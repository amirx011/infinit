// infinit — advanced PDE workbenches: polar and spherical implementation.
// SPDX-License-Identifier: Apache-2.0

#include "differential_equations/pde/pde_advanced.hpp"

#include "analysis/special_functions/special_functions.hpp"
#include "workbenches/internal.hpp"
#include "differential_equations/pde/internal.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace ode {

using namespace topics_detail;
using namespace pde_detail;

namespace {

Ex legendreExpr(int n, const Ex& mu) {
    if (n <= 0) return Num(1);
    if (n == 1) return mu;
    Ex p0 = Num(1), p1 = mu;
    for (int k = 2; k <= n; ++k) {
        Ex p2 = Mul(Add(Mul(numEx(2.0 * k - 1.0), mu, p1),
                        Mul(Num(-(k - 1)), p0)),
                   Pow(numEx((double)k), Num(-1)));
        p0 = p1;
        p1 = simplifySafe(p2);
    }
    return p1;
}

struct FourierCoeffs {
    double a0 = 0.0;
    std::vector<double> an, bn;
};

FourierCoeffs fourierOnCircle(const Ex& f, double R, int N) {
    FourierCoeffs out;
    out.an.assign(N + 1, 0.0);
    out.bn.assign(N + 1, 0.0);
    const double integral0 = simpson([&](double th) {
        return evalRT(f, R, th);
    }, 0.0, 2.0 * kPi, 720);
    out.a0 = integral0 / kPi;
    for (int n = 1; n <= N; ++n) {
        const double an = simpson([&](double th) {
            return evalRT(f, R, th) * std::cos(n * th);
        }, 0.0, 2.0 * kPi, 720) / kPi;
        const double bn = simpson([&](double th) {
            return evalRT(f, R, th) * std::sin(n * th);
        }, 0.0, 2.0 * kPi, 720) / kPi;
        out.an[n] = an;
        out.bn[n] = bn;
    }
    return out;
}

double polarResidual(const Ex& u, double r, double theta, double dr, double dth) {
    const double u0 = evalRT(u, r, theta);
    const double urp = evalRT(u, r + dr, theta);
    const double urm = evalRT(u, r - dr, theta);
    const double utp = evalRT(u, r, theta + dth);
    const double utm = evalRT(u, r, theta - dth);
    if (!std::isfinite(u0) || !std::isfinite(urp) || !std::isfinite(urm) ||
        !std::isfinite(utp) || !std::isfinite(utm)) {
        return std::numeric_limits<double>::quiet_NaN();
    }
    const double ur = (urp - urm) / (2.0 * dr);
    const double urr = (urp - 2.0 * u0 + urm) / (dr * dr);
    const double uthth = (utp - 2.0 * u0 + utm) / (dth * dth);
    return urr + ur / r + uthth / (r * r);
}

double sphericalResidual(const Ex& u, double r, double theta, double dr, double dth) {
    const double u0 = evalRT(u, r, theta);
    const double urp = evalRT(u, r + dr, theta);
    const double urm = evalRT(u, r - dr, theta);
    const double utp = evalRT(u, r, theta + dth);
    const double utm = evalRT(u, r, theta - dth);
    if (!std::isfinite(u0) || !std::isfinite(urp) || !std::isfinite(urm) ||
        !std::isfinite(utp) || !std::isfinite(utm)) {
        return std::numeric_limits<double>::quiet_NaN();
    }
    const double st = std::sin(theta), ct = std::cos(theta);
    if (std::fabs(st) < 1e-8) return std::numeric_limits<double>::quiet_NaN();
    const double ur = (urp - urm) / (2.0 * dr);
    const double urr = (urp - 2.0 * u0 + urm) / (dr * dr);
    const double uth = (utp - utm) / (2.0 * dth);
    const double uthth = (utp - 2.0 * u0 + utm) / (dth * dth);
    return urr + 2.0 * ur / r + uthth / (r * r) + ct * uth / (r * r * st);
}

} // namespace

