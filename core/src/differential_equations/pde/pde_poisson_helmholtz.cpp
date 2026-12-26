// infinit — advanced PDE workbenches: Poisson and Helmholtz implementation.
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

// ---------------------------------------------------------------- Poisson/Helmholtz
namespace {

struct RectangleEigenResult {
    bool ok = false;
    std::string errorCode;
    Ex solution;
    bool decimal = false;
};

RectangleEigenResult rectangleEigenExpansion(const Ex& source, double a, double b,
                                             int nx, int ny, double k2,
                                             bool helmholtz) {
    RectangleEigenResult out;
    if (!(a > 0.0) || !(b > 0.0)) {
        out.errorCode = "bad_length";
        return out;
    }
    std::vector<Ex> parts;
    for (int m = 1; m <= nx; ++m) {
        for (int n = 1; n <= ny; ++n) {
            const double mu = m * kPi / a;
            const double nu = n * kPi / b;
            const double lambda = mu * mu + nu * nu;
            double proj = 0.0;
            const int qx = 48, qy = 48;
            for (int ix = 0; ix <= qx; ++ix) {
                const double x = a * ix / qx;
                const double wx = (ix == 0 || ix == qx) ? 1.0 : (ix % 2 ? 4.0 : 2.0);
                for (int iy = 0; iy <= qy; ++iy) {
                    const double y = b * iy / qy;
                    const double wy = (iy == 0 || iy == qy) ? 1.0 : (iy % 2 ? 4.0 : 2.0);
                    const double fv = evalXY(source, x, y);
                    if (!std::isfinite(fv)) {
                        out.errorCode = "evaluation_failed";
                        return out;
                    }
                    proj += wx * wy * fv * std::sin(mu * x) * std::sin(nu * y);
                }
            }
            proj *= (a / qx) * (b / qy) / 9.0;
            const double fmn = 4.0 / (a * b) * proj;
            if (!std::isfinite(fmn)) {
                out.errorCode = "not_integrable";
                return out;
            }
            if (std::fabs(fmn) < 1e-10) continue;
            const double denom = helmholtz ? (k2 - lambda) : -lambda;
            if (std::fabs(denom) < 1e-10) {
                if (helmholtz && std::fabs(fmn) > 1e-8) {
                    out.errorCode = "resonance_not_solvable";
                    return out;
                }
                continue;
            }
            const double cmn = fmn / denom;
            Ex coeff = fourierCoeffEx(cmn);
            if (!coeff) continue;
            if (containsDecimal(coeff)) out.decimal = true;
            const Ex bx = sinEx(Mul(numEx(mu), Sym("x")));
            const Ex by = sinEx(Mul(numEx(nu), Sym("y")));
            parts.push_back(Mul(coeff, bx, by));
        }
    }
    out.solution = parts.empty() ? Num(0) : simplifySafe(Add(parts));
    out.ok = true;
    return out;
}

} // namespace


