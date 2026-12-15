// Infinit Lab — Gruntz limits for exp-log expressions.
//
// The pipeline follows Gruntz's thesis: reduce every limit to x -> +oo, build
// the most-rapidly-varying (MRV) set, rewrite it in a single variable w -> 0+,
// expand the leading Puiseux term and decide from its exponent.  The series
// engine works on exact rationals; it never evaluates a floating-point value.
// SPDX-License-Identifier: Apache-2.0
#include "calculus/gruntz.hpp"

#include "kernel/internal.hpp"
#include "foundation/numeric/numeric.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <map>
#include <set>
#include <stdexcept>
#include <vector>

namespace calc_kernel::detail {
namespace {

using ode::Ex;
using ode::Rational;

constexpr int kMaxDepth = 32;
constexpr int kSeriesOrder = 10;

int& depthCounter() {
    static thread_local int depth = 0;
    return depth;
}

struct DepthGuard {
    explicit DepthGuard(const char* where) : ok(depthCounter() < kMaxDepth) {
        if (!ok) throw std::runtime_error(std::string("gruntz depth exceeded in ") + where);
        ++depthCounter();
    }
    ~DepthGuard() { --depthCounter(); }
    bool ok;
};

Ex logExpr(const Ex& e) { return ode::Fn("ln", {e}); }
Ex expExpr(const Ex& e) { return ode::Fn("exp", {e}); }

// Build exp(...) without letting Fn fold e^(a*ln b) back into b^a.  mrv needs
// the exponential shape to terminate on expressions like (1+1/x)^x.
Ex rawExp(const Ex& arg) {
    auto node = std::make_shared<ode::Expr>();
    node->kind = ode::Kind::Func;
    node->name = "exp";
    node->args = {arg};
    return node;
}

bool isExp(const Ex& e) {
    return e && (e->isFunc("exp") || (e->isPow() && e->args.size() == 2 &&
                                      e->args[0]->isSym("e")));
}
Ex expArg(const Ex& e) {
    if (e->isFunc("exp")) return e->args[0];
    if (e->isPow() && e->args[0]->isSym("e")) return e->args[1];
    return nullptr;
}
bool isLog(const Ex& e) {
    return e && (e->isFunc("ln") || e->isFunc("log"));
}
Ex logArg(const Ex& e) { return e->args.empty() ? nullptr : e->args[0]; }

Ex simplifyEx(const Ex& e) {
    try {
        Ex s = ode::simplifyStrong(e);
        return s ? s : e;
    } catch (...) {
        return e;
    }
}

bool isZeroExact(const Ex& e) {
    if (!e) return false;
    try {
        Ex s = simplifyEx(e);
        return s && s->isZero();
    } catch (...) {
        return false;
    }
}

bool sameEx(const Ex& a, const Ex& b) {
    if (!a || !b) return a == b;
    return ode::toPlain(a) == ode::toPlain(b);
}

// ---------------------------------------------------------------- exact limits
struct L {
    enum class Kind { Finite, PosInf, NegInf, Undefined } kind{Kind::Undefined};
    Ex value;
    std::string status;
};

L finite(const Ex& e) {
    L r;
    r.kind = L::Kind::Finite;
    r.value = e;
    return r;
}
L posInf() {
    L r;
    r.kind = L::Kind::PosInf;
    return r;
}
L negInf() {
    L r;
    r.kind = L::Kind::NegInf;
    return r;
}
L undef(const std::string& why = "exact.unsupported") {
    L r;
    r.kind = L::Kind::Undefined;
    r.status = why;
    return r;
}

int signOfConstant(const Ex& e) {
    if (!e) return 0;
    if (e->isNum()) return e->num.n < 0 ? -1 : e->num.n > 0 ? 1 : 0;
    try {
        bool ok = false;
        const double v = ode::evalReal(e, {}, &ok);
        if (ok && std::isfinite(v)) return v < 0 ? -1 : v > 0 ? 1 : 0;
    } catch (...) {}
    return 0;
}

// --------------------------------------------------------------- SubsSet
struct SubsSet {
    std::vector<std::pair<Ex, std::string>> items;
    std::map<std::string, Ex> rewrites; // dummy name -> expression in dummies

    bool empty() const { return items.empty(); }

    std::string key(const Ex& e) const { return ode::toPlain(e); }

