// infinit — Fu's trigonometric simplification (TR0–TR22 subset with
// the documented cost-guided pipeline).
// SPDX-License-Identifier: Apache-2.0
#include "kernel/plugins.hpp"

#include "kernel/internal.hpp"
#include "kernel/plugin_util.hpp"

#include "calc_kernel/core/plugin.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <map>
#include <vector>

namespace calc_kernel {
namespace {

using detail::Ex;

int countTrig(const Ex& e) {
    if (!e) return 0;
    int n = 0;
    if (e->isFunc()) {
        static const char* names[] = {"sin", "cos", "tan", "cot", "sec", "csc"};
        for (const char* name : names)
            if (e->name == name) { n = 1; break; }
    }
    for (const auto& a : e->args) n += countTrig(a);
    return n;
}

int countOps(const Ex& e) {
    if (!e) return 0;
    int n = e->isNum() || e->isSym() ? 0 : 1;
    for (const auto& a : e->args) n += countOps(a);
    return n;
}

int costMetric(const Ex& e) { return 10 * countTrig(e) + countOps(e); }

Ex mapArgs(const Ex& e, const std::function<Ex(const Ex&)>& f) {
    if (!e) return e;
    if (e->args.empty()) return e;
    std::vector<Ex> args;
    args.reserve(e->args.size());
    for (const auto& a : e->args) args.push_back(f(a));
    if (e->isAdd()) return ode::Add(args);
    if (e->isMul()) return ode::Mul(args);
    if (e->isPow() && args.size() == 2) return ode::Pow(args[0], args[1]);
    if (e->isFunc()) return ode::Fn(e->name, args);
    return e;
}

Ex rewriteFunctions(const Ex& e) {
    if (!e) return e;
    if (e->isFunc() && e->args.size() == 1) {
        const Ex& u = e->args[0];
        if (e->name == "tan") return ode::Mul({ode::Fn("sin", {u}), ode::Pow(ode::Fn("cos", {u}), ode::Num(-1))});
        if (e->name == "cot") return ode::Mul({ode::Fn("cos", {u}), ode::Pow(ode::Fn("sin", {u}), ode::Num(-1))});
        if (e->name == "sec") return ode::Pow(ode::Fn("cos", {u}), ode::Num(-1));
        if (e->name == "csc") return ode::Pow(ode::Fn("sin", {u}), ode::Num(-1));
    }
    return mapArgs(e, rewriteFunctions);
}

// TR5 and TR6 are alternatives, not one simultaneous rewrite: applying both
// would only swap sin^2 and cos^2 for each other.  Each call selects one
// direction, and the pipeline compares the resulting costs.
Ex pythagoreanBranch(const Ex& e, bool replaceSin, bool replaceCos) {
    if (!e) return e;
    if (replaceSin && e->isPow() && e->args.size() == 2 && e->args[1]->isNum() &&
        e->args[1]->num.n == 2 && e->args[1]->num.d == 1 && e->args[0]->isFunc("sin")) {
        Ex c = ode::Fn("cos", e->args[0]->args);
        return ode::Add(ode::Num(1), ode::Mul(ode::Num(-1), ode::Pow(c, ode::Num(2))));
    }
    if (replaceCos && e->isPow() && e->args.size() == 2 && e->args[1]->isNum() &&
        e->args[1]->num.n == 2 && e->args[1]->num.d == 1 && e->args[0]->isFunc("cos")) {
        Ex s = ode::Fn("sin", e->args[0]->args);
        return ode::Add(ode::Num(1), ode::Mul(ode::Num(-1), ode::Pow(s, ode::Num(2))));
    }
    return mapArgs(e, [&](const Ex& a) { return pythagoreanBranch(a, replaceSin, replaceCos); });
}

Ex bestPythagorean(const Ex& e) {
    Ex onlyCos = detail::simplifyExact(pythagoreanBranch(e, true, false));
    Ex onlySin = detail::simplifyExact(pythagoreanBranch(e, false, true));
    Ex best = e;
    int bestCost = countOps(e);
    if (onlyCos && countOps(onlyCos) < bestCost) {
        best = onlyCos;
        bestCost = countOps(onlyCos);
    }
    if (onlySin && countOps(onlySin) < bestCost) best = onlySin;
    return best;
}

Ex productToSum(const Ex& e) {
    if (!e) return e;
    if (e->isMul()) {
        std::vector<int> sins, coss;
        for (int i = 0; i < (int)e->args.size(); ++i) {
            const Ex& f = e->args[(size_t)i];
            if (f->isFunc("sin") && f->args.size() == 1) sins.push_back(i);
            else if (f->isFunc("cos") && f->args.size() == 1) coss.push_back(i);
        }
        Ex result;
        std::vector<int> used;
        Ex half = ode::Num(ode::Rational(1, 2));
        if (!sins.empty() && !coss.empty()) {
            const Ex& sinA = e->args[(size_t)sins[0]]->args[0];
            const Ex& cosA = e->args[(size_t)coss[0]]->args[0];
            Ex p = ode::Add(sinA, cosA);
            Ex m = ode::Add(sinA, ode::Mul(ode::Num(-1), cosA));
            result = ode::Mul({half, ode::Add(ode::Fn("sin", {p}), ode::Fn("sin", {m}))});
            used = {sins[0], coss[0]};
        } else if (sins.size() >= 2) {
            const Ex& a = e->args[(size_t)sins[0]]->args[0];
            const Ex& b = e->args[(size_t)sins[1]]->args[0];
            result = ode::Mul({half, ode::Add(ode::Fn("cos", {ode::Add(a, ode::Mul(ode::Num(-1), b))}),
                                              ode::Mul(ode::Num(-1), ode::Fn("cos", {ode::Add(a, b)})))});
            used = {sins[0], sins[1]};
        } else if (coss.size() >= 2) {
            const Ex& a = e->args[(size_t)coss[0]]->args[0];
            const Ex& b = e->args[(size_t)coss[1]]->args[0];
            result = ode::Mul({half, ode::Add(ode::Fn("cos", {ode::Add(a, ode::Mul(ode::Num(-1), b))}),
                                              ode::Fn("cos", {ode::Add(a, b)}))});
            used = {coss[0], coss[1]};
        }
        if (result) {
            std::vector<Ex> factors;
            for (int i = 0; i < (int)e->args.size(); ++i) {
                if (std::find(used.begin(), used.end(), i) == used.end())
                    factors.push_back(e->args[(size_t)i]);
            }
            factors.push_back(result);
            return factors.size() == 1 ? factors[0] : ode::Mul(factors);
        }
    }
    return mapArgs(e, productToSum);
}

// sin(n*u) and cos(n*u) for integer n >= 2, expanded recursively through the
// double-angle and addition identities.
Ex expandMultipleCos(long long n, const Ex& u);

Ex expandMultipleSin(long long n, const Ex& u) {
    if (n <= 1) return ode::Fn("sin", {u});
    if (n % 2 == 0)
        return ode::Mul(ode::Num(2), expandMultipleSin(n / 2, u),
                        expandMultipleCos(n / 2, u));
    return ode::Add(ode::Mul(expandMultipleSin(n - 1, u), ode::Fn("cos", {u})),
                    ode::Mul(expandMultipleCos(n - 1, u), ode::Fn("sin", {u})));
}

Ex expandMultipleCos(long long n, const Ex& u) {
    if (n <= 1) return ode::Fn("cos", {u});
    if (n % 2 == 0) {
        Ex c = expandMultipleCos(n / 2, u);
        return ode::Add(ode::Mul(ode::Num(2), ode::Pow(c, ode::Num(2))),
                        ode::Num(-1));
    }
    return ode::Add(ode::Mul(expandMultipleCos(n - 1, u), ode::Fn("cos", {u})),
                    ode::Mul(ode::Num(-1), expandMultipleSin(n - 1, u),
                             ode::Fn("sin", {u})));
}

Ex angleSum(const Ex& e) {
    if (!e) return e;
    if (e->isFunc() && e->args.size() == 1) {
        Ex u = e->args[0];
        if (u->isAdd() && u->args.size() == 2) {
            Ex a = u->args[0], b = u->args[1];
            if (e->name == "sin")
                return ode::Add(ode::Mul({ode::Fn("sin", {a}), ode::Fn("cos", {b})}),
                                ode::Mul({ode::Fn("cos", {a}), ode::Fn("sin", {b})}));
            if (e->name == "cos")
                return ode::Add(ode::Mul({ode::Fn("cos", {a}), ode::Fn("cos", {b})}),
                                ode::Mul({ode::Num(-1), ode::Fn("sin", {a}), ode::Fn("sin", {b})}));
        }
        if (u->isMul()) {
            // sin(n*u), cos(n*u) for an integer factor n >= 2.
            for (const auto& f : u->args) {
                if (f->isNum() && f->num.d == 1 && f->num.n >= 2 && f->num.n <= 8) {
                    std::vector<Ex> rest;
                    for (const auto& g : u->args)
                        if (g != f) rest.push_back(g);
                    Ex v = rest.empty() ? ode::Num(1) : ode::Mul(rest);
                    if (e->name == "sin") return expandMultipleSin(f->num.n, v);
                    if (e->name == "cos") return expandMultipleCos(f->num.n, v);
                }
            }
        }
    }
    return mapArgs(e, angleSum);
}

namespace {

// The special-angle table applies to rational multiples of pi only.  A raw
// rational like sin(1/6) is 0.165... radians, not sin(pi/6).
bool piMultiple(const Ex& arg, ode::Rational* q) {
    if (!arg) return false;
    if (arg->isSym("pi")) { *q = ode::Rational(1); return true; }
    if (!arg->isMul()) return false;
    ode::Rational coefficient(1);
    int piCount = 0;
    for (const auto& factor : arg->args) {
        if (factor->isNum()) coefficient = coefficient * factor->num;
        else if (factor->isSym("pi")) ++piCount;
        else return false;
    }
    // Exactly one factor of pi: pi^2 must not be treated as pi.
    if (piCount != 1) return false;
    *q = coefficient;
    return true;
}

bool lessRational(const ode::Rational& a, const ode::Rational& b) {
    return a < b;
}

// Reduce a rational multiple of pi into [0, 2*pi).
ode::Rational wrapTwoPi(ode::Rational q) {
    const long long period = 2 * q.d;
    long long r = q.n % period;
    if (r < 0) r += period;
    return ode::Rational(r, q.d);
}

Ex sqrtRatio(long long n, long long d) {
    return ode::Mul(ode::Num(ode::Rational(1, d)),
                    ode::Pow(ode::Num(n), ode::Num(ode::Rational(1, 2))));
}

Ex specialAngleValue(const std::string& name, const Ex& arg) {
    if (arg->isNum() && arg->num.isZero()) {
        if (name == "sin" || name == "tan") return ode::Num(0);
        if (name == "cos") return ode::Num(1);
        return nullptr;
    }
    ode::Rational q;
    if (!piMultiple(arg, &q)) return nullptr;
    q = wrapTwoPi(q);
    const ode::Rational half(1, 2), one(1), threeHalves(3, 2), two(2);
    const ode::Rational sixth(1, 6), quarter(1, 4), third(1, 3);
    ode::Rational reference;
    int sinSign = 1, cosSign = 1;
    if (lessRational(q, half)) {
        reference = q;
    } else if (lessRational(q, one)) {
        reference = one - q;
        cosSign = -1;
    } else if (lessRational(q, threeHalves)) {
        reference = q - one;
        sinSign = -1;
        cosSign = -1;
    } else {
        reference = two - q;
        sinSign = -1;
    }
    Ex sinValue, cosValue;
    if (reference.isZero()) {
        sinValue = ode::Num(0);
        cosValue = ode::Num(1);
    } else if (reference == sixth) {
        sinValue = ode::Num(ode::Rational(1, 2));
        cosValue = sqrtRatio(3, 2);
    } else if (reference == quarter) {
        sinValue = sqrtRatio(2, 2);
        cosValue = sqrtRatio(2, 2);
    } else if (reference == third) {
        sinValue = sqrtRatio(3, 2);
        cosValue = ode::Num(ode::Rational(1, 2));
    } else if (reference == half) {
        sinValue = ode::Num(1);
        cosValue = ode::Num(0);
    } else {
        return nullptr;
    }
    if (sinSign < 0) sinValue = ode::Mul(ode::Num(-1), sinValue);
    if (cosSign < 0) cosValue = ode::Mul(ode::Num(-1), cosValue);
    if (name == "sin") return sinValue;
    if (name == "cos") return cosValue;
    if (name == "tan") {
        // tan(pi/2) is undefined; leave it symbolic instead of inventing a value.
        if (cosValue->isNum() && cosValue->num.isZero()) return nullptr;
        return ode::simplify(ode::Mul(sinValue, ode::Pow(cosValue, ode::Num(-1))));
    }
    return nullptr;
}

} // namespace

Ex specialAngles(const Ex& e) {
    if (!e) return e;
    if (e->isFunc() && e->args.size() == 1 &&
        (e->name == "sin" || e->name == "cos" || e->name == "tan")) {
        if (Ex value = specialAngleValue(e->name, e->args[0])) return value;
    }
    return mapArgs(e, specialAngles);
}

Ex runPipeline(const Ex& input, bool tanFocused) {
    Ex e = rewriteFunctions(input);
    if (tanFocused) {
        for (int i = 0; i < 6; ++i) {
            Ex next = specialAngles(productToSum(angleSum(e)));
            next = detail::simplifyExact(next);
            if (costMetric(next) >= costMetric(e)) break;
            e = next;
        }
    } else {
        for (int i = 0; i < 6; ++i) {
            Ex next = specialAngles(productToSum(angleSum(e)));
            next = bestPythagorean(next);
            next = detail::simplifyExact(next);
            if (costMetric(next) >= costMetric(e)) break;
            e = next;
        }
    }
    return e;
}

bool hasImaginaryUnit(const Ex& e) {
    if (!e) return false;
    if (e->isSym("i")) return true;
    for (const auto& a : e->args)
        if (hasImaginaryUnit(a)) return true;
    return false;
}

class TrigFuPlugin final : public ISolverPlugin {
public:
    std::string name() const override { return "TrigFuPlugin"; }
    int priority() const override { return 55; }