namespace {

double evalDisk(const Ex& e, double r, double theta, bool* okOut = nullptr) {
    bool ok = false;
    const double out = evalReal(e, {{"x", r * std::cos(theta)},
                                    {"y", r * std::sin(theta)},
                                    {"r", r},
                                    {"theta", theta}},
                                &ok);
    if (okOut) *okOut = ok && std::isfinite(out);
    return ok && std::isfinite(out) ? out : std::numeric_limits<double>::quiet_NaN();
}

struct DiskEigenResult {
    bool ok = false;
    std::string errorCode;
    double value = 0.0;
    double residual = std::numeric_limits<double>::quiet_NaN();
    double boundary = 0.0;
    std::string table;
    std::string description;
    std::function<double(double, double)> evaluate;
};

DiskEigenResult diskEigenExpansion(const Ex& source, double R, int maxM, int maxN,
                                   double k2, bool helmholtz) {
    DiskEigenResult out;
    if (!(R > 0.0) || maxM < 0 || maxN < 1) {
        out.errorCode = "bad_arguments";
        return out;
    }
    struct Mode {
        int m = 0;
        int n = 0;
        double j = 0.0;
        double ccos = 0.0;
        double csin = 0.0;
        bool hasCos = true;
        bool hasSin = false;
    };
    std::vector<Mode> modes;
    const int qr = 64, qt = 72;
    auto radialNorm = [&](int m, double j) {
        const double jp = besselJ(m + 1.0, j);
        return 0.5 * R * R * jp * jp;
    };
    for (int m = 0; m <= maxM; ++m) {
        for (int n = 1; n <= maxN; ++n) {
            const double j = besselZero(n, m);
            if (!std::isfinite(j)) {
                out.errorCode = "bessel_zero_failed";
                return out;
            }
            const double rn = radialNorm(m, j);
            if (!std::isfinite(rn) || rn < 1e-14) {
                out.errorCode = "not_integrable";
                return out;
            }
            const double angularNormCos = (m == 0 ? 2.0 * kPi : kPi);
            const double angularNormSin = kPi;
            double numCos = 0.0, numSin = 0.0;
            for (int ir = 0; ir <= qr; ++ir) {
                const double r = R * ir / qr;
                const double wr = (ir == 0 || ir == qr) ? 1.0 : (ir % 2 ? 4.0 : 2.0);
                for (int it = 0; it <= qt; ++it) {
                    const double th = 2.0 * kPi * it / qt;
                    const double wt = (it == 0 || it == qt) ? 1.0 : (it % 2 ? 4.0 : 2.0);
                    const double fv = evalDisk(source, r, th);
                    if (!std::isfinite(fv)) {
                        out.errorCode = "evaluation_failed";
                        return out;
                    }
                    const double basisR = besselJ(m, j * r / R);
                    const double weight = wr * wt * r * fv * basisR;
                    numCos += weight * std::cos(m * th);
                    if (m > 0) numSin += weight * std::sin(m * th);
                }
            }
            const double quadrature = (R / qr) * (2.0 * kPi / qt) / 9.0;
            numCos *= quadrature;
            numSin *= quadrature;
            const double fcos = numCos / (rn * angularNormCos);
            const double fsin = m > 0 ? numSin / (rn * angularNormSin) : 0.0;
            if (!std::isfinite(fcos) || !std::isfinite(fsin)) {
                out.errorCode = "not_integrable";
                return out;
            }
            const double lambda = (j / R) * (j / R);
            double denom;
            if (helmholtz) {
                denom = k2 - lambda;
                if (std::fabs(denom) < 1e-9) {
                    if (std::fabs(fcos) > 1e-8 ||
                        (m > 0 && std::fabs(fsin) > 1e-8)) {
                        out.errorCode = "resonance_not_solvable";
                        return out;
                    }
                    continue;
                }
            } else {
                denom = -lambda;
            }
            Mode md;
            md.m = m;
            md.n = n;
            md.j = j;
            md.ccos = fcos / denom;
            md.csin = (m > 0) ? fsin / denom : 0.0;
            md.hasCos = std::fabs(md.ccos) > 1e-12 || m == 0;
            md.hasSin = m > 0 && std::fabs(md.csin) > 1e-12;
            if (std::fabs(md.ccos) > 1e-12 || md.hasSin)
                modes.push_back(md);
        }
    }
    auto evaluate = [modes, R](double r, double theta) {
        double sum = 0.0;
        for (const auto& md : modes) {
            const double jr = besselJ(md.m, md.j * r / R);
            if (std::fabs(md.ccos) > 1e-14)
                sum += md.ccos * jr * std::cos(md.m * theta);
            if (md.m > 0 && std::fabs(md.csin) > 1e-14)
                sum += md.csin * jr * std::sin(md.m * theta);
        }
        return sum;
    };
    out.evaluate = evaluate;
    out.ok = true;
    out.value = evaluate(0.4 * R, 0.3);
    // Boundary residual at r = R.
    out.boundary = 0.0;
    for (int it = 1; it < 12; ++it) {
        const double th = 2.0 * kPi * it / 12.0;
        out.boundary = std::max(out.boundary, std::fabs(evaluate(R, th)));
    }
    // Independent finite-difference PDE residual in polar coordinates.
    const double rr = 0.43 * R, th0 = 0.37;
    const double dr = 1e-3 * R, dth = 1e-3;
    const double u0 = evaluate(rr, th0);
    const double urp = evaluate(rr + dr, th0), urm = evaluate(rr - dr, th0);
    const double utp = evaluate(rr, th0 + dth), utm = evaluate(rr, th0 - dth);
    const double urr = (urp - 2.0 * u0 + urm) / (dr * dr);
    const double ur = (urp - urm) / (2.0 * dr);
    const double uthth = (utp - 2.0 * u0 + utm) / (dth * dth);
    const double lap = urr + ur / rr + uthth / (rr * rr);
    const double fv = evalDisk(source, rr, th0);
    out.residual = std::fabs(lap + (helmholtz ? k2 * u0 : 0.0) - fv);
    std::ostringstream table;
    table << "m\tn\tj_mn\tc_cos\tc_sin\n";
    for (const auto& md : modes) {
        table << md.m << "\t" << md.n << "\t" << numStr(md.j, 8) << "\t"
              << numStr(md.ccos, 8) << "\t" << numStr(md.csin, 8) << "\n";
    }
    out.table = table.str();
    out.description = "u(r,theta) = sum c_mn J_m(j_mn r/R) cos(m theta) + "
                      "s_mn J_m(j_mn r/R) sin(m theta)";
    return out;
}

} // namespace

