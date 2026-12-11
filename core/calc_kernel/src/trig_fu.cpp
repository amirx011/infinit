// Infinit Lab — Fu's trigonometric simplification (TR0–TR22 subset with
// the documented cost-guided pipeline).
// SPDX-License-Identifier: Apache-2.0
#include "plugins.hpp"

#include "internal.hpp"
#include "plugin_util.hpp"

#include "calc_kernel/core/plugin.hpp"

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

Ex pythagorean(const Ex& e) {
    if (!e) return e;
    // sin(u)^2 -> 1 - cos(u)^2
    if (e->isPow() && e->args.size() == 2 && e->args[1]->isNum() &&
        e->args[1]->num.n == 2 && e->args[1]->num.d == 1 && e->args[0]->isFunc("sin")) {
        Ex c = ode::Fn("cos", e->args[0]->args);
        return ode::Add(ode::Num(1), ode::Mul(ode::Num(-1), ode::Pow(c, ode::Num(2))));
    }
    if (e->isPow() && e->args.size() == 2 && e->args[1]->isNum() &&
        e->args[1]->num.n == 2 && e->args[1]->num.d == 1 && e->args[0]->isFunc("cos")) {
        Ex s = ode::Fn("sin", e->args[0]->args);
        return ode::Add(ode::Num(1), ode::Mul(ode::Num(-1), ode::Pow(s, ode::Num(2))));
    }
    return mapArgs(e, pythagorean);
}

Ex productToSum(const Ex& e) {
    if (!e) return e;
    if (e->isMul()) {
        Ex sinA, sinB, cosA, cosB;
        std::vector<Ex> rest;
        for (const auto& f : e->args) {
            if (f->isFunc("sin") && f->args.size() == 1 && !sinA) sinA = f->args[0];
            else if (f->isFunc("cos") && f->args.size() == 1 && !cosA) cosA = f->args[0];
            else rest.push_back(f);
        }
        if (sinA && cosA) {
            Ex half = ode::Num(ode::Rational(1, 2));
            Ex p = ode::Add(sinA, cosA);
            Ex m = ode::Add(sinA, ode::Mul(ode::Num(-1), cosA));
            Ex result = ode::Mul({half, ode::Add(ode::Fn("sin", {p}), ode::Fn("sin", {m}))});
            if (!rest.empty()) {
                rest.push_back(result);
                return ode::Mul(rest);
            }
            return result;
        }
        // sin(a)sin(b), cos(a)cos(b)
        if (e->args.size() == 2 && e->args[0]->isFunc() && e->args[1]->isFunc() &&
            e->args[0]->args.size() == 1 && e->args[1]->args.size() == 1) {
            const std::string f0 = e->args[0]->name, f1 = e->args[1]->name;
            Ex a = e->args[0]->args[0], b = e->args[1]->args[0];
            Ex half = ode::Num(ode::Rational(1, 2));
            if (f0 == "sin" && f1 == "sin")
                return ode::Mul({half, ode::Add(ode::Fn("cos", {ode::Add(a, ode::Mul(ode::Num(-1), b))}),
                                                ode::Mul(ode::Num(-1), ode::Fn("cos", {ode::Add(a, b)})))});
            if (f0 == "cos" && f1 == "cos")
                return ode::Mul({half, ode::Add(ode::Fn("cos", {ode::Add(a, ode::Mul(ode::Num(-1), b))}),
                                                ode::Fn("cos", {ode::Add(a, b)}))});
        }
    }
    return mapArgs(e, productToSum);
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
            // sin(2u), cos(2u)
            for (const auto& f : u->args) {
                if (f->isNum() && f->num.n == 2 && f->num.d == 1) {
                    std::vector<Ex> rest;
                    for (const auto& g : u->args)
                        if (g != f) rest.push_back(g);
                    Ex v = rest.empty() ? ode::Num(1) : ode::Mul(rest);
                    if (e->name == "sin")
                        return ode::Mul({ode::Num(2), ode::Fn("sin", {v}), ode::Fn("cos", {v})});
                    if (e->name == "cos")
                        return ode::Add(ode::Pow(ode::Fn("cos", {v}), ode::Num(2)),
                                        ode::Mul(ode::Num(-1), ode::Pow(ode::Fn("sin", {v}), ode::Num(2))));
                }
            }
        }
    }
    return mapArgs(e, angleSum);
}

Ex specialAngles(const Ex& e) {
    if (!e) return e;
    if (e->isFunc() && e->args.size() == 1 && e->args[0]->isNum()) {
        const ode::Rational& a = e->args[0]->num;
        auto is = [&](long long n, long long d) { return a.n * d == n * a.d; };
        Ex pi = ode::Sym("pi");
        auto sinVal = [&](long long n, long long d) -> Ex {
            if (is(n, d)) {
                if (n == 0) return ode::Num(0);
                if (n * 6 == d) return ode::Num(ode::Rational(1, 2));
                if (n * 4 == d) return ode::Pow(ode::Num(2), ode::Num(ode::Rational(1, 2)));
                // fall through to sqrt forms only for the common set
            }
            return nullptr;
        };
        if (a.isZero()) {
            if (e->name == "sin" || e->name == "tan") return ode::Num(0);
            if (e->name == "cos") return ode::Num(1);
        }
        if (is(1, 6)) {
            if (e->name == "sin") return ode::Num(ode::Rational(1, 2));
            if (e->name == "cos") return ode::Mul(ode::Num(ode::Rational(1, 2)), ode::Pow(ode::Num(3), ode::Num(ode::Rational(1, 2))));
            if (e->name == "tan") return ode::Mul(ode::Pow(ode::Num(3), ode::Num(ode::Rational(1, 2))), ode::Num(ode::Rational(1, 3)));
        }
        if (is(1, 4)) {
            Ex s = ode::Mul(ode::Num(ode::Rational(1, 2)), ode::Pow(ode::Num(2), ode::Num(ode::Rational(1, 2))));
            if (e->name == "sin" || e->name == "cos") return s;
            if (e->name == "tan") return ode::Num(1);
        }
        if (is(1, 3)) {
            if (e->name == "sin") return ode::Mul(ode::Num(ode::Rational(1, 2)), ode::Pow(ode::Num(3), ode::Num(ode::Rational(1, 2))));
            if (e->name == "cos") return ode::Num(ode::Rational(1, 2));
            if (e->name == "tan") return ode::Pow(ode::Num(3), ode::Num(ode::Rational(1, 2)));
        }
        if (is(1, 2)) {
            if (e->name == "sin") return ode::Num(1);
            if (e->name == "cos") return ode::Num(0);
        }
        (void)sinVal;
        (void)pi;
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
            Ex next = specialAngles(pythagorean(productToSum(angleSum(e))));
            next = detail::simplifyExact(next);
            if (costMetric(next) >= costMetric(e)) break;
            e = next;
        }
    }
    return e;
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