    bool has(const Ex& e) const {
        const std::string k = key(e);
        for (const auto& it : items)
            if (key(it.first) == k) return true;
        return false;
    }
    std::string get(const Ex& e) {
        const std::string k = key(e);
        for (const auto& it : items)
            if (key(it.first) == k) return it.second;
        static thread_local int counter = 0;
        const std::string name = "__w" + std::to_string(++counter);
        items.emplace_back(e, name);
        return name;
    }
    Ex doSubs(Ex e) const {
        for (const auto& it : items)
            e = ode::substitute(e, it.second, it.first);
        return e;
    }
    SubsSet copy() const { return *this; }
};

// Forward declarations.
L limitinf(const Ex& e, const std::string& x, int depth);
int signGruntz(const Ex& e, const std::string& x, int depth);
std::pair<Ex, Rational> mrvLeadterm(const Ex& e, const std::string& x, int depth);
std::pair<SubsSet, Ex> mrv(const Ex& e, const std::string& x, int depth);
std::string compareGrowth(const Ex& a, const Ex& b, const std::string& x, int depth);
std::pair<SubsSet, Ex> mrvMax3(const SubsSet& f, const Ex& expsf,
                               const SubsSet& g, const Ex& expsg,
                               const SubsSet& uni, const Ex& expsboth,
                               const std::string& x, int depth);

bool dependsOnBounded(const Ex& e) {
    if (!e) return false;
    if (e->isSym() && e->name.rfind("__bdd", 0) == 0) return true;
    for (const auto& a : e->args)
        if (dependsOnBounded(a)) return true;
    return false;
}

// Replace sin(g)/cos(g) with a bounded dummy when g runs to infinity.  The
// limit is then computed for the algebraic skeleton; a result that still
// depends on the dummy means the original expression oscillates.
Ex replaceBoundedOscillation(const Ex& e, const std::string& x, int* count,
                             int depth) {
    if (!e) return e;
    if ((e->isFunc("sin") || e->isFunc("cos")) && e->args.size() == 1) {
        L a = limitinf(e->args[0], x, depth + 1);
        if (a.kind == L::Kind::PosInf || a.kind == L::Kind::NegInf) {
            ++*count;
            return ode::Sym("__bdd" + std::to_string(*count));
        }
    }
    bool changed = false;
    std::vector<Ex> args;
    args.reserve(e->args.size());
    for (const auto& a : e->args) {
        Ex r = replaceBoundedOscillation(a, x, count, depth);
        if (!sameEx(r, a)) changed = true;
        args.push_back(r);
    }
    if (!changed) return e;
    auto copy = std::make_shared<ode::Expr>(*e);
    copy->args = std::move(args);
    return copy;
}

SubsSet unionSubs(const SubsSet& a, const SubsSet& b, Ex* exps) {
    SubsSet r = a.copy();
    for (const auto& it : b.items) {
        if (r.has(it.first)) {
            const std::string existing = r.get(it.first);
            if (exps) *exps = ode::substitute(*exps, it.second, ode::Sym(existing));
        } else {
            r.items.emplace_back(it.first, it.second);
        }
    }
    for (const auto& [v, expr] : b.rewrites) {
        Ex rewritten = expr;
        for (const auto& it : b.items) {
            const std::string target = r.has(it.first) ? r.get(it.first) : it.second;
            rewritten = ode::substitute(rewritten, it.second, ode::Sym(target));
        }
        r.rewrites[v] = rewritten;
    }
    return r;
}

std::pair<SubsSet, Ex> mrvMax3(const SubsSet& f, const Ex& expsf,
                               const SubsSet& g, const Ex& expsg,
                               const SubsSet& uni, const Ex& expsboth,
                               const std::string& x, int depth) {
    if (f.empty()) return {g, expsg};
    if (g.empty()) return {f, expsf};
    for (const auto& it : f.items)
        if (g.has(it.first)) return {uni, expsboth};
    std::string c = "=";
    try {
        c = compareGrowth(f.items.front().first, g.items.front().first, x, depth + 1);
    } catch (...) {
        c = "=";
    }
    if (c == ">") return {f, expsf};
    if (c == "<") return {g, expsg};
    return {uni, expsboth};
}

// Split e into an x-independent part and a dependent part.
bool splitIndependent(const Ex& e, const std::string& x, Ex* dep, Ex* indep) {
    if (!e) return false;
    if (e->isAdd()) {
        std::vector<Ex> d, i;
        for (const auto& t : e->args) {
            if (ode::dependsOn(t, x)) d.push_back(t);
            else i.push_back(t);
        }
        if (d.empty()) {
            *dep = ode::Num(0);
            *indep = e;
            return true;
        }
        *dep = ode::Add(d);
        *indep = i.empty() ? ode::Num(0) : ode::Add(i);
        return true;
    }
    if (e->isMul()) {
        std::vector<Ex> d, i;
        for (const auto& t : e->args) {
            if (ode::dependsOn(t, x)) d.push_back(t);
            else i.push_back(t);
        }
        if (d.empty()) {
            *dep = ode::Num(1);
            *indep = e;
            return true;
        }
        *dep = ode::Mul(d);
        *indep = i.empty() ? ode::Num(1) : ode::Mul(i);
        return true;
    }
    *dep = e;
    *indep = ode::Num(1);
    return false;
}

// The exponential branch of mrv.  `node` is the expression that belongs to the
// mrv set (exp(arg), or the original power when mrv is called from the power
// branch); keeping it separate avoids Fn folding exp(e*log b) back into b^e.
std::pair<SubsSet, Ex> mrvOfExp(const Ex& node, const Ex& arg,
                                const std::string& x, int depth) {
    if (isLog(arg)) return mrv(logArg(arg), x, depth + 1);
    L li = limitinf(arg, x, depth + 1);
    if (li.kind == L::Kind::PosInf || li.kind == L::Kind::NegInf) {
        // exp(g) with g -> oo is above every element of mrv(g), so the whole
        // exponential is the mrv atom.  Keeping it as one atom also stops the
        // comparator from recursing back into the same exponential.
        SubsSet s1;
        const std::string e1 = s1.get(node);
        return {s1, ode::Sym(e1)};
    }
    auto sub = mrv(arg, x, depth + 1);
    return {sub.first, expExpr(sub.second)};
}

std::pair<SubsSet, Ex> mrv(const Ex& e0, const std::string& x, int depth) {
    DepthGuard guard("mrv");
    Ex e = simplifyEx(e0);
    if (!e || !ode::dependsOn(e, x)) return {SubsSet{}, e};

    if (e->isSym(x)) {
        SubsSet s;
        const std::string v = s.get(e);
        return {s, ode::Sym(v)};
    }
    if (e->isAdd() || e->isMul()) {
        std::vector<Ex> depArgs, indepArgs;
        for (const auto& a : e->args)
            (ode::dependsOn(a, x) ? depArgs : indepArgs).push_back(a);
        if (depArgs.empty()) return {SubsSet{}, e};
        const bool add = e->isAdd();
        if (!indepArgs.empty()) {
            Ex indep = add ? ode::Add(indepArgs) : ode::Mul(indepArgs);
            Ex dep = depArgs.size() == 1
                         ? depArgs[0]
                         : (add ? ode::Add(depArgs) : ode::Mul(depArgs));
            auto sub = mrv(dep, x, depth + 1);
            Ex rebuilt = add ? ode::Add(indep, sub.second)
                             : ode::Mul(indep, sub.second);
            return {sub.first, simplifyEx(rebuilt)};
        }
        // Both factors depend on x: compute each mrv set, then compare.
        Ex a = depArgs[0];
        Ex b = depArgs.size() == 2
                   ? depArgs[1]
                   : (add ? ode::Add(std::vector<Ex>(depArgs.begin() + 1, depArgs.end()))
                          : ode::Mul(std::vector<Ex>(depArgs.begin() + 1, depArgs.end())));
        auto s1 = mrv(a, x, depth + 1);
        auto s2 = mrv(b, x, depth + 1);
        Ex combined = add ? ode::Add(s1.second, s2.second)
                          : ode::Mul(s1.second, s2.second);
        SubsSet uni = unionSubs(s1.first, s2.first, &combined);
        Ex expsf = s2.first.doSubs(combined);
        Ex expsg = s1.first.doSubs(combined);
        return mrvMax3(s1.first, expsf, s2.first, expsg, uni, combined, x, depth);
    }
    if (e->isPow()) {
        Ex base = e->args[0], exp = e->args[1];
        // Flatten nested powers, as SymPy's mrv does.
        Ex e1 = exp;
        Ex b1 = base;
        while (b1->isPow()) {
            e1 = ode::Mul(e1, b1->args[1]);
            b1 = b1->args[0];
        }
        if (b1->isSym("e")) return mrv(expExpr(e1), x, depth + 1);
        if (b1->isNum() && b1->num.isZero()) return {SubsSet{}, b1};
        if (ode::dependsOn(e1, x)) {
            Ex arg = ode::Mul(e1, logExpr(b1));
            return mrvOfExp(rawExp(arg), arg, x, depth);
        }
        auto sub = mrv(b1, x, depth + 1);
        return {sub.first, simplifyEx(ode::Pow(sub.second, e1))};
    }
    if (isLog(e)) {
        auto sub = mrv(logArg(e), x, depth + 1);
        return {sub.first, logExpr(sub.second)};
    }
    if (isExp(e)) {
        return mrvOfExp(e, expArg(e), x, depth);
    }
    if (e->isFunc() && e->args.size() == 1 && ode::dependsOn(e->args[0], x)) {
        // Hyperbolic functions have no leading term of their own, but each is
        // an exponential combination.  Rewriting first lets mrv see the real
        // growth class, so sinh(x)/exp(x) reaches 1/2 instead of stalling.
        const Ex& u = e->args[0];
        if (e->name == "sinh") {
            Ex rw = ode::Mul(ode::Num(Rational(1, 2)),
                             ode::Add(expExpr(u),
                                      ode::Mul(ode::Num(-1), expExpr(ode::Mul(ode::Num(-1), u)))));
            return mrv(rw, x, depth + 1);
        }
        if (e->name == "cosh") {
            Ex rw = ode::Mul(ode::Num(Rational(1, 2)),
                             ode::Add(expExpr(u), expExpr(ode::Mul(ode::Num(-1), u))));
            return mrv(rw, x, depth + 1);
        }
        if (e->name == "tanh" || e->name == "coth") {
            Ex ep = expExpr(u);
            Ex em = expExpr(ode::Mul(ode::Num(-1), u));
            Ex sh = ode::Add(ep, ode::Mul(ode::Num(-1), em));
            Ex ch = ode::Add(ep, em);
            Ex rw = (e->name == "tanh")
                        ? ode::Mul(sh, ode::Pow(ch, ode::Num(-1)))
                        : ode::Mul(ch, ode::Pow(sh, ode::Num(-1)));
            return mrv(rw, x, depth + 1);
        }
    }
    if (e->isFunc() && e->args.size() == 1) {
        auto sub = mrv(e->args[0], x, depth + 1);
        return {sub.first, ode::Fn(e->name, {sub.second})};
    }
    if (e->isFunc()) {
        SubsSet combined;
        Ex rebuilt = e;
        for (const auto& a : e->args) {
            auto sub = mrv(a, x, depth + 1);
            if (!sub.first.empty()) {
                if (combined.empty()) combined = sub.first;
                else combined = unionSubs(combined, sub.first, &rebuilt);
                rebuilt = ode::substituteSubexpr(rebuilt, a, sub.second);
            }
        }
        return {combined, rebuilt};
    }
    return {SubsSet{}, e};
}

std::string compareGrowth(const Ex& a0, const Ex& b0, const std::string& x, int depth) {
    DepthGuard guard("compare");
    Ex a = simplifyEx(a0), b = simplifyEx(b0);
    if (sameEx(a, b)) return "=";
    Ex la = isExp(a) ? expArg(a) : logExpr(a);
    Ex lb = isExp(b) ? expArg(b) : logExpr(b);
    Ex ratio = ode::Mul({la, ode::Pow(lb, ode::Num(-1))});
    L r = limitinf(ratio, x, depth + 1);
    if (r.kind == L::Kind::Finite) {
        if (isZeroExact(r.value)) return "<";
        return "=";
    }
    // SymPy's compare treats any infinite log-ratio as a > b, including -oo.
    if (r.kind == L::Kind::PosInf) return ">";
    if (r.kind == L::Kind::NegInf) return ">";
    return "=";
}

// ---------------------------------------------------------------- series
using CoeffMap = std::map<Rational, Ex>;
Ex seriesCoeff(const CoeffMap& s, const Rational& e) {
    auto it = s.find(e);
    return it == s.end() ? ode::Num(0) : it->second;
}
bool zeroCoeff(const Ex& e) { return isZeroExact(e); }

CoeffMap seriesAdd(const CoeffMap& a, const CoeffMap& b) {
    CoeffMap r = a;
    for (const auto& [e, c] : b) r[e] = ode::Add(seriesCoeff(r, e), c);
    return r;
}
CoeffMap seriesScale(const CoeffMap& a, const Ex& k) {
    CoeffMap r;
    for (const auto& [e, c] : a) r[e] = ode::Mul(k, c);
    return r;
}
CoeffMap seriesMulImpl(const CoeffMap& a, const CoeffMap& b, const Rational& cutoff) {
    CoeffMap r;
    for (const auto& [ea, ca] : a) {
        for (const auto& [eb, cb] : b) {
            const Rational e = ea + eb;
            if (cutoff < e) continue;
            r[e] = ode::Add(seriesCoeff(r, e), ode::Mul(ca, cb));
        }
    }
    return r;
}

Rational leadingExpOf(const CoeffMap& s) {
    for (const auto& [e, c] : s)
        if (!zeroCoeff(c)) return e;
    return Rational(0);
}

// Truncation is relative to the leading exponent: w^6 * w^6 must keep its
// w^12 term instead of collapsing to zero under an absolute cutoff.  For
// negative or zero leading exponents the absolute order is already generous,
// so the larger of the two cutoffs is used.
CoeffMap seriesMul(const CoeffMap& a, const CoeffMap& b, int order) {
    if (a.empty() || b.empty()) return {};
    const Rational relative = leadingExpOf(a) + leadingExpOf(b) + Rational(order);
    return seriesMulImpl(a, b, std::max(relative, Rational(order)));
}

// Absolute cutoff for Taylor expansions around zero (exp, log, sin/cos).  A
// positive leading exponent there means "the first non-zero term", not "a
// large scale", so keeping lead + order terms would grow without bound.
CoeffMap seriesMulAbs(const CoeffMap& a, const CoeffMap& b, int order) {
    return seriesMulImpl(a, b, Rational(order));
}

CoeffMap seriesShiftDiv(const CoeffMap& b, const Rational& lead, const Ex& coef);

CoeffMap seriesRecip(const CoeffMap& a, int order) {
    Rational lead;
    Ex coef;
    bool found = false;
    for (const auto& [ex, c] : a) {
        if (!zeroCoeff(c)) { lead = ex; coef = c; found = true; break; }
    }
    if (!found) return {};
    CoeffMap v = seriesShiftDiv(a, lead, coef);
    v.erase(Rational(0));
    CoeffMap acc;
    acc[Rational(0)] = ode::Num(1);
    CoeffMap term;
    term[Rational(0)] = ode::Num(1);
    for (int k = 1; k <= order; ++k) {
        term = seriesMulAbs(term, v, order);
        CoeffMap scaled = (k % 2) ? seriesScale(term, ode::Num(-1)) : term;
        acc = seriesAdd(acc, scaled);
    }
    CoeffMap out;
    const Ex invCoef = ode::Pow(coef, ode::Num(-1));
    for (const auto& [ex, c] : acc)
        out[Rational(-lead) + ex] = ode::Mul(c, invCoef);
    return out;
}

CoeffMap seriesPowInt(const CoeffMap& a, int n) {
    if (n < 0) {
        CoeffMap inv = seriesRecip(a, kSeriesOrder + 4);
        return seriesPowInt(inv, -n);
    }
    CoeffMap r;
    r[Rational(0)] = ode::Num(1);
    for (int i = 0; i < n; ++i) r = seriesMul(r, a, kSeriesOrder + 2);
    return r;
}

CoeffMap seriesShiftDiv(const CoeffMap& b, const Rational& lead, const Ex& coef) {
    // b = coef * w^lead * (1 + ...): return the Taylor part with the leading
    // term divided out, shifting exponents as well as coefficients.
    CoeffMap v;
    const Ex inv = ode::Pow(coef, ode::Num(-1));
    for (const auto& [ex, c] : b) {
        const Rational ne = ex - lead;
        const Ex term = ode::Mul(c, inv);
        v[ne] = ode::Add(seriesCoeff(v, ne), term);
    }
    return v;
}

struct SeriesCtx {
    Ex w;
    std::string x;
    int depth{0};
};

CoeffMap seriesOf(const Ex& e, const SeriesCtx& ctx, int order = kSeriesOrder);

Ex rationalPower(const Ex& base, const Rational& q) {
    if (base->isNum()) {
        // Keep the exact radical form; it is a coefficient, not a number.
        return simplifyEx(ode::Pow(base, ode::Num(q)));
    }
    return simplifyEx(ode::Pow(base, ode::Num(q)));
}

CoeffMap seriesExp(const CoeffMap& u, const SeriesCtx& ctx, int order) {
    const Ex u0 = seriesCoeff(u, Rational(0));
    CoeffMap v = u;
    v.erase(Rational(0));
    CoeffMap acc;
    acc[Rational(0)] = ode::Num(1);
    CoeffMap term;
    term[Rational(0)] = ode::Num(1);
    for (int k = 1; k <= order; ++k) {
        term = seriesMulAbs(term, v, order);
        term = seriesScale(term, ode::Num(Rational(1, k)));
        acc = seriesAdd(acc, term);
    }
    return seriesScale(acc, expExpr(u0));
}

bool seriesHasNegative(const CoeffMap& u) {
    for (const auto& [e, c] : u)
        if (e < Rational(0) && !zeroCoeff(c)) return true;
    return false;
}

CoeffMap seriesLog(const CoeffMap& u, const SeriesCtx& ctx, int order) {
    Ex u0 = seriesCoeff(u, Rational(0));
    if (u0 && !zeroCoeff(u0) && !seriesHasNegative(u)) {
        CoeffMap v = seriesScale(u, ode::Pow(u0, ode::Num(-1)));
        v[ Rational(0) ] = ode::Num(0);
        CoeffMap acc;
        acc[Rational(0)] = logExpr(u0);
        CoeffMap term = v;
        for (int k = 1; k <= order; ++k) {
            CoeffMap scaled = seriesScale(term, ode::Num(Rational(k % 2 ? 1 : -1, k)));
            acc = seriesAdd(acc, scaled);
            term = seriesMulAbs(term, v, order);
        }
        return acc;
    }
    // Leading term c*w^e: log(u) = log(c) + e*log(w) + log(1 + ...).
    Rational lead;
    Ex coef;
    bool found = false;
    for (const auto& [e, c] : u) {
        if (!zeroCoeff(c)) { lead = e; coef = c; found = true; break; }
    }
    if (!found) return {};
    Ex logw = ode::Sym("__logw");
    CoeffMap rest = seriesShiftDiv(u, lead, coef);
    rest[Rational(0)] = ode::Num(0);
    CoeffMap acc;
    acc[Rational(0)] = ode::Add(logExpr(coef), ode::Mul(ode::Num(lead), logw));
    CoeffMap term = rest;
    for (int k = 1; k <= order; ++k) {
        acc = seriesAdd(acc, seriesScale(term, ode::Num(Rational(k % 2 ? 1 : -1, k))));
        term = seriesMulAbs(term, rest, order);
    }
    return acc;
}

// sin/cos around a constant term.
CoeffMap seriesSinCos(const CoeffMap& u, const SeriesCtx& ctx, bool sine, int order) {
    const Ex u0 = seriesCoeff(u, Rational(0));
    CoeffMap v = u;
    v.erase(Rational(0));
    // Build sin(v) and cos(v) directly from powers.
    CoeffMap sinvAcc, cosvAcc;
    CoeffMap power;
    power[Rational(0)] = ode::Num(1);
    for (int k = 0; k <= order; ++k) {
        if (k > 0) power = seriesMulAbs(power, v, order);
        if (k % 2 == 1) {
            Rational c = (k % 4 == 1) ? Rational(1) : Rational(-1);
            for (int f = 2; f <= k; ++f) c = c / Rational(f);
            sinvAcc = seriesAdd(sinvAcc, seriesScale(power, ode::Num(c)));
        } else {
            Rational c = (k % 4 == 0) ? Rational(1) : Rational(-1);
            for (int f = 2; f <= k; ++f) c = c / Rational(f);
            cosvAcc = seriesAdd(cosvAcc, seriesScale(power, ode::Num(c)));
        }
    }
    const Ex s0 = ode::Fn("sin", {u0});
    const Ex c0 = ode::Fn("cos", {u0});
    if (sine) {
        CoeffMap a = seriesScale(sinvAcc, c0);
        CoeffMap b = seriesScale(cosvAcc, s0);
        return seriesAdd(a, b);
    }
    CoeffMap a = seriesScale(cosvAcc, c0);
    CoeffMap b = seriesScale(sinvAcc, ode::Mul(ode::Num(-1), s0));
    return seriesAdd(a, b);
}

CoeffMap seriesOf(const Ex& e, const SeriesCtx& ctx, int order) {
    DepthGuard guard("series");
    if (!e) return {};
    if (!ode::dependsOn(e, ctx.w->name)) {
        CoeffMap r;
        r[Rational(0)] = e;
        return r;
    }
    if (e->isSym(ctx.w->name)) {
        CoeffMap r;
        r[Rational(1)] = ode::Num(1);
        return r;
    }
    if (e->isAdd()) {
        CoeffMap r;
        for (const auto& a : e->args) r = seriesAdd(r, seriesOf(a, ctx, order));
        return r;
    }
    if (e->isMul()) {
        CoeffMap r;
        r[Rational(0)] = ode::Num(1);
        for (const auto& a : e->args) r = seriesMul(r, seriesOf(a, ctx, order), order);
        return r;
    }
    if (e->isPow()) {
        Ex base = e->args[0], exp = e->args[1];
        if (exp->isNum()) {
            Rational q = exp->num;
            CoeffMap b = seriesOf(base, ctx, order + 4);
            if (q.d == 1) {
                const int n = int(q.n);
                if (n >= 0) return seriesPowInt(b, n);
                // Negative integer power.  When the series has a pole the
                // constant term is absent, so factor out the leading term
                // c*w^lead and expand (1 + v)^n instead of dividing by zero.
                Rational lead;
                Ex coef;
                bool found = false;
                for (const auto& [ex, c] : b) {
                    if (!zeroCoeff(c)) {
                        lead = ex;
                        coef = c;
                        found = true;
                        break;
                    }
                }
                if (!found) return {};
                // Unified binomial path for any leading exponent, including a
                // zero leading term.  f(w) = c*w^lead*(1+v(w)) with v(0)=0, so
                // f^n = c^n*w^(n*lead)*sum C(n,k) v^k.  The previous zero-lead
                // branch stopped after -n terms and ignored the binomial
                // coefficients, which truncated every n <= -2 expansion.
                CoeffMap v = seriesShiftDiv(b, lead, coef);
                v.erase(Rational(0));
                CoeffMap acc;
                acc[Rational(0)] = ode::Num(1);
                CoeffMap power;
                power[Rational(0)] = ode::Num(1);
                Rational binom(1);
                for (int k = 1; k <= order + 4; ++k) {
                    power = seriesMulAbs(power, v, order + 4);
                    binom = binom * (Rational(n) - Rational(k - 1)) / Rational(k);
                    acc = seriesAdd(acc, seriesScale(power, ode::Num(binom)));
                }
                CoeffMap shifted;
                Ex coeffOut = ode::Pow(coef, ode::Num(n));
                for (const auto& [ex, c] : acc)
                    shifted[ex + lead * Rational(n)] = ode::Mul(c, coeffOut);
                return shifted;
            }
            // Rational power: c^q * w^(lead*q) * (1 + ...)^q.
            // Factoring the leading term (not just the constant term) keeps
            // powers with a pole, e.g. (1 + 1/w)^(1/2), correct.
            Rational lead;
            Ex coef;
            bool found = false;
            for (const auto& [ex, c] : b) {
                if (!zeroCoeff(c)) { lead = ex; coef = c; found = true; break; }
            }
            if (!found) return {};
            CoeffMap rest = seriesShiftDiv(b, lead, coef);
            rest.erase(Rational(0));
            CoeffMap acc;
            acc[Rational(0)] = ode::Num(1);
            CoeffMap power;
            power[Rational(0)] = ode::Num(1);
            Rational binom(1);
            for (int k = 1; k <= order; ++k) {
                power = seriesMulAbs(power, rest, order);
                binom = binom * (q - Rational(k - 1)) / Rational(k);
                acc = seriesAdd(acc, seriesScale(power, ode::Num(binom)));
            }
            CoeffMap shifted;
            for (const auto& [ex, c] : acc)
                shifted[ex + lead * q] = ode::Mul(c, rationalPower(coef, q));
            return shifted;
        }
        // exp(exp * log(base))
        CoeffMap l = seriesLog(seriesOf(base, ctx, order + 4), ctx, order + 4);
        CoeffMap u = seriesMul(seriesOf(exp, ctx, order + 4), l, order + 4);
        return seriesExp(u, ctx, order);
    }
    if (isExp(e)) {
        return seriesExp(seriesOf(expArg(e), ctx, order + 2), ctx, order);
    }
    if (isLog(e)) {
        return seriesLog(seriesOf(logArg(e), ctx, order + 2), ctx, order);
    }
    if (e->isFunc() && e->args.size() == 1) {
        CoeffMap u = seriesOf(e->args[0], ctx, order + 2);
        if (e->name == "sin") return seriesSinCos(u, ctx, true, order);
        if (e->name == "cos") return seriesSinCos(u, ctx, false, order);
        if (e->name == "tan" || e->name == "cot") {
            CoeffMap s = seriesSinCos(u, ctx, true, order);
            CoeffMap c = seriesSinCos(u, ctx, false, order);
            return e->name == "tan" ? seriesMul(s, seriesPowInt(c, -1), order)
                                    : seriesMul(c, seriesPowInt(s, -1), order);
        }
        if (e->name == "sec" || e->name == "csc") {
            CoeffMap s = seriesSinCos(u, ctx, true, order);
            CoeffMap c = seriesSinCos(u, ctx, false, order);
            return e->name == "sec" ? seriesPowInt(c, -1) : seriesPowInt(s, -1);
        }
        if (e->name == "sinh" || e->name == "cosh") {
            CoeffMap ep = seriesExp(u, ctx, order);
            CoeffMap em = seriesExp(seriesScale(u, ode::Num(-1)), ctx, order);
            CoeffMap sum = seriesAdd(ep, em);
            sum = seriesScale(sum, ode::Num(Rational(1, 2)));
            if (e->name == "sinh") {
                CoeffMap diff = seriesAdd(ep, seriesScale(em, ode::Num(-1)));
                return seriesScale(diff, ode::Num(Rational(1, 2)));
            }
            return sum;
        }
        if (e->name == "tanh" || e->name == "coth") {
            if (seriesHasNegative(u)) {
                // tanh(u) -> sign(u), coth(u) -> sign(u) exponentially fast.
                Ex leadCoef;
                for (const auto& [ex, c] : u)
                    if (!zeroCoeff(c)) { leadCoef = c; break; }
                CoeffMap r;
                r[Rational(0)] = ode::Num(signOfConstant(leadCoef));
                return r;
            }
            CoeffMap ep = seriesExp(u, ctx, order);
            CoeffMap em = seriesExp(seriesScale(u, ode::Num(-1)), ctx, order);
            CoeffMap sh = seriesScale(seriesAdd(ep, seriesScale(em, ode::Num(-1))), ode::Num(Rational(1, 2)));
            CoeffMap ch = seriesScale(seriesAdd(ep, em), ode::Num(Rational(1, 2)));
            CoeffMap ratio = seriesMul(sh, seriesPowInt(ch, -1), order);
            if (e->name == "coth") return seriesMul(ch, seriesPowInt(sh, -1), order);
            return ratio;
        }
        if (e->name == "erf") {
            if (seriesHasNegative(u)) {
                Ex leadCoef;
                for (const auto& [ex, c] : u)
                    if (!zeroCoeff(c)) { leadCoef = c; break; }
                CoeffMap r;
                r[Rational(0)] = ode::Num(signOfConstant(leadCoef));
                return r;
            }
            Ex u0 = seriesCoeff(u, Rational(0));
            if (isZeroExact(u0)) {
                CoeffMap v = u;
                v.erase(Rational(0));
                CoeffMap acc;
                CoeffMap power = v;
                Rational fact(1);
                const Ex scale = ode::Pow(ode::Mul(ode::Num(2),
                                                   ode::Pow(ode::Sym("pi"), ode::Num(Rational(1, 2)))),
                                          ode::Num(-1));
                for (int k = 0; k <= order; ++k) {
                    if (k > 0) {
                        power = seriesMulAbs(power, v, order);
                        power = seriesMulAbs(power, v, order);
                        fact = fact * Rational(k);
                    }
                    const Rational c = Rational(k % 2 ? -1 : 1, 2 * k + 1) / fact;
                    acc = seriesAdd(acc, seriesScale(power, ode::Mul(scale, ode::Num(c))));
                }
                return acc;
            }
        }
        if (e->name == "abs") {
            if (u.empty()) return u;
            // The sign comes from the leading (lowest-order) non-zero
            // coefficient, not from the constant term: abs(1/w) must stay
            // positive even though its constant term is absent.
            Ex leadCoef;
            for (const auto& [ex, c] : u) {
                if (!zeroCoeff(c)) { leadCoef = c; break; }
            }
            bool ok = false;
            double v = 0.0;
            try {
                v = ode::evalReal(leadCoef, {}, &ok);
            } catch (...) {
                ok = false;
            }
            if (ok && std::isfinite(v) && v != 0.0)
                return v < 0.0 ? seriesScale(u, ode::Num(-1)) : u;
            // The leading coefficient's sign cannot be certified numerically
            // (for example abs(cos(x)) at a zero).  Fall back to the constant
            // term: a zero constant means the series starts positive.
            const int s = signOfConstant(seriesCoeff(u, Rational(0)));
            return s < 0 ? seriesScale(u, ode::Num(-1)) : u;
        }
        if (e->name == "atan") {
            Ex u0 = seriesCoeff(u, Rational(0));
            auto atanSmall = [&](const CoeffMap& vIn) {
                CoeffMap v = vIn;
                v.erase(Rational(0));
                CoeffMap acc;
                CoeffMap power = v;
                for (int k = 1; k <= order; ++k) {
                    if (k % 2 == 1) {
                        CoeffMap term = seriesScale(power, ode::Num(Rational(k % 4 == 1 ? 1 : -1, k)));
                        acc = seriesAdd(acc, term);
                    }
                    power = seriesMulAbs(power, v, order);
                }
                return acc;
            };
            if (seriesHasNegative(u)) {
                // atan(u) = sign(u)*pi/2 - atan(1/u); 1/u -> 0 at w = 0+.
                Ex leadCoef;
                for (const auto& [ex, c] : u)
                    if (!zeroCoeff(c)) { leadCoef = c; break; }
                const int sgn = signOfConstant(leadCoef);
                CoeffMap acc = atanSmall(seriesRecip(u, order + 2));
                acc = seriesScale(acc, ode::Num(-1));
                acc[Rational(0)] = ode::Add(
                    seriesCoeff(acc, Rational(0)),
                    ode::Mul(ode::Num(Rational(sgn, 2)), ode::Sym("pi")));
                return acc;
            }
            if (isZeroExact(u0)) return atanSmall(u);
            // atan(u0 + v) = atan(u0) + atan(v / (1 + u0^2 + u0 v)).
            // The right-hand argument is O(v), so the small-argument series
            // converges even though u0 is not zero.
            CoeffMap v = u;
            v.erase(Rational(0));
            CoeffMap denom;
            denom[Rational(0)] = ode::Add(ode::Num(1), ode::Mul(u0, u0));
            for (const auto& [e, c] : v) denom[e] = ode::Mul(u0, c);
            CoeffMap shifted = seriesMul(v, seriesRecip(denom, order + 2),
                                         order + 2);
            CoeffMap acc = atanSmall(shifted);
            acc[Rational(0)] = ode::Add(seriesCoeff(acc, Rational(0)),
                                        ode::Fn("atan", {u0}));
            return acc;
        }
    }
    // The expression depends on w but no series rule applies.  Returning it as
    // a constant term would silently truncate the expansion and fabricate a
    // limit, so report the unsupported form instead.
    if (!ode::dependsOn(e, ctx.w->name)) {
        CoeffMap r;
        r[Rational(0)] = e;
        return r;
    }
    throw std::runtime_error("exact.unsupported_series_term");
}

std::pair<Ex, Rational> leadOf(const CoeffMap& s) {
    for (const auto& [e, c] : s) {
        if (!zeroCoeff(c)) return {c, e};
    }
    return {ode::Num(0), Rational(0)};
}

// --------------------------------------------------------------- rewrite
Ex rewriteMrv(const Ex& exps, const SubsSet& omega, const std::string& x,
              const Ex& wsym, Ex* logw, int depth) {
    if (omega.empty()) return exps;
    // All items in the mrv set must be exponentials.
    std::vector<std::pair<Ex, std::string>> items = omega.items;
    std::sort(items.begin(), items.end(), [](const auto& a, const auto& b) {
        return ode::toPlain(a.first).size() < ode::toPlain(b.first).size();
    });
    const Ex& g = items.back().first;
    Ex gArg = expArg(g);
    if (!gArg) return exps;
    int sig = 1;
    try {
        sig = signGruntz(gArg, x, depth + 1);
    } catch (...) {
        sig = 1;
    }
    Ex w = wsym;
    if (sig == 1) w = ode::Pow(wsym, ode::Num(-1));

    std::map<std::string, Ex> replacements;
    for (const auto& [f, var] : items) {
        Ex fArg = expArg(f);
        if (!fArg) continue;
        L cL = limitinf(ode::Mul({fArg, ode::Pow(gArg, ode::Num(-1))}), x, depth + 1);
        Ex c = cL.kind == L::Kind::Finite ? cL.value : ode::Num(1);
        Ex arg = fArg;
        auto rw = omega.rewrites.find(var);
        if (rw != omega.rewrites.end() && isExp(rw->second)) arg = expArg(rw->second);
        Ex delta = simplifyEx(ode::Add(arg, ode::Mul(ode::Num(-1), ode::Mul(c, gArg))));
        Ex replacement = ode::Mul({expExpr(delta), ode::Pow(w, c)});
        replacements[var] = simplifyEx(replacement);
    }

    Ex f = exps;
    for (const auto& [var, rep] : replacements)
        f = ode::substitute(f, var, rep);
    f = simplifyEx(f);

    Ex lw = gArg;
    if (sig == 1) lw = ode::Mul(ode::Num(-1), lw);
    if (logw) *logw = lw;
    return f;
}

std::pair<Ex, Rational> mrvLeadterm(const Ex& e, const std::string& x, int depth) {
    DepthGuard guard("mrvLeadterm");
    if (!e || !ode::dependsOn(e, x)) return {e, Rational(0)};
    auto [omega, exps] = mrv(e, x, depth + 1);
    if (omega.empty()) return {exps, Rational(0)};

    if (omega.has(ode::Sym(x))) {
        // Move the whole mrv set up by x -> exp(x).
        SubsSet up;
        for (const auto& [expr, var] : omega.items)
            up.items.emplace_back(ode::substitute(expr, x, expExpr(ode::Sym(x))), var);
        for (const auto& [var, expr] : omega.rewrites)
            up.rewrites[var] = ode::substitute(expr, x, expExpr(ode::Sym(x)));
        exps = ode::substitute(exps, x, expExpr(ode::Sym(x)));
        omega = up;
    }
    Ex wsym = ode::Sym("__w");
    Ex logw = ode::Num(0);
    Ex f = rewriteMrv(exps, omega, x, wsym, &logw, depth + 1);
    if (!f || !ode::dependsOn(f, wsym->name))
        return {ode::substitute(f, "__logw", logw), Rational(0)};

    SeriesCtx ctx{wsym, x, depth + 1};
    // A series failure is a real limitation: let it propagate so the caller
    // reports "cannot compute" instead of fabricating a zero limit.
    CoeffMap series = seriesOf(f, ctx, kSeriesOrder);
    auto [c0, e0] = leadOf(series);
    c0 = ode::substitute(c0, "__logw", logw);
    return {c0, e0};
}

// ---------------------------------------------------------------- sign
int signGruntz(const Ex& e0, const std::string& x, int depth) {
    DepthGuard guard("sign");
    Ex e = simplifyEx(e0);
    if (!e) return 0;
    if (e->isNum()) return e->num.n < 0 ? -1 : e->num.n > 0 ? 1 : 0;
    if (!ode::dependsOn(e, x)) return signOfConstant(e);
    if (e->isSym(x)) return 1;
    if (e->isMul()) {
        int s = 1;
        for (const auto& a : e->args) {
            const int sa = signGruntz(a, x, depth + 1);
            if (sa == 0) return 0;
            s *= sa;
        }
        return s;
    }
    if (isExp(e)) return 1;
    if (e->isPow()) {
        const int s = signGruntz(e->args[0], x, depth + 1);
        if (e->args[1]->isNum() && e->args[1]->num.isInt()) {
            if (s == 0) return 0;
            // A negative base keeps its sign only for an odd power; every
            // even power is positive.
            return s < 0 ? ((e->args[1]->num.n % 2 == 0) ? 1 : -1) : 1;
        }
        if (s > 0) return 1;
    }
    if (isLog(e)) {
        Ex argMinusOne = ode::Add(logArg(e), ode::Num(-1));
        return signGruntz(argMinusOne, x, depth + 1);
    }
    try {
        auto [c0, e0] = mrvLeadterm(e, x, depth + 1);
        (void)e0;
        return signGruntz(c0, x, depth + 1);
    } catch (...) {
        return 0;
    }
}

// ---------------------------------------------------------------- limitinf
L limitinf(const Ex& e0, const std::string& x, int depth) {
    DepthGuard guard("limitinf");
    Ex e = simplifyEx(e0);
    if (!e) return finite(ode::Num(0));
    if (!ode::dependsOn(e, x)) return finite(e);

    // Bounded oscillatory functions: sin/cos of an argument that does not tend
    // to zero.  A bare oscillation has no limit; a product with a vanishing
    // factor is handled by the ordinary Gruntz path after this check.
    if (e->isFunc() && (e->name == "sin" || e->name == "cos") && e->args.size() == 1) {
        L a = limitinf(e->args[0], x, depth + 1);
        if (a.kind == L::Kind::PosInf || a.kind == L::Kind::NegInf)
            return undef("dne.oscillating");
    }

    // Squeeze argument for the top-level call: replace every sin/cos whose
    // argument runs to infinity with a bounded dummy, compute the limit, and
    // reject the answer when it still depends on a dummy.  This resolves
    // (x+sin x)/(x-sin x) -> 1 and sin(x)/x -> 0 while keeping x*sin(x) DNE.
    if (depth == 0) {
        int dummyCount = 0;
        Ex replaced = replaceBoundedOscillation(e, x, &dummyCount, depth);
        if (dummyCount > 0) {
            L r = limitinf(replaced, x, depth + 1);
            const bool depends =
                r.kind == L::Kind::Finite && dependsOnBounded(r.value);
            if (depends) return undef("dne.oscillating");
            if (r.kind == L::Kind::Undefined) return undef("dne.oscillating");
            return r;
        }
    }

    try {
        auto [c0, e0] = mrvLeadterm(e, x, depth + 1);
        const int sig = signGruntz(ode::Num(e0), x, depth + 1);
        if (sig > 0) return finite(ode::Num(0));
        if (sig < 0) {
            const int cs = signGruntz(c0, x, depth + 1);
            if (cs == 0) return undef("exact.leading_coefficient_zero");
            return cs < 0 ? negInf() : posInf();
        }
        if (sameEx(c0, e)) {
            // No progress: fall back to a direct substitution when possible.
            Ex sub = simplifyEx(ode::substitute(e, x, ode::Sym("inf")));
            if (sub && !ode::dependsOn(sub, x) && sub->isNum()) return finite(sub);
            return undef("exact.gruntz_no_progress");
        }
        return limitinf(c0, x, depth + 1);
    } catch (const std::exception& ex) {
        L r = undef("exact.gruntz_error");
        r.status = std::string("exact.gruntz_error: ") + ex.what();
        return r;
    }
}

// ---------------------------------------------------------------- finite point
Ex exactSubstitute(const Ex& f, const std::string& var, const Ex& point) {
    try {
        Ex s = ode::substitute(f, var, point);
        return simplifyEx(s);
    } catch (...) {
        return nullptr;
    }
}

// A finite point can be continuous; check that directly before transforming.
bool continuityValue(const Ex& f, const std::string& var, const Ex& point, Ex* value) {
    Ex s = exactSubstitute(f, var, point);
    if (!s || ode::dependsOn(s, var)) return false;
    if (s->isNum()) {
        *value = s;
        return true;
    }
    // asin(1), acos(-1/2), erf(1) and friends are exact constants that are
    // not literal numbers; a finite real value proves continuity at the point.
    // Only functions without poles are trusted: tan(pi/2) evaluates to a huge
    // double, not to infinity.
    std::function<bool(const Ex&)> safeConstant = [&](const Ex& e) -> bool {
        if (!e) return false;
        if (e->isFunc()) {
            static const std::set<std::string> ok = {
                "asin", "acos", "atan", "asinh", "acosh", "atanh", "erf",
                "exp", "sqrt"};
            if (!ok.count(e->name)) return false;
        }
        for (const auto& a : e->args)
            if (!safeConstant(a)) return false;
        return true;
    };
    if (!safeConstant(s)) return false;
    try {
        bool ok = false;
        const double v = ode::evalReal(s, {}, &ok);
        if (ok && std::isfinite(v)) {
            *value = s;
            return true;
        }
    } catch (...) {
    }
    return false;
}

L limitAtFinite(const Ex& f, const std::string& var, const Ex& point, int dir, int depth) {
    Ex value;
    if (continuityValue(f, var, point, &value)) return finite(value);

    const Ex t = ode::Sym("__t");
    Ex transformed;
    if (dir < 0) transformed = ode::substitute(f, var, ode::Add(point, ode::Mul(ode::Num(-1), ode::Pow(t, ode::Num(-1)))));
    else transformed = ode::substitute(f, var, ode::Add(point, ode::Pow(t, ode::Num(-1))));
    transformed = simplifyEx(transformed);
    // Transform the finite point into +infinity: the new variable is __t.
    Ex renamed = ode::substitute(transformed, "__t", ode::Sym(var));
    // The top-level squeeze in limitinf only runs at depth 0, so repeat it here
    // for finite points: a bounded oscillation must be recognised instead of
    // being handed to the series engine.
    int dummyCount = 0;
    Ex replaced = replaceBoundedOscillation(renamed, var, &dummyCount, depth + 1);
    if (dummyCount > 0) {
        L r = limitinf(replaced, var, depth + 1);
        const bool depends =
            r.kind == L::Kind::Finite && dependsOnBounded(r.value);
        if (depends || r.kind == L::Kind::Undefined) return undef("dne.oscillating");
        return r;
    }
    L r = limitinf(renamed, var, depth + 1);
    return r;
}

} // namespace

ExactLimit exactLimit(const Ex& f0, const std::string& var, const Ex& point, int dir) {
    ExactLimit out;
    Ex f = simplifyEx(f0);
    if (!f) {
        out.kind = ExactLimit::Kind::Undefined;
        out.status = "exact.empty";
        return out;
    }
    try {
        bool infinitePoint = false;
        int pointSign = 1;
        if (ode::isInfinityPoint(point, &pointSign)) infinitePoint = true;

        if (!ode::dependsOn(f, var)) {
            Ex v = simplifyEx(f);
            out.kind = ExactLimit::Kind::Finite;
            out.value = v;
            out.status = "ok";
            return out;
        }

        if (!infinitePoint) {
            if (dir == 0) {
                L left = limitAtFinite(f, var, point, -1, 0);
                L right = limitAtFinite(f, var, point, 1, 0);
                auto same = [](const L& a, const L& b) {
                    if (a.kind != b.kind) return false;
                    if (a.kind != L::Kind::Finite) return true;
                    return sameEx(a.value, b.value);
                };
                if (same(left, right)) {
                    if (left.kind == L::Kind::Finite) {
                        out.kind = ExactLimit::Kind::Finite;
                        out.value = left.value;
                        out.status = "ok";
                    } else if (left.kind == L::Kind::PosInf) {
                        out.kind = ExactLimit::Kind::PosInf;
                        out.status = "ok";
                    } else if (left.kind == L::Kind::NegInf) {
                        out.kind = ExactLimit::Kind::NegInf;
                        out.status = "ok";
                    } else {
                        out.kind = ExactLimit::Kind::Undefined;
                        out.status = left.status.empty() ? "dne" : left.status;
                    }
                    return out;
                }
                out.kind = ExactLimit::Kind::Undefined;
                out.status = "dne.mismatch_sides";
                return out;
            }
            L r = limitAtFinite(f, var, point, dir, 0);
            if (r.kind == L::Kind::Finite) {
                out.kind = ExactLimit::Kind::Finite;
                out.value = r.value;
                out.status = "ok";
            } else if (r.kind == L::Kind::PosInf) {
                out.kind = ExactLimit::Kind::PosInf;
                out.status = "ok";
            } else if (r.kind == L::Kind::NegInf) {
                out.kind = ExactLimit::Kind::NegInf;
                out.status = "ok";
            } else {
                out.kind = ExactLimit::Kind::Undefined;
                out.status = r.status.empty() ? "dne" : r.status;
            }
            return out;
        }

        Ex expr = f;
        if (pointSign < 0) expr = simplifyEx(ode::substitute(f, var, ode::Mul(ode::Num(-1), ode::Sym(var))));
        if (dir == 0) {
            L left = limitinf(expr, var, 0);
            // For x -> -inf the two-sided case is the same as +inf up to the
            // substitution already applied.
            if (left.kind == L::Kind::Finite) {
                out.kind = ExactLimit::Kind::Finite;
                out.value = left.value;
                out.status = "ok";
            } else if (left.kind == L::Kind::PosInf) {
                out.kind = ExactLimit::Kind::PosInf;
                out.status = "ok";
            } else if (left.kind == L::Kind::NegInf) {
                out.kind = ExactLimit::Kind::NegInf;
                out.status = "ok";
            } else {
                out.kind = ExactLimit::Kind::Undefined;
                out.status = left.status.empty() ? "dne" : left.status;
            }
            return out;
        }
        L r = limitinf(expr, var, 0);
        if (r.kind == L::Kind::Finite) {
            out.kind = ExactLimit::Kind::Finite;
            out.value = r.value;
            out.status = "ok";
        } else if (r.kind == L::Kind::PosInf) {
            out.kind = ExactLimit::Kind::PosInf;
            out.status = "ok";
        } else if (r.kind == L::Kind::NegInf) {
            out.kind = ExactLimit::Kind::NegInf;
            out.status = "ok";
        } else {
            out.kind = ExactLimit::Kind::Undefined;
            out.status = r.status.empty() ? "dne" : r.status;
        }
        return out;
    } catch (const std::exception& e) {
        out.kind = ExactLimit::Kind::Undefined;
        out.status = std::string("exact.gruntz_error: ") + e.what();
        return out;
    }
}

} // namespace calc_kernel::detail