Result pdePoissonTopic(const TopicRequest& req, bool en) {
    (void)en;
    Result r;
    baseId(r, "topic", "pde_poisson", "x");
    const double a = req.number("a", kPi);
    const double b = req.number("b", kPi);
    const int nx = clampedInt(req.number("nx", 4.0), 1, 16);
    const int ny = clampedInt(req.number("ny", 4.0), 1, 16);
    const bool disk = req.topic == "pde_poisson_disk" ||
                      req.text("domain", "rectangle") == "disk";
    if (disk) {
        const double R = req.number("R", 1.0);
        const int maxM = clampedInt(req.number("m", 4.0), 0, 12);
        const int maxN = clampedInt(req.number("N", 8.0), 1, 24);
        if (!std::isfinite(R) || R <= 0.0) {
            failCode(r, "bad_length");
            return r;
        }
        Ex source;
        if (!parseSeriesProfile(r, req.text("f", "-4"), "Poisson source", source).ok)
            return r;
        source = substitute(source, "R", numEx(R));
        const std::string unknown = unknownFunction(source);
        if (!unknown.empty()) {
            r.ok = false;
            r.verified = false;
            r.errorCode = "unknown_function";
            r.errorDetail = "unknown function: " + unknown;
            return r;
        }
        DiskEigenResult sol = diskEigenExpansion(source, R, maxM, maxN, 0.0, false);
        if (!sol.ok) {
            failCode(r, sol.errorCode);
            return r;
        }
        r.solution = Sym(sol.description);
        r.normalized = Sym("Delta u = f(r,theta) on r < " + numStr(R) +
                           ",  u = 0 on r = " + numStr(R));
        r.closedForm = false;
        r.numericOnly = true;
        r.numericNote = "Disk eigenfunction expansion uses Bessel modes and quadrature.";
        r.functions.push_back("Poisson equation on a disk of radius " + numStr(R));
        r.functions.push_back(sol.description);
        r.functions.push_back(sol.table);
        r.functions.push_back("u(0.4 R, 0.3) = " + numStr(sol.value, 8));
        addStep(r, "step.title.write_the_model",
                Sym("Delta u = f(r,theta),  u = 0 at r = " + numStr(R)));
        addStep(r, "step.title.write_the_bessel_equation",
                Sym("J_m(j r/R),  -Delta phi = (j/R)^2 phi"));
        addStepRaw(r, "step.title.compute_the_fourier_coefficients", nullptr,
                   sol.table);
        addStep(r, "step.title.write_the_series_solution", r.solution,
                "step.note.each_mode_satisfies_the_equation_and_the_boundary_conditions");
        addCheck(r, "check.the_boundary_values_match_the_data",
                 sol.boundary < 2e-2 * (1.0 + std::fabs(sol.value)), "", "",
                 "max |u(R,theta)| = " + numStr(sol.boundary, 3));
        double fscale = 1.0;
        const double fv = evalDisk(source, 0.43 * R, 0.37);
        if (std::isfinite(fv)) fscale += std::fabs(fv);
        addCheck(r, "check.pde_residual",
                 std::isfinite(sol.residual) && sol.residual < 0.05 * fscale,
                 "", "", "sampled disk residual = " + numStr(sol.residual, 3));
        r.value = numEx(sol.value);
        return r;
    }
    if (!std::isfinite(a) || !std::isfinite(b) || a <= 0.0 || b <= 0.0) {
        failCode(r, "bad_length");
        return r;
    }
    Ex source;
    if (!parseSeriesProfile(r, req.text("f", "-2*sin(x)*sin(y)"), "Poisson source", source).ok)
        return r;
    source = substitute(source, "a", numEx(a));
    source = substitute(source, "b", numEx(b));
    const std::string unknown = unknownFunction(source);
    if (!unknown.empty()) {
        r.ok = false;
        r.verified = false;
        r.errorCode = "unknown_function";
        r.errorDetail = "unknown function: " + unknown;
        return r;
    }
    RectangleEigenResult sol = rectangleEigenExpansion(source, a, b, nx, ny, 0.0, false);
    if (!sol.ok) {
        failCode(r, sol.errorCode);
        if (sol.errorCode == "resonance_not_solvable") r.errorDetail = "resonant eigenmode";
        return r;
    }
    r.solution = sol.solution;
    r.normalized = Sym("u_xx + u_yy = f(x,y),  0 < x < a, 0 < y < b,  u = 0 on boundary");
    r.closedForm = !sol.decimal;
    if (sol.decimal) r.numericOnly = true;
    r.functions.push_back("double sine series over (m,n) = 1.." +
                          std::to_string(nx) + ", 1.." + std::to_string(ny));
    r.functions.push_back("u_mn = -f_mn / ((m pi/a)^2 + (n pi/b)^2)");
    addStep(r, "step.title.write_the_model",
            Sym("u_xx + u_yy = f(x,y),  u = 0 on the rectangle boundary"));
    addStep(r, "step.title.expand_the_forcing",
            Sym("f(x,y) ~ sum f_mn sin(m pi x/a) sin(n pi y/b)"));
    addStep(r, "step.title.divide_by_the_eigenvalue",
            Sym("u_mn = -f_mn / ((m pi/a)^2 + (n pi/b)^2)"));
    addStep(r, "step.title.write_the_series_solution", r.solution,
            "step.note.each_mode_satisfies_the_equation_and_the_boundary_conditions");

    double boundaryErr = 0.0;
    for (double s : {0.0, 0.25, 0.5, 0.75, 1.0}) {
        boundaryErr = std::max(boundaryErr, std::fabs(evalXY(r.solution, 0.0, s * b)));
        boundaryErr = std::max(boundaryErr, std::fabs(evalXY(r.solution, a, s * b)));
        boundaryErr = std::max(boundaryErr, std::fabs(evalXY(r.solution, s * a, 0.0)));
        boundaryErr = std::max(boundaryErr, std::fabs(evalXY(r.solution, s * a, b)));
    }
    addCheck(r, "check.the_boundary_values_are_exact", boundaryErr < 1e-8, "", "",
             "max boundary value = " + numStr(boundaryErr, 3));
    const double x0 = 0.41 * a, y0 = 0.37 * b;
    const double dx = 1e-3 * a, dy = 1e-3 * b;
    const double u0 = evalXY(r.solution, x0, y0);
    const double uxx = (evalXY(r.solution, x0 + dx, y0) - 2.0 * u0 +
                        evalXY(r.solution, x0 - dx, y0)) / (dx * dx);
    const double uyy = (evalXY(r.solution, x0, y0 + dy) - 2.0 * u0 +
                        evalXY(r.solution, x0, y0 - dy)) / (dy * dy);
    const double fv = evalXY(source, x0, y0);
    const double res = std::fabs(uxx + uyy - fv);
    addCheck(r, "check.pde_residual",
             std::isfinite(res) && res < 5e-2 * (1.0 + std::fabs(fv) + std::fabs(u0)),
             "", "", "u_xx + u_yy - f = " + numStr(res, 3));
    r.value = numEx(u0);
    return r;
}

