// Infinit Lab — differentiation and exact integration: differentiation implementation.
// SPDX-License-Identifier: Apache-2.0

#include "analysis/calculus/internal.hpp"

namespace ode {

using namespace calculus_detail;

Ex diff(const Ex& a, const std::string& v) {
    if (!a) return Num(0);
    switch (a->kind) {
        case Kind::Num: return Num(0);
        case Kind::Sym: return a->isSym(v) ? Num(1) : Num(0);
        case Kind::Add: {
            std::vector<Ex> t;
            for (auto& x : a->args) t.push_back(diff(x, v));
            return Add(t);
        }
        case Kind::Mul: {
            std::vector<Ex> terms;
            for (size_t i = 0; i < a->args.size(); ++i) {
                if (!dependsOn(a->args[i], v)) continue;
                std::vector<Ex> fs = a->args;
                fs[i] = diff(fs[i], v);
                terms.push_back(Mul(fs));
            }
            return Add(terms);
        }
        case Kind::Pow: {
            const Ex& b = a->args[0];
            const Ex& e = a->args[1];
            bool bc = !dependsOn(b, v), ec = !dependsOn(e, v);
            if (ec) return Mul(e, Pow(b, Add(e, Num(-1))), diff(b, v));
            if (bc) return Mul(a, Fn("ln", {b}), diff(e, v));
            return Mul(a, Add(Mul(diff(e, v), Fn("ln", {b})), Mul(e, diff(b, v), Pow(b, Num(-1)))));
        }
        case Kind::Func: {
            if (a->name == "Deriv") {
                if (a->args[1]->isSym(v))
                    return Deriv(a->args[0], v, derivOrder(a) + 1);
                return Num(0);
            }
            if (a->name == "Integral" && a->args.size() == 2 && a->args[1]->isSym(v))
                return a->args[0];
            const Ex& u = a->args[0];
            Ex du = diff(u, v);
            if (du->isZero()) return Num(0);
            const std::string& f = a->name;
            Ex outer;
            if (f == "sin") outer = Fn("cos", {u});
            else if (f == "cos") outer = Mul(Num(-1), Fn("sin", {u}));
            else if (f == "tan") outer = Pow(Fn("cos", {u}), Num(-2));
            else if (f == "cot") outer = Mul(Num(-1), Pow(Fn("sin", {u}), Num(-2)));
            else if (f == "sec") outer = Mul(Fn("sec", {u}), Fn("tan", {u}));
            else if (f == "csc") outer = Mul(Num(-1), Fn("csc", {u}), Fn("cot", {u}));
            else if (f == "asin") outer = Pow(Add(Num(1), Mul(Num(-1), Pow(u, Num(2)))), Num(Rational(-1, 2)));
            else if (f == "acos") outer = Mul(Num(-1), Pow(Add(Num(1), Mul(Num(-1), Pow(u, Num(2)))), Num(Rational(-1, 2))));
            else if (f == "atan") outer = Pow(Add(Num(1), Pow(u, Num(2))), Num(-1));
            else if (f == "sinh") outer = Fn("cosh", {u});
            else if (f == "cosh") outer = Fn("sinh", {u});
            else if (f == "tanh") outer = Pow(Fn("cosh", {u}), Num(-2));
            else if (f == "asinh") outer = Pow(Add(Pow(u, Num(2)), Num(1)), Num(Rational(-1, 2)));
            else if (f == "acosh") outer = Mul(Pow(Add(u, Num(-1)), Num(Rational(-1, 2))), Pow(Add(u, Num(1)), Num(Rational(-1, 2))));
            else if (f == "atanh") outer = Pow(Add(Num(1), Mul(Num(-1), Pow(u, Num(2)))), Num(-1));
            else if (f == "ln" || f == "log") {
                if (u->isFunc("abs")) return Mul(diff(u->args[0], v), Pow(u->args[0], Num(-1)));
                outer = Pow(u, Num(-1));
            }
            else if (f == "exp") outer = Fn("exp", {u});
            else if (f == "erf")
                outer = Mul(Num(2), Pow(Sym("pi"), Num(Rational(-1, 2))),
                            Fn("exp", {Mul(Num(-1), Pow(u, Num(2)))}));
            else if (f == "erfc")
                outer = Mul(Num(-2), Pow(Sym("pi"), Num(Rational(-1, 2))),
                            Fn("exp", {Mul(Num(-1), Pow(u, Num(2)))}));
            else if (f == "abs") {
                return Mul(du, u, Pow(a, Num(-1)));
            } else if (f == "u") {
                // distributional derivative of the unit step
                return Mul(Fn("delta", {u}), du);
            } else if (f == "delta") {
                return Num(0);
            } else {
                // unknown function: formal derivative
                return Deriv(Fn(f, a->args), v, 1);
            }
            return Mul(outer, du);
        }
    }
    return Num(0);
}

// ---------------------------------------------------------------- helpers

} // namespace ode
