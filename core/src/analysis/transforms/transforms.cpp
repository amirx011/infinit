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

Result inverseLaplace(const TopicRequest& req, bool en) {
    Result r;
    baseId(r, "topic", "inverse_laplace", "s");
    const std::string input = req.text("F", "1/(s^2+1)");
    Ex F;
    try { F = parseExpr(input); } catch (const std::exception& e) {
        failFrom(r, e, "inverse laplace");
        return r;
    }
    r.normalized = F;
    // Split F into numerator and denominator.  Only the table forms below are
    // accepted; anything else is reported honestly instead of guessed.
    Ex s = Sym("s");
    Ex num = Num(1);
    Ex den = Num(1);
    long long power = 1;
    bool denominatorSet = false;
    auto addDen = [&](const Ex& d) {
        den = denominatorSet ? Mul(den, d) : d;
        denominatorSet = true;
    };
    auto addNum = [&](const Ex& n) { num = Mul(num, n); };

    if (F->isPow() && F->args[1]->isNum() && F->args[1]->num.isInt() &&
        F->args[1]->num.n < 0) {
        addDen(F->args[0]);
        power = -F->args[1]->num.n;
    } else if (F->isMul()) {
        for (const auto& factor : F->args) {
            if (factor->isPow() && factor->args[1]->isNum() && factor->args[1]->num.isInt() &&
                factor->args[1]->num.n < 0) {
                addDen(factor->args[0]);
                power = std::max<long long>(power, -factor->args[1]->num.n);
            } else {
                addNum(factor);
            }
        }
    } else {
        addNum(F);
    }

    Ex f;
    std::string rule;
    // Pull a constant numerator out of the table lookup: 5/(s^2+4) is five
    // times the tabulated 1/(s^2+4), not an unsupported form.
    // A constant numerator can be pulled out of the table lookup. A numerator
    // that still depends on s must keep its coefficients: evaluating it at
    // s = 0 would silently replace 3s - 2 by -2.
    double numScale = 1.0;
    bool scaleOk = false;
    const double numValue = (num && !dependsOn(num, "s")) ? evalReal(num, {}, &scaleOk) : 0.0;
    if (scaleOk && std::isfinite(numValue) && std::fabs(numValue) > 0.0) {
        numScale = numValue;
        num = Num(1);
    }
    auto factorial = [](long long n, long long* out) {
        long long v = 1;
        for (long long i = 2; i <= n; ++i) {
            if (v > std::numeric_limits<long long>::max() / i) return false;
            v *= i;
        }
        *out = v;
        return true;
    };
    long long factorialValue = 0;
    if (!factorial(power - 1, &factorialValue)) {
        // 1/s^67 needs 66!; an overflowed denominator would print as 1/0.
        failCode(r, "integer_overflow");
        return r;
    }

    if (den->isSym("s") && equals(num, Num(1))) {
        f = Mul(Pow(Sym("t"), Num(power - 1)), Num(Rational(1, factorialValue)));
        rule = "1/s^n -> t^(n-1)/(n-1)!";
    } else if (den->isAdd()) {
        // Collect the coefficients of s^2, s and the constant term.  A term
        // like 2*s must count as the linear coefficient, not as a constant.
        Ex s2Coef, sCoef, constant;
        bool quadratic = true;
        for (const auto& term : den->args) {
            Ex sPower;
            Ex coeffPart = Num(1);
            if (term->isSym("s")) {
                sPower = term;
            } else if (term->isPow() && term->args[0]->isSym("s") &&
                       term->args[1]->isNum() && term->args[1]->num.isInt() &&
                       term->args[1]->num.n == 2) {
                sPower = term;
            } else if (term->isMul()) {
                Ex dep = Num(1), rest = Num(1);
                for (const auto& factor : term->args) {
                    if (dependsOn(factor, "s")) dep = Mul(dep, factor);
                    else rest = Mul(rest, factor);
                }
                if (dep->isSym("s") ||
                    (dep->isPow() && dep->args[0]->isSym("s") && dep->args[1]->isNum() &&
                     dep->args[1]->num.isInt() && dep->args[1]->num.n == 2)) {
                    sPower = dep;
                    coeffPart = rest;
                } else {
                    quadratic = false;
                    break;
                }
            } else if (!dependsOn(term, "s")) {
                coeffPart = term;
            } else {
                quadratic = false;
                break;
            }
            if (!sPower) {
                constant = constant ? Add(constant, coeffPart) : coeffPart;
            } else if (sPower->isSym("s")) {
                sCoef = sCoef ? Add(sCoef, coeffPart) : coeffPart;
            } else {
                s2Coef = s2Coef ? Add(s2Coef, coeffPart) : coeffPart;
            }
        }
        bool s2Ok = false, sOk = false, cOk = false;
        const double A = (quadratic && s2Coef) ? evalReal(s2Coef, {}, &s2Ok) : 0.0;
        const double B = (quadratic && sCoef) ? evalReal(sCoef, {}, &sOk) : 0.0;
        const double C = (quadratic && constant) ? evalReal(constant, {}, &cOk) : 0.0;
        const bool coefficientsKnown = (!s2Coef || (s2Ok && std::isfinite(A))) &&
                                       (!sCoef || (sOk && std::isfinite(B))) &&
                                       (!constant || (cOk && std::isfinite(C)));
        const bool numIsOne = equals(num, Num(1));
        // A numerator linear in s, Ns + M, keeps both table entries: the
        // cosine term from N s and the sine term from the constant.
        std::vector<Ex> numCoeffs;
        bool numLinear = polyCoeffs(expand(num), "s", numCoeffs) && numCoeffs.size() <= 2;
        double nS = 0.0, nC = 0.0;
        bool nSOk = true, nCOk = true;
        if (numLinear) {
            Ex nSEx = numCoeffs.size() > 1 ? numCoeffs[1] : Num(0);
            Ex nCEx = numCoeffs.size() > 0 ? numCoeffs[0] : Num(0);
            nS = dependsOn(nSEx, "s") ? 0.0 : evalReal(nSEx, {}, &nSOk);
            nC = dependsOn(nCEx, "s") ? 0.0 : evalReal(nCEx, {}, &nCOk);
        } else {
            nSOk = false;
        }
        const bool numUsable = numLinear && nSOk && nCOk &&
                               std::isfinite(nS) && std::isfinite(nC);

        if (quadratic && coefficientsKnown && std::fabs(A) > 1e-14) {
            // A general quadratic denominator: normalize to s^2+p s+q and
            // complete the square.
            if (power != 1 || !numUsable) {
                // Higher powers of a quadratic need convolution, not this table.
            } else {
                const double scale = 1.0 / A;
                const double p = B / A;
                const double q = C / A;
                const double disc = p * p - 4.0 * q;
                const double discTol = 1e-10 * (1.0 + p * p + std::fabs(q));
                if (std::fabs(disc) <= discTol) {
                    // (Ns+M)/(s-a)^2 = N/(s-a) + (M+N a)/(s-a)^2.
                    const double alpha = -p / 2.0;
                    f = Mul(Add(numEx(nS),
                                Mul(numEx(nC + nS * alpha), Sym("t"))),
                            expEx(Mul(numEx(alpha), Sym("t"))));
                    rule = "(N s+M)/(s-a)^2 -> (N+(M+N a)t) e^(at)";
                } else if (disc > 0) {
                    const double root = std::sqrt(disc);
                    const double r1 = (-p + root) / 2.0;
                    const double r2 = (-p - root) / 2.0;
                    const Ex e1 = expEx(Mul(numEx(r1), Sym("t")));
                    const Ex e2 = expEx(Mul(numEx(r2), Sym("t")));
                    // Partial fractions: (Ns+M)/((s-r1)(s-r2)).
                    const double c1 = (nS * r1 + nC) / (r1 - r2);
                    const double c2 = (nS * r2 + nC) / (r2 - r1);
                    f = Add(Mul(numEx(c1), e1), Mul(numEx(c2), e2));
                    rule = "(N s+M)/((s-r1)(s-r2)) -> c1 e^(r1 t)+c2 e^(r2 t)";
                } else {
                    const double alpha = -p / 2.0;
                    const double beta = std::sqrt(-disc) / 2.0;
                    const Ex env = expEx(Mul(numEx(alpha), Sym("t")));
                    // (Ns+M) = N(s-a) + (M+N a).
                    f = Mul(env,
                            Add(Mul(numEx(nS), cosEx(Mul(numEx(beta), Sym("t")))),
                                Mul(numEx((nC + nS * alpha) / beta),
                                    sinEx(Mul(numEx(beta), Sym("t"))))));
                    rule = "(N s+M)/((s-a)^2+b^2) -> e^(at)(N cos(bt)+(M+N a) sin(bt)/b)";
                }
                if (f) f = Mul(numEx(scale), f);
            }
        } else if (quadratic && coefficientsKnown && std::fabs(B) > 1e-14 &&
                   numIsOne && !s2Coef) {
            // Linear denominator B(s - a): shift the exponential and scale.
            const double shift = -C / B;
            const double bPow = std::pow(B, static_cast<double>(power));
            if (!std::isfinite(bPow) || std::fabs(bPow) < 1e-300) {
                failCode(r, "integer_overflow");
                return r;
            }
            f = Mul(numEx(1.0 / bPow), Pow(Sym("t"), Num(power - 1)),
                    Num(Rational(1, factorialValue)),
                    expEx(Mul(numEx(shift), Sym("t"))));
            rule = "1/(B(s-a)^n) -> t^(n-1)/(B (n-1)!) e^(at)";
        }
    }
    // A constant numerator was pulled out of the table lookup, so it still has
    // to be restored.  The generic partial-fraction path receives the original
    // F, numerator included, and must not be scaled a second time.
    const bool usedTable = f != nullptr;
    if (!f) {
        // The specialised table lookup above covers the common entries.  A
        // proper rational function with a factorable denominator is handled
        // by exact partial fractions, which adds real/complex/repeated roots.
        Ex genericNum, genericDen;
        if (splitRationalParts(F, genericNum, genericDen)) {
            f = inverseLaplaceRational(genericNum, genericDen, "s", "t");
            if (f) rule = "partial fractions in s";
        }
    }
    if (!f) {
        failCode(r, "unsupported_form");
        return r;
    }
    if (usedTable && std::fabs(numScale - 1.0) > 1e-15)
        f = Mul(numEx(numScale), f);
    r.solution = simplify(f);
    addStep(r, "step.title.read_the_transform", F, "step.note.we_need_the_function_whose_laplace_transform_is_f_s");
    addStepRaw(r, "step.title.match_a_table_entry", nullptr, rule);
    addStep(r, "step.title.write_the_inverse", r.solution, "step.note.the_result_is_a_function_of_t");
    double probeS = 0.0, probeGot = 0.0, probeWant = 0.0;
    if (laplaceSampleMatches(r.solution, F, probeS, probeGot, probeWant)) {
        addCheck(r, "check.table_check", true, "check.table_entry_valid", "",
                 "s = " + numStr(probeS) + ": integral = " + numStr(probeGot) +
                     ", F(s) = " + numStr(probeWant));
    } else {
        // Some transforms have no safely samplable growth rate.  The entry is
        // still the answer, but it is not verified, so the check must say so
        // instead of passing silently.
        addCheck(r, "check.table_check", false, "check.table_entry_valid");
    }
    return r;
}