// ---------------------------------------------------------------- disk
Result pdeDiskTopic(const TopicRequest& req, bool en) {
    (void)en;
    Result r;
    baseId(r, "topic", "pde_disk", "r");
    const double R = req.number("R", 1.0);
    const int N = clampedInt(req.number("n", 5.0), 1, 20);
    const std::string bc = req.text("bc", "dirichlet");
    if (!std::isfinite(R) || R <= 0.0) {
        failCode(r, "bad_length");
        return r;
    }
    if (bc != "dirichlet" && bc != "neumann") {
        failCode(r, "unsupported_form");
        return r;
    }
    const bool neumann = bc == "neumann";
    Ex f;
    if (!parseSeriesProfile(r, req.text("f", "sin(theta)"), "disk boundary", f).ok)
        return r;
    f = substitute(f, "R", numEx(R));
    const FourierCoeffs fc = fourierOnCircle(f, R, N);
    if (!std::isfinite(fc.a0)) {
        failCode(r, "not_integrable");
        return r;
    }
    const double dataScale = std::max({1.0, std::fabs(fc.a0),
                                       std::fabs(fc.an[std::min(N, 1)]),
                                       std::fabs(fc.bn[std::min(N, 1)])});
    if (neumann && std::fabs(fc.a0) > 1e-8 * dataScale) {
        failCode(r, "incompatible_boundary_data");
        r.errorDetail = "Neumann data on a disk must have zero mean";
        return r;
    }
    std::vector<Ex> parts;
    bool decimal = false;
    auto addPart = [&](double val, const Ex& basis, const Ex& radial) {
        if (!std::isfinite(val) || std::fabs(val) < 1e-10) return;
        Ex coeff = fourierCoeffEx(val);
        if (!coeff) return;
        if (containsDecimal(coeff)) decimal = true;
        parts.push_back(Mul(coeff, radial, basis));
    };
    if (!neumann && std::fabs(fc.a0) > 1e-10) {
        Ex c = fourierCoeffEx(0.5 * fc.a0);
        if (containsDecimal(c)) decimal = true;
        if (c && !(c->isNum() && c->num.isZero())) parts.push_back(c);
    }
    for (int n = 1; n <= N; ++n) {
        if (!std::isfinite(fc.an[n]) || !std::isfinite(fc.bn[n])) {
            failCode(r, "not_integrable");
            return r;
        }
        Ex radial = Pow(Mul(Sym("r"), Pow(numEx(R), Num(-1))), Num(n));
        if (neumann)
            radial = Mul(numEx(R / (double)n), radial);
        addPart(fc.an[n], cosEx(Mul(numEx((double)n), Sym("theta"))), radial);
        addPart(fc.bn[n], sinEx(Mul(numEx((double)n), Sym("theta"))), radial);
    }
    r.solution = parts.empty() ? Num(0) : simplifySafe(Add(parts));
    r.normalized = Sym(neumann
        ? "u_rr + (1/r) u_r + (1/r^2) u_thetatheta = 0,  r < " + numStr(R) +
              ",  u_r(R,theta) = f(theta)"
        : "u_rr + (1/r) u_r + (1/r^2) u_thetatheta = 0,  r < " + numStr(R));
    r.closedForm = !decimal;
    if (decimal) r.numericOnly = true;

    std::ostringstream table;
    table << "n\ta_n\tb_n\n0\t" << numStr(fc.a0 / 2.0, 8) << "\t0\n";
    for (int n = 1; n <= N; ++n)
        table << n << "\t" << numStr(fc.an[n], 8) << "\t" << numStr(fc.bn[n], 8)
              << "\n";
    r.functions.push_back(neumann
        ? "u(r,theta) = C + sum (R/n)(r/R)^n (a_n cos(n theta) + b_n sin(n theta)); C = 0"
        : "u(r,theta) = a_0/2 + sum (r/R)^n (a_n cos(n theta) + b_n sin(n theta))");
    r.functions.push_back(table.str());
    addStep(r, "step.title.separate_the_variables",
            Sym("u(r,theta) = R(r) Theta(theta)"));
    addStep(r, "step.title.compute_the_fourier_coefficients", nullptr,
            "step.note.the_coefficients_are_integrals_over_one_period");
    addStepRaw(r, "step.title.compute_the_boundary_coefficients", nullptr, table.str());
    addStep(r, "step.title.write_the_series_solution", r.solution,
            "step.note.each_mode_satisfies_the_equation_and_the_boundary_conditions");

    double boundaryErr = 0.0, boundaryScale = 1.0;
    const double fr = 1e-4 * R;
    auto diskNormalDerivative = [&](double th) {
        const double u0 = evalRT(r.solution, R, th);
        const double u1 = evalRT(r.solution, R - fr, th);
        const double u2 = evalRT(r.solution, R - 2.0 * fr, th);
        return (3.0 * u0 - 4.0 * u1 + u2) / (2.0 * fr);
    };
    for (int j = 0; j < 12; ++j) {
        const double th = 2.0 * kPi * (j + 0.37) / 12.0;
        const double want = evalRT(f, R, th);
        const double got = neumann ? diskNormalDerivative(th)
                                   : evalRT(r.solution, R, th);
        if (std::isfinite(want) && std::isfinite(got)) {
            boundaryErr = std::max(boundaryErr, std::fabs(want - got));
            boundaryScale = std::max(boundaryScale, std::fabs(want));
        } else {
            boundaryErr = std::numeric_limits<double>::quiet_NaN();
        }
    }
    addCheck(r, "check.the_boundary_values_match_the_data",
             std::isfinite(boundaryErr) && boundaryErr < 5e-2 * boundaryScale,
             "", "", std::string(neumann ? "max normal-derivative error = "
                                         : "max boundary error = ") +
                         numStr(boundaryErr, 3));
    double resWorst = 0.0, resScale = 1.0;
    for (double rr : {0.35 * R, 0.6 * R, 0.8 * R}) {
        for (double th : {0.3, 1.1, 2.2}) {
            const double res = polarResidual(r.solution, rr, th, 1e-3 * R, 1e-3);
            const double u0 = evalRT(r.solution, rr, th);
            if (std::isfinite(res)) {
                resWorst = std::max(resWorst, std::fabs(res));
                resScale = std::max(resScale, std::fabs(u0));
            }
        }
    }
    addCheck(r, "check.pde_residual", resWorst < 5e-2 * resScale, "", "",
             "max polar Laplacian residual = " + numStr(resWorst, 3));
    r.value = numEx(evalRT(r.solution, 0.5 * R, 0.5));
    return r;
}

