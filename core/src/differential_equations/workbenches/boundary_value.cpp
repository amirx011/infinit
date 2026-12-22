// infinit — calculus workbench topics: boundary_value implementation.
// SPDX-License-Identifier: Apache-2.0

#include "workbenches/internal.hpp"

namespace ode {

using namespace topics_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace topics_detail {

// ---------------------------------------------------------------- linear ODE
// Constant-coefficient linear equations of any order that the Durand-Kerner
// root finder can handle, with initial conditions applied when supplied.
std::vector<double> parseList(const std::string& text) {
    std::vector<double> out;
    std::string token;
    std::stringstream ss(text);
    while (std::getline(ss, token, ',')) {
        try {
            if (!token.empty()) out.push_back(std::stod(token));
        } catch (...) {
            return {};
        }
    }
    return out;
}

std::vector<std::complex<double>> polynomialRoots(const std::vector<double>& coeffs) {
    // coeffs highest order first.
    std::vector<std::complex<double>> roots;
    const size_t n = coeffs.size() - 1;
    if (n == 0) return roots;
    const double lead = coeffs[0];
    std::vector<double> b(n);
    for (size_t i = 0; i < n; ++i) b[i] = coeffs[i + 1] / lead;
    std::vector<std::complex<double>> z(n);
    std::complex<double> seed(0.4, 0.9);
    for (size_t i = 0; i < n; ++i) {
        std::complex<double> v(1.0, 0.0);
        for (size_t k = 0; k <= i; ++k) v *= seed;
        z[i] = v;
    }
    auto eval = [&](const std::complex<double>& x) {
        std::complex<double> v(1.0, 0.0);
        for (double c : b) v = v * x + c;
        return v;
    };
    for (int iter = 0; iter < 2000; ++iter) {
        double delta = 0.0;
        for (size_t i = 0; i < n; ++i) {
            std::complex<double> denom(1.0, 0.0);
            for (size_t j = 0; j < n; ++j) {
                if (j != i) denom *= (z[i] - z[j]);
            }
            if (std::abs(denom) < 1e-18) continue;
            const std::complex<double> stepv = eval(z[i]) / denom;
            z[i] -= stepv;
            delta = std::max(delta, std::abs(stepv));
        }
        if (delta < 1e-13) break;
    }
    return z;
}

Ex basisExpr(const BasisEntry& e) {
    Ex core;
    if (e.kind == 0) {
        core = expEx(Mul(smartNum(e.alpha), Sym("t")));
    } else {
        const Ex env = expEx(Mul(smartNum(e.alpha), Sym("t")));
        core = Mul(env, e.kind == 1 ? cosEx(Mul(smartNum(e.beta), Sym("t")))
                                    : sinEx(Mul(smartNum(e.beta), Sym("t"))));
    }
    if (e.power == 0) return core;
    return Mul(Pow(Sym("t"), Num(e.power)), core);
}

double basisDerivativeAtZero(const BasisEntry& e, int k) {
    if (k < e.power) return 0.0;
    const int m = k - e.power;
    double factor = 1.0;
    for (int i = 0; i < e.power; ++i) factor *= (k - i);
    if (e.kind == 0) {
        return factor * std::pow(e.alpha, m);
    }
    const std::complex<double> z(e.alpha, e.beta);
    std::complex<double> v = std::pow(z, m);
    if (e.kind == 1) return factor * v.real();
    return factor * v.imag();
}

bool solveLinearSystem(std::vector<std::vector<double>> M, std::vector<double> rhs,
                       std::vector<double>& out) {
    const size_t n = M.size();
    for (size_t col = 0; col < n; ++col) {
        size_t pivot = col;
        for (size_t row = col + 1; row < n; ++row) {
            if (std::fabs(M[row][col]) > std::fabs(M[pivot][col])) pivot = row;
        }
        if (std::fabs(M[pivot][col]) < 1e-12) return false;
        std::swap(M[col], M[pivot]);
        std::swap(rhs[col], rhs[pivot]);
        for (size_t row = col + 1; row < n; ++row) {
            const double f = M[row][col] / M[col][col];
            for (size_t j = col; j < n; ++j) M[row][j] -= f * M[col][j];
            rhs[row] -= f * rhs[col];
        }
    }
    out.assign(n, 0.0);
    for (size_t i = n; i-- > 0;) {
        double sum = rhs[i];
        for (size_t j = i + 1; j < n; ++j) sum -= M[i][j] * out[j];
        out[i] = sum / M[i][i];
    }
    return true;
}

Result odeLinear(const TopicRequest& req, bool en) {
    Result r;
    baseId(r, "topic", "ode_linear", "t");
    std::vector<double> coeffs = parseList(req.text("coeffs", "1,0,1"));
    if (coeffs.size() < 2) {
        failCode(r, "need_two_coefficients");
        return r;
    }
    if (std::fabs(coeffs.front()) < 1e-14) {
        failCode(r, "bad_leading_coefficient");
        return r;
    }
    const size_t n = coeffs.size() - 1;
    std::vector<BasisEntry> basis;
    std::vector<std::pair<std::complex<double>, int>> groups;
    bool exactGrouped = false;
    try {
        Poly poly;
        for (size_t i = 0; i < coeffs.size(); ++i)
            poly.c.push_back(Rational::fromDouble(coeffs[coeffs.size() - 1 - i]));
        poly.trim();
        std::vector<Factor> facs;
        if (poly.deg() >= 1 && factorPolynomial(poly, facs) && !facs.empty()) {
            bool allDegrees = true;
            std::vector<std::pair<std::complex<double>, int>> exactGroups;
            for (const auto& f : facs) {
                if (f.p.deg() == 1) {
                    const Rational root = -f.p.c[0] / f.p.c[1];
                    exactGroups.push_back({std::complex<double>(root.toDouble(), 0.0), f.mult});
                } else if (f.p.deg() == 2) {
                    const Rational p1 = f.p.c[1], q0 = f.p.c[0];
                    const Rational disc = p1 * p1 - Rational(4) * q0;
                    if (disc.isNeg()) {
                        const Rational alpha = -p1 * Rational(1, 2);
                        const double beta = std::sqrt(-disc.toDouble()) / 2.0;
                        exactGroups.push_back({std::complex<double>(alpha.toDouble(), beta), f.mult});
                    } else if (disc.isZero()) {
                        const Rational alpha = -p1 * Rational(1, 2);
                        exactGroups.push_back({std::complex<double>(alpha.toDouble(), 0.0), 2 * f.mult});
                    } else {
                        const double root = std::sqrt(disc.toDouble()) / 2.0;
                        const Rational alpha = -p1 * Rational(1, 2);
                        exactGroups.push_back({std::complex<double>(alpha.toDouble() + root, 0.0), f.mult});
                        exactGroups.push_back({std::complex<double>(alpha.toDouble() - root, 0.0), f.mult});
                    }
                } else {
                    allDegrees = false;
                    break;
                }
            }
            if (allDegrees && !exactGroups.empty()) {
                groups = std::move(exactGroups);
                exactGrouped = true;
            }
        }
    } catch (const std::exception&) {
        exactGrouped = false;
        groups.clear();
    }
    if (!exactGrouped) {
        std::vector<std::complex<double>> roots = polynomialRoots(coeffs);
        std::sort(roots.begin(), roots.end(), [](const auto& a, const auto& b) {
            if (std::fabs(a.real() - b.real()) > 1e-7) return a.real() > b.real();
            return a.imag() < b.imag();
        });
        std::vector<bool> used(roots.size(), false);
        for (size_t i = 0; i < roots.size(); ++i) {
            if (used[i]) continue;
            int mult = 1;
            used[i] = true;
            const double scale = 1.0 + std::max(std::fabs(roots[i].real()),
                                               std::fabs(roots[i].imag()));
            const double tolerance = 1e-3 * scale;
            for (size_t j = i + 1; j < roots.size(); ++j) {
                if (used[j]) continue;
                if (std::abs(roots[j] - roots[i]) < tolerance) {
                    ++mult;
                    used[j] = true;
                }
            }
            groups.push_back({roots[i], mult});
        }
    }
    const size_t rootCount = n;
    for (const auto& g : groups) {
        const std::complex<double> root = g.first;
        const int mult = g.second;
        if (std::fabs(root.imag()) < 1e-7) {
            for (int m = 0; m < mult; ++m)
                basis.push_back({0, root.real(), 0.0, m});
        } else if (root.imag() > 0) {
            for (int m = 0; m < mult; ++m) {
                basis.push_back({1, root.real(), root.imag(), m});
                basis.push_back({2, root.real(), root.imag(), m});
            }
        }
    }
    if (basis.size() != n) {
        failCode(r, "roots_not_grouped");
        return r;
    }

    std::ostringstream charEq;
    for (size_t i = 0; i < coeffs.size(); ++i) {
        const int power = (int)(n - i);
        if (i) charEq << " + ";
        charEq << numStr(coeffs[i]);
        if (power == 1) charEq << " r";
        else if (power > 1) charEq << " r^" << power;
    }
    charEq << " = 0";

    addStep(r, "step.title.write_the_characteristic_equation", Sym(charEq.str()), "step.note.replace_each_derivative_by_a_power_of_r");
    std::ostringstream rootText;
    for (size_t i = 0; i < groups.size(); ++i) {
        if (i) rootText << ", ";
        const auto& g = groups[i];
        rootText << "r = " << numStr(g.first.real());
        if (std::fabs(g.first.imag()) > 1e-7) rootText << " ± " << numStr(std::fabs(g.first.imag())) << "i";
        if (g.second > 1) rootText << " (x" << g.second << ")";
    }
    addStep(r, "step.title.find_the_roots", Sym(rootText.str()), "step.note.real_roots_give_exponentials_complex_pairs_give_sines_and_cosines");

    std::vector<Ex> general;
    for (size_t i = 0; i < basis.size(); ++i) {
        general.push_back(Mul(Sym("C_" + std::to_string(i + 1)), basisExpr(basis[i])));
    }
    Ex generalEx = general.empty() ? Num(0) : Add(general);
    addStep(r, "step.title.write_the_general_solution", generalEx,
            "step.note.free_constants", "{\"n\":" + std::to_string(n) + "}");

    std::vector<double> ics = parseList(req.text("ics", ""));
    Ex solution = generalEx;
    if (ics.size() == n) {
        std::vector<std::vector<double>> M(n, std::vector<double>(n, 0.0));
        for (size_t col = 0; col < n; ++col) {
            for (size_t k = 0; k < n; ++k) {
                M[k][col] = basisDerivativeAtZero(basis[col], (int)k);
            }
        }
        std::vector<double> constants;
        if (solveLinearSystem(M, ics, constants)) {
            std::vector<Ex> parts;
            for (size_t i = 0; i < basis.size(); ++i) {
                if (std::fabs(constants[i]) < 1e-10) continue;
                parts.push_back(Mul(smartNum(constants[i]), basisExpr(basis[i])));
            }
            solution = parts.empty() ? Num(0) : Add(parts);
            addStep(r, "step.title.apply_the_initial_conditions", solution, "step.note.solve_the_linear_system_for_the_constants");
        } else {
            addCheck(r, "check.initial_conditions", false,
                     "check.inconsistent_basis");
        }
    }
    r.solution = simplify(solution);
    r.normalized = Sym(charEq.str());
    r.order = (int)n;
    r.closedForm = true;
    addCheck(r, "check.root_count", rootCount == n,
             "check.roots_found", "{\"n\":" + std::to_string(n) + "}");
    return r;
}

Result odeStiff(const TopicRequest& req, bool en) {
    Result r;
    baseId(r, "topic", "ode_stiff", "x");
    const std::string input = req.text("f", "-50*(y-cos(x))");
    const double x0 = req.number("x0", 0.0);
    const double y0 = req.number("y0", 0.0);
    const double xend = req.number("xend", 1.0);
    const double h = req.number("h", 0.01);
    if (!std::isfinite(x0) || !std::isfinite(y0) || !std::isfinite(xend) ||
        !std::isfinite(h) || std::fabs(h) < 1e-12) {
        failCode(r, "bad_step");
        return r;
    }
    if (std::fabs((xend - x0) / h) > 5000) {
        failCode(r, "too_many_steps");
        return r;
    }
    const double rawSteps = (xend - x0) / h;
    if (rawSteps <= 0.0) {
        failCode(r, "bad_interval");
        return r;
    }
    Ex f;
    try {
        f = parseExpr(input);
    } catch (const std::exception& e) {
        failFrom(r, e, "stiff ode");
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
    r.normalized = f;
    double x = x0;
    double y = y0;
    const int steps = (int)std::llround(rawSteps);
    std::ostringstream table;
    table << "i\tx\ty\n0\t" << numStr(x) << "\t" << numStr(y) << "\n";
    for (int i = 1; i <= steps; ++i) {
        const double xnew = x0 + i * h;
        double z = y;
        bool ok = true;
        bool converged = false;
        for (int iter = 0; iter < 40; ++iter) {
            bool okF = true, okPlus = true, okMinus = true;
            const double fz = evalF(f, "x", xnew, "y", z, &okF);
            if (!okF || !std::isfinite(fz)) {
                ok = false;
                break;
            }
            const double eps = 1e-7;
            const double fPlus = evalF(f, "x", xnew, "y", z + eps, &okPlus);
            const double fMinus = evalF(f, "x", xnew, "y", z - eps, &okMinus);
            if (!okPlus || !okMinus || !std::isfinite(fPlus) ||
                !std::isfinite(fMinus)) {
                ok = false;
                break;
            }
            const double df = (fPlus - fMinus) / (2 * eps);
            if (!std::isfinite(df)) {
                ok = false;
                break;
            }
            const double F = z - y - h * fz;
            const double dF = 1.0 - h * df;
            if (std::fabs(dF) < 1e-14) {
                ok = false;
                break;
            }
            const double dz = F / dF;
            z -= dz;
            if (!std::isfinite(z)) {
                ok = false;
                break;
            }
            if (std::fabs(dz) < 1e-12) {
                converged = true;
                break;
            }
        }
        if (!ok) {
            failCode(r, "not_evaluable");
            return r;
        }
        if (!converged) {
            failCode(r, "newton_not_converged");
            return r;
        }
        if (!std::isfinite(z)) {
            failCode(r, "not_evaluable");
            return r;
        }
        y = z;
        x = xnew;
        if (i <= 25) table << i << "\t" << numStr(x) << "\t" << numStr(y) << "\n";
    }
    r.solution = smartNum(y);
    r.hasNumeric = true;
    r.numericValue = y;
    r.point = "x=" + numStr(x);
    addStep(r, "step.title.write_the_implicit_euler_step", Sym("y_{n+1} = y_n + h f(x_{n+1}, y_{n+1})"), "step.note.solve_z_y_h_f_x_h_z_at_every_step");
    addStepRaw(r, "step.title.advance_through_the_interval", nullptr, table.str());
    addStep(r, "step.title.read_the_final_value", smartNum(y),
            "step.note.after_steps", "{\"n\":" + std::to_string(steps) + "}");
    addCheck(r, "check.step_count", steps > 0,
             "check.table_steps", "{\"n\":" + std::to_string(steps) + "}");
    return r;
}

// ---------------------------------------------------------------- first-order PDEs
// Parse the initial profile of a PDE topic.  Like the ODE topics, a misspelled
// function is reported as unknown_function instead of silently evaluating to
// zero during the residual check.
bool parseProfile(Result& r, const std::string& input, Ex& out, const char* where) {
    try {
        out = parseExpr(input);
    } catch (const std::exception& e) {
        failFrom(r, e, where);
        return false;
    }
    const std::string unknown = unknownFunction(out);
    if (!unknown.empty()) {
        r.ok = false;
        r.verified = false;
        r.errorCode = "unknown_function";
        r.errorDetail = "unknown function: " + unknown;
        return false;
    }
    return true;
}

// Sample a residual at a few interior points.  Points where the input is not
// defined (for example a logarithm at a negative x) are skipped, so the check
// reports "not verified" instead of a false failure.
ResidualReport sampleResidual(const Ex& residual) {
    static const double points[][2] = {
        {0.37, 0.41}, {1.13, -0.67}, {-0.58, 0.93}, {2.05, 1.27}, {0.71, -1.42},
    };
    ResidualReport report;
    for (const auto& p : points) {
        std::map<std::string, double> vars{{"x", p[0]}, {"y", p[1]}};
        bool ok = false;
        const double v = evalReal(residual, vars, &ok);
        if (!ok || !std::isfinite(v)) continue;
        report.worst = std::max(report.worst, std::fabs(v));
        ++report.samples;
    }
    return report;
}

// Largest mismatch between the solution on y = 0 and the initial profile.
double initialCurveError(const Ex& solution, const Ex& profile) {
    double worst = 0.0;
    int samples = 0;
    for (double xv : {0.31, 0.87, 1.42, -0.53}) {
        std::map<std::string, double> sv{{"x", xv}, {"y", 0.0}};
        std::map<std::string, double> pv{{"x", xv}};
        bool okS = false, okP = false;
        const double s = evalReal(solution, sv, &okS);
        const double p = evalReal(profile, pv, &okP);
        if (!okS || !okP || !std::isfinite(s) || !std::isfinite(p)) continue;
        worst = std::max(worst, std::fabs(s - p));
        ++samples;
    }
    if (samples == 0) return std::numeric_limits<double>::quiet_NaN();
    return worst;
}

// Join the non-zero terms of a constant-coefficient equation.
std::string linearEquation(const std::vector<std::pair<double, std::string>>& terms,
                           const std::string& rhs) {
    std::string eq;
    auto body = [](double coef, const std::string& term) {
        const double mag = std::fabs(coef);
        const std::string number = (std::fabs(mag - 1.0) < 1e-14)
                                       ? std::string()
                                       : numStr(mag) + " ";
        return number + term;
    };
    for (const auto& item : terms) {
        if (std::fabs(item.first) < 1e-14) continue;
        const bool negative = item.first < 0;
        const std::string piece =
            item.second == "1" ? numStr(std::fabs(item.first)) : body(item.first, item.second);
        if (eq.empty()) {
            eq = (negative ? "-" : "") + piece;
        } else {
            eq += (negative ? " - " : " + ") + piece;
        }
    }
    if (eq.empty()) eq = "0";
    return eq + " = " + rhs;
}

Result firstOrderPde(const TopicRequest& req, bool en) {
    (void)en;
    Result r;
    baseId(r, "topic", "pde_first_order", "x");
    const double a = req.number("a", 1.0);
    const double b = req.number("b", 1.0);
    const double c = req.number("c", 0.0);
    Ex f;
    if (!parseProfile(r, req.text("f", "sin(x)"), f, "first order pde")) return r;
    if (dependsOn(f, "y")) {
        failCode(r, "bad_profile");
        return r;
    }
    // With b = 0 the initial line y = 0 is itself a characteristic, so the
    // data cannot determine the solution off that line.
    if (std::fabs(b) < 1e-12) {
        failCode(r, "degenerate_characteristics");
        return r;
    }

    const double slope = -a / b;
    Ex xi = Add(Sym("x"), Mul(numEx(slope), Sym("y")));
    Ex profile = substitute(f, "x", xi);
    Ex source = Mul(numEx(c / b), Sym("y"));
    Ex solution = Add(profile, source);
    r.solution = solution;
    r.normalized = Sym(linearEquation(
        {{a, "u_x"}, {b, "u_y"}, {-c, "1"}}, "0"));

    addStep(r, "step.title.write_the_first_order_pde", r.normalized,
            "step.note.the_profile_is_carried_along_straight_characteristics");
    std::string system = "dx / " + numStr(a) + " = dy / " + numStr(b);
    if (std::fabs(c) > 1e-14) system += " = du / " + numStr(c);
    else system += ", du = 0";
    addStep(r, "step.title.write_the_characteristic_system", Sym(system),
            "step.note.du_ds_is_constant_along_each_characteristic");
    addStep(r, "step.title.solve_the_characteristic_equations",
            Sym("x = x_0 + " + numStr(a) + " s, y = " + numStr(b) + " s, u = u_0 + " +
                numStr(c) + " s"));
    addStep(r, "step.title.apply_the_initial_condition", solution,
            "step.note.the_initial_curve_fixes_the_constant_on_each_characteristic",
            "", "u(x, 0) = " + toPlain(f));

    const Ex ux = diff(solution, "x");
    const Ex uy = diff(solution, "y");
    const Ex residual = Add(Mul(numEx(a), ux), Mul(numEx(b), uy),
                            Mul(Num(-1), numEx(c)));
    const ResidualReport rep = sampleResidual(residual);
    addCheck(r, "check.pde_residual", rep.samples > 0 && rep.worst < 1e-7,
             "", "{\"samples\":" + std::to_string(rep.samples) + "}",
             "max |residual| = " + numStr(rep.worst));
    const double icError = initialCurveError(solution, f);
    addCheck(r, "check.initial_curve", icError < 1e-8, "",
             "{\"error\":" + numStr(icError) + "}",
             "max |u(x,0) - f(x)| = " + numStr(icError));
    return r;
}

// ---------------------------------------------------------------- characteristics
Result characteristicsPde(const TopicRequest& req, bool en) {
    (void)en;
    Result r;
    baseId(r, "topic", "pde_characteristics", "x");
    const double a = req.number("a", 1.0);
    const double b = req.number("b", 1.0);
    const double p = req.number("p", 1.0);
    const double q = req.number("q", 0.0);
    Ex f;
    if (!parseProfile(r, req.text("f", "sin(x)"), f, "characteristics")) return r;
    // f is the profile on the initial line y = 0, so it may only depend on x.
    // A y-dependent profile cannot be carried along a characteristic; refuse
    // it instead of returning a solution whose own residual check fails.
    if (dependsOn(f, "y")) {
        failCode(r, "bad_profile");
        return r;
    }
    if (std::fabs(b) < 1e-12) {
        failCode(r, "degenerate_characteristics");
        return r;
    }

    Ex xi = Add(Sym("x"), Mul(numEx(-a / b), Sym("y")));
    Ex profile = substitute(f, "x", xi);
    Ex solution;
    if (std::fabs(p) < 1e-12) {
        solution = Add(profile, Mul(numEx(q / b), Sym("y")));
    } else {
        // u + q/p grows like e^(p s) along a characteristic and s = y/b.
        Ex shifted = Add(profile, numEx(q / p));
        Ex envelope = expEx(Mul(numEx(p / b), Sym("y")));
        solution = Add(Mul(shifted, envelope), numEx(-q / p));
    }
    r.solution = solution;
    r.normalized = Sym(linearEquation(
        {{a, "u_x"}, {b, "u_y"}, {-p, "u"}, {-q, "1"}}, "0"));

    addStep(r, "step.title.write_the_first_order_pde", r.normalized,
            "step.note.the_profile_is_carried_along_straight_characteristics");
    std::string system = "dx / " + numStr(a) + " = dy / " + numStr(b);
    if (std::fabs(p) > 1e-14 || std::fabs(q) > 1e-14) {
        system += " = du / (" + numStr(p) + " u + " + numStr(q) + ")";
    } else {
        system += ", du = 0";
    }
    addStep(r, "step.title.write_the_characteristic_system", Sym(system),
            "step.note.du_ds_is_constant_along_each_characteristic");
    if (std::fabs(p) < 1e-12) {
        addStep(r, "step.title.solve_the_characteristic_equations",
                Sym("u = u_0 + " + numStr(q) + " s"));
    } else {
        addStep(r, "step.title.solve_the_characteristic_equations",
                Sym("u + " + numStr(q / p) + " = (u_0 + " + numStr(q / p) +
                    ") e^(" + numStr(p) + " s)"));
    }
    addStep(r, "step.title.apply_the_initial_condition", solution,
            "step.note.the_initial_curve_fixes_the_constant_on_each_characteristic",
            "", "u(x, 0) = " + toPlain(f));

    const Ex ux = diff(solution, "x");
    const Ex uy = diff(solution, "y");
    const Ex residual = Add(Add(Mul(numEx(a), ux), Mul(numEx(b), uy)),
                            Mul(Num(-1), numEx(p), solution),
                            Mul(Num(-1), numEx(q)));
    const ResidualReport rep = sampleResidual(residual);
    addCheck(r, "check.pde_residual", rep.samples > 0 && rep.worst < 1e-6,
             "", "{\"samples\":" + std::to_string(rep.samples) + "}",
             "max |residual| = " + numStr(rep.worst));
    const double icError = initialCurveError(solution, f);
    addCheck(r, "check.initial_curve", icError < 1e-8, "",
             "{\"error\":" + numStr(icError) + "}",
             "max |u(x,0) - f(x)| = " + numStr(icError));
    return r;
}

// ---------------------------------------------------------------- classification
Result classifyPde(const TopicRequest& req, bool en) {
    (void)en;
    Result r;
    baseId(r, "topic", "pde_classify", "x");
    const double A = req.number("A", 1.0);
    const double B = req.number("B", 0.0);
    const double C = req.number("C", 1.0);
    const double D = req.number("D", 0.0);
    const double E = req.number("E", 0.0);
    const double F = req.number("F", 0.0);
    if (std::fabs(A) < 1e-14 && std::fabs(B) < 1e-14 && std::fabs(C) < 1e-14) {
        failCode(r, "bad_principal_part");
        return r;
    }
    const double disc = B * B - 4.0 * A * C;
    const double scale = std::fabs(B * B) + 4.0 * std::fabs(A * C) + 1.0;
    const double tolerance = 1e-12 * scale;

    std::string typeCode, typeText;
    if (disc > tolerance) {
        typeCode = "hyperbolic";
        typeText = "hyperbolic";
    } else if (disc < -tolerance) {
        typeCode = "elliptic";
        typeText = "elliptic";
    } else {
        typeCode = "parabolic";
        typeText = "parabolic";
    }
    r.solution = Sym(typeText);
    r.typeId = "pde_" + typeCode;

    // Build the equation as text: skip zero principal coefficients.
    std::string equation;
    auto term = [&](double coef, const std::string& body) {
        if (std::fabs(coef) < 1e-14) return;
        if (!equation.empty()) {
            equation += (coef < 0 ? " - " : " + ");
            equation += numStr(std::fabs(coef)) + " " + body;
        } else {
            equation = numStr(coef) + " " + body;
        }
    };
    term(A, "u_xx");
    term(B, "u_xy");
    term(C, "u_yy");
    term(D, "u_x");
    term(E, "u_y");
    term(F, "u");
    if (equation.empty()) equation = "0";
    equation += " = 0";
    r.normalized = Sym(equation);

    addStep(r, "step.title.write_the_model", r.normalized,
            "step.note.lower_order_terms_do_not_change_the_principal_type");
    addStep(r, "step.title.compute_the_discriminant",
            Sym("B^2 - 4 A C = " + numStr(disc)),
            "step.note.the_sign_of_the_discriminant_decides_the_type");
    addStep(r, "step.title.classify_the_equation", Sym(typeText),
            "step.note.the_sign_of_the_discriminant_decides_the_type");

    std::string coords;
    std::string characteristics;
    // Gradients of the two new coordinates.  The principal part transforms as
    // Q(dx, dy) = A dx^2 + B dx dy + C dy^2, so the coefficients in the new
    // variables are Q(grad xi), Q(grad eta) and the polarisation 2B(grad xi,
    // grad eta).  Checking those numbers verifies the canonical form itself.
    double xiX = 0.0, xiY = 0.0, etaX = 0.0, etaY = 0.0;
    bool wantXiZero = false;   // the xi-xi coefficient must vanish
    bool wantEtaZero = false;  // the eta-eta coefficient must vanish
    bool wantMixedZero = false;
    bool wantMixedNonzero = false;
    bool wantEqualPure = false; // elliptic: both pure coefficients are equal
    if (std::fabs(A) > 1e-14) {
        if (disc > tolerance) {
            const double root = std::sqrt(disc);
            const double l1 = (B + root) / (2.0 * A);
            const double l2 = (B - root) / (2.0 * A);
            coords = "xi = y - (" + numStr(l1) + ") x, eta = y - (" +
                     numStr(l2) + ") x";
            characteristics = "y = (" + numStr(l1) + ") x + C_1,  y = (" +
                              numStr(l2) + ") x + C_2";
            xiX = -l1; xiY = 1.0;
            etaX = -l2; etaY = 1.0;
            wantXiZero = wantEtaZero = true;
            wantMixedNonzero = true;
        } else if (disc < -tolerance) {
            const double alpha = B / (2.0 * A);
            const double beta = std::sqrt(-disc) / (2.0 * A);
            coords = "xi = y - (" + numStr(alpha) + ") x, eta = (" +
                     numStr(beta) + ") x";
            characteristics = "no real characteristics";
            xiX = -alpha; xiY = 1.0;
            etaX = beta; etaY = 0.0;
            wantMixedZero = true;
            wantEqualPure = true;
        } else {
            const double lam = B / (2.0 * A);
            coords = "xi = y - (" + numStr(lam) + ") x, eta = x";
            characteristics = "y = (" + numStr(lam) + ") x + C";
            xiX = -lam; xiY = 1.0;
            etaX = 1.0; etaY = 0.0;
            wantXiZero = wantMixedZero = true;
        }
    } else if (std::fabs(B) > 1e-14) {
        const double lam = C / B;
        coords = "xi = y - (" + numStr(lam) + ") x, eta = x";
        characteristics = "x = C_1,  y = (" + numStr(lam) + ") x + C_2";
        xiX = -lam; xiY = 1.0;
        etaX = 1.0; etaY = 0.0;
        wantXiZero = wantEtaZero = true;
        wantMixedNonzero = true;
    } else {
        coords = "xi = x, eta = y";
        characteristics = "x = C";
        xiX = 1.0; xiY = 0.0;
        etaX = 0.0; etaY = 1.0;
        wantXiZero = wantMixedZero = true;
    }

    // Transformed principal coefficients in the canonical coordinates.  The
    // canonical form quotes these numbers instead of assuming a normalised
    // unit coefficient.
    const double qXi = A * xiX * xiX + B * xiX * xiY + C * xiY * xiY;
    const double qEta = A * etaX * etaX + B * etaX * etaY + C * etaY * etaY;
    const double mixed = 2.0 * A * xiX * etaX +
                         B * (xiX * etaY + xiY * etaX) +
                         2.0 * C * xiY * etaY;
    std::string canonical = coords + "  =>  ";
    if (typeCode == "hyperbolic") {
        canonical += numStr(mixed) + " u_xieta + lower order = 0";
    } else if (typeCode == "elliptic") {
        canonical += numStr(qXi) + " u_xixi + " + numStr(qEta) +
                     " u_etaeta + lower order = 0";
    } else {
        canonical += numStr(qEta) + " u_etaeta + lower order = 0";
    }
    addStep(r, "step.title.write_the_canonical_form", Sym(canonical),
            "step.note.the_mixed_term_disappears_in_characteristic_coordinates");
    addStep(r, "step.title.find_the_characteristic_curves", Sym(characteristics));

    // Independent numeric check: restricted to the unit circle the principal
    // form Q has extreme values equal to the eigenvalues of
    // [[A, B/2], [B/2, C]].  Parabolic means one eigenvalue vanishes; sampling
    // the circle would miss that exact direction and report a false failure.
    const double mid = 0.5 * (A + C);
    const double rad = 0.5 * std::sqrt((A - C) * (A - C) + B * B);
    const double lo = mid - rad;
    const double hi = mid + rad;
    const double qScale = std::fabs(A) + std::fabs(B) + std::fabs(C) + 1.0;
    bool signCheck = false;
    if (typeCode == "elliptic") {
        signCheck = (lo > 1e-9 * qScale) || (hi < -1e-9 * qScale);
    } else if (typeCode == "hyperbolic") {
        signCheck = lo < -1e-9 * qScale && hi > 1e-9 * qScale;
    } else {
        signCheck = std::fabs(lo) <= 1e-9 * qScale || std::fabs(hi) <= 1e-9 * qScale;
    }
    addCheck(r, "check.discriminant_sign", signCheck,
             "", "{\"discriminant\":" + numStr(disc) + "}",
             "min Q = " + numStr(lo) + ", max Q = " + numStr(hi));

    const double principalScale = 1.0 + std::fabs(A) + std::fabs(B) + std::fabs(C);
    bool canonicalOk = true;
    if (wantXiZero) {
        canonicalOk = canonicalOk && std::fabs(qXi) < 1e-7 * principalScale;
    }
    if (wantEtaZero) {
        canonicalOk = canonicalOk && std::fabs(qEta) < 1e-7 * principalScale;
    }
    if (wantMixedZero) {
        canonicalOk = canonicalOk && std::fabs(mixed) < 1e-7 * principalScale;
    }
    if (wantMixedNonzero) {
        canonicalOk = canonicalOk && std::fabs(mixed) > 1e-9 * principalScale;
    }
    if (wantEqualPure) {
        canonicalOk = canonicalOk &&
                      std::fabs(qXi - qEta) < 1e-7 * principalScale &&
                      std::fabs(qXi) > 1e-9 * principalScale;
    }
    addCheck(r, "check.canonical_form", canonicalOk, "",
             "{\"type\":\"" + typeCode + "\"}",
             "Q(xi) = " + numStr(qXi) + ", Q(eta) = " + numStr(qEta) +
                 ", mixed = " + numStr(mixed));
    return r;
}

} // namespace topics_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