bool containsIntegralNode(const Ex& e) {
    if (!e) return false;
    if (e->isFunc("Integral")) return true;
    for (const auto& a : e->args) {
        if (containsIntegralNode(a)) return true;
    }
    return false;
}

double midpointIntegral(const Ex& f, const std::string& x, double a, double b, int n,
                        const std::map<std::string, double>& fixed) {
    if (!(b > a) || n < 1) return 0.0;
    const double h = (b - a) / n;
    bool ok = true;
    double sum = 0.0;
    for (int i = 0; i < n; ++i) {
        std::map<std::string, double> vars = fixed;
        vars[x] = a + (i + 0.5) * h;
        const double v = evalReal(f, vars, &ok);
        if (!ok) return std::numeric_limits<double>::quiet_NaN();
        sum += v;
    }
    return sum * h;
}

std::string complexStr(double re, double im) {
    if (std::fabs(im) < 1e-12) return numStr(re);
    if (std::fabs(re) < 1e-12) return numStr(im) + " i";
    return numStr(re) + (im < 0 ? " - " : " + ") + numStr(std::fabs(im)) + " i";
}

Result convolution(const TopicRequest& req, bool en) {
    Result r;
    baseId(r, "topic", "convolution", "t");
    const double t = req.number("t", 1.0);
    if (t < 0.0) {
        failCode(r, "bad_convolution_time");
        return r;
    }
    Ex f, g;
    if (!parseProfile(r, req.text("f", "t"), f, "convolution")) return r;
    if (!parseProfile(r, req.text("g", "sin(t)"), g, "convolution")) return r;
    r.normalized = Sym("(f * g)(t) = int_0^t f(tau) g(t - tau) dtau");

    const Ex ft = substitute(f, "t", Sym("tau"));
    const Ex gt = substitute(g, "t", Add(Sym("t"), Mul(Num(-1), Sym("tau"))));
    const Ex integrand = simplify(Mul(ft, gt));
    DomainIssue issue;
    if (t > 0.0 && checkDomain(integrand, "tau", {{"t", t}}, 0.0, t, &issue)) {
        failDomain(r, en, issue);
        return r;
    }

    const double numeric = t == 0.0
        ? 0.0
        : quadratureAdaptive(
              [&](double tau) {
                  bool ok = false;
                  return evalReal(integrand, {{"tau", tau}, {"t", t}}, &ok);
              }, 0.0, t, 1e-11);
    if (!std::isfinite(numeric)) {
        failCode(r, "not_integrable");
        return r;
    }

    // Try the exact antiderivative; fall back to the numeric value when the
    // integrator cannot close it.
    Ex exact;
    bool closed = false;
    Ex antiderivative = integrate(integrand, "tau", &closed);
    if (closed && antiderivative && !containsIntegralNode(antiderivative)) {
        exact = simplify(Add(substitute(antiderivative, "tau", Sym("t")),
                             Mul(Num(-1), substitute(antiderivative, "tau", Num(0)))));
    }
    if (exact) {
        bool exactOk = false;
        const double atT = evalReal(exact, {{"t", t}}, &exactOk);
        if (!exactOk || !std::isfinite(atT) ||
            std::fabs(atT - numeric) > 1e-6 * (1.0 + std::fabs(numeric))) {
            exact = nullptr;
        }
    }

    r.solution = exact ? exact : smartNum(numeric);
    r.hasNumeric = true;
    r.numericValue = numeric;
    r.point = "t=" + numStr(t);

    addStep(r, "step.title.write_the_convolution_definition",
            Sym("(f * g)(t) = int_0^t f(tau) g(t - tau) dtau"),
            "step.note.the_convolution_folds_one_function_onto_the_other");
    addStep(r, "step.title.form_the_integrand", integrand,
            "step.note.replace_t_by_tau_in_f_and_by_t_minus_tau_in_g");
    addStep(r, "step.title.evaluate_the_convolution", r.solution,
            "step.note.integrate_over_tau_from_zero_to_t", "",
            "t = " + numStr(t));

    // Simpson against the swapped midpoint rule: an independent quadrature
    // and the commutativity of convolution in one check.
    const Ex swapped = simplify(Mul(substitute(g, "t", Sym("tau")),
                                    substitute(f, "t", Add(Sym("t"), Mul(Num(-1), Sym("tau"))))));
    const double other = t == 0.0
        ? 0.0
        : midpointIntegral(swapped, "tau", 0.0, t, 4001, {{"t", t}});
    const bool convOk = std::isfinite(other) &&
                        std::fabs(other - numeric) <= 2e-6 * (1.0 + std::fabs(numeric));
    addCheck(r, "check.convolution_value", convOk, "", "",
             "integral = " + numStr(numeric) + ", swapped = " + numStr(other));
    return r;
}