Result pdeHelmholtzTopic(const TopicRequest& req, bool en) {
    (void)en;
    Result r;
    baseId(r, "topic", "pde_helmholtz", "x");
    const double a = req.number("a", kPi);
    const double b = req.number("b", kPi);
    const double k = req.number("k", 1.0);
    const int nx = clampedInt(req.number("nx", 4.0), 1, 16);
    const int ny = clampedInt(req.number("ny", 4.0), 1, 16);
    const bool disk = req.topic == "pde_helmholtz_disk" ||
                      req.text("domain", "rectangle") == "disk";
    if (disk) {
        const double R = req.number("R", 1.0);
        const int maxM = clampedInt(req.number("m", 4.0), 0, 12);
        const int maxN = clampedInt(req.number("N", 8.0), 1, 24);
        if (!std::isfinite(R) || R <= 0.0 || !std::isfinite(k)) {
            failCode(r, "bad_arguments");
            return r;
        }
        Ex source;
        if (!parseSeriesProfile(r, req.text("f", "sin(pi*r/R)*cos(theta)"),
                                "Helmholtz source", source).ok)
            return r;
        source = substitute(source, "R", numEx(R));
        const std::string unknown = unknownFunction(source);
        if (!unknown.empty()) {
            r.ok = false;
            r.verified = false;
            r.errorCode = "unknown_function";
            r.errorDetail = "unknown function: " + unknown;
            return r;
        }
        DiskEigenResult sol = diskEigenExpansion(source, R, maxM, maxN, k * k, true);
        if (!sol.ok) {
            failCode(r, sol.errorCode);
            if (sol.errorCode == "resonance_not_solvable")
                r.errorDetail = "k^2 equals a Dirichlet disk eigenvalue";
            return r;
        }
        r.solution = Sym(sol.description);
        r.normalized = Sym("Delta u + k^2 u = f(r,theta) on r < " + numStr(R) +
                           ",  u = 0 on r = " + numStr(R));
        r.closedForm = false;
        r.numericOnly = true;
        r.numericNote = "Disk Helmholtz expansion uses Bessel modes and quadrature.";
        r.functions.push_back("Helmholtz equation on a disk of radius " + numStr(R));
        r.functions.push_back(sol.description);
        r.functions.push_back(sol.table);
        r.functions.push_back("u(0.4 R, 0.3) = " + numStr(sol.value, 8));
        addStep(r, "step.title.write_the_model",
                Sym("Delta u + k^2 u = f,  u = 0 at r = " + numStr(R)));
        addStep(r, "step.title.write_the_bessel_equation",
                Sym("J_m(j r/R),  (Delta + k^2) phi = (k^2 - (j/R)^2) phi"));
        addStepRaw(r, "step.title.compute_the_fourier_coefficients", nullptr,
                   sol.table);
        addStep(r, "step.title.write_the_series_solution", r.solution,
                "step.note.each_mode_satisfies_the_equation_and_the_boundary_conditions");
        addCheck(r, "check.the_boundary_values_match_the_data",
                 sol.boundary < 2e-2 * (1.0 + std::fabs(sol.value)), "", "",
                 "max |u(R,theta)| = " + numStr(sol.boundary, 3));
        double fscale = 1.0;
        const double fv = evalDisk(source, 0.43 * R, 0.37);
        if (std::isfinite(fv)) fscale += std::fabs(fv);
        addCheck(r, "check.pde_residual",
                 std::isfinite(sol.residual) && sol.residual < 0.05 * fscale,
                 "", "", "sampled disk residual = " + numStr(sol.residual, 3));
        r.value = numEx(sol.value);
        return r;
    }
    if (!std::isfinite(a) || !std::isfinite(b) || a <= 0.0 || b <= 0.0 ||
        !std::isfinite(k)) {
        failCode(r, "bad_arguments");
        return r;
    }
    Ex source;
    if (!parseSeriesProfile(r, req.text("f", "sin(pi*x/a)*sin(pi*y/b)"),
                            "Helmholtz source", source).ok)
        return r;
    source = substitute(source, "a", numEx(a));
    source = substitute(source, "b", numEx(b));
    const std::string unknown = unknownFunction(source);
    if (!unknown.empty()) {
        r.ok = false;
        r.verified = false;
        r.errorCode = "unknown_function";
        r.errorDetail = "unknown function: " + unknown;
        return r;
    }
    RectangleEigenResult sol = rectangleEigenExpansion(source, a, b, nx, ny, k * k, true);
    if (!sol.ok) {
        failCode(r, sol.errorCode);
        if (sol.errorCode == "resonance_not_solvable") r.errorDetail = "k^2 equals a Dirichlet eigenvalue";
        return r;
    }
    r.solution = sol.solution;
    r.normalized = Sym("u_xx + u_yy + k^2 u = f(x,y),  k = " + numStr(k));
    r.closedForm = !sol.decimal;
    if (sol.decimal) r.numericOnly = true;
    r.functions.push_back("double sine series with denominator k^2 - ((m pi/a)^2 + (n pi/b)^2)");
    addStep(r, "step.title.write_the_model",
            Sym("u_xx + u_yy + k^2 u = f(x,y),  u = 0 on the rectangle boundary"));
    addStep(r, "step.title.expand_the_forcing",
            Sym("f(x,y) ~ sum f_mn sin(m pi x/a) sin(n pi y/b)"));
    addStep(r, "step.title.divide_by_the_eigenvalue",
            Sym("u_mn = f_mn / (k^2 - ((m pi/a)^2 + (n pi/b)^2))"));
    addStep(r, "step.title.write_the_series_solution", r.solution,
            "step.note.each_mode_satisfies_the_equation_and_the_boundary_conditions");
    double boundaryErr = 0.0;
    for (double s : {0.0, 0.33, 0.66, 1.0}) {
        boundaryErr = std::max(boundaryErr, std::fabs(evalXY(r.solution, 0.0, s * b)));
        boundaryErr = std::max(boundaryErr, std::fabs(evalXY(r.solution, a, s * b)));
        boundaryErr = std::max(boundaryErr, std::fabs(evalXY(r.solution, s * a, 0.0)));
        boundaryErr = std::max(boundaryErr, std::fabs(evalXY(r.solution, s * a, b)));
    }
    addCheck(r, "check.the_boundary_values_are_exact", boundaryErr < 1e-8, "", "",
             "max boundary value = " + numStr(boundaryErr, 3));
    const double x0 = 0.42 * a, y0 = 0.38 * b;
    const double dx = 1e-3 * a, dy = 1e-3 * b;
    const double u0 = evalXY(r.solution, x0, y0);
    const double uxx = (evalXY(r.solution, x0 + dx, y0) - 2.0 * u0 +
                        evalXY(r.solution, x0 - dx, y0)) / (dx * dx);
    const double uyy = (evalXY(r.solution, x0, y0 + dy) - 2.0 * u0 +
                        evalXY(r.solution, x0, y0 - dy)) / (dy * dy);
    const double fv = evalXY(source, x0, y0);
    const double res = std::fabs(uxx + uyy + k * k * u0 - fv);
    addCheck(r, "check.pde_residual",
             std::isfinite(res) && res < 5e-2 * (1.0 + std::fabs(fv) + std::fabs(u0)),
             "", "", "u_xx + u_yy + k^2 u - f = " + numStr(res, 3));
    r.value = numEx(u0);
    return r;
}

} // namespace ode