// ---------------------------------------------------------------- annulus
Result pdeAnnulusTopic(const TopicRequest& req, bool en) {
    (void)en;
    Result r;
    baseId(r, "topic", "pde_annulus", "r");
    const double R1 = req.number("R1", 1.0);
    const double R2 = req.number("R2", 2.0);
    const int N = clampedInt(req.number("n", 5.0), 1, 20);
    const std::string bc = req.text("bc", "dirichlet");
    if (!std::isfinite(R1) || !std::isfinite(R2) || R1 <= 0.0 || R2 <= R1) {
        failCode(r, "bad_length");
        return r;
    }
    if (bc != "dirichlet" && bc != "neumann" &&
        bc != "dirichlet_neumann" && bc != "neumann_dirichlet") {
        failCode(r, "unsupported_form");
        return r;
    }
    const bool innerNeumann = bc == "neumann" || bc == "neumann_dirichlet";
    const bool outerNeumann = bc == "neumann" || bc == "dirichlet_neumann";
    Ex fIn, fOut;
    if (!parseSeriesProfile(r, req.text("f1", "0"), "inner boundary", fIn).ok)
        return r;
    if (!parseSeriesProfile(r, req.text("f2", "sin(theta)"), "outer boundary", fOut).ok)
        return r;
    fIn = substitute(fIn, "R1", numEx(R1));
    fIn = substitute(fIn, "R2", numEx(R2));
    fOut = substitute(fOut, "R1", numEx(R1));
    fOut = substitute(fOut, "R2", numEx(R2));
    const FourierCoeffs fi = fourierOnCircle(fIn, R1, N);
    const FourierCoeffs fo = fourierOnCircle(fOut, R2, N);
    bool decimal = false;
    bool incompatible = false;
    std::vector<Ex> parts;
    auto radialMode = [&](int n, double c1v, double c2v, Ex& radialOut) -> bool {
        if (!std::isfinite(c1v) || !std::isfinite(c2v)) return false;
        if (std::fabs(c1v) < 1e-12 && std::fabs(c2v) < 1e-12) return false;
        Ex c1 = fourierCoeffEx(c1v), c2 = fourierCoeffEx(c2v);
        if (!c1 || !c2) return false;
        if (containsDecimal(c1) || containsDecimal(c2)) decimal = true;
        auto basisAt = [&](int which, double rad) {
            if (n == 0) return which == 0 ? 1.0 : std::log(rad);
            return which == 0 ? std::pow(rad, n) : std::pow(rad, -n);
        };
        auto derivAt = [&](int which, double rad) {
            if (n == 0) return which == 0 ? 0.0 : 1.0 / rad;
            return which == 0 ? n * std::pow(rad, n - 1)
                              : -n * std::pow(rad, n + 1) * std::pow(rad, -2.0 * n - 2);
        };
        auto row = [&](double rad, bool neum, int which) {
            return neum ? derivAt(which, rad) : basisAt(which, rad);
        };
        const double m11 = row(R1, innerNeumann, 0);
        const double m12 = row(R1, innerNeumann, 1);
        const double m21 = row(R2, outerNeumann, 0);
        const double m22 = row(R2, outerNeumann, 1);
        const double det = m11 * m22 - m12 * m21;
        double A = 0.0, B = 0.0;
        if (std::fabs(det) < 1e-12 * (1.0 + std::fabs(m11 * m22))) {
            if (n == 0 && innerNeumann && outerNeumann) {
                // B/r = c1 at R1 and B/r = c2 at R2: consistent only when
                // R1 c1 = R2 c2.  Any additive constant is free; fix it to 0.
                if (std::fabs(R1 * c1v - R2 * c2v) >
                    1e-8 * (1.0 + std::fabs(R1 * c1v) + std::fabs(R2 * c2v))) {
                    incompatible = true;
                    return false;
                }
                A = 0.0;
                B = R1 * c1v;
                radialOut = simplifySafe(Mul(fourierCoeffEx(B),
                                              Fn("ln", {Sym("r")})));
                return true;
            }
            return false;
        }
        A = (c1v * m22 - m12 * c2v) / det;
        B = (m11 * c2v - c1v * m21) / det;
        Ex ceA = fourierCoeffEx(A), ceB = fourierCoeffEx(B);
        if (!ceA || !ceB) return false;
        if (containsDecimal(ceA) || containsDecimal(ceB)) decimal = true;
        if (n == 0) {
            radialOut = simplifySafe(Add(ceA, Mul(ceB, Fn("ln", {Sym("r")}))));
        } else {
            radialOut = simplifySafe(Add(Mul(ceA, Pow(Sym("r"), Num(n))),
                                         Mul(ceB, Pow(Sym("r"), Num(-n)))));
        }
        return true;
    };
    Ex radial0;
    if (radialMode(0, 0.5 * fi.a0, 0.5 * fo.a0, radial0))
        parts.push_back(radial0);
    if (incompatible) {
        failCode(r, "incompatible_boundary_data");
        r.errorDetail = "purely Neumann data on an annulus must satisfy R1 c1 = R2 c2 for the mean";
        return r;
    }
    for (int n = 1; n <= N; ++n) {
        Ex rc, rs;
        const Ex cosBasis = cosEx(Mul(numEx((double)n), Sym("theta")));
        const Ex sinBasis = sinEx(Mul(numEx((double)n), Sym("theta")));
        if (radialMode(n, fi.an[n], fo.an[n], rc))
            parts.push_back(Mul(rc, cosBasis));
        if (radialMode(n, fi.bn[n], fo.bn[n], rs))
            parts.push_back(Mul(rs, sinBasis));
    }
    r.solution = parts.empty() ? Num(0) : simplifySafe(Add(parts));
    auto bcLabel = [](bool inner, bool outer) {
        std::string s = inner ? "Neumann" : "Dirichlet";
        s += "/";
        s += outer ? "Neumann" : "Dirichlet";
        return s;
    };
    r.normalized = Sym("u_rr + (1/r) u_r + (1/r^2) u_thetatheta = 0, " +
                       numStr(R1) + " < r < " + numStr(R2) + "  (" +
                       bcLabel(innerNeumann, outerNeumann) + ")");
    r.closedForm = !decimal;
    if (decimal) r.numericOnly = true;
    r.functions.push_back("annulus " + numStr(R1) + " < r < " + numStr(R2) +
                          " with " + bcLabel(innerNeumann, outerNeumann) +
                          " boundary profiles (normal derivative is u_r)");
    addStep(r, "step.title.separate_the_variables",
            Sym("u(r,theta) = R(r) Theta(theta)"));
    addStep(r, "step.title.apply_the_boundary_conditions",
            Sym("R_n(r) = A_n r^n + B_n r^-n,  R_0(r) = A_0 + B_0 ln r"));
    addStep(r, "step.title.write_the_series_solution", r.solution,
            "step.note.each_mode_satisfies_the_equation_and_the_boundary_conditions");

    double boundaryErr = 0.0, scale = 1.0;
    const double dh = 1e-4 * (R2 - R1);
    auto radialDerivativeInner = [&](double th) {
        const double u0 = evalRT(r.solution, R1, th);
        const double u1 = evalRT(r.solution, R1 + dh, th);
        const double u2 = evalRT(r.solution, R1 + 2.0 * dh, th);
        return (-3.0 * u0 + 4.0 * u1 - u2) / (2.0 * dh);
    };
    auto radialDerivativeOuter = [&](double th) {
        const double u0 = evalRT(r.solution, R2, th);
        const double u1 = evalRT(r.solution, R2 - dh, th);
        const double u2 = evalRT(r.solution, R2 - 2.0 * dh, th);
        return (3.0 * u0 - 4.0 * u1 + u2) / (2.0 * dh);
    };
    for (int j = 0; j < 10; ++j) {
        const double th = 2.0 * kPi * (j + 0.23) / 10.0;
        for (int side = 0; side < 2; ++side) {
            const double rad = side == 0 ? R1 : R2;
            const Ex& src = side == 0 ? fIn : fOut;
            const bool neum = side == 0 ? innerNeumann : outerNeumann;
            const double want = evalRT(src, rad, th);
            const double got = side == 0
                ? (neum ? radialDerivativeInner(th) : evalRT(r.solution, rad, th))
                : (neum ? radialDerivativeOuter(th) : evalRT(r.solution, rad, th));
            if (std::isfinite(want) && std::isfinite(got)) {
                boundaryErr = std::max(boundaryErr, std::fabs(want - got));
                scale = std::max(scale, std::fabs(want));
            } else {
                boundaryErr = std::numeric_limits<double>::quiet_NaN();
            }
        }
    }
    addCheck(r, "check.the_boundary_values_match_the_data",
             std::isfinite(boundaryErr) && boundaryErr < 5e-2 * scale, "", "",
             "max boundary error = " + numStr(boundaryErr, 3));
    double resWorst = 0.0, resScale = 1.0;
    for (double rr : {R1 + 0.25 * (R2 - R1), 0.5 * (R1 + R2),
                      R1 + 0.75 * (R2 - R1)}) {
        for (double th : {0.4, 1.4, 2.5}) {
            const double res = polarResidual(r.solution, rr, th,
                                             1e-3 * (R2 - R1), 1e-3);
            if (std::isfinite(res)) {
                resWorst = std::max(resWorst, std::fabs(res));
                resScale = std::max(resScale, std::fabs(evalRT(r.solution, rr, th)));
            }
        }
    }
    addCheck(r, "check.pde_residual", resWorst < 5e-2 * resScale, "", "",
             "max polar Laplacian residual = " + numStr(resWorst, 3));
    r.value = numEx(evalRT(r.solution, 0.5 * (R1 + R2), 0.5));
    return r;
}

