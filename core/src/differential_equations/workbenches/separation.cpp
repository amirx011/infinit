// infinit — calculus workbench topics: separation implementation.
// SPDX-License-Identifier: Apache-2.0

#include "workbenches/internal.hpp"

namespace ode {

using namespace topics_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace topics_detail {

// ---------------------------------------------------------------- separation
Result separationPde(const TopicRequest& req, bool en) {
    (void)en;
    Result r;
    baseId(r, "topic", "pde_separation", "x");
    const double A = req.number("A", 1.0);
    const double C = req.number("C", 1.0);
    const double L = req.number("L", kPi);
    int modes = (int)std::llround(req.number("n", 1.0));
    if (modes < 1) modes = 1;
    if (modes > 4) modes = 4;
    if (std::fabs(A) < 1e-12 || std::fabs(C) < 1e-12) {
        failCode(r, "bad_principal_part");
        return r;
    }
    if (!std::isfinite(L) || L <= 1e-12) {
        failCode(r, "bad_length");
        return r;
    }
    const double ratio = A / C;
    const bool hyperbolicInY = ratio > 0.0;
    const double freq = std::sqrt(std::fabs(ratio));
    // Keep sqrt(|A/C|) exact.  Rounding it to a six-digit rational would make
    // the printed solution fail its own residual check.
    const Rational ratioRat = Rational::fromDouble(std::fabs(ratio), 1000000);
    const Ex freqEx = Pow(Num(ratioRat), Num(Rational(1, 2)));
    r.normalized = Sym(linearEquation({{A, "u_xx"}, {C, "u_yy"}}, "0"));

    addStep(r, "step.title.separate_the_variables", Sym("u(x,y) = X(x) Y(y)"),
            "step.note.separation_turns_one_pde_into_two_odes");
    addStep(r, "step.title.apply_the_boundary_conditions",
            Sym("X(0) = X(L) = 0  =>  lambda_n = " + numStr(A) +
                " (n pi / " + numStr(L) + ")^2,  X_n = sin(n pi x / L)"),
            "step.note.zero_end_values_allow_only_sine_eigenfunctions");
    std::string yForm;
    if (hyperbolicInY) {
        yForm = "Y_n = A_n sinh(" + toPretty(freqEx) +
                " n pi y / L) + B_n cosh(" + toPretty(freqEx) + " n pi y / L)";
    } else {
        yForm = "Y_n = A_n cos(" + toPretty(freqEx) +
                " n pi y / L) + B_n sin(" + toPretty(freqEx) + " n pi y / L)";
    }
    addStep(r, "step.title.solve_the_second_factor", Sym(yForm),
            "step.note.the_sign_of_a_over_c_decides_sinh_or_sine_in_y");

    std::vector<Ex> terms;
    std::ostringstream table;
    table << "n\tlambda_n\tk_n\n";
    for (int n = 1; n <= modes; ++n) {
        const Ex kn = piMultiple(n, L);
        const Ex xPart = sinEx(Mul(kn, Sym("x")));
        const Ex scaled = Mul(freqEx, kn, Sym("y"));
        Ex yPart;
        if (hyperbolicInY) {
            yPart = Add(Mul(Sym("A_" + std::to_string(n)), sinhEx(scaled)),
                        Mul(Sym("B_" + std::to_string(n)), coshEx(scaled)));
        } else {
            yPart = Add(Mul(Sym("A_" + std::to_string(n)), cosEx(scaled)),
                        Mul(Sym("B_" + std::to_string(n)), sinEx(scaled)));
        }
        terms.push_back(Mul(xPart, yPart));
        const Ex lambda = Mul(numEx(A), Pow(kn, Num(2)));
        table << n << "\t" << toPretty(lambda) << "\t" << toPretty(kn) << "\n";
    }
    const Ex solution = Add(terms);
    r.solution = solution;
    addStepRaw(r, "step.title.compute_the_coefficients", nullptr, table.str());
    addStep(r, "step.title.write_the_series_solution", solution,
            "step.note.each_mode_satisfies_the_equation_and_the_boundary_conditions");

    // Differentiate the first mode with A_1 = 1, B_1 = 0 and check that
    // A u_xx + C u_yy vanishes away from y = 0.
    const Ex k1 = piMultiple(1, L);
    const Ex xFirst = sinEx(Mul(k1, Sym("x")));
    const Ex scaledFirst = Mul(freqEx, k1, Sym("y"));
    const Ex mode = hyperbolicInY
                        ? Mul(xFirst, sinhEx(scaledFirst))
                        : Mul(xFirst, cosEx(scaledFirst));
    const Ex uxx = diff(mode, "x");
    const Ex modeResidual = Add(Mul(numEx(A), diff(uxx, "x")),
                                Mul(numEx(C), diff(diff(mode, "y"), "y")));
    const ResidualReport rep = sampleResidual(modeResidual);
    addCheck(r, "check.pde_residual", rep.samples > 0 && rep.worst < 1e-6,
             "", "{\"samples\":" + std::to_string(rep.samples) + "}",
             "max |residual| = " + numStr(rep.worst));
    const double left = std::sin(0.0);
    bool okRight = false;
    const double right = evalReal(xFirst, {{"x", L}}, &okRight);
    addCheck(r, "check.eigenfunction",
             std::fabs(left) < 1e-9 && okRight && std::fabs(right) < 1e-9,
             "", "{\"n\":1}",
             "sin(0) = " + numStr(left) + ", sin(k_1 L) = " +
                 numStr(okRight ? right : std::numeric_limits<double>::quiet_NaN()));
    return r;
}

} // namespace topics_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
