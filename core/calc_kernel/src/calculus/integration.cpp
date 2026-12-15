// Infinit Lab — exact calculus solver plugin: integration implementation.
// SPDX-License-Identifier: Apache-2.0

#include "calculus/internal.hpp"

namespace calc_kernel {

using namespace calculus_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace calculus_detail {

SolveOutcome integrate(const SolveRequest& req, const Ex& f, const std::string& var,
                       bool definite, const Ex& lower, const Ex& upper) {
    SolveOutcome out;
    out.handled = true;
    out.numeric_only = false;
    bool closed = false;
    std::string method;
    Ex anti = ode::integrate(f, var, &closed, &method);
    if (!closed) {
        out.closed_form = false;
        out.diagnostic_code = "exact.non_elementary";
        out.result_expr = detail::plain(anti);
        out.result_latex = detail::latex(anti);
        out.result_ir = *detail::irFromExpr(anti);
        detail::addStep(out, "No elementary antiderivative", detail::latex(anti),
                        "integral.non_elementary");
        return out;
    }
    if (!definite) {
        out.closed_form = true;
        out.result_expr = detail::plain(anti);
        out.result_latex = detail::latex(anti);
        out.result_ir = *detail::irFromExpr(anti);
        detail::addStep(out, "Antiderivative", detail::latex(anti),
                        method.empty() ? "integral.exact" : method);
        out.next_actions = {"differentiate", "simplify", "factor"};
        return out;
    }

    // Definite integral: check every interior singularity before applying
    // Newton-Leibniz.  This is what makes int(1/x^2, x, -1, 1) divergent.
    const double lo = boundValue(lower), hi = boundValue(upper);
    const bool hasLoInf = ode::isInfinityPoint(lower);
    const bool hasHiInf = ode::isInfinityPoint(upper);
    const bool finiteBounds = !hasLoInf && !hasHiInf;
    const double low = std::min(lo, hi), high = std::max(lo, hi);
    if (!finiteBounds &&
        (unboundedTrigPole(f, var, lower) || unboundedTrigPole(f, var, upper))) {
        out.closed_form = true;
        out.result_expr = "divergent";
        out.result_latex = "\\text{divergent}";
        out.result_ir = *detail::irFromExpr(ode::Sym("inf"));
        out.diagnostic_code = "integral.divergent";
        detail::addStep(out, "Infinitely many poles", "x\\to\\infty",
                        "integral.singularity");
        return out;
    }
    {
        // Non-polynomial denominators (1 - cos x, sin x, sqrt(x) - 1, ...) have
        // no exact root routine here.  Scan a finite window: on a bounded
        // interval the interval itself, otherwise 64 units from the finite end.
        double windowLo = low, windowHi = high;
        if (!std::isfinite(windowLo) && !std::isfinite(windowHi)) {
            windowLo = -32.0;
            windowHi = 32.0;
        } else if (!std::isfinite(windowLo)) {
            windowLo = windowHi - 64.0;
        } else if (!std::isfinite(windowHi)) {
            windowHi = windowLo + 64.0;
        }
        if (sampledInteriorSingularity(f, var, windowLo, windowHi)) {
            out.closed_form = true;
            out.result_expr = "divergent";
            out.result_latex = "\\text{divergent}";
            out.result_ir = *detail::irFromExpr(ode::Sym("inf"));
            out.diagnostic_code = "integral.divergent";
            detail::addStep(out, "Interior pole", "\\text{sampled singularity}",
                            "integral.singularity");
            return out;
        }
    }
    {
        // Interior poles matter on infinite ranges too: int(1/x^2,-inf,inf)
        // and int(1/(x-1)^2,0,inf) diverge even though their antiderivatives
        // have finite endpoint limits.
        constexpr int kMaxInteriorPoles = 64;
        for (const auto& r : denominatorRoots(f, var, low, high, hasLoInf, hasHiInf,
                                              kMaxInteriorPoles)) {
            const double at = approx(r);
            if (!std::isfinite(at)) continue;
            if (at > low && at < high) {
                if (poleDiverges(f, var, r)) {
                    out.closed_form = true;
                    out.result_expr = "divergent";
                    out.result_latex = "\\text{divergent}";
                    out.result_ir = *detail::irFromExpr(ode::Sym("inf"));
                    out.diagnostic_code = "integral.divergent";
                    detail::addStep(out, "Interior pole",
                                    "x=" + detail::latex(r), "integral.singularity");
                    return out;
                }
                ExactLimit left = detail::exactLimit(anti, var, r, -1);
                ExactLimit right = detail::exactLimit(anti, var, r, 1);
                const bool leftInf = left.kind == ExactLimit::Kind::PosInf ||
                                     left.kind == ExactLimit::Kind::NegInf;
                const bool rightInf = right.kind == ExactLimit::Kind::PosInf ||
                                      right.kind == ExactLimit::Kind::NegInf;
                if (leftInf || rightInf || left.kind == ExactLimit::Kind::Undefined ||
                    right.kind == ExactLimit::Kind::Undefined) {
                    out.closed_form = true;
                    out.result_expr = "divergent";
                    out.result_latex = "\\text{divergent}";
                    out.result_ir = *detail::irFromExpr(ode::Sym("inf"));
                    out.diagnostic_code = "integral.divergent";
                    detail::addStep(out, "Interior singularity",
                                    "x=" + detail::latex(r), "integral.singularity");
                    return out;
                }
            }
        }
    }

    // A pole exactly at a bound makes the integral improper there.  Check the
    // one-sided limit from inside the interval: infinite means divergent,
    // finite means the improper integral converges to that value.
    Ex Fb, Fa;
    bool haveB = false, haveA = false;
    if (finiteBounds) {
        const int loDir = hi > lo ? 1 : -1;
        auto endpoint = [&](const Ex& point, int dir, Ex* value, bool* have) {
            for (const auto& r : denominatorRoots(f, var, lo, hi)) {
                if (std::fabs(approx(r) - approx(point)) > 1e-9) continue;
                if (poleDiverges(f, var, r)) {
                    out.closed_form = true;
                    out.result_expr = "divergent";
                    out.result_latex = "\\text{divergent}";
                    out.result_ir = *detail::irFromExpr(ode::Sym("inf"));
                    out.diagnostic_code = "integral.divergent";
                    detail::addStep(out, "Endpoint pole",
                                    "x=" + detail::latex(r), "integral.singularity");
                    return true;
                }
                ExactLimit lim = detail::exactLimit(anti, var, r, dir);
                if (lim.kind == ExactLimit::Kind::PosInf ||
                    lim.kind == ExactLimit::Kind::NegInf) {
                    out.closed_form = true;
                    out.result_expr = "divergent";
                    out.result_latex = "\\text{divergent}";
                    out.result_ir = *detail::irFromExpr(ode::Sym("inf"));
                    out.diagnostic_code = "integral.divergent";
                    detail::addStep(out, "Endpoint singularity",
                                    "x=" + detail::latex(r), "integral.singularity");
                    return true;
                }
                if (lim.kind == ExactLimit::Kind::Finite) {
                    *value = lim.value;
                    *have = true;
                }
                return false;
            }
            return false;
        };
        if (endpoint(lower, loDir, &Fa, &haveA)) return out;
        if (endpoint(upper, -loDir, &Fb, &haveB)) return out;
    }
    auto resolveEndpoint = [&](const Ex& point, int dir, Ex* value, bool* have) {
        if (*have) return false;
        if (poleDiverges(f, var, point)) {
            out.closed_form = true;
            out.result_expr = "divergent";
            out.result_latex = "\\text{divergent}";
            out.result_ir = *detail::irFromExpr(ode::Sym("inf"));
            out.diagnostic_code = "integral.divergent";
            detail::addStep(out, "Endpoint pole",
                            "x=" + detail::latex(point), "integral.singularity");
            return true;
        }
        Ex v = differenceAt(anti, var, point);
        if (v) { *value = v; *have = true; return false; }
        ExactLimit lim = detail::exactLimit(anti, var, point, dir);
        if (lim.kind == ExactLimit::Kind::PosInf ||
            lim.kind == ExactLimit::Kind::NegInf) {
            out.closed_form = true;
            out.result_expr = "divergent";
            out.result_latex = "\\text{divergent}";
            out.result_ir = *detail::irFromExpr(ode::Sym("inf"));
            out.diagnostic_code = "integral.divergent";
            detail::addStep(out, "Endpoint singularity",
                            "x=" + detail::latex(point), "integral.singularity");
            return true;
        }
        if (lim.kind == ExactLimit::Kind::Finite) {
            *value = lim.value;
            *have = true;
        }
        return false;
    };
    {
        const int loDir = hi > lo ? 1 : -1;
        if (resolveEndpoint(lower, loDir, &Fa, &haveA)) return out;
        if (resolveEndpoint(upper, -loDir, &Fb, &haveB)) return out;
    }
    if (!haveB) Fb = differenceAt(anti, var, upper);
    if (!haveA) Fa = differenceAt(anti, var, lower);
    if (!Fb || !Fa) {
        out.closed_form = false;
        out.diagnostic_code = "integral.endpoint_limit_unavailable";
        out.result_expr = detail::plain(anti);
        out.result_latex = detail::latex(anti);
        out.result_ir = *detail::irFromExpr(anti);
        return out;
    }
    Ex result = detail::simplifyExact(ode::Add(Fb, ode::Mul(ode::Num(-1), Fa)));
    out.closed_form = true;
    out.result_expr = detail::plain(result);
    out.result_latex = detail::latex(result);
    out.result_ir = *detail::irFromExpr(result);
    detail::addStep(out, "Antiderivative", detail::latex(anti),
                    method.empty() ? "integral.exact" : method);
    detail::addStep(out, "Evaluate at the bounds",
                    "\\left[" + detail::latex(anti) + "\\right]_{" +
                        detail::latex(lower) + "}^{" + detail::latex(upper) + "}",
                    "integral.newton_leibniz");
    return out;
}

} // namespace calculus_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace calc_kernel