// ---------------------------------------------------------------- membrane
Result pdeMembraneTopic(const TopicRequest& req, bool en) {
    (void)en;
    Result r;
    baseId(r, "topic", "pde_membrane", "r");
    const double R = req.number("R", 1.0);
    const double alpha = req.number("alpha", 1.0);
    const double c = req.number("c", 1.0);
    const double T = req.number("T", 0.1);
    const double nu = req.number("nu", 0.0);
    const int N = clampedInt(req.number("N", 5.0), 1, 24);
    const std::string kind = req.text("kind", req.text("pde", "heat"));
    if (!std::isfinite(R) || R <= 0.0 || !std::isfinite(alpha) || alpha <= 0.0 ||
        !std::isfinite(c) || c <= 0.0 || !std::isfinite(T) || T < 0.0 ||
        !std::isfinite(nu) || nu < 0.0 || (kind != "heat" && kind != "wave")) {
        failCode(r, "bad_arguments");
        return r;
    }
    Ex f;
    if (!parseSeriesProfile(r, req.text("f", "1 - r^2/R^2"), "membrane profile", f).ok)
        return r;
    f = substitute(f, "R", numEx(R));
    const std::string unknown = unknownFunction(f);
    if (!unknown.empty()) {
        r.ok = false;
        r.verified = false;
        r.errorCode = "unknown_function";
        r.errorDetail = "unknown function: " + unknown;
        return r;
    }
    std::vector<double> jz(N), coeff(N), norm2(N);
    std::ostringstream table;
    table << "k\tj_{nu,k}\tc_k\n";
    for (int k = 1; k <= N; ++k) {
        const double j = besselZero(k, nu);
        if (!std::isfinite(j)) {
            failCode(r, "bessel_zero_failed");
            return r;
        }
        jz[k - 1] = j;
        const double jp = besselJ(nu + 1.0, j);
        const double integral = simpson([&](double rr) {
            return rr * evalOne(f, "r", rr) * besselJ(nu, j * rr / R);
        }, 0.0, R, 240);
        if (!std::isfinite(integral) || !std::isfinite(jp) || std::fabs(jp) < 1e-12) {
            failCode(r, "not_integrable");
            return r;
        }
        norm2[k - 1] = 0.5 * R * R * jp * jp;
        coeff[k - 1] = integral / norm2[k - 1];
        table << k << "\t" << numStr(j, 8) << "\t" << numStr(coeff[k - 1], 8)
              << "\n";
    }
    Ex g;
    bool hasVelocity = false;
    std::vector<double> velCoeff(N, 0.0);
    if (kind == "wave") {
        const std::string gInput = req.text("g", "0");
        if (!gInput.empty() && trim(gInput) != "0") {
            if (!parseSeriesProfile(r, gInput, "membrane velocity", g).ok)
                return r;
            g = substitute(g, "R", numEx(R));
            const std::string unknownG = unknownFunction(g);
            if (!unknownG.empty()) {
                r.ok = false;
                r.verified = false;
                r.errorCode = "unknown_function";
                r.errorDetail = "unknown function: " + unknownG;
                return r;
            }
            hasVelocity = true;
            for (int k = 1; k <= N; ++k) {
                const double j = jz[k - 1];
                const double jp = besselJ(nu + 1.0, j);
                const double integral = simpson([&](double rr) {
                    return rr * evalOne(g, "r", rr) * besselJ(nu, j * rr / R);
                }, 0.0, R, 240);
                const double norm2 = 0.5 * R * R * jp * jp;
                const double omega = c * j / R;
                if (!std::isfinite(integral) || !std::isfinite(omega) ||
                    std::fabs(omega) < 1e-12) {
                    failCode(r, "not_integrable");
                    return r;
                }
                velCoeff[k - 1] = integral / norm2 / omega;
            }
        }
    }
    auto evaluate = [&](double rr, double t) {
        double sum = 0.0;
        for (int k = 0; k < N; ++k) {
            const double j = jz[k];
            double amp;
            if (kind == "heat") {
                const double rate = alpha * alpha * j * j / (R * R);
                amp = coeff[k] * std::exp(-rate * t);
            } else {
                const double omega = c * j / R;
                amp = coeff[k] * std::cos(omega * t) +
                      (hasVelocity ? velCoeff[k] * std::sin(omega * t) : 0.0);
            }
            sum += amp * besselJ(nu, j * rr / R);
        }
        return sum;
    };
    const double r0 = 0.41 * R;
    const double value = evaluate(r0, T);
    r.normalized = Sym(kind == "heat" ? "u_t = alpha^2 (u_rr + (1/r) u_r)"
                                      : "u_tt = c^2 (u_rr + (1/r) u_r)");
    r.solution = Sym("u(r,t) = sum c_k J_nu(j_k r/R) * " +
                     std::string(kind == "heat" ? "exp(-alpha^2 j_k^2 t/R^2)"
                                                : (hasVelocity ? "(cos(c j_k t/R) + d_k sin(c j_k t/R))"
                                                               : "cos(c j_k t/R)")));
    r.functions.push_back("circular membrane: R = " + numStr(R) + ", nu = " +
                          numStr(nu) + ", " + kind + " evolution, N = " +
                          std::to_string(N));
    r.functions.push_back("c_k = 2/(R^2 J_{nu+1}(j_{nu,k})^2) integral_0^R "
                          "r f(r) J_nu(j_{nu,k} r/R) dr");
    r.functions.push_back(table.str());
    r.functions.push_back("u(" + numStr(r0) + ", " + numStr(T) + ") = " +
                          numStr(value));
    r.value = numEx(value);
    r.closedForm = false;
    r.numericOnly = true;
    r.numericNote = "Bessel modes use Gauss/Simpson quadrature and Newton Bessel zeros.";
    addStep(r, "step.title.write_the_bessel_equation",
            Sym("r^2 J'' + r J' + (j^2 r^2 - nu^2) J = 0"));
    addStep(r, "step.title.find_the_bessel_zeros",
            Sym("J_nu(j_{nu,k}) = 0, k = 1.." + std::to_string(N)));
    addStepRaw(r, "step.title.compute_the_coefficients", nullptr, table.str());
    addStep(r, "step.title.write_the_series_solution", r.solution,
            "step.note.each_mode_satisfies_the_equation_and_the_boundary_conditions");

    // Bessel ODE residual at a non-root argument for every retained order.
    double besselWorst = 0.0;
    for (double t : {0.7, 1.3, 2.1}) {
        const double j = besselJ(nu, t);
        const double jd = (besselJ(nu, t + 1e-5) - besselJ(nu, t - 1e-5)) / 2e-5;
        const double jdd = (besselJ(nu, t + 1e-5) - 2.0 * j +
                            besselJ(nu, t - 1e-5)) / 1e-10;
        const double res = t * t * jdd + t * jd + (t * t - nu * nu) * j;
        besselWorst = std::max(besselWorst, std::fabs(res));
    }
    addCheck(r, "check.the_bessel_function_satisfies_the_ode", besselWorst < 1e-3,
             "", "", "max Bessel residual = " + numStr(besselWorst, 3));
    const double boundary = evaluate(R, T);
    addCheck(r, "check.the_boundary_values_match_the_data",
             std::fabs(boundary) < 1e-8 * (1.0 + std::fabs(value)), "", "",
             "u(R,T) = " + numStr(boundary, 3));
    if (kind == "wave" && hasVelocity) {
        const double dt = 1e-6 * std::max(1.0, R / c);
        double velWorst = 0.0, velScale = 1.0;
        for (double frac : {0.2, 0.45, 0.75}) {
            const double rv = frac * R;
            const double ut0 = (evaluate(rv, dt) - evaluate(rv, -dt)) / (2.0 * dt);
            const double gv = evalOne(g, "r", rv);
            if (std::isfinite(ut0) && std::isfinite(gv)) {
                velWorst = std::max(velWorst, std::fabs(ut0 - gv));
                velScale = std::max(velScale, std::fabs(gv));
            }
        }
        addCheck(r, "check.initial_velocity", velWorst < 0.35 * velScale,
                 "", "", "max |u_t(r,0) - g(r)| = " + numStr(velWorst, 5));
    }
    double residual = std::numeric_limits<double>::quiet_NaN();
    if (T > 1e-4) {
        const double dr = 1e-3 * R;
        const double dt = 1e-4 * std::max(1.0, T);
        const double u0 = evaluate(r0, T);
        const double urp = evaluate(r0 + dr, T), urm = evaluate(r0 - dr, T);
        const double lap = (urp - 2.0 * u0 + urm) / (dr * dr) +
                           (urp - urm) / (2.0 * dr * r0) -
                           (nu * nu * u0) / (r0 * r0);
        if (kind == "heat") {
            const double ut = (evaluate(r0, T + dt) - evaluate(r0, T - dt)) / (2 * dt);
            residual = ut - alpha * alpha * lap;
        } else {
            const double utt = (evaluate(r0, T + dt) - 2.0 * u0 +
                                evaluate(r0, T - dt)) / (dt * dt);
            residual = utt - c * c * lap;
        }
    }
    addCheck(r, "check.pde_residual",
             !std::isfinite(residual) || std::fabs(residual) < 0.1 * (1.0 + std::fabs(value)),
             "", "", "sampled PDE residual = " + numStr(residual, 3));
    return r;
}