// ---------------------------------------------------------------- step functions and shifts
// Split a rational expression into numerator and denominator.  `together`
// returns a single fraction, so every negative power belongs to the
// denominator and every other factor to the numerator.
bool splitRationalParts(const Ex& e, Ex& num, Ex& den) {
    if (!e) return false;
    Ex t = together(e);
    num = Num(1);
    den = Num(1);
    std::vector<Ex> stack{t};
    while (!stack.empty()) {
        Ex x = stack.back();
        stack.pop_back();
        if (x->isMul()) {
            for (const auto& factor : x->args) stack.push_back(factor);
            continue;
        }
        if (x->isPow() && x->args.size() == 2 && x->args[1]->isNum() &&
            x->args[1]->num.isInt() && x->args[1]->num.n < 0) {
            den = Mul(den, Pow(x->args[0], Num(-x->args[1]->num.n)));
        } else {
            num = Mul(num, x);
        }
    }
    num = expand(num);
    den = expand(den);
    return true;
}

// Read an expanded polynomial in s as power -> coefficient pairs.
bool polynomialCoefficients(const Ex& e, const std::string& s,
                            std::map<long long, Ex>& out) {
    Ex expanded = e;
    try {
        expanded = expand(e);
    } catch (...) {
        return false;
    }
    if (!expanded) return false;
    const std::vector<Ex> terms =
        expanded->isAdd() ? expanded->args : std::vector<Ex>{expanded};
    for (const auto& term : terms) {
        Ex coef = Num(1);
        long long power = 0;
        const std::vector<Ex> factors =
            term->isMul() ? term->args : std::vector<Ex>{term};
        for (const auto& factor : factors) {
            if (factor->isSym(s)) { ++power; continue; }
            if (factor->isPow() && factor->args.size() == 2 &&
                factor->args[0]->isSym(s) && factor->args[1]->isNum() &&
                factor->args[1]->num.isInt() && factor->args[1]->num.n >= 0) {
                power += factor->args[1]->num.n;
                continue;
            }
            coef = Mul(coef, factor);
        }
        auto it = out.find(power);
        out[power] = it == out.end() ? coef : Add(it->second, coef);
    }
    return true;
}

// Move a common constant factor out of a polynomial denominator, e.g.
// e*s + e becomes e*(s + 1) with content e.  A shifted exponential leaves the
// constant e^(-a) on the denominator; the partial-fraction solver needs numeric
// coefficients, so the caller folds 1/content into the result instead.
Ex extractDenominatorContent(Ex& den, const std::string& s) {
    std::map<long long, Ex> coeffs;
    if (!polynomialCoefficients(den, s, coeffs) || coeffs.empty()) return Num(1);
    const Ex& lead = coeffs.rbegin()->second;
    if (lead->isNum()) return Num(1);
    for (const auto& entry : coeffs) {
        const Ex q = simplify(Mul(entry.second, Pow(lead, Num(-1))));
        if (!q || !q->isNum()) return Num(1);
    }
    den = simplify(Mul(den, Pow(lead, Num(-1))));
    return lead;
}

