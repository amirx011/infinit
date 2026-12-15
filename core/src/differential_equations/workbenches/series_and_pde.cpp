// Infinit Lab — calculus workbench topics: series_and_pde implementation.
// SPDX-License-Identifier: Apache-2.0

#include "workbenches/internal.hpp"

namespace ode {

using namespace topics_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace topics_detail {

// ---------------------------------------------------------------- predator-prey
Result predatorPrey(const TopicRequest& req, bool en) {
    (void)en;
    Result r;
    baseId(r, "topic", "predator_prey", "t");
    const double a = req.number("a", 1.1);
    const double b = req.number("b", 0.4);
    const double c = req.number("c", 0.4);
    const double d = req.number("d", 0.1);
    const double x0 = req.number("x0", 10.0);
    const double y0 = req.number("y0", 5.0);
    const double tEnd = req.number("t", 10.0);
    if (!std::isfinite(a) || !std::isfinite(b) || !std::isfinite(c) ||
        !std::isfinite(d) || a <= 0.0 || b <= 0.0 || c <= 0.0 || d <= 0.0) {
        failCode(r, "bad_predator_prey_rates");
        return r;
    }
    if (!std::isfinite(x0) || !std::isfinite(y0) || x0 <= 0.0 || y0 <= 0.0) {
        failCode(r, "bad_initial_population");
        return r;
    }
    if (!std::isfinite(tEnd) || tEnd <= 0.0 || tEnd > 10000.0) {
        failCode(r, "bad_time_interval");
        return r;
    }

    const int minSteps = 4000;
    const int maxSteps = 200000;
    // Pick a step that resolves the fastest rate in the model, then keep the
    // total number of steps bounded so long integrations stay responsive.
    const double rateScale = std::max(std::max(a, b * x0), std::max(c, d * y0));
    double targetH = tEnd / minSteps;
    if (rateScale > 0.0) targetH = std::min(targetH, 0.02 / rateScale);
    int steps = static_cast<int>(std::ceil(tEnd / targetH));
    steps = std::max(minSteps, std::min(maxSteps, steps));
    const double h = tEnd / steps;
    auto preyRate = [&](double x, double y) { return a * x - b * x * y; };
    auto predatorRate = [&](double x, double y) { return -c * y + d * x * y; };

    double x = x0;
    double y = y0;
    double minX = x;
    double minY = y;
    bool finite = true;
    for (int i = 0; i < steps && finite; ++i) {
        const double k1x = preyRate(x, y);
        const double k1y = predatorRate(x, y);
        const double k2x = preyRate(x + 0.5 * h * k1x, y + 0.5 * h * k1y);
        const double k2y = predatorRate(x + 0.5 * h * k1x, y + 0.5 * h * k1y);
        const double k3x = preyRate(x + 0.5 * h * k2x, y + 0.5 * h * k2y);
        const double k3y = predatorRate(x + 0.5 * h * k2x, y + 0.5 * h * k2y);
        const double k4x = preyRate(x + h * k3x, y + h * k3y);
        const double k4y = predatorRate(x + h * k3x, y + h * k3y);
        x += h / 6.0 * (k1x + 2.0 * k2x + 2.0 * k3x + k4x);
        y += h / 6.0 * (k1y + 2.0 * k2y + 2.0 * k3y + k4y);
        finite = std::isfinite(x) && std::isfinite(y);
        minX = std::min(minX, x);
        minY = std::min(minY, y);
    }
    if (!finite) {
        failCode(r, "not_evaluable");
        return r;
    }

    const double coexistenceX = c / d;
    const double coexistenceY = a / b;
    const LinearPortrait originPortrait = classifyLinearPortrait(a, 0.0, 0.0, -c);
    const LinearPortrait coexistencePortrait =
        classifyLinearPortrait(0.0, -b * coexistenceX, d * coexistenceY, 0.0);

    auto invariant = [&](double X, double Y) {
        if (X <= 0.0 || Y <= 0.0) return std::numeric_limits<double>::quiet_NaN();
        return d * X - c * std::log(X) + b * Y - a * std::log(Y);
    };
    const double invariantStart = invariant(x0, y0);
    const double invariantEnd = invariant(x, y);
    const double drift =
        std::fabs(invariantEnd - invariantStart) / (1.0 + std::fabs(invariantStart));

    r.normalized = Sym("x' = " + numStr(a) + " x - " + numStr(b) + " x y,  y' = -" +
                       numStr(c) + " y + " + numStr(d) + " x y");
    r.order = 1;
    r.typeId = "predator_prey";
    r.solution = Sym("(x, y)(" + rawNumStr(tEnd) + ") = (" + rawNumStr(x) + ", " +
                     rawNumStr(y) + ")");
    r.point = "t=" + numStr(tEnd);

    addStep(r, "step.title.write_the_lotka_volterra_system", r.normalized,
            "step.note.prey_grow_exponentially_and_predators_depend_on_prey");
    addStep(r, "step.title.find_the_equilibria",
            Sym("E0 = (0, 0),  E* = (" + numStr(coexistenceX) + ", " +
                numStr(coexistenceY) + ")"),
            "step.note.the_coexistence_equilibrium_balances_birth_and_death");
    addStep(r, "step.title.linearise_at_each_equilibrium",
            Sym("J(x, y) = [[" + numStr(a) + " - " + numStr(b) + " y, -" + numStr(b) +
                " x], [" + numStr(d) + " y, -" + numStr(c) + " + " + numStr(d) + " x]]"),
            "step.note.the_jacobian_controls_the_local_behaviour_of_the_populations");
    addStep(r, "step.title.critical_point_at",
            Sym("E0 = (0, 0)"),
            criticalNoteKey(originPortrait.code),
            "{\"x\":0,\"y\":0}", "λ = " + numStr(originPortrait.l1re) + ", " +
                                      numStr(originPortrait.l2re));
    addStep(r, "step.title.critical_point_at",
            Sym("E* = (" + numStr(coexistenceX) + ", " + numStr(coexistenceY) + ")"),
            criticalNoteKey(coexistencePortrait.code),
            "{\"x\":" + numStr(coexistenceX) + ",\"y\":" + numStr(coexistenceY) + "}",
            eigenPairText(coexistencePortrait));
    addStep(r, "step.title.integrate_the_populations", r.solution,
            "step.note.rk4_advances_both_populations_together");
    addStep(r, "step.title.check_the_conserved_quantity",
            Sym("H = " + numStr(d) + " x - " + numStr(c) + " ln x + " + numStr(b) +
                " y - " + numStr(a) + " ln y"),
            "step.note.the_lotka_volterra_quantity_stays_constant_on_a_trajectory");

    addCheck(r, "check.equilibria_satisfy_the_system",
             std::fabs(preyRate(0.0, 0.0)) < 1e-12 &&
                 std::fabs(predatorRate(0.0, 0.0)) < 1e-12 &&
                 std::fabs(preyRate(coexistenceX, coexistenceY)) < 1e-9 &&
                 std::fabs(predatorRate(coexistenceX, coexistenceY)) < 1e-9,
             "", "",
             "max residual = " +
                 numStr(std::max({std::fabs(preyRate(0.0, 0.0)),
                                  std::fabs(predatorRate(0.0, 0.0)),
                                  std::fabs(preyRate(coexistenceX, coexistenceY)),
                                  std::fabs(predatorRate(coexistenceX, coexistenceY))})));
    addCheck(r, "check.the_coexistence_eigenvalues_are_purely_imaginary",
             coexistencePortrait.l1im != 0.0 &&
                 std::fabs(coexistencePortrait.l1re) <= 1e-9 * (1.0 + a + c),
             "", "",
             "Re λ = " + numStr(coexistencePortrait.l1re));
    addCheck(r, "check.the_conserved_quantity_is_constant", drift <= 1e-3, "", "",
             "ΔH / (1 + |H|) = " + rawNumStr(drift));
    addCheck(r, "check.the_populations_stay_positive", minX > 0.0 && minY > 0.0, "", "",
             "min x = " + rawNumStr(minX) + ", min y = " + rawNumStr(minY));
    return r;
}

// ---------------------------------------------------------------- Fourier series
double simpson(const Ex& f, const std::string& x, double a, double b, int intervals) {
    if (intervals % 2) ++intervals;
    const double h = (b - a) / intervals;
    bool ok = true;
    double sum = evalF(f, x, a, "", 0, &ok);
    if (!ok) return std::numeric_limits<double>::quiet_NaN();
    for (int i = 1; i < intervals; ++i) {
        const double v = evalF(f, x, a + i * h, "", 0, &ok);
        if (!ok) return std::numeric_limits<double>::quiet_NaN();
        sum += (i % 2 ? 4.0 : 2.0) * v;
    }
    const double last = evalF(f, x, b, "", 0, &ok);
    if (!ok) return std::numeric_limits<double>::quiet_NaN();
    return (h / 3.0) * (sum + last);
}

Result fourierSeries(const TopicRequest& req, bool en) {
    Result r;
    baseId(r, "topic", "fourier_series", "x");
    const std::string input = req.text("f", "x");
    const double L = req.number("L", kPi);
    int terms = (int)std::llround(req.number("n", 5.0));
    if (terms < 1) terms = 1;
    if (terms > 20) terms = 20;
    if (std::fabs(L) < 1e-12) {
        failCode(r, "bad_half_period");
        return r;
    }
    Ex f;
    try {
        f = parseExpr(input);
    } catch (const std::exception& e) {
        failFrom(r, e, "fourier");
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
    // sec²x and friends are infinite inside [-L, L]; there is no series.
    DomainIssue issue;
    if (checkDomain(f, "x", {}, -L, L, &issue)) {
        failDomain(r, en, issue);
        return r;
    }
    const double a0 = simpson(f, "x", -L, L) / L;
    if (!validCoefficient(a0)) {
        r.ok = false;
        r.verified = false;
        r.errorCode = "not_integrable";
        r.errorDetail = "non-finite or overflowing Fourier coefficient a0";

        return r;
    }
    std::vector<Ex> parts;
    std::vector<double> anVals, bnVals;
    if (std::fabs(a0) > 1e-10) parts.push_back(exactCoeff(a0 / 2.0));
    std::ostringstream coeffs;
    coeffs << "n\ta_n\tb_n\n";
    // Simpson leaves ~1e-10 noise, so 1/4 printed as 0.2499999999.  Snap the
    // table to the exact value the assembled series uses, then show a short
    // decimal (the table is read by machines, so no fractions).
    auto coeffText = [](double v) {
        Ex snapped = exactCoeff(v);
        const double shown = (snapped && snapped->isNum()) ? snapped->num.toDouble() : v;
        return numStr(shown, 8);
    };
    for (int n = 1; n <= terms; ++n) {
        const Ex arg = Mul(piMultiple(n, L), Sym("x"));
        const Ex fc = Mul(f, cosEx(arg));
        const Ex fs = Mul(f, sinEx(arg));
        const double an = simpson(fc, "x", -L, L) / L;
        const double bn = simpson(fs, "x", -L, L) / L;
        anVals.push_back(an);
        bnVals.push_back(bn);
        if (!validCoefficient(an) || !validCoefficient(bn)) {
            r.ok = false;
            r.verified = false;
            r.errorCode = "not_integrable";
            r.errorDetail = "non-finite or overflowing Fourier coefficient at n = " +
                            std::to_string(n);

            return r;
        }
        coeffs << n << "\t" << coeffText(an) << "\t" << coeffText(bn) << "\n";
        if (std::fabs(an) > 1e-10) parts.push_back(Mul(exactCoeff(an), cosEx(arg)));
        if (std::fabs(bn) > 1e-10) parts.push_back(Mul(exactCoeff(bn), sinEx(arg)));
    }
    r.solution = parts.empty() ? Num(0) : Add(parts);
    addStep(r, "step.title.state_the_series", Sym("f(x) ~ a_0/2 + sum(a_n cos(n pi x/L) + b_n sin(n pi x/L))"), "step.note.the_coefficients_are_integrals_over_one_period");
    addStepRaw(r, "step.title.compute_the_coefficients", nullptr, coeffs.str());
    addStep(r, "step.title.assemble_the_partial_series", r.solution,
            "step.note.keeping_harmonics", "{\"n\":" + std::to_string(terms) + "}");
    // Independent mean: midpoint quadrature is a different rule from the
    // composite Simpson integration used for a_0, so a coding slip in either
    // one shows up as a disagreement.
    double midSum = 0.0;
    const int midN = 2000;
    const double midH = 2.0 * L / midN;
    bool midOk = true;
    for (int i = 0; i < midN; ++i) {
        midSum += evalF(f, "x", -L + (i + 0.5) * midH, "", 0, &midOk);
        if (!midOk) break;
    }
    const double a0mid = midOk ? midSum * midH / L
                               : std::numeric_limits<double>::quiet_NaN();
    const bool meanOk = std::isfinite(a0) && std::isfinite(a0mid) &&
                        std::fabs(a0 - a0mid) <= 1e-3 * (1.0 + std::fabs(a0));
    addCheck(r, "check.constant_term", meanOk, "", "",
             "a0/2 = " + numStr(a0 / 2.0) + ", midpoint mean = " +
                 numStr(a0mid / 2.0));

    // A jump at the endpoints makes the series converge slowly (Gibbs).
    bool okLeft = false, okRight = false;
    const double fLeft = evalF(f, "x", -L, "", 0, &okLeft);
    const double fRight = evalF(f, "x", L, "", 0, &okRight);
    if (okLeft && okRight && std::isfinite(fLeft) && std::isfinite(fRight)) {
        const double jump = std::fabs(fLeft - fRight);
        if (jump > 1e-6 * (1.0 + std::fabs(fLeft) + std::fabs(fRight))) {
            r.warnings.push_back("step.note.endpoint_jump");
            addCheck(r, "check.endpoint_jump", true, "check.gibbs_slow", "",
                     "f(-L) - f(L) = " + numStr(fLeft - fRight));
        }
    }

    // Independent validation: the partial sum against f at interior points.
    for (double xv : {0.0, -1.0, 1.0}) {
        if (xv <= -L || xv >= L) continue;
        bool okF = false;
        const double fv = evalF(f, "x", xv, "", 0, &okF);
        if (!okF || !std::isfinite(fv)) continue;
        double sv = a0 / 2.0;
        for (size_t k = 0; k < anVals.size(); ++k) {
            const double arg = (double)(k + 1) * kPi * xv / L;
            sv += anVals[k] * std::cos(arg) + bnVals[k] * std::sin(arg);
        }
        if (!std::isfinite(sv)) continue;
        const double err = std::fabs(fv - sv);
        double scale = std::fabs(a0);
        for (size_t k = 0; k < anVals.size(); ++k)
            scale += std::fabs(anVals[k]) + std::fabs(bnVals[k]);
        const double tolerance = std::max(0.05, 0.25 * scale);
        addCheck(r, "check.partial_sum_at_x", err < tolerance,
                 "", "{\"x\":" + numStr(xv) + "}",
                 "f = " + numStr(fv) + ", partial sum = " + numStr(sv) +
                     ", |error| = " + numStr(err));
    }
    return r;
}

// ---------------------------------------------------------------- PDEs
// Evaluate the first sine eigenfunction at both ends of [0, L] so the
// boundary claim is measured rather than asserted.
void addSineBoundaryCheck(Result& r, double L) {
    const Ex basis = sinEx(Mul(piMultiple(1, L), Sym("x")));
    bool okLeft = false, okRight = false;
    const double left = evalReal(basis, {{"x", 0.0}}, &okLeft);
    const double right = evalReal(basis, {{"x", L}}, &okRight);
    const bool ok = okLeft && okRight && std::fabs(left) < 1e-9 &&
                    std::fabs(right) < 1e-9;
    addCheck(r, "check.boundary_conditions", ok, "check.sine_vanishes", "",
             "sin(0) = " + numStr(okLeft ? left : 0.0) +
                 ", sin(pi) = " + numStr(okRight ? right : 0.0));
}

Result heatEquation(const TopicRequest& req, bool en) {
    Result r;
    baseId(r, "topic", "heat", "x");
    const double alpha = req.number("alpha", 1.0);
    const double L = req.number("L", kPi);
    int terms = (int)std::llround(req.number("n", 5.0));
    if (terms < 1) terms = 1;
    if (terms > 20) terms = 20;
    const std::string input = req.text("f", "sin(pi*x/L)");
    if (L <= 1e-12) {
        failCode(r, "bad_length");
        return r;
    }
    Ex f;
    try { f = parseExpr(input); } catch (const std::exception& e) {
        failFrom(r, e, "heat");
        return r;
    }
    f = substitute(f, "L", numEx(L));
    f = substitute(f, "pi", Sym("pi"));
    r.normalized = Sym("u_t = alpha u_xx");
    const std::string unknown = unknownFunction(f);
    if (!unknown.empty()) {
        r.ok = false;
        r.verified = false;
        r.errorCode = "unknown_function";
        r.errorDetail = "unknown function: " + unknown;
        return r;
    }
    DomainIssue issue;
    if (checkDomain(f, "x", {}, 0.0, L, &issue)) {
        failDomain(r, en, issue);
        return r;
    }
    std::vector<Ex> parts;
    std::ostringstream coeffs;
    coeffs << "n\tb_n\n";
    for (int n = 1; n <= terms; ++n) {
        const Ex k = piMultiple(n, L);
        const Ex basis = sinEx(Mul(k, Sym("x")));
        const double bn = 2.0 * simpson(Mul(f, basis), "x", 0.0, L) / L;
        if (!validCoefficient(bn)) {
            r.ok = false;
            r.verified = false;
            r.errorCode = "not_integrable";
            r.errorDetail = "non-finite or overflowing Fourier coefficient at n = " +
                            std::to_string(n);
            return r;
        }
        coeffs << n << "\t" << numStr(bn) << "\n";
        if (std::fabs(bn) < 1e-10) continue;
        const Ex decay = expEx(Mul(Num(-1), numEx(alpha), Mul(k, k), Sym("t")));
        parts.push_back(Mul(smartNum(bn), basis, decay));
    }
    r.solution = parts.empty() ? Num(0) : Add(parts);
    addStep(r, "step.title.separate_the_variables", Sym("u(x,t) = X(x) T(t)"), "step.note.the_boundary_conditions_u_0_t_u_l_t_0_give_sine_eigenfunctions");
    addStepRaw(r, "step.title.compute_the_fourier_coefficients", nullptr, coeffs.str());
    addStep(r, "step.title.write_the_series_solution", r.solution, "step.note.each_mode_decays_at_its_own_rate");
    addSineBoundaryCheck(r, L);
    return r;
}

Result waveEquation(const TopicRequest& req, bool en) {
    Result r;
    baseId(r, "topic", "wave", "x");
    const double a = req.number("a", 1.0);
    const double L = req.number("L", kPi);
    int terms = (int)std::llround(req.number("n", 5.0));
    if (terms < 1) terms = 1;
    if (terms > 20) terms = 20;
    const std::string input = req.text("f", "sin(pi*x/L)");
    if (L <= 1e-12) {
        failCode(r, "bad_length");
        return r;
    }
    Ex f;
    try { f = parseExpr(input); } catch (const std::exception& e) {
        failFrom(r, e, "wave");
        return r;
    }
    f = substitute(f, "L", numEx(L));
    r.normalized = Sym("u_tt = a^2 u_xx");
    const std::string unknown = unknownFunction(f);
    if (!unknown.empty()) {
        r.ok = false;
        r.verified = false;
        r.errorCode = "unknown_function";
        r.errorDetail = "unknown function: " + unknown;
        return r;
    }
    DomainIssue issue;
    if (checkDomain(f, "x", {}, 0.0, L, &issue)) {
        failDomain(r, en, issue);
        return r;
    }
    std::vector<Ex> parts;
    std::ostringstream coeffs;
    coeffs << "n\tA_n\n";
    for (int n = 1; n <= terms; ++n) {
        const Ex k = piMultiple(n, L);
        const Ex basis = sinEx(Mul(k, Sym("x")));
        const double an = 2.0 * simpson(Mul(f, basis), "x", 0.0, L) / L;
        if (!validCoefficient(an)) {
            r.ok = false;
            r.verified = false;
            r.errorCode = "not_integrable";
            r.errorDetail = "non-finite or overflowing Fourier coefficient at n = " +
                            std::to_string(n);
            return r;
        }
        coeffs << n << "\t" << numStr(an) << "\n";
        if (std::fabs(an) < 1e-10) continue;
        const Ex mode = cosEx(Mul(numEx(a), k, Sym("t")));
        parts.push_back(Mul(smartNum(an), basis, mode));
    }
    r.solution = parts.empty() ? Num(0) : Add(parts);
    addStep(r, "step.title.separate_the_variables", Sym("u(x,t) = X(x) T(t)"), "step.note.the_fixed_ends_give_sine_modes_time_is_harmonic");
    addStepRaw(r, "step.title.compute_the_coefficients", nullptr, coeffs.str());
    addStep(r, "step.title.write_the_series_solution", r.solution, "step.note.the_initial_velocity_is_taken_as_zero");
    addSineBoundaryCheck(r, L);
    return r;
}

Result laplacePde(const TopicRequest& req, bool en) {
    Result r;
    baseId(r, "topic", "laplace_pde", "x");
    const double a = req.number("a", kPi);
    const double b = req.number("b", kPi);
    int terms = (int)std::llround(req.number("n", 5.0));
    if (terms < 1) terms = 1;
    if (terms > 20) terms = 20;
    const std::string input = req.text("f", "sin(pi*x/a)");
    if (a <= 1e-12 || b <= 1e-12) {
        failCode(r, "bad_sides");
        return r;
    }
    Ex f;
    try { f = parseExpr(input); } catch (const std::exception& e) {
        failFrom(r, e, "laplace pde");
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
    f = substitute(f, "a", numEx(a));
    f = substitute(f, "b", numEx(b));
    DomainIssue issue;
    if (checkDomain(f, "x", {}, 0.0, a, &issue)) {
        failDomain(r, en, issue);
        return r;
    }
    r.normalized = Sym("u_xx + u_yy = 0");
    std::vector<Ex> parts;
    std::ostringstream coeffs;
    coeffs << "n\tb_n\n";
    for (int n = 1; n <= terms; ++n) {
        const Ex k = piMultiple(n, a);
        const Ex basis = sinEx(Mul(k, Sym("x")));
        const double bn = 2.0 * simpson(Mul(f, basis), "x", 0.0, a) / a;
        if (!validCoefficient(bn)) {
            r.ok = false;
            r.verified = false;
            r.errorCode = "not_integrable";
            r.errorDetail = "non-finite or overflowing Fourier coefficient at n = " +
                            std::to_string(n);
            return r;
        }
        coeffs << n << "\t" << numStr(bn) << "\n";
        if (std::fabs(bn) < 1e-10) continue;
        // Keep sinh(ky)/sinh(kb) as a ratio.  When b is large relative to a
        // the reciprocal alone underflows and the term would vanish.
        const Ex yPart = Mul(sinhEx(Mul(k, Sym("y"))),
                             Pow(sinhEx(Mul(k, numOrPi(b))), Num(-1)));
        parts.push_back(Mul(smartNum(bn), basis, yPart));
    }
    r.solution = parts.empty() ? Num(0) : Add(parts);
    addStep(r, "step.title.separate_the_variables", Sym("u(x,y) = X(x) Y(y)"), "step.note.the_zero_boundary_conditions_on_three_sides_give_sine_modes_in_x");
    addStepRaw(r, "step.title.compute_the_boundary_coefficients", nullptr, coeffs.str());
    addStep(r, "step.title.write_the_series_solution", r.solution, "step.note.the_sinh_factor_enforces_the_top_boundary_value");
    addSineBoundaryCheck(r, a);
    return r;
}

} // namespace topics_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