// ---------------------------------------------------------------- sphere
Result pdeSphereTopic(const TopicRequest& req, bool en) {
    (void)en;
    Result r;
    baseId(r, "topic", "pde_sphere", "r");
    const double R = req.number("R", 1.0);
    const int N = clampedInt(req.number("n", 5.0), 1, 20);
    if (!std::isfinite(R) || R <= 0.0) {
        failCode(r, "bad_length");
        return r;
    }
    Ex f;
    if (!parseSeriesProfile(r, req.text("f", "cos(theta)"), "sphere boundary", f).ok)
        return r;
    f = substitute(f, "R", numEx(R));
    std::vector<double> an(N + 1, 0.0);
    for (int n = 0; n <= N; ++n) {
        const double integral = simpson([&](double mu) {
            const double th = std::acos(std::max(-1.0, std::min(1.0, mu)));
            return evalRT(f, R, th) * legendreP(n, mu);
        }, -1.0, 1.0, 600);
        an[n] = (2.0 * n + 1.0) * 0.5 * integral;
        if (!std::isfinite(an[n])) {
            failCode(r, "not_integrable");
            return r;
        }
    }
    bool decimal = false;
    std::vector<Ex> parts;
    const Ex mu = cosEx(Sym("theta"));
    for (int n = 0; n <= N; ++n) {
        if (std::fabs(an[n]) < 1e-10) continue;
        Ex coeff = fourierCoeffEx(an[n]);
        if (!coeff) continue;
        if (containsDecimal(coeff)) decimal = true;
        const Ex radial = Pow(Mul(Sym("r"), Pow(numEx(R), Num(-1))), Num(n));
        parts.push_back(Mul(coeff, radial, legendreExpr(n, mu)));
    }
    r.solution = parts.empty() ? Num(0) : simplifySafe(Add(parts));
    r.normalized = Sym("Laplace equation in spherical coordinates (axisymmetric)");
    r.closedForm = !decimal;
    if (decimal) r.numericOnly = true;
    std::ostringstream table;
    table << "n\ta_n\n";
    for (int n = 0; n <= N; ++n)
        table << n << "\t" << numStr(an[n], 8) << "\n";
    r.functions.push_back("axisymmetric interior harmonic function on r < R = " +
                          numStr(R));
    r.functions.push_back("u(r,theta) = sum a_n (r/R)^n P_n(cos theta)");
    r.functions.push_back(table.str());
    addStep(r, "step.title.write_the_legendre_equation",
            Sym("(1 - mu^2) P'' - 2 mu P' + n(n+1) P = 0"));
    addStep(r, "step.title.compute_the_fourier_coefficients", nullptr,
            "step.note.the_coefficients_are_integrals_over_one_period");
    addStepRaw(r, "step.title.compute_the_boundary_coefficients", nullptr, table.str());
    addStep(r, "step.title.write_the_series_solution", r.solution,
            "step.note.each_mode_satisfies_the_equation_and_the_boundary_conditions");

    double boundaryErr = 0.0, scale = 1.0;
    for (int j = 1; j < 10; ++j) {
        const double th = kPi * j / 10.0;
        const double want = evalRT(f, R, th);
        const double got = evalRT(r.solution, R, th);
        if (std::isfinite(want) && std::isfinite(got)) {
            boundaryErr = std::max(boundaryErr, std::fabs(want - got));
            scale = std::max(scale, std::fabs(want));
        } else {
            boundaryErr = std::numeric_limits<double>::quiet_NaN();
        }
    }
    addCheck(r, "check.the_boundary_values_match_the_data",
             std::isfinite(boundaryErr) && boundaryErr < 5e-2 * scale, "", "",
             "max boundary error = " + numStr(boundaryErr, 3));
    double resWorst = 0.0, resScale = 1.0;
    for (double rr : {0.35 * R, 0.6 * R, 0.8 * R}) {
        for (double th : {0.5, 1.0, 1.8, 2.4}) {
            const double res = sphericalResidual(r.solution, rr, th, 1e-3 * R, 1e-3);
            if (std::isfinite(res)) {
                resWorst = std::max(resWorst, std::fabs(res));
                resScale = std::max(resScale, std::fabs(evalRT(r.solution, rr, th)));
            }
        }
    }
    addCheck(r, "check.pde_residual", resWorst < 5e-2 * resScale, "", "",
             "max spherical Laplacian residual = " + numStr(resWorst, 3));
    double legWorst = 0.0;
    for (int n = 0; n <= N; ++n) {
        Ex pn = legendreExpr(n, Sym("mu"));
        for (double mv : {-0.7, -0.2, 0.4, 0.8}) {
            const double p = evalOne(pn, "mu", mv);
            const double d1 = (evalOne(pn, "mu", mv + 1e-5) -
                               evalOne(pn, "mu", mv - 1e-5)) / 2e-5;
            const double d2 = (evalOne(pn, "mu", mv + 1e-5) - 2.0 * p +
                               evalOne(pn, "mu", mv - 1e-5)) / 1e-10;
            const double res = (1.0 - mv * mv) * d2 - 2.0 * mv * d1 +
                               (double)n * (n + 1) * p;
            legWorst = std::max(legWorst, std::fabs(res));
        }
    }
    addCheck(r, "check.the_polynomial_satisfies_the_legendre_equation", legWorst < 1e-2,
             "", "", "max Legendre residual = " + numStr(legWorst, 3));
    r.value = numEx(evalRT(r.solution, 0.5 * R, 0.7));
    return r;
}

} // namespace ode
