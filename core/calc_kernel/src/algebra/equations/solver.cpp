// infinit — exact equation solver plugin: solver implementation.
// SPDX-License-Identifier: Apache-2.0

#include "algebra/equations/internal.hpp"

namespace calc_kernel {

using namespace solveset_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace solveset_detail {

namespace {

// Exact multiplicity of a rational root in a univariate polynomial.
int rationalRootMultiplicity(const Poly& poly, const Rational& r) {
    if (poly.isZero()) return 0;
    std::vector<Rational> c = poly.c;
    int mult = 0;
    try {
        while (c.size() > 1) {
            const size_t n = c.size() - 1;
            std::vector<Rational> q(n);
            Rational carry = c[n];
            q[n - 1] = carry;
            for (size_t i = n - 1; i >= 1; --i) {
                carry = c[i] + carry * r;
                q[i - 1] = carry;
            }
            const Rational rem = c[0] + carry * r;
            if (!rem.isZero()) break;
            c = std::move(q);
            ++mult;
        }
    } catch (const std::exception&) {
        return mult > 0 ? mult : 1;
    }
    return mult;
}

} // namespace

class SolvesetPlugin final : public ISolverPlugin {
public:
    std::string name() const override { return "ExactSolvesetPlugin"; }
    int priority() const override { return 45; }

    bool can_handle(const SolveRequest& req) const override {
        const std::string& a = req.requested_action;
        return a == "solve" || a == "inequality" || a == "roots" ||
               a == "solve_complex" || a == "complex_roots";
    }

    SolveOutcome execute(const SolveRequest& req) const override {
        detail::ParsedInput p = detail::parseInput(req.expression, req.variable);
        if (!p.ok) return {};

        std::string var = req.variable;
        // The variable is part of the call: read it before parsing the body so
        // `solve(..., y)` builds its polynomial in y.
        if (p.is_call && (p.call == "inequality" || p.call == "solve" ||
                          p.call == "roots" || p.call == "solve_complex" ||
                          p.call == "complex_roots")) {
            if (p.call_args.empty()) return {};
            if (p.call_args.size() >= 2) {
                std::string candidate = detail::trim(p.call_args[1]);
                if (!candidate.empty()) var = candidate;
            }
            detail::ParsedInput sub = detail::parseInput(p.call_args[0], var);
            if (!sub.ok) return {};
            p = sub;
        }
        // Dispatching also differentiates equations from the notebook, where a
        // prime expands to `diff(body, x)` before the polynomial solver runs.
        p.lhs = evaluateDerivatives(p.lhs, var);
        p.rhs = evaluateDerivatives(p.rhs, var);
        p.expr = evaluateDerivatives(p.expr, var);
        if (!p.is_relation) {
            // A bare expression: solve expr = 0.
            p.is_relation = true;
            p.relation = "=";
            p.lhs = p.expr;
            p.rhs = ode::Num(0);
            p.expr = p.lhs;
        }

        if (p.relation != "=") {
            // Coefficient growth in Sturm/factorisation can exceed int64.
            // Report that honestly rather than letting an internal overflow
            // escape as a different error.
            std::string set;
            try {
                SolveOutcome abs;
                if (solveAbsInequality(req, p.expr, var, p.relation, &abs)) return abs;
                set = solvePolynomialInequality(p.expr, var, p.relation);
            } catch (const ode::OverflowError&) {
                set.clear();
            } catch (const std::runtime_error&) {
                set.clear();
            }
            if (set.empty()) {
                SolveOutcome out;
                out.handled = true;
                out.closed_form = false;
                out.diagnostic_code = "exact.unsupported_inequality";
                out.result_ir = req.input_ir;
                return out;
            }
            SolveOutcome out;
            out.handled = true;
            out.closed_form = true;
            out.solution_set = set;
            out.result_expr = set;
            out.result_latex = set;
            out.result_ir = *detail::irFromExpr(ode::Num(0));
            detail::addStep(out, "Sturm sign chart", set, "solveset.inequality_sturm");
            return out;
        }

        // Trig equations first: they produce an ImageSet, not a finite list.
        SolveOutcome trig;
        try {
            trig = solveTrig(req, p.lhs, p.rhs, var);
        } catch (const ode::OverflowError&) {
            trig = solveNumericTrigEquation(req, p.lhs, p.rhs, var);
        }
        if (trig.handled) return trig;
        SolveOutcome inverseTrig = solveInverseTrigEquation(req, p.lhs, p.rhs, var);
        if (inverseTrig.handled) return inverseTrig;

        std::function<bool(const Ex&)> hasImagUnit = [&](const Ex& e) -> bool {
            if (!e) return false;
            if (e->isSym("i")) return true;
            for (const auto& a : e->args)
                if (hasImagUnit(a)) return true;
            return false;
        };
        const bool complexDomain =
            req.requested_action == "solve_complex" ||
            req.requested_action == "complex_roots" ||
            hasImagUnit(p.expr);
        if (complexDomain) {
            std::vector<Ex> cRoots;
            bool exactComplex = true;
            if (solveComplexPolynomial(p.expr, var, cRoots, exactComplex)) {
                std::vector<Ex> verifiedComplex;
                for (const auto& r : cRoots) {
                    if (verifiesAt(p.expr, var, r)) verifiedComplex.push_back(r);
                }
                dedupeRoots(verifiedComplex);
                std::stable_sort(verifiedComplex.begin(), verifiedComplex.end(),
                                 [](const Ex& a, const Ex& b) {
                                     return approx(a) < approx(b);
                                 });
                SolveOutcome out;
                out.handled = true;
                out.numeric_only = false;
                out.closed_form = exactComplex;
                if (verifiedComplex.empty()) {
                    out.solution_set = "\\varnothing";
                    out.result_expr = "\\varnothing";
                    out.result_latex = "\\varnothing";
                    out.result_ir = *detail::irFromExpr(ode::Num(0));
                    detail::addStep(out, "No solution", "\\varnothing", "solveset.empty");
                    return out;
                }
                for (const auto& r : verifiedComplex) {
                    out.finite_solutions.push_back(detail::plain(r));
                    out.finite_solutions_latex.push_back(detail::latex(r));
                }
                out.solution_set = "\\{";
                for (size_t i = 0; i < verifiedComplex.size(); ++i) {
                    if (i) out.solution_set += ",\\ ";
                    out.solution_set += detail::latex(verifiedComplex[i]);
                }
                out.solution_set += "\\}";
                out.result_expr = out.solution_set;
                out.result_latex = out.solution_set;
                out.result_ir = *detail::irFromExpr(verifiedComplex.front());
                out.next_actions = {"simplify", "factor", "differentiate"};
                detail::addStep(out, "Solve over the complex numbers",
                                out.solution_set, "solveset.exact");
                return out;
            }
        }

        const Ex diff = ode::expand(p.expr);
        SolveOutcome trans;
        // Log equations first: a negative power such as ln(1/x) must be
        // rewritten before the generic substitution reaches 0^-1.
        if (solveLogEquation(req, p.expr, var, &trans)) return trans;
        if (solveHyperbolicEquation(req, p.expr, var, &trans)) return trans;
        if (solveTranscendentalEquation(req, p.expr, var, &trans)) return trans;
        if (solveExponentialPolynomial(req, p.expr, var, &trans)) return trans;
        if (solveAbsEquation(req, p.expr, var, &trans)) return trans;
        std::vector<Ex> roots;
        bool polynomial = false;
        bool rationalAttempted = false;
        Poly poly;
        if (ode::toPoly(diff, var, poly)) {
            polynomial = true;
            if (poly.deg() == 1)
                roots.push_back(ode::Num(-poly.c[0] / poly.c[1]));
            else if (poly.deg() == 2)
                roots = ode::solveQuadraticExact(poly.c[2], poly.c[1], poly.c[0]);
            else if (poly.deg() == 3) {
                // Rational roots keep the answer short; Cardano only runs for a
                // genuinely irreducible cubic.
                roots = ode::solvePoly(diff, var, 3);
                if (roots.empty())
                    roots = solveCubic(poly.c[3], poly.c[2], poly.c[1], poly.c[0]);
            }
            else if (poly.deg() > 3) {
                roots = ode::solvePoly(diff, var, poly.deg());
                if (roots.empty() && poly.deg() % 2 == 0)
                    roots = solveEvenPoly(poly, var);
                if (roots.empty()) roots = solvePurePower(diff, var, poly.deg());
            }
        }

        if (!polynomial) {
            // Rational equation: solve the numerator, reject denominator zeros.
            std::vector<Ex> nums, dens;
            std::function<void(const Ex&, bool)> walk = [&](const Ex& e, bool inDen) {
                if (!e) return;
                if (e->isMul()) {
                    for (const auto& a : e->args) walk(a, inDen);
                } else if (e->isPow() && e->args.size() == 2 && e->args[1]->isNum() &&
                           e->args[1]->num.isInt() && e->args[1]->num.n < 0) {
                    walk(e->args[0], !inDen);
                } else {
                    (inDen ? dens : nums).push_back(e);
                }
            };
            walk(ode::together(diff), false);
            if (!dens.empty()) {
                Ex N = nums.empty() ? ode::Num(1) : ode::Mul(nums);
                Ex D = dens.size() == 1 ? dens[0] : ode::Mul(dens);
                // Only a polynomial numerator of degree at most four has an
                // exact root method here.  Anything else must fall through to
                // the honest "unsupported" result, not an empty set.
                Poly nPoly;
                if (ode::toPoly(ode::expand(N), var, nPoly) && nPoly.deg() <= 4) {
                    rationalAttempted = true;
                    std::vector<Ex> nr = ode::solvePoly(N, var, 4);
                    for (const auto& r : nr) {
                        Ex d = ode::substitute(D, var, r);
                        if (!isZeroExact(d)) roots.push_back(r);
                    }
                }
            }
            // Radical equations: isolate one radical, square, verify.
            if (roots.empty()) {
                std::function<Ex(const Ex&)> findRadical = [&](const Ex& e) -> Ex {
                    if (!e) return nullptr;
                    if (e->isPow() && e->args.size() == 2 && e->args[1]->isNum() &&
                        e->args[1]->num.n == 1 && e->args[1]->num.d == 2)
                        return e;
                    for (const auto& a : e->args) {
                        Ex r = findRadical(a);
                        if (r) return r;
                    }
                    return nullptr;
                };
                std::function<bool(const Ex&)> hasVarRadical = [&](const Ex& e) -> bool {
                    if (!e) return false;
                    if (e->isPow() && e->args.size() == 2 && e->args[1]->isNum() &&
                        !e->args[1]->num.isInt() && ode::dependsOn(e->args[0], var))
                        return true;
                    for (const auto& a : e->args)
                        if (hasVarRadical(a)) return true;
                    return false;
                };
                Ex rad = findRadical(diff);
                if (rad) {
                    // Write diff == c*rad + rest.  Squaring is only valid when
                    // diff is genuinely linear in this radical and nothing in
                    // c or rest still carries a fractional power of var.
                    Ex radCoeff = ode::Num(0), rest = ode::Num(0);
                    bool linear = true;
                    const std::vector<Ex> diffTerms =
                        diff->isAdd() ? diff->args : std::vector<Ex>{diff};
                    for (const auto& term : diffTerms) {
                        std::vector<Ex> factors =
                            term->isMul() ? term->args : std::vector<Ex>{term};
                        size_t hit = factors.size();
                        for (size_t i = 0; i < factors.size(); ++i) {
                            if (sameValue(factors[i], rad)) { hit = i; break; }
                        }
                        if (hit == factors.size()) {
                            if (hasVarRadical(term)) { linear = false; break; }
                            rest = ode::Add(rest, term);
                            continue;
                        }
                        Ex coeff = ode::Num(1);
                        for (size_t i = 0; i < factors.size() && linear; ++i) {
                            if (i == hit) continue;
                            if (hasVarRadical(factors[i])) { linear = false; break; }
                            coeff = ode::Mul(coeff, factors[i]);
                        }
                        if (!linear) break;
                        radCoeff = ode::Add(radCoeff, coeff);
                    }
                    if (linear && !isZeroExact(radCoeff) && !hasVarRadical(radCoeff) &&
                        !hasVarRadical(rest)) {
                        Ex squared = ode::expand(ode::Add(
                            ode::Mul(ode::Pow(radCoeff, ode::Num(2)), rad->args[0]),
                            ode::Mul(ode::Num(-1), ode::Pow(rest, ode::Num(2)))));
                        Poly sqPoly;
                        if (ode::toPoly(squared, var, sqPoly) && sqPoly.deg() <= 4) {
                            rationalAttempted = true;
                            roots = ode::solvePoly(squared, var, 4);
                        }
                    }
                }
            }
            // Two radicals: sqrt(A) +/- sqrt(B) = C, squared twice.
            if (roots.empty()) {
                if (Ex polyEq = twoRadicalPolynomial(diff, var)) {
                    Poly rp;
                    if (ode::toPoly(polyEq, var, rp) && rp.deg() >= 1 && rp.deg() <= 8) {
                        rationalAttempted = true;
                        roots = ode::solvePoly(polyEq, var, rp.deg());
                    }
                }
            }
            // Rational in one affine radical: substitute base = t^q.  This
            // covers reciprocal radicals such as 1/sqrt(x) = 2.
            if (roots.empty()) {
                std::vector<Ex> radicalRoots;
                if (solveRadicalSubstitution(diff, var, &radicalRoots)) {
                    rationalAttempted = true;
                    roots = std::move(radicalRoots);
                }
            }
        }

        // Verify every candidate in the original equation and drop extraneous
        // roots.  This is mandatory for radical and rational equations.
        std::vector<Ex> verified;
        for (const auto& r : roots) {
            if (verifiesAt(p.expr, var, r)) verified.push_back(r);
        }
        dedupeRoots(verified);
        if (polynomial) {
            // Preserve root multiplicity for polynomial equations.  The
            // benchmark and textbook convention list repeated roots once per
            // multiplicity (a double root appears twice).
            std::vector<Ex> expanded;
            for (const auto& r : verified) {
                int mult = 1;
                if (r && r->isNum()) {
                    const int m = rationalRootMultiplicity(poly, r->num);
                    if (m > 0) mult = m;
                }
                for (int k = 0; k < mult; ++k) expanded.push_back(r);
            }
            verified.swap(expanded);
        }
        std::stable_sort(verified.begin(), verified.end(), [](const Ex& a, const Ex& b) {
            return approx(a) < approx(b);
        });

        // A transcendental equation the exact solver cannot reduce is not an
        // empty solution set: report "no closed form" instead of inventing one.
        if (!polynomial && verified.empty() && !rationalAttempted) {
            SolveOutcome out;
            out.handled = true;
            out.closed_form = false;
            out.numeric_only = false;
            out.diagnostic_code = "exact.unsupported_equation";
            out.result_expr = detail::plain(p.expr);
            out.result_latex = detail::latex(p.expr);
            out.result_ir = req.input_ir;
            detail::addStep(out, "No closed form", out.result_latex,
                            "solveset.no_closed_form");
            return out;
        }

        SolveOutcome out;
        out.handled = true;
        out.numeric_only = false;
        out.result_ir = *detail::irFromExpr(ode::Num(0));
        if (verified.empty()) {
            if (polynomial && poly.deg() >= 5) {
                out.closed_form = false;
                out.diagnostic_code = "exact.abel_ruffini_no_radicals";
                out.result_expr = detail::plain(p.expr);
                out.result_latex = detail::latex(p.expr);
                detail::addStep(out, "No radical closed form",
                                "\\text{irreducible degree }" + std::to_string(poly.deg()) +
                                    "\\text{ has no radical solution}",
                                "solveset.abel_ruffini");
            } else {
                out.closed_form = true;
                out.solution_set = "\\varnothing";
                out.result_expr = "\\varnothing";
                out.result_latex = "\\varnothing";
                detail::addStep(out, "No real solution", "\\varnothing", "solveset.empty");
            }
            return out;
        }
        out.closed_form = true;
        for (const auto& r : verified) {
            out.finite_solutions.push_back(detail::plain(r));
            out.finite_solutions_latex.push_back(detail::latex(r));
        }
        out.solution_set = "\\{";
        for (size_t i = 0; i < verified.size(); ++i) {
            if (i) out.solution_set += ",\\ ";
            out.solution_set += detail::latex(verified[i]);
        }
        out.solution_set += "\\}";
        out.result_expr = out.solution_set;
        out.result_latex = out.solution_set;
        out.result_ir = *detail::irFromExpr(verified.front());
        out.next_actions = {"simplify", "factor", "differentiate"};
        detail::addStep(out, "Solve exactly", out.solution_set, "solveset.exact");
        return out;
    }
};

std::unique_ptr<ISolverPlugin> makeSolvesetPluginImpl() {
    return std::make_unique<SolvesetPlugin>();
}

} // namespace solveset_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace calc_kernel
