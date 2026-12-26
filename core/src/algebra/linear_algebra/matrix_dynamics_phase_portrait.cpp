// infinit — calculus workbench topics: matrix dynamics phase portrait implementation.
// SPDX-License-Identifier: Apache-2.0

#include "workbenches/internal.hpp"
#include "algebra/linear_algebra/advanced_linear.hpp"
#include "algebra/linear_algebra/advanced_linear_detail.hpp"
#include "foundation/numeric/numeric.hpp"

#include <complex>

namespace ode {

using namespace topics_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace topics_detail {

LinearPortrait classifyLinearPortrait(double a, double b, double c, double d) {
    LinearPortrait p;
    p.tr = a + d;
    p.det = a * d - b * c;
    p.disc = p.tr * p.tr - 4.0 * p.det;
    const double entryScale = std::max(std::max(std::fabs(a), std::fabs(b)),
                                       std::max(std::fabs(c), std::fabs(d)));
    const double scale = std::max(entryScale, 1e-300);
    const double trTol = 1e-9 * scale;
    const double detTol = 1e-9 * scale * scale;
    const double discTol = detTol;
    if (p.disc >= -discTol) {
        const double root = std::sqrt(std::max(0.0, p.disc));
        p.l1re = (p.tr + root) / 2.0;
        p.l2re = (p.tr - root) / 2.0;
    } else {
        p.l1re = p.l2re = p.tr / 2.0;
        p.l1im = std::sqrt(-p.disc) / 2.0;
        p.l2im = -p.l1im;
    }
    if (p.det < -detTol) {
        p.code = "saddle";
    } else if (std::fabs(p.det) <= detTol) {
        p.code = "degenerate";
    } else if (p.disc > discTol) {
        p.code = p.tr < 0.0 ? "stable_node" : "unstable_node";
    } else if (p.disc < -discTol) {
        p.code = std::fabs(p.tr) <= trTol
                     ? "center"
                     : (p.tr < 0.0 ? "stable_spiral" : "unstable_spiral");
    } else {
        p.code = p.tr < 0.0 ? "stable_degenerate_node" : "unstable_degenerate_node";
    }
    return p;
}

std::string portraitName(const std::string& code) {
    if (code == "saddle") return "saddle";
    if (code == "stable_node") return "stable node";
    if (code == "unstable_node") return "unstable node";
    if (code == "stable_degenerate_node") return "stable degenerate node";
    if (code == "unstable_degenerate_node") return "unstable degenerate node";
    if (code == "center") return "centre";
    if (code == "stable_spiral") return "stable spiral";
    if (code == "unstable_spiral") return "unstable spiral";
    if (code == "degenerate") return "degenerate (non-hyperbolic)";
    return code;
}

std::string portraitFamily(const std::string& code) {
    if (code == "saddle") return "saddle";
    if (code == "stable_node" || code == "unstable_node" ||
        code == "stable_degenerate_node" || code == "unstable_degenerate_node")
        return "node";
    if (code == "stable_spiral" || code == "unstable_spiral") return "spiral";
    if (code == "center") return "center";
    return "degenerate";
}

std::string linearFormText(double u, double v) {
    std::string s;
    bool any = false;
    auto add = [&](double k, char var) {
        if (std::fabs(k) <= 1e-12) return;
        if (any) s += (k < 0.0 ? " - " : " + ");
        else if (k < 0.0) s += "-";
        const double magnitude = std::fabs(k);
        if (std::fabs(magnitude - 1.0) > 1e-12) s += numStr(magnitude) + " ";
        s += var;
        any = true;
    };
    add(u, 'x');
    add(v, 'y');
    return any ? s : "0";
}

std::string eigenPairText(const LinearPortrait& p) {
    if (p.l1im == 0.0) {
        return "λ1 = " + numStr(p.l1re) + ",  λ2 = " + numStr(p.l2re);
    }
    auto part = [](double re, double im) {
        std::string s;
        if (std::fabs(re) > 1e-12) s += numStr(re);
        const std::string mag =
            std::fabs(std::fabs(im) - 1.0) < 1e-12 ? "" : numStr(std::fabs(im));
        const std::string unit = mag + "i";
        if (s.empty()) s += (im < 0 ? "-" : "") + unit;
        else s += (im < 0 ? " - " : " + ") + unit;
        return s;
    };
    return "λ1 = " + part(p.l1re, p.l1im) + ",  λ2 = " + part(p.l2re, p.l2im);
}

Result phasePortrait(const TopicRequest& req, bool en) {
    (void)en;
    Result r;
    baseId(r, "topic", "phase_portrait", "t");
    const double a = req.number("a", -1.0);
    const double b = req.number("b", 0.0);
    const double c = req.number("c", 0.0);
    const double d = req.number("d", -2.0);
    if (!validCoefficient(a) || !validCoefficient(b) || !validCoefficient(c) ||
        !validCoefficient(d)) {
        failCode(r, "coefficient_not_evaluable");
        return r;
    }
    const double magnitude = std::max(std::max(std::fabs(a), std::fabs(b)),
                                      std::max(std::fabs(c), std::fabs(d)));
    if (magnitude < 1e-12) {
        failCode(r, "degenerate_system");
        return r;
    }

    const LinearPortrait p = classifyLinearPortrait(a, b, c, d);
    const std::string matrix = "A = [[" + numStr(a) + ", " + numStr(b) + "], [" +
                               numStr(c) + ", " + numStr(d) + "]]";
    r.normalized = Sym(matrix);
    r.order = 1;
    r.typeId = p.code;
    r.solution = Sym(portraitName(p.code));

    addStep(r, "step.title.write_the_system_and_coefficient_matrix",
            Sym("X' = A X,  " + matrix),
            "step.note.a_linear_phase_portrait_is_read_from_the_eigenvalues_of_the_coefficient_matrix");
    addStep(r, "step.title.compute_trace_determinant_and_discriminant",
            Sym("tr = " + numStr(p.tr) + ",  det = " + numStr(p.det) +
                ",  Δ = " + numStr(p.disc)),
            "step.note.the_signs_of_the_trace_and_determinant_fix_the_portrait_type");
    addStep(r, "step.title.find_the_eigenvalues", Sym(eigenPairText(p)),
            "step.note.real_eigenvalues_give_straight_line_directions_and_complex_ones_give_rotation");
    addStep(r, "step.title.classify_the_equilibrium", Sym(portraitName(p.code)),
            p.code == "degenerate" ? "step.note.the_linearisation_is_not_hyperbolic"
                                   : "step.note.origin_" + p.code);
    addStep(r, "step.title.draw_the_nullclines",
            Sym(linearFormText(a, b) + " = 0,  " + linearFormText(c, d) + " = 0"),
            "step.note.the_nullclines_are_the_lines_where_one_velocity_component_vanishes");

    // λ² − tr λ + det must vanish at both eigenvalues.
    auto charResidual = [&](double re, double im) {
        const std::complex<double> lambda(re, im);
        const std::complex<double> value =
            lambda * lambda - p.tr * lambda + std::complex<double>(p.det, 0.0);
        return std::abs(value);
    };
    const double residual =
        std::max(charResidual(p.l1re, p.l1im), charResidual(p.l2re, p.l2im));
    const double charScale = 1.0 + std::fabs(p.tr) + std::fabs(p.det);
    addCheck(r, "check.eigenvalues_satisfy_the_characteristic_polynomial",
             residual <= 1e-9 * charScale, "", "",
             "max |λ² - tr λ + det| = " + numStr(residual));

    if (p.l1im == 0.0) {
        auto eigenvector = [&](double lambda, double& vx, double& vy) {
            if (std::fabs(b) > 1e-12) {
                vx = b;
                vy = lambda - a;
            } else if (std::fabs(c) > 1e-12) {
                vx = lambda - d;
                vy = c;
            } else if (std::fabs(lambda - a) <= 1e-9) {
                vx = 1.0;
                vy = 0.0;
            } else {
                vx = 0.0;
                vy = 1.0;
            }
        };
        auto eigenResidual = [&](double lambda, double vx, double vy) {
            const double r1 = a * vx + b * vy - lambda * vx;
            const double r2 = c * vx + d * vy - lambda * vy;
            return std::fabs(r1) + std::fabs(r2);
        };
        double v1x, v1y, v2x, v2y;
        eigenvector(p.l1re, v1x, v1y);
        eigenvector(p.l2re, v2x, v2y);
        const double worst =
            std::max(eigenResidual(p.l1re, v1x, v1y),
                     eigenResidual(p.l2re, v2x, v2y));
        const double eigenScale = 1.0 + std::fabs(a) + std::fabs(b) + std::fabs(c) +
                                  std::fabs(d) + std::fabs(p.l1re) + std::fabs(p.l2re);
        addCheck(r, "check.eigenvectors_satisfy_av_lambda_v",
                 worst <= 1e-9 * eigenScale, "", "",
                 "max |Av - λv| = " + numStr(worst));
    }

    std::string fromEigen;
    if (p.l1im != 0.0) {
        fromEigen = std::fabs(p.l1re) <= 1e-9 * (1.0 + std::fabs(p.l1re)) ? "center"
                                                                         : "spiral";
    } else if (p.l1re * p.l2re < 0.0) {
        fromEigen = "saddle";
    } else if (std::fabs(p.l1re) < 1e-9 || std::fabs(p.l2re) < 1e-9) {
        fromEigen = "degenerate";
    } else {
        fromEigen = "node";
    }
    addCheck(r, "check.the_portrait_matches_the_eigenvalues",
             portraitFamily(p.code) == fromEigen, "", "",
             "from the eigenvalues: " + fromEigen);
    return r;
}

} // namespace topics_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