// Inverse Laplace when the numerator carries symbolic constants such as
// sin(a) and cos(a) from a phase-shifted sine.  The partial-fraction map is
// linear in the numerator, so split the expanded numerator into monomials
// c*s^j and invert each monomial against the same rational denominator.
Ex inverseLaplaceWithConstants(const Ex& num, const Ex& den, const std::string& s,
                               const std::string& t) {
    const Ex expanded = expand(num);
    std::vector<Ex> terms;
    if (expanded->isAdd())
        terms.assign(expanded->args.begin(), expanded->args.end());
    else
        terms.push_back(expanded);
    const Ex S = Sym(s);
    Ex total = Num(0);
    for (const auto& term : terms) {
        Ex coef = Num(1);
        int power = 0;
        if (term->isSym(s)) {
            power = 1;
        } else if (term->isPow() && term->args[0]->isSym(s) && term->args[1]->isNum() &&
                   term->args[1]->num.isInt()) {
            power = (int)term->args[1]->num.n;
            if (power < 0) return nullptr;
        } else if (term->isMul()) {
            bool found = false;
            for (const auto& factor : term->args) {
                if (factor->isSym(s)) {
                    if (found) return nullptr;
                    found = true;
                    power = 1;
                } else if (factor->isPow() && factor->args[0]->isSym(s) &&
                           factor->args[1]->isNum() && factor->args[1]->num.isInt()) {
                    if (found) return nullptr;
                    found = true;
                    power = (int)factor->args[1]->num.n;
                    if (power < 0) return nullptr;
                } else {
                    coef = Mul(coef, factor);
                }
            }
            if (!found) power = 0;
        } else if (!dependsOn(term, s)) {
            power = 0;
            coef = term;
        } else {
            return nullptr;
        }
        Ex termDen = den;
        const Ex content = extractDenominatorContent(termDen, s);
        Ex inverse = inverseLaplaceRational(Pow(S, Num(power)), termDen, s, t);
        if (!inverse) return nullptr;
        total = Add(total, Mul(Mul(coef, Pow(content, Num(-1))), inverse));
    }
    return simplify(total);
}

Ex delayedCopy(const Ex& e, double shift) {
    const Ex tau = Add(Sym("t"), numEx(-shift));
    return Mul(Fn("u", {tau}), substitute(e, "t", tau));
}

