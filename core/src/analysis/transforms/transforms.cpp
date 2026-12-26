// infinit — calculus workbench topics: transforms implementation.
// SPDX-License-Identifier: Apache-2.0

#include "workbenches/internal.hpp"

namespace ode {

using namespace topics_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace topics_detail {

bool trigRate(const Ex& arg, const std::string& t, Rational& rate) {
    if (arg->isSym(t)) { rate = Rational(1); return true; }
    if (!arg->isMul()) return false;
    Ex other = Num(1);
    for (const auto& f : arg->args) {
        if (f->isSym(t)) continue;
        if (!f->isNum()) return false;
        other = Mul(other, f);
    }
    // Every factor must be numeric except t itself.
    int tCount = 0;
    for (const auto& f : arg->args) if (f->isSym(t)) ++tCount;
    if (tCount != 1 || !other->isNum()) return false;
    rate = other->num;
    return true;
}

bool collectTrigMonomials(const Ex& f, const std::string& t,
                          std::vector<TrigMonomial>& out) {
    if (f->isAdd()) {
        for (const auto& term : f->args)
            if (!collectTrigMonomials(term, t, out)) return false;
        return true;
    }
    TrigMonomial m;
    std::vector<Ex> facs = f->isMul() ? f->args : std::vector<Ex>{f};
    for (const auto& fac : facs) {
        if (!dependsOn(fac, t)) { m.coef = Mul(m.coef, fac); continue; }
        std::string name;
        Rational count(1);
        Ex arg;
        if (fac->isFunc("sin") || fac->isFunc("cos")) {
            name = fac->name;
            arg = fac->args[0];
        } else if (fac->isPow() && fac->args[0]->isFunc() &&
                   (fac->args[0]->name == "sin" || fac->args[0]->name == "cos") &&
                   fac->args[1]->isNum() && fac->args[1]->num.isInt() &&
                   fac->args[1]->num.n > 0 && fac->args[1]->num.n <= 12) {
            name = fac->args[0]->name;
            arg = fac->args[0]->args[0];
            count = fac->args[1]->num;
        } else {
            return false;
        }
        Rational rate;
        if (!trigRate(arg, t, rate)) return false;
        for (long long k = 0; k < count.n; ++k) m.factors.emplace_back(name, rate);
    }
    out.push_back(m);
    return true;
}

Ex trigFactorExpr(const std::string& name, const Rational& rate, const std::string& t) {
    Ex arg = rate.isOne() ? Ex(Sym(t)) : Mul(Num(rate), Sym(t));
    return Fn(name, {arg});
}

// Split a product into its trigonometric part and everything else, so
// e^(-t) sin^2 t can be rewritten as e^(-t)(1/2 - cos(2t)/2) and then shifted.
bool splitTrigProduct(const Ex& f, const std::string& t, Ex& other, Ex& trig,
                      size_t& trigCount) {
    if (!f->isMul()) return false;
    std::vector<Ex> rest, tfs;
    for (const auto& fac : f->args) {
        if (fac->isFunc("sin") || fac->isFunc("cos")) {
            Rational rate;
            if (!trigRate(fac->args[0], t, rate)) return false;
            tfs.push_back(fac);
            continue;
        }
        if (fac->isPow() && fac->args[0]->isFunc() &&
            (fac->args[0]->name == "sin" || fac->args[0]->name == "cos") &&
            fac->args[1]->isNum() && fac->args[1]->num.isInt() &&
            fac->args[1]->num.n > 0 && fac->args[1]->num.n <= 12) {
            Rational rate;
            if (!trigRate(fac->args[0]->args[0], t, rate)) return false;
            tfs.push_back(fac);
            continue;
        }
        rest.push_back(fac);
    }
    trigCount = 0;
    for (const auto& p : tfs)
        trigCount += (p->isPow() ? (size_t)p->args[1]->num.n : 1);
    if (rest.empty() || tfs.empty() || trigCount < 2) return false;
    other = rest.size() == 1 ? rest[0] : Mul(rest);
    trig = tfs.size() == 1 ? tfs[0] : Mul(tfs);
    return true;
}

// true when the rewrite changed the expression into a first-harmonic sum.
bool expandTrigPowers(const Ex& f, const std::string& t, Ex& out) {
    std::vector<TrigMonomial> work;
    if (!collectTrigMonomials(f, t, work)) {
        Ex other, trig;
        size_t trigCount = 0;
        if (!splitTrigProduct(f, t, other, trig, trigCount)) return false;
        Ex inner;
        if (!expandTrigPowers(trig, t, inner)) return false;
        out = expand(Mul(other, inner));
        return true;
    }
    size_t trigCount = 0;
    for (const auto& m : work) trigCount += m.factors.size();
    if (trigCount < 2) return false;
    if (work.size() * 16 > 4096) return false;
    int guard = 0;
    while (true) {
        size_t idx = work.size();
        for (size_t i = 0; i < work.size(); ++i)
            if (work[i].factors.size() >= 2) { idx = i; break; }
        if (idx == work.size()) break;
        if (++guard > 512) return false;
        TrigMonomial m = work[idx];
        work.erase(work.begin() + idx);
        auto f1 = m.factors.back();
        m.factors.pop_back();
        auto f2 = m.factors.back();
        m.factors.pop_back();
        const Ex half = Num(Rational(1, 2));
        const Rational sum = f1.second + f2.second;
        const Rational diff = f1.second - f2.second;
        auto push = [&](const std::string& name, const Rational& rate, bool negative) {
            // A zero rate is sin(0) = 0 or cos(0) = 1.  Dropping the sine term
            // is not cosmetic: keeping the coefficient alone would add a
            // spurious constant to the transform.
            if (name == "sin" && rate.isZero()) return;
            TrigMonomial n = m;
            n.coef = Mul(n.coef, half);
            if (negative) n.coef = Mul(n.coef, Num(-1));
            if (!rate.isZero()) n.factors.emplace_back(name, rate);
            work.push_back(n);
        };
        // sin A sin B = [cos(A-B) - cos(A+B)]/2, cos A cos B = [cos(A-B) + cos(A+B)]/2,
        // sin A cos B = [sin(A+B) + sin(A-B)]/2.
        if (f1.first == "sin" && f2.first == "sin") {
            push("cos", diff, false);
            push("cos", sum, true);
        } else if (f1.first == "cos" && f2.first == "cos") {
            push("cos", diff, false);
            push("cos", sum, false);
        } else {
            // sin(A-B) is not symmetric: the difference is (sine rate) -
            // (cosine rate), and the factors can arrive in either order.
            const Rational sinRate = f1.first == "sin" ? f1.second : f2.second;
            const Rational cosRate = f1.first == "sin" ? f2.second : f1.second;
            const Rational d = sinRate - cosRate;
            push("sin", sum, false);
            push("sin", d.abs(), d.isNeg());
        }
    }
    std::vector<Ex> terms;
    for (const auto& m : work) {
        Ex term = m.coef;
        for (const auto& f : m.factors)
            term = Mul(term, trigFactorExpr(f.first, f.second, t));
        terms.push_back(term);
    }
    out = terms.empty() ? Num(0) : Add(terms);
    return true;
}

Ex laplaceOf(const Ex& f, const std::string& t, std::string& rule, bool& ok) {
    ok = true;
    if (!f) { ok = false; return nullptr; }
    // A phase inside exp/sin/cos hides a constant offset that the table needs
    // separately: e^(at+b) = e^b e^(at).  Split it once, then retry.
    {
        Ex split = expandPhaseShift(f);
        if (split && !equals(split, f)) {
            std::string sub;
            bool subOk = true;
            Ex g = laplaceOf(split, t, sub, subOk);
            if (subOk && g) { rule = sub; return g; }
        }
    }
    if (f->isNum()) {
        rule = "L{c} = c/s";
        return Mul(f, Pow(Sym("s"), Num(-1)));
    }
    if (!dependsOn(f, t)) {
        // Symbolic constants such as pi, e or exp(2) follow the same rule.
        rule = "L{c} = c/s";
        return Mul(f, Pow(Sym("s"), Num(-1)));
    }
    if (f->isSym(t)) {
        rule = "L{t} = 1/s^2";
        return Pow(Sym("s"), Num(-2));
    }
    // Powers and products of sines and cosines: rewrite to first harmonics and
    // transform the sum term by term.  Placed before the product rules, which
    // can only carry one trigonometric factor.
    {
        Ex rewritten;
        if (expandTrigPowers(f, t, rewritten) && !equals(rewritten, f)) {
            std::string sub;
            bool subOk = true;
            Ex G = laplaceOf(rewritten, t, sub, subOk);
            if (subOk && G) {
                rule = "linearity";
                return G;
            }
        }
    }
    if (f->isAdd()) {
        std::vector<Ex> out;
        for (const auto& term : f->args) {
            std::string sub;
            bool subOk = true;
            Ex v = laplaceOf(term, t, sub, subOk);
            if (!subOk) { ok = false; return nullptr; }
            out.push_back(v);
        }
        rule = "linearity";
        return Add(out);
    }
    if (f->isMul()) {
        // Recognise the shifted table entries before the generic constant
        // multiple rule: e^(at) sin(bt), e^(at) cos(bt), t^n e^(at).
        auto linearRate = [&](const Ex& arg, Ex& rate) -> bool {
            if (arg->isSym(t)) { rate = Num(1); return true; }
            if (!arg->isMul()) return false;
            Ex rest = Num(1);
            for (const auto& factor : arg->args) {
                if (!dependsOn(factor, t)) rate = rate ? Mul(rate, factor) : factor;
                else rest = Mul(rest, factor);
            }
            return rest->isSym(t) && rate != nullptr;
        };
        // A phase may carry a constant offset, e.g. exp(-t - 1).  Split it into
        // the rate a and the offset b, so the shift table sees e^(at) and the
        // constant e^b multiplies the result.
        auto decomposePhase = [&](const Ex& arg, Ex& rate, Ex& offset) -> bool {
            offset = Num(0);
            Ex tPart = Num(0);
            const std::vector<Ex> terms =
                arg->isAdd() ? arg->args : std::vector<Ex>{arg};
            for (const auto& term : terms) {
                if (dependsOn(term, t)) tPart = Add(tPart, term);
                else offset = Add(offset, term);
            }
            if (tPart->isZero()) { rate = Num(0); return true; }
            if (tPart->isSym(t)) { rate = Num(1); return true; }
            if (!tPart->isMul()) return false;
            Ex rest = Num(1), r = Num(1);
            for (const auto& factor : tPart->args) {
                if (!dependsOn(factor, t)) r = Mul(r, factor);
                else if (factor->isSym(t)) rest = Mul(rest, factor);
                else return false;
            }
            if (!rest->isSym(t)) return false;
            rate = r;
            return true;
        };
        // A polynomial in t, already multiplied out: maps each power t^n to its
        // coefficient.  Anything else (a sin, a fraction, t^-1) is rejected so
        // the caller can fall through to the generic rules.
        auto polynomialMonomials = [&](const Ex& p,
                                       std::map<long long, Rational>& out) -> bool {
            Ex e;
            try {
                e = expand(p);
            } catch (...) {
                return false;
            }
            if (!e) return false;
            std::vector<Ex> parts;
            if (e->isAdd()) parts = e->args;
            else parts.push_back(e);
            for (const auto& part : parts) {
                Rational c(1);
                long long n = 0;
                std::vector<Ex> factors;
                if (part->isMul()) factors = part->args;
                else factors.push_back(part);
                for (const auto& fac : factors) {
                    if (fac->isNum()) { c = c * fac->num; continue; }
                    if (fac->isSym(t)) { ++n; continue; }
                    if (fac->isPow() && fac->args[0]->isSym(t) && fac->args[1]->isNum() &&
                        fac->args[1]->num.isInt() && fac->args[1]->num.n >= 0) {
                        n += fac->args[1]->num.n;
                        continue;
                    }
                    return false;
                }
                if (!c.isZero()) {
                    auto it = out.find(n);
                    if (it == out.end()) out[n] = c;
                    else it->second = it->second + c;
                }
            }
            return true;
        };
        Ex expFactor, trigFactor, polyFactor, coef = Num(1);
        bool hasOtherT = false;
        bool polyMonomial = false;
        for (const auto& factor : f->args) {
            if (factor->isFunc("exp") && factor->args.size() == 1) {
                // A constant exponential such as e^(-1) is just a coefficient;
                // only the t-dependent factor belongs to the shift table.
                if (!dependsOn(factor, t)) coef = Mul(coef, factor);
                else if (!expFactor) expFactor = factor;
                else { hasOtherT = true; }
            }
            else if ((factor->isFunc("sin") || factor->isFunc("cos")) &&
                     dependsOn(factor, t)) {
                if (trigFactor) hasOtherT = true;
                else trigFactor = factor;
            }
            else if (factor->isSym(t)) {
                if (polyFactor) hasOtherT = true;
                else { polyFactor = factor; polyMonomial = true; }
            }
            else if (factor->isPow() && factor->args[0]->isSym(t) && factor->args[1]->isNum() &&
                     factor->args[1]->num.isInt() && factor->args[1]->num.n > 0) {
                if (polyFactor) hasOtherT = true;
                else { polyFactor = factor; polyMonomial = true; }
            }
            else if (!dependsOn(factor, t))
                coef = Mul(coef, factor);
            else {
                // A polynomial written as a sum such as t^2 + 1 belongs to
                // the polynomial factor, not to the unsupported terms.
                std::map<long long, Rational> probe;
                if (!polyFactor && polynomialMonomials(factor, probe) &&
                    !probe.empty())
                    polyFactor = factor;
                else
                    hasOtherT = true;
            }
        }
        Ex rate, offset, freq;
        if (!hasOtherT && expFactor && trigFactor && !polyFactor &&
            decomposePhase(expFactor->args[0], rate, offset) &&
            linearRate(trigFactor->args[0], freq)) {
            const Ex shift = Add(Sym("s"), Mul(Num(-1), rate));
            const Ex den = Add(Pow(shift, Num(2)), Pow(freq, Num(2)));
            const Ex expOffset = offset->isZero() ? Num(1)
                                                  : simplify(Fn("exp", {offset}));
            if (trigFactor->name == "sin") {
                rule = "L{e^(at) sin(bt)} = b/((s-a)^2+b^2)";
                return Mul(Mul(coef, expOffset), Mul(freq, Pow(den, Num(-1))));
            }
            rule = "L{e^(at) cos(bt)} = (s-a)/((s-a)^2+b^2)";
            return Mul(Mul(coef, expOffset), Mul(shift, Pow(den, Num(-1))));
        }
        if (!hasOtherT && expFactor && polyFactor && polyMonomial && !trigFactor &&
            decomposePhase(expFactor->args[0], rate, offset)) {
            long long n = 1;
            if (polyFactor->isPow() && polyFactor->args.size() == 2 &&
                polyFactor->args[1]->isNum())
                n = polyFactor->args[1]->num.n;
            long long fact = 1;
            for (long long i = 2; i <= n; ++i) fact *= i;
            rule = "L{t^n e^(at)} = n!/(s-a)^(n+1)";
            const Ex expOffset = offset->isZero() ? Num(1)
                                                 : simplify(Fn("exp", {offset}));
            return Mul(Mul(coef, expOffset), Mul(Num(fact),
                   Pow(Add(Sym("s"), Mul(Num(-1), rate)), Num(-(n + 1)))));
        }
        // L{e^(at) p(t)} with a polynomial that is not just t^n: multiply it
        // out and add the shifted entry for each power, so exp(-t)*(t^2+1)
        // becomes 2/(s+1)^3 + 1/(s+1).
        if (!hasOtherT && expFactor && decomposePhase(expFactor->args[0], rate, offset)) {
            Ex others = Num(1);
            for (const auto& factor : f->args)
                if (factor != expFactor) others = Mul(others, factor);
            std::map<long long, Rational> poly;
            if (polynomialMonomials(others, poly) && !poly.empty()) {
                const Ex shift = Add(Sym("s"), Mul(Num(-1), rate));
                Ex total = Num(0);
                for (const auto& entry : poly) {
                    const long long n = entry.first;
                    long long fact = 1;
                    for (long long i = 2; i <= n; ++i) fact *= i;
                    total = Add(total, Mul(Num(entry.second),
                                           Mul(Num(fact), Pow(shift, Num(-(n + 1))))));
                }
                const Ex expOffset = offset->isZero() ? Num(1)
                                                     : simplify(Fn("exp", {offset}));
                rule = "L{e^(at) p(t)} = sum c_n n!/(s-a)^(n+1)";
                // `total` already carries every factor except the exponential,
                // so adding `coef` here would count the constants twice.
                return Mul(expOffset, total);
            }
        }
        // L{t^n f(t)} = (-1)^n d^n/ds^n F(s).  This is what turns t cos t and
        // t e^(-t) sin(3t) into table entries once the rest is transformed.
        if (!hasOtherT && polyFactor && polyMonomial) {
            Ex g = Num(1);
            for (const auto& factor : f->args)
                if (factor != polyFactor) g = Mul(g, factor);
            long long n = 1;
            if (polyFactor->isPow() && polyFactor->args[1]->isNum())
                n = polyFactor->args[1]->num.n;
            std::string sub;
            bool subOk = true;
            Ex G = laplaceOf(g, t, sub, subOk);
            if (subOk && G) {
                Ex deriv = G;
                for (long long k = 0; k < n; ++k) deriv = simplify(diff(deriv, "s"));
                if (n % 2) deriv = Mul(Num(-1), deriv);
                rule = "L{t^n f(t)} = (-1)^n F^(n)(s)";
                return simplify(deriv);
            }
        }
        Ex constant = Num(1);
        Ex rest = Num(1);
        for (const auto& factor : f->args) {
            if (!dependsOn(factor, t)) constant = Mul(constant, factor);
            else rest = Mul(rest, factor);
        }
        if (!rest->isOne()) {
            if (equals(rest, f)) { ok = false; return nullptr; }
            std::string sub;
            bool subOk = true;
            Ex v = laplaceOf(rest, t, sub, subOk);
            if (!subOk) { ok = false; return nullptr; }
            rule = "constant multiple";
            return Mul(constant, v);
        }
        rule = "L{c} = c/s";
        return Mul(f, Pow(Sym("s"), Num(-1)));
    }
    if (f->isPow() && f->args[0]->isSym(t) && f->args[1]->isNum() && f->args[1]->num.isInt() &&
        f->args[1]->num.n >= 0) {
        const long long n = f->args[1]->num.n;
        long long fact = 1;
        for (long long i = 2; i <= n; ++i) fact *= i;
        rule = "L{t^n} = n!/s^(n+1)";
        return Mul(Num(fact), Pow(Sym("s"), Num(-(n + 1))));
    }
    if (f->isFunc() && f->args.size() == 1) {
        const Ex& arg = f->args[0];
        // A phase-shifted exponential is a constant multiple of e^(at).  The
        // expression engine folds exp(a)*exp(b) back into exp(a+b), so split
        // the additive argument here instead of relying on the product form.
        if (f->name == "exp" && arg->isAdd()) {
            Ex base = Num(0), offset = Num(0);
            for (const auto& term : arg->args) {
                if (dependsOn(term, t)) base = Add(base, term);
                else offset = Add(offset, term);
            }
            Ex rate;
            if (base->isSym(t)) {
                rate = Num(1);
            } else if (base->isMul()) {
                Ex rest = Num(1), r = Num(1);
                bool good = true;
                for (const auto& factor : base->args) {
                    if (!dependsOn(factor, t)) r = Mul(r, factor);
                    else if (factor->isSym(t)) rest = Mul(rest, factor);
                    else { good = false; break; }
                }
                if (good && rest->isSym(t)) rate = r;
            }
            if (rate && !equals(offset, Num(0))) {
                rule = "L{e^(at+b)} = e^b/(s-a)";
                return Mul(Fn("exp", {offset}),
                           Pow(Add(Sym("s"), Mul(Num(-1), rate)), Num(-1)));
            }
        }
        Ex a;
        if (arg->isSym(t)) a = Num(1);
        else if (arg->isMul()) {
            Ex rest = Num(1);
            for (const auto& factor : arg->args) {
                if (!dependsOn(factor, t)) a = a ? Mul(a, factor) : factor;
                else rest = Mul(rest, factor);
            }
            if (!rest->isSym(t)) a = nullptr;
        }
        if (a) {
            if (f->name == "exp") {
                rule = "L{e^(at)} = 1/(s-a)";
                return Pow(Add(Sym("s"), Mul(Num(-1), a)), Num(-1));
            }
            if (f->name == "sin") {
                rule = "L{sin(bt)} = b/(s^2+b^2)";
                return Mul(a, Pow(Add(Pow(Sym("s"), Num(2)), Pow(a, Num(2))), Num(-1)));
            }
            if (f->name == "cos") {
                rule = "L{cos(bt)} = s/(s^2+b^2)";
                return Mul(Sym("s"), Pow(Add(Pow(Sym("s"), Num(2)), Pow(a, Num(2))), Num(-1)));
            }
            if (f->name == "sinh") {
                rule = "L{sinh(bt)} = b/(s^2-b^2)";
                return Mul(a, Pow(Add(Pow(Sym("s"), Num(2)), Mul(Num(-1), Pow(a, Num(2)))), Num(-1)));
            }
            if (f->name == "cosh") {
                rule = "L{cosh(bt)} = s/(s^2-b^2)";
                return Mul(Sym("s"), Pow(Add(Pow(Sym("s"), Num(2)), Mul(Num(-1), Pow(a, Num(2)))), Num(-1)));
            }
        }
    }
    ok = false;
    return nullptr;
}

// Numerically verify a Laplace pair by integrating f(t) e^(-s t) on a finite
// window at a few values of s.  The half-window comparison estimates the tail,
// so a slowly converging candidate is skipped instead of producing a false
// mismatch.  Returns false when no candidate could be sampled reliably.
bool laplaceSampleMatches(const Ex& f, const Ex& F, double& sOut, double& gotOut,
                          double& wantOut) {
    static const double candidates[] = {3.0, 5.0, 10.0, 20.0, 50.0, 100.0};
    for (double s : candidates) {
        bool fOk = true, FOk = true;
        const double want = evalReal(F, {{"s", s}}, &FOk);
        if (!FOk || !std::isfinite(want)) continue;
        const Ex integrand = Mul(f, expEx(Mul(Num(-s), Sym("t"))));
        const double whole = simpson(integrand, "t", 0.0, 20.0, 4000);
        if (!std::isfinite(whole)) continue;
        const double half = simpson(integrand, "t", 0.0, 10.0, 2000);
        if (!std::isfinite(half)) continue;
        if (std::fabs(whole - half) > 5e-3 * std::fabs(whole) + 1e-7) continue;
        // Relative tolerance, with a tiny absolute floor.  A loose
        // `(1 + |want|)` tolerance used to accept a wrong entry when the
        // transform value was small.
        if (std::fabs(whole - want) <= 2e-3 * std::fabs(want) + 1e-8) {
            sOut = s;
            gotOut = whole;
            wantOut = want;
            return true;
        }
    }
    return false;
}

Result laplaceTransform(const TopicRequest& req, bool en) {
    Result r;
    baseId(r, "topic", "laplace", "t");
    const std::string input = req.text("f", "t");
    Ex f;
    try { f = parseExpr(input); } catch (const std::exception& e) {
        failFrom(r, e, "laplace");
        return r;
    }
    r.normalized = f;
    const std::string unknown = unknownFunction(f);
    if (!unknown.empty()) {
        r.ok = false;
        r.verified = false;
        r.errorCode = "unknown_function";
        r.errorDetail = "unknown function: " + unknown;
        return r;
    }
    // Show the first-harmonic rewrite as its own step; the transform itself is
    // then a plain application of linearity to table entries.
    Ex harmonics;
    const bool rewrote =
        expandTrigPowers(f, "t", harmonics) && !equals(harmonics, f);
    std::string rule;
    bool ok = true;
    Ex F = laplaceOf(f, "t", rule, ok);
    if (!ok || !F) {
        failCode(r, "unsupported_form");
        return r;
    }
    r.solution = simplify(F);
    try {
        r.solution = simplifyStrong(r.solution);
    } catch (...) {
    }
    addStep(r, "step.title.start_from_the_definition", Sym("F(s) = integral_0^inf e^(-s t) f(t) dt"), "step.note.the_transform_turns_differentiation_into_multiplication_by_s");
    if (rewrote)
        addStep(r, "step.title.rewrite_the_product_as_first_harmonics", harmonics,
                "step.note.powers_and_products_of_sine_and_cosine_expand_into_first_harmonics");
    addStepRaw(r, "step.title.match_a_table_entry", f, rule);
    addStep(r, "step.title.write_the_transform", r.solution, "step.note.the_result_is_a_function_of_s");
    double probeS = 0.0, probeGot = 0.0, probeWant = 0.0;
    if (laplaceSampleMatches(f, r.solution, probeS, probeGot, probeWant)) {
        addCheck(r, "check.domain", true, "check.transform_domain", "",
                 "s = " + numStr(probeS) + ": F(s) = " + numStr(probeWant) +
                     ", integral = " + numStr(probeGot));
    } else {
        // The numeric probe is the only independent check here, so when it
        // cannot confirm the value the transform is not verified.  The answer
        // is still returned: the probe also fails for transforms that grow
        // faster than the sampling window can absorb.
        r.verified = false;
        addCheck(r, "check.domain", false, "check.transform_domain");
    }
    return r;
}

} // namespace topics_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