    bool can_handle(const SolveRequest& req) const override {
        if (req.requested_action != "simplify") return false;
        detail::ParsedInput p = detail::parseInput(req.expression, req.variable);
        return p.ok && detail::hasTrig(p.expr);
    }

    SolveOutcome execute(const SolveRequest& req) const override {
        detail::ParsedInput p = detail::parseInput(req.expression, req.variable);
        if (!p.ok) return {};
        Ex original = p.expr;
        // Complex trig expressions carry their canonical form in simplifyExact:
        // de Moivre and Euler rewrites must run before the real-only pipeline.
        if (hasImaginaryUnit(original)) {
            Ex complexForm = detail::simplifyExact(original);
            if (complexForm) original = complexForm;
        }
        Ex rl1 = runPipeline(original, true);
        Ex rl2 = runPipeline(original, false);
        Ex best = costMetric(rl1) <= costMetric(rl2) ? rl1 : rl2;
        if (costMetric(best) > costMetric(original)) best = detail::simplifyExact(original);
        auto out = detail::outcomeFor(req, best);
        detail::addStep(out, "Rewrite in sin and cos", detail::latex(best), "trig.fu");
        detail::addStep(out, "Choose the lower-cost form",
                        "\\operatorname{cost}=" + std::to_string(costMetric(best)),
                        "trig.cost");
        out.next_actions = {"expand", "differentiate", "integrate", "solve"};
        return out;
    }
};

} // namespace

std::unique_ptr<ISolverPlugin> makeTrigFuPlugin() {
    return std::make_unique<TrigFuPlugin>();
}

} // namespace calc_kernel