Result transformDerivatives(const TopicRequest& req, bool en) {
    Result r;
    baseId(r, "topic", "transform_derivatives", "s");
    const std::string input = req.text("f", "t");
    Ex f;
    try {
        f = parseExpr(input);
    } catch (const std::exception& e) {
        failFrom(r, e, "transform derivatives");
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
    const double y0 = req.number("y0", 0.0);
    const double v0 = req.number("v0", 0.0);
    if (!std::isfinite(y0) || !std::isfinite(v0)) {
        failCode(r, "unsupported_form");
        return r;
    }
    std::string rule;
    bool ok = true;
    Ex F = laplaceOf(f, "t", rule, ok);
    if (!ok || !F) {
        failCode(r, "unsupported_form");
        return r;
    }
    const Ex S = Sym("s");
    const Ex first = Add(Mul(S, F), numEx(-y0));
    const Ex second = Add(Mul(Pow(S, Num(2)), F), Mul(Num(-1), Mul(S, numEx(y0))), numEx(-v0));
    r.solution = simplify(second);

    addStep(r, "step.title.start_from_the_definition",
            Sym("L{y(t)} = Y(s)"), "step.note.the_transform_turns_differentiation_into_multiplication_by_s");
    addStepRaw(r, "step.title.match_a_table_entry", f, rule);
    addStep(r, "step.title.transform_each_derivative", first,
            "step.note.the_transform_of_a_derivative_uses_the_initial_value");
    addStep(r, "step.title.apply_the_initial_conditions", second,
            "step.note.the_second_derivative_brings_in_both_initial_values");
    addStep(r, "step.title.write_the_transform", r.solution,
            "step.note.the_result_is_a_function_of_s");

    Ex fp = simplify(diff(f, "t"));
    bool f0Ok = false;
    const double f0 = evalReal(f, {{"t", 0.0}}, &f0Ok);
    const Ex probeFirst = f0Ok ? Add(Mul(S, F), numEx(-f0)) : first;
    double probeS = 0.0, probeGot = 0.0, probeWant = 0.0;
    if (f0Ok && laplaceSampleMatches(fp, probeFirst, probeS, probeGot, probeWant)) {
        addCheck(r, "check.transform_of_derivative", true, "check.transform_pair_valid", "",
                 "s = " + numStr(probeS) + ": integral = " + numStr(probeGot) +
                     ", sF(s) - f(0) = " + numStr(probeWant));
    } else {
        addCheck(r, "check.transform_of_derivative", false, "check.transform_pair_valid");
    }
    return r;
}

Result laplaceIvp(const TopicRequest& req, bool en) {
    Result r;
    baseId(r, "topic", "laplace_ivp", "s");
    const double a = req.number("a", 1.0);
    const double b = req.number("b", 3.0);
    const double c = req.number("c", 2.0);
    const double y0 = req.number("y0", 1.0);
    const double v0 = req.number("v0", 0.0);
    if (!std::isfinite(a) || !std::isfinite(b) || !std::isfinite(c) ||
        !std::isfinite(y0) || !std::isfinite(v0) || std::fabs(a) < 1e-14) {
        failCode(r, "unsupported_form");
        return r;
    }
    Ex g;
    try {
        g = parseExpr(req.text("g", "exp(t)"));
        // A student may type the forcing in a form the transform table does
        // not recognise, such as (t^2-1)/(t-1); simplify before matching.
        g = simplifyStrong(g);
    } catch (const std::exception& e) {
        failFrom(r, e, "laplace ivp");
        return r;
    }
    const std::string unknown = unknownFunction(g);
    if (!unknown.empty()) {
        r.ok = false;
        r.verified = false;
        r.errorCode = "unknown_function";
        r.errorDetail = "unknown function: " + unknown;
        return r;
    }
    std::string rule;
    bool ok = true;
    Ex G = laplaceOf(g, "t", rule, ok);
    if (!ok || !G) {
        failCode(r, "unsupported_form");
        return r;
    }
    Ex Gnum, Gden;
    if (!splitRationalParts(G, Gnum, Gden)) {
        failCode(r, "unsupported_form");
        return r;
    }
    const Ex S = Sym("s");
    const Ex characteristic = Add(Mul(numEx(a), Pow(S, Num(2))), Mul(numEx(b), S), numEx(c));
    const Ex initial = Add(Mul(numEx(a), Add(Mul(S, numEx(y0)), numEx(v0))), Mul(numEx(b), numEx(y0)));
    // Y = (G + initial)/characteristic, so the numerator keeps G's own
    // numerator unaugmented: Gnum/(Gden*char) + initial/char.
    const Ex Ynum = expand(Add(Gnum, Mul(initial, Gden)));
    const Ex Yden = expand(Mul(Gden, characteristic));
    Ex y = inverseLaplaceWithConstants(Ynum, Yden, "s", "t");
    if (!y) {
        failCode(r, "unsupported_form");
        return r;
    }
    r.solution = simplify(y);
    r.normalized = Add(std::vector<Ex>{Mul(numEx(a), Deriv(Sym("y"), "t", 2)),
                                       Mul(numEx(b), Deriv(Sym("y"), "t", 1)),
                                       Mul(numEx(c), Sym("y")), Mul(Num(-1), g)});

    // Boyce, Section 6.2: transform both sides, apply the initial conditions,
    // solve the resulting algebraic equation, then invert term by term.
    const Ex Y = Sym("Y");
    const Ex firstTransform = Add(Mul(S, Y), numEx(-y0));
    const Ex secondTransform =
        Add(Mul(Pow(S, Num(2)), Y), Mul(Num(-1), Mul(S, numEx(y0))), numEx(-v0));
    const Ex transformedLeft =
        Add(std::vector<Ex>{Mul(numEx(a), secondTransform), Mul(numEx(b), firstTransform),
                            Mul(numEx(c), Y)});
    const Ex transformEquation = Add(Mul(characteristic, Y), Mul(Num(-1), Add(G, initial)));
    addStep(r, "step.title.classify_the_equation",
            Add(std::vector<Ex>{Mul(numEx(a), Deriv(Sym("y"), "t", 2)),
                                Mul(numEx(b), Deriv(Sym("y"), "t", 1)),
                                Mul(numEx(c), Sym("y")), Mul(Num(-1), g)}),
            "step.note.constant_coefficients_allow_the_laplace_method");
    addStep(r, "step.title.apply_the_initial_conditions", transformedLeft,
            "step.note.replace_y_and_its_derivatives_by_their_transforms", "",
            "y(0) = " + numStr(y0) + ", y'(0) = " + numStr(v0));
    addStepRaw(r, "step.title.match_a_table_entry", g, rule);
    addStep(r, "step.title.form_the_transform_equation", transformEquation,
            "step.note.substitute_the_transform_into_the_equation");
    addStep(r, "step.title.solve_for_y_of_s", Mul(Ynum, Pow(Yden, Num(-1))),
            "step.note.solve_the_algebraic_equation_for_y_of_s");
    addStep(r, "step.title.invert_with_partial_fractions", r.solution,
            "step.note.decompose_the_rational_function_into_partial_fractions");

    // Check the initial conditions and the differential equation itself.
    bool y0Ok = false, v0Ok = false;
    const double yAt0 = evalReal(r.solution, {{"t", 0.0}}, &y0Ok);
    Ex yp = simplify(diff(r.solution, "t"));
    const double vAt0 = evalReal(yp, {{"t", 0.0}}, &v0Ok);
    const bool initialOk = y0Ok && v0Ok && std::isfinite(yAt0) && std::isfinite(vAt0) &&
                           std::fabs(yAt0 - y0) <= 1e-7 * (1.0 + std::fabs(y0)) &&
                           std::fabs(vAt0 - v0) <= 1e-7 * (1.0 + std::fabs(v0));
    addCheck(r, "check.initial_conditions", initialOk, "check.initial_conditions_hold", "",
             "y(0) = " + numStr(yAt0) + ", y'(0) = " + numStr(vAt0));

    Ex ypp = simplify(diff(yp, "t"));
    const Ex residual = simplify(Add(std::vector<Ex>{Mul(numEx(a), ypp), Mul(numEx(b), yp),
                                                     Mul(numEx(c), r.solution), Mul(Num(-1), g)}));
    bool substituted = true;
    double worst = 0.0;
    for (double probe : {0.13, 0.37, 0.71, 1.19}) {
        bool pointOk = false;
        const double value = evalReal(residual, {{"t", probe}}, &pointOk);
        if (!pointOk || !std::isfinite(value)) { substituted = false; break; }
        worst = std::max(worst, std::fabs(value));
    }
    addCheck(r, "check.substitution", substituted && worst <= 1e-6,
             "check.solution_satisfies_the_equation", "",
             "max residual = " + numStr(worst));
    return r;
}

Result stepFunctions(const TopicRequest& req, bool en) {
    Result r;
    baseId(r, "topic", "step_functions", "s");
    Ex f;
    try {
        f = parseExpr(req.text("f", "t"));
    } catch (const std::exception& e) {
        failFrom(r, e, "step functions");
        return r;
    }
    const std::string unknown = unknownFunction(f);
    if (!unknown.empty()) {
        r.ok = false;
        r.verified = false;
        r.errorCode = "unknown_function";
        r.errorDetail = "unknown function: " + unknown;
        return r;
    }
    const double shift = req.number("shift", 1.0);
    if (!std::isfinite(shift) || shift < 0.0) {
        failCode(r, "bad_shift");
        return r;
    }
    std::string rule;
    bool ok = true;
    Ex F = laplaceOf(f, "t", rule, ok);
    if (!ok || !F) {
        failCode(r, "unsupported_form");
        return r;
    }
    const Ex S = Sym("s");
    const Ex timeShift = Mul(expEx(Mul(numEx(-shift), S)), F);
    const Ex freqShift = substitute(F, "s", Add(S, numEx(-shift)));
    r.solution = simplify(timeShift);

    addStep(r, "step.title.write_the_step_function",
            Mul(Fn("u", {Add(Sym("t"), numEx(-shift))}),
                substitute(f, "t", Add(Sym("t"), numEx(-shift)))),
            "step.note.a_step_switches_the_forcing_on_at_t_equals_a", "",
            "a = " + numStr(shift));
    addStepRaw(r, "step.title.match_a_table_entry", f, rule);
    // Boyce, Section 6.3 pairs the two translation theorems.  The delayed copy
    // is what the step function produces; the frequency shift is shown as the
    // companion identity before the final answer is written.
    addStep(r, "step.title.apply_the_frequency_shift", freqShift,
            "step.note.the_frequency_shift_replaces_s_by_s_minus_a");
    addStep(r, "step.title.apply_the_time_shift", r.solution,
            "step.note.the_time_shift_multiplies_by_e_to_the_minus_as");
    addStep(r, "step.title.write_the_transform", r.solution,
            "step.note.the_result_is_a_function_of_s", "",
            "a = " + numStr(shift));

    const Ex delayed = delayedCopy(f, shift);
    double probeS = 0.0, probeGot = 0.0, probeWant = 0.0;
    if (laplaceSampleMatches(delayed, r.solution, probeS, probeGot, probeWant)) {
        addCheck(r, "check.time_shift", true, "check.transform_pair_valid", "",
                 "s = " + numStr(probeS) + ": integral = " + numStr(probeGot) +
                     ", e^(-as)F(s) = " + numStr(probeWant));
    } else {
        addCheck(r, "check.time_shift", false, "check.transform_pair_valid");
    }
    return r;
}

// The Laplace table only lists sin(bt), cos(bt) and e^(at) with no additive
// constant inside the argument.  After substituting t -> t + a the forcing can
// carry such an offset, so expand it with the addition formulas first:
//   sin(A+B) = sin A cos B + cos A sin B
//   cos(A+B) = cos A cos B - sin A sin B
//   e^(A+B)  = e^A e^B
// This keeps the lookup inside the table instead of declaring the input
// unsupported.
Ex expandPhaseShift(const Ex& e) {
    if (!e) return e;
    if (e->isAdd() || e->isMul()) {
        std::vector<Ex> args;
        for (const auto& arg : e->args) args.push_back(expandPhaseShift(arg));
        return e->isAdd() ? Add(args) : Mul(args);
    }
    if (e->isPow()) {
        return Pow(expandPhaseShift(e->args[0]), expandPhaseShift(e->args[1]));
    }
    if (!e->isFunc() || e->args.size() != 1) return e;
    Ex arg = expandPhaseShift(e->args[0]);
    if (e->name != "sin" && e->name != "cos" && e->name != "exp")
        return Fn(e->name, {arg});
    // A constant phase has no base to split off; leave it in place.
    if (!dependsOn(arg, "t")) return Fn(e->name, {arg});
    Ex base = Num(0), offset = Num(0);
    if (arg->isAdd()) {
        for (const auto& term : arg->args) {
            if (dependsOn(term, "t")) base = Add(base, term);
            else offset = Add(offset, term);
        }
    } else if (dependsOn(arg, "t")) {
        base = arg;
    } else {
        offset = arg;
    }
    if (equals(offset, Num(0))) return Fn(e->name, {arg});
    if (e->name == "exp")
        return Mul(Fn("exp", {base}), simplify(Fn("exp", {offset})));
    const Ex sinBase = Fn("sin", {base});
    const Ex cosBase = Fn("cos", {base});
    const Ex sinOffset = simplify(Fn("sin", {offset}));
    const Ex cosOffset = simplify(Fn("cos", {offset}));
    if (e->name == "sin")
        return Add(Mul(sinBase, cosOffset), Mul(cosBase, sinOffset));
    return Add(Mul(cosBase, cosOffset), Mul(Num(-1), Mul(sinBase, sinOffset)));
}

Result discontinuousForcing(const TopicRequest& req, bool en) {
    Result r;
    baseId(r, "topic", "discontinuous_forcing", "s");
    const double a = req.number("a", 1.0);
    const double b = req.number("b", 3.0);
    const double c = req.number("c", 2.0);
    const double shift = req.number("shift", 1.0);
    const double y0 = req.number("y0", 0.0);
    const double v0 = req.number("v0", 0.0);
    if (!std::isfinite(a) || !std::isfinite(b) || !std::isfinite(c) ||
        !std::isfinite(y0) || !std::isfinite(v0)) {
        failCode(r, "unsupported_form");
        return r;
    }
    if (std::fabs(a) < 1e-14) {
        failCode(r, "unsupported_form");
        return r;
    }
    if (!std::isfinite(shift) || shift < 0.0) {
        failCode(r, "bad_shift");
        return r;
    }
    Ex f;
    try {
        f = parseExpr(req.text("f", "1"));
    } catch (const std::exception& e) {
        failFrom(r, e, "discontinuous forcing");
        return r;
    }
    const std::string unknown = unknownFunction(f);
    if (!unknown.empty()) {
        r.ok = false;
        r.verified = false;
        r.errorCode = "unknown_function";
        r.errorDetail = "unknown function: " + unknown;
        return r;
    }
    std::string rule, shiftedRule;
    bool ok = true, shiftedOk = true;
    Ex F = laplaceOf(f, "t", rule, ok);
    const Ex fShifted = expand(expandPhaseShift(substitute(f, "t", Add(Sym("t"), numEx(shift)))));
    Ex Fa = laplaceOf(fShifted, "t", shiftedRule, shiftedOk);
    if (!ok || !F || !shiftedOk || !Fa) {
        failCode(r, "unsupported_form");
        return r;
    }
    Ex Fnum, Fden, Fanum, Faden;
    if (!splitRationalParts(F, Fnum, Fden) || !splitRationalParts(Fa, Fanum, Faden)) {
        failCode(r, "unsupported_form");
        return r;
    }
    const Ex S = Sym("s");
    const Ex characteristic = Add(Mul(numEx(a), Pow(S, Num(2))), Mul(numEx(b), S), numEx(c));
    const Ex initial = Add(Mul(numEx(a), Add(Mul(S, numEx(y0)), numEx(v0))), Mul(numEx(b), numEx(y0)));
    const Ex Y0num = expand(Add(Fnum, Mul(initial, Fden)));
    const Ex Y0den = expand(Mul(Fden, characteristic));
    const Ex Y1num = expand(Fanum);
    const Ex Y1den = expand(Mul(Faden, characteristic));
    Ex y0part = inverseLaplaceWithConstants(Y0num, Y0den, "s", "t");
    Ex y1part = inverseLaplaceWithConstants(Y1num, Y1den, "s", "t");
    if (!y0part || !y1part) {
        failCode(r, "unsupported_form");
        return r;
    }
    r.solution = simplify(Add(y0part, Mul(Num(-1), delayedCopy(y1part, shift))));

    const Ex gate = Add(Num(1), Mul(Num(-1), Fn("u", {Add(Sym("t"), numEx(-shift))})));
    const Ex model = Add(std::vector<Ex>{
        Mul(numEx(a), Deriv(Sym("y"), "t", 2)), Mul(numEx(b), Deriv(Sym("y"), "t", 1)),
        Mul(numEx(c), Sym("y")), Mul(Num(-1), Mul(f, gate))});
    addStep(r, "step.title.classify_the_equation", model,
            "step.note.constant_coefficients_allow_the_laplace_method");
    addStep(r, "step.title.split_the_forcing", Add(f, Mul(Num(-1), Mul(f, Fn("u", {Add(Sym("t"), numEx(-shift))})))),
            "step.note.a_step_switches_the_forcing_off_at_t_equals_a", "",
            "a = " + numStr(shift));
    const Ex Y = Sym("Y");
    const Ex firstTransform = Add(Mul(S, Y), numEx(-y0));
    const Ex secondTransform =
        Add(Mul(Pow(S, Num(2)), Y), Mul(Num(-1), Mul(S, numEx(y0))), numEx(-v0));
    const Ex transformedLeft =
        Add(std::vector<Ex>{Mul(numEx(a), secondTransform), Mul(numEx(b), firstTransform),
                            Mul(numEx(c), Y)});
    addStep(r, "step.title.apply_the_initial_conditions", transformedLeft,
            "step.note.replace_y_and_its_derivatives_by_their_transforms", "",
            "y(0) = " + numStr(y0) + ", y'(0) = " + numStr(v0));
    addStepRaw(r, "step.title.match_a_table_entry", f, rule);
    addStep(r, "step.title.form_the_transform_equation",
            Add(std::vector<Ex>{F, Mul(Num(-1), Mul(expEx(Mul(numEx(-shift), S)), Fa)), initial}),
            "step.note.substitute_the_transform_into_the_equation");
    addStep(r, "step.title.solve_for_y_of_s", Add(Mul(Y0num, Pow(Y0den, Num(-1))),
                                                   Mul(Num(-1), Mul(expEx(Mul(numEx(-shift), S)),
                                                                    Mul(Y1num, Pow(Y1den, Num(-1)))))),
            "step.note.solve_the_algebraic_equation_for_y_of_s");
    addStep(r, "step.title.invert_with_partial_fractions", r.solution,
            "step.note.decompose_the_rational_function_into_partial_fractions");
    addStep(r, "step.title.apply_the_time_shift", r.solution,
            "step.note.the_time_shift_multiplies_by_e_to_the_minus_as");

    const Ex Yexpr = Add(Mul(Y0num, Pow(Y0den, Num(-1))),
                         Mul(Num(-1), Mul(expEx(Mul(numEx(-shift), S)),
                                          Mul(Y1num, Pow(Y1den, Num(-1))))));
    double probeS = 0.0, probeGot = 0.0, probeWant = 0.0;
    if (laplaceSampleMatches(r.solution, Yexpr, probeS, probeGot, probeWant)) {
        addCheck(r, "check.transform_pair", true, "check.transform_pair_valid", "",
                 "s = " + numStr(probeS) + ": integral = " + numStr(probeGot) +
                     ", Y(s) = " + numStr(probeWant));
    } else {
        addCheck(r, "check.transform_pair", false, "check.transform_pair_valid");
    }

    // Substitute the answer back into the differential equation away from the
    // switch at t = a, where the step function is smooth.
    Ex yp = simplify(diff(r.solution, "t"));
    Ex ypp = simplify(diff(yp, "t"));
    const Ex forcing = Mul(f, gate);
    const Ex residual = simplify(Add(std::vector<Ex>{
        Mul(numEx(a), ypp), Mul(numEx(b), yp), Mul(numEx(c), r.solution),
        Mul(Num(-1), forcing)}));
    bool substituted = true;
    double worst = 0.0;
    for (double probe : {0.13, 0.41, shift + 0.27, shift + 0.63}) {
        if (std::fabs(probe - shift) < 1e-3) continue;
        bool pointOk = false;
        const double value = evalReal(residual, {{"t", probe}}, &pointOk);
        if (!pointOk || !std::isfinite(value)) { substituted = false; break; }
        worst = std::max(worst, std::fabs(value));
    }
    addCheck(r, "check.substitution", substituted && worst <= 1e-6,
             "check.solution_satisfies_the_equation", "",
             "max residual = " + numStr(worst));
    return r;
}

Result impulse(const TopicRequest& req, bool en) {
    Result r;
    baseId(r, "topic", "impulse", "s");
    const double a = req.number("a", 1.0);
    const double b = req.number("b", 0.0);
    const double c = req.number("c", 4.0);
    const double k = req.number("k", 1.0);
    const double shift = req.number("shift", 1.0);
    const double y0 = req.number("y0", 0.0);
    const double v0 = req.number("v0", 0.0);
    if (!std::isfinite(a) || !std::isfinite(b) || !std::isfinite(c) ||
        !std::isfinite(k) || !std::isfinite(y0) || !std::isfinite(v0)) {
        failCode(r, "unsupported_form");
        return r;
    }
    if (std::fabs(a) < 1e-14) {
        failCode(r, "unsupported_form");
        return r;
    }
    if (!std::isfinite(shift) || shift < 0.0) {
        failCode(r, "bad_shift");
        return r;
    }
    const Ex S = Sym("s");
    const Ex characteristic = Add(Mul(numEx(a), Pow(S, Num(2))), Mul(numEx(b), S), numEx(c));
    const Ex initial = Add(Mul(numEx(a), Add(Mul(S, numEx(y0)), numEx(v0))), Mul(numEx(b), numEx(y0)));
    Ex homogeneous = inverseLaplaceRational(initial, characteristic, "s", "t");
    Ex response = inverseLaplaceRational(Num(1), characteristic, "s", "t");
    if (!homogeneous || !response) {
        failCode(r, "unsupported_form");
        return r;
    }
    r.solution = simplify(Add(homogeneous, Mul(numEx(k), delayedCopy(response, shift))));

    const Ex Y = Sym("Y");
    const Ex firstTransform = Add(Mul(S, Y), numEx(-y0));
    const Ex secondTransform =
        Add(Mul(Pow(S, Num(2)), Y), Mul(Num(-1), Mul(S, numEx(y0))), numEx(-v0));
    const Ex transformedLeft =
        Add(std::vector<Ex>{Mul(numEx(a), secondTransform), Mul(numEx(b), firstTransform),
                            Mul(numEx(c), Y)});
    const Ex model = Add(std::vector<Ex>{
        Mul(numEx(a), Deriv(Sym("y"), "t", 2)), Mul(numEx(b), Deriv(Sym("y"), "t", 1)),
        Mul(numEx(c), Sym("y")),
        Mul(Num(-1), Mul(numEx(k), Fn("delta", {Add(Sym("t"), numEx(-shift))})))});
    addStep(r, "step.title.classify_the_equation", model,
            "step.note.constant_coefficients_allow_the_laplace_method");
    addStep(r, "step.title.use_the_impulse_transform", expEx(Mul(numEx(-shift), S)),
            "step.note.the_impulse_contributes_e_to_the_minus_as", "",
            "a = " + numStr(shift) + ", k = " + numStr(k));
    addStep(r, "step.title.apply_the_initial_conditions", transformedLeft,
            "step.note.the_second_derivative_brings_in_both_initial_values");
    addStep(r, "step.title.solve_for_y_of_s",
            Add(Mul(initial, Pow(characteristic, Num(-1))),
                Mul(numEx(k), Mul(expEx(Mul(numEx(-shift), S)), Pow(characteristic, Num(-1))))),
            "step.note.solve_the_algebraic_equation_for_y_of_s");
    addStep(r, "step.title.invert_with_partial_fractions", r.solution,
            "step.note.decompose_the_rational_function_into_partial_fractions");
    addStep(r, "step.title.apply_the_time_shift", r.solution,
            "step.note.the_time_shift_multiplies_by_e_to_the_minus_as");

    const Ex Yexpr = Add(Mul(initial, Pow(characteristic, Num(-1))),
                         Mul(numEx(k), Mul(expEx(Mul(numEx(-shift), S)), Pow(characteristic, Num(-1)))));
    double probeS = 0.0, probeGot = 0.0, probeWant = 0.0;
    if (laplaceSampleMatches(r.solution, Yexpr, probeS, probeGot, probeWant)) {
        addCheck(r, "check.impulse_response", true, "check.transform_pair_valid", "",
                 "s = " + numStr(probeS) + ": integral = " + numStr(probeGot) +
                     ", Y(s) = " + numStr(probeWant));
    } else {
        addCheck(r, "check.impulse_response", false, "check.transform_pair_valid");
    }

    // Away from the impulse the equation is homogeneous, so substitution is a
    // direct check of the response between impulses.
    Ex yp = simplify(diff(r.solution, "t"));
    Ex ypp = simplify(diff(yp, "t"));
    const Ex residual = simplify(Add(std::vector<Ex>{
        Mul(numEx(a), ypp), Mul(numEx(b), yp), Mul(numEx(c), r.solution)}));
    bool substituted = true;
    double worst = 0.0;
    for (double probe : {0.13, 0.41, shift + 0.27, shift + 0.63}) {
        if (std::fabs(probe - shift) < 1e-3) continue;
        bool pointOk = false;
        const double value = evalReal(residual, {{"t", probe}}, &pointOk);
        if (!pointOk || !std::isfinite(value)) { substituted = false; break; }
        worst = std::max(worst, std::fabs(value));
    }
    addCheck(r, "check.substitution", substituted && worst <= 1e-6,
             "check.solution_satisfies_the_equation", "",
             "max residual = " + numStr(worst));
    return r;
}

// ---------------------------------------------------------------- Fourier transform
bool fourierWindow(const Ex& f, double w, double T, double& re, double& im) {
    const Ex cosine = Mul(f, cosEx(Mul(numEx(w), Sym("x"))));
    const Ex sine = Mul(f, sinEx(Mul(numEx(w), Sym("x"))));
    int intervals = 4000;
    if (T > 16.0 || std::fabs(w) > 4.0) {
        const double wanted = 2.0 * T * std::max(1.0, std::fabs(w)) * 8.0;
        intervals = (int)std::min(400000.0, std::max(4000.0, wanted));
    }
    if (intervals % 2) ++intervals;
    re = simpson(cosine, "x", -T, T, intervals);
    im = -simpson(sine, "x", -T, T, intervals);
    return std::isfinite(re) && std::isfinite(im);
}

Result fourierTransform(const TopicRequest& req, bool en) {
    Result r;
    baseId(r, "topic", "fourier_transform", "x");
    const double w = req.number("w", 1.0);
    Ex f;
    if (!parseProfile(r, req.text("f", "exp(-abs(x))"), f, "fourier transform")) return r;
    r.normalized = f;

    double re = 0.0, im = 0.0, prevRe = 0.0, prevIm = 0.0;
    bool converged = false;
    double T = 8.0;
    for (int step = 0; step < 10; ++step, T *= 2.0) {
        // A pole or runaway growth anywhere in the window means the integral
        // over the whole line cannot converge to a finite value.
        DomainIssue issue;
        if (checkDomain(f, "x", {}, -T, T, &issue, 801)) {
            r.ok = false;
            r.verified = false;
            r.errorCode = "fourier_not_convergent";
            r.errorDetail = issue.detail;
            return r;
        }
        if (!fourierWindow(f, w, T, re, im)) {
            r.ok = false;
            r.verified = false;
            r.errorCode = "fourier_not_convergent";
            r.errorDetail = "non-finite Fourier integral on [" + numStr(-T) + ", " +
                            numStr(T) + "]";
            return r;
        }
        if (step > 0) {
            const double tolRe = 2e-3 * std::fabs(re) + 1e-7;
            const double tolIm = 2e-3 * std::fabs(im) + 1e-7;
            if (std::fabs(re - prevRe) <= tolRe && std::fabs(im - prevIm) <= tolIm) {
                converged = true;
                break;
            }
        }
        prevRe = re;
        prevIm = im;
    }
    if (!converged) {
        r.ok = false;
        r.verified = false;
        r.errorCode = "fourier_not_convergent";
        r.errorDetail = "the windowed integral did not settle by T = " + numStr(T);
        return r;
    }

    const double magnitude = std::hypot(re, im);
    const double phase = std::atan2(im, re);
    r.solution = Sym(complexStr(re, im));
    r.hasNumeric = true;
    r.numericValue = magnitude;
    r.point = "w=" + numStr(w);

    addStep(r, "step.title.write_the_fourier_definition",
            Sym("F(w) = int_{-inf}^{inf} f(x) e^(-i w x) dx"),
            "step.note.eulers_formula_turns_the_complex_exponential_into_cosines_and_sines");
    addStep(r, "step.title.split_into_real_and_imaginary_parts",
            Sym("Re F(w) = " + numStr(re) + ",  Im F(w) = " + numStr(im)),
            "step.note.the_cosine_part_is_real_and_the_sine_part_is_imaginary");
    addStep(r, "step.title.evaluate_the_transform",
            Sym("F(" + numStr(w) + ") = " + complexStr(re, im)),
            "step.note.the_magnitude_and_phase_describe_the_complex_value", "",
            "|F| = " + numStr(magnitude) + ", phase = " + numStr(phase));

    // Independent quadrature for the real part: midpoint versus Simpson.
    const Ex cosine = Mul(f, cosEx(Mul(numEx(w), Sym("x"))));
    const double midRe = midpointIntegral(cosine, "x", -T, T, 4001);
    const bool valueOk = std::isfinite(midRe) &&
                         std::fabs(midRe - re) <= 1e-3 * (1e-6 + std::fabs(re));
    addCheck(r, "check.fourier_value", valueOk, "", "",
             "Simpson = " + numStr(re) + ", midpoint = " + numStr(midRe));

    // F(-w) is the complex conjugate of F(w).
    double negRe = 0.0, negIm = 0.0;
    const bool negOk = fourierWindow(f, -w, T, negRe, negIm);
    const bool symOk = negOk &&
                       std::fabs(negRe - re) <= 1e-3 * (1e-6 + std::fabs(re)) &&
                       std::fabs(negIm + im) <= 1e-3 * (1e-6 + std::fabs(im));
    addCheck(r, "check.fourier_symmetry", symOk, "", "",
             "F(-w) = " + complexStr(negRe, negIm));
    return r;
}

} // namespace topics_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
