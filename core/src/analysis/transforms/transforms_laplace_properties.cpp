// infinit — calculus workbench topics: Laplace transform properties and IVP/forcing/impulse topics implementation.
// SPDX-License-Identifier: Apache-2.0

#include "workbenches/internal.hpp"

namespace ode {

using namespace topics_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace topics_detail {

Ex delayedCopy(const Ex& e, double shift) {
    const Ex tau = Add(Sym("t"), numEx(-shift));
    return Mul(Fn("u", {tau}), substitute(e, "t", tau));
}

Result transformDerivatives(const TopicRequest& req, bool en) {
    Result r;
    baseId(r, "topic", "transform_derivatives", "s");
    const std::string input = req.text("f", "t");
    Ex f;
    try {
        f = parseExpr(input);
    } catch (const std::exception& e) {
        failFrom(r, e, "transform derivatives");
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
    const double y0 = req.number("y0", 0.0);
    const double v0 = req.number("v0", 0.0);
    if (!std::isfinite(y0) || !std::isfinite(v0)) {
        failCode(r, "unsupported_form");
        return r;
    }
    std::string rule;
    bool ok = true;
    Ex F = laplaceOf(f, "t", rule, ok);
    if (!ok || !F) {
        failCode(r, "unsupported_form");
        return r;
    }
    const Ex S = Sym("s");
    const Ex first = Add(Mul(S, F), numEx(-y0));
    const Ex second = Add(Mul(Pow(S, Num(2)), F), Mul(Num(-1), Mul(S, numEx(y0))), numEx(-v0));
    r.solution = simplify(second);

    addStep(r, "step.title.start_from_the_definition",
            Sym("L{y(t)} = Y(s)"), "step.note.the_transform_turns_differentiation_into_multiplication_by_s");
    addStepRaw(r, "step.title.match_a_table_entry", f, rule);
    addStep(r, "step.title.transform_each_derivative", first,
            "step.note.the_transform_of_a_derivative_uses_the_initial_value");
    addStep(r, "step.title.apply_the_initial_conditions", second,
            "step.note.the_second_derivative_brings_in_both_initial_values");
    addStep(r, "step.title.write_the_transform", r.solution,
            "step.note.the_result_is_a_function_of_s");

    Ex fp = simplify(diff(f, "t"));
    bool f0Ok = false;
    const double f0 = evalReal(f, {{"t", 0.0}}, &f0Ok);
    const Ex probeFirst = f0Ok ? Add(Mul(S, F), numEx(-f0)) : first;
    double probeS = 0.0, probeGot = 0.0, probeWant = 0.0;
    if (f0Ok && laplaceSampleMatches(fp, probeFirst, probeS, probeGot, probeWant)) {
        addCheck(r, "check.transform_of_derivative", true, "check.transform_pair_valid", "",
                 "s = " + numStr(probeS) + ": integral = " + numStr(probeGot) +
                     ", sF(s) - f(0) = " + numStr(probeWant));
    } else {
        addCheck(r, "check.transform_of_derivative", false, "check.transform_pair_valid");
    }
    return r;
}

Result laplaceIvp(const TopicRequest& req, bool en) {
    Result r;
    baseId(r, "topic", "laplace_ivp", "s");
    const double a = req.number("a", 1.0);
    const double b = req.number("b", 3.0);
    const double c = req.number("c", 2.0);
    const double y0 = req.number("y0", 1.0);
    const double v0 = req.number("v0", 0.0);
    if (!std::isfinite(a) || !std::isfinite(b) || !std::isfinite(c) ||
        !std::isfinite(y0) || !std::isfinite(v0) || std::fabs(a) < 1e-14) {
        failCode(r, "unsupported_form");
        return r;
    }
    Ex g;
    try {
        g = parseExpr(req.text("g", "exp(t)"));
        // A student may type the forcing in a form the transform table does
        // not recognise, such as (t^2-1)/(t-1); simplify before matching.
        g = simplifyStrong(g);
    } catch (const std::exception& e) {
        failFrom(r, e, "laplace ivp");
        return r;
    }
    const std::string unknown = unknownFunction(g);
    if (!unknown.empty()) {
        r.ok = false;
        r.verified = false;
        r.errorCode = "unknown_function";
        r.errorDetail = "unknown function: " + unknown;
        return r;
    }
    std::string rule;
    bool ok = true;
    Ex G = laplaceOf(g, "t", rule, ok);
    if (!ok || !G) {
        failCode(r, "unsupported_form");
        return r;
    }
    Ex Gnum, Gden;
    if (!splitRationalParts(G, Gnum, Gden)) {
        failCode(r, "unsupported_form");
        return r;
    }
    const Ex S = Sym("s");
    const Ex characteristic = Add(Mul(numEx(a), Pow(S, Num(2))), Mul(numEx(b), S), numEx(c));
    const Ex initial = Add(Mul(numEx(a), Add(Mul(S, numEx(y0)), numEx(v0))), Mul(numEx(b), numEx(y0)));
    // Y = (G + initial)/characteristic, so the numerator keeps G's own
    // numerator unaugmented: Gnum/(Gden*char) + initial/char.
    const Ex Ynum = expand(Add(Gnum, Mul(initial, Gden)));
    const Ex Yden = expand(Mul(Gden, characteristic));
    Ex y = inverseLaplaceWithConstants(Ynum, Yden, "s", "t");
    if (!y) {
        failCode(r, "unsupported_form");
        return r;
    }
    r.solution = simplify(y);
    r.normalized = Add(std::vector<Ex>{Mul(numEx(a), Deriv(Sym("y"), "t", 2)),
                                       Mul(numEx(b), Deriv(Sym("y"), "t", 1)),
                                       Mul(numEx(c), Sym("y")), Mul(Num(-1), g)});

    // Boyce, Section 6.2: transform both sides, apply the initial conditions,
    // solve the resulting algebraic equation, then invert term by term.
    const Ex Y = Sym("Y");
    const Ex firstTransform = Add(Mul(S, Y), numEx(-y0));
    const Ex secondTransform =
        Add(Mul(Pow(S, Num(2)), Y), Mul(Num(-1), Mul(S, numEx(y0))), numEx(-v0));
    const Ex transformedLeft =
        Add(std::vector<Ex>{Mul(numEx(a), secondTransform), Mul(numEx(b), firstTransform),
                            Mul(numEx(c), Y)});
    const Ex transformEquation = Add(Mul(characteristic, Y), Mul(Num(-1), Add(G, initial)));
    addStep(r, "step.title.classify_the_equation",
            Add(std::vector<Ex>{Mul(numEx(a), Deriv(Sym("y"), "t", 2)),
                                Mul(numEx(b), Deriv(Sym("y"), "t", 1)),
                                Mul(numEx(c), Sym("y")), Mul(Num(-1), g)}),
            "step.note.constant_coefficients_allow_the_laplace_method");
    addStep(r, "step.title.apply_the_initial_conditions", transformedLeft,
            "step.note.replace_y_and_its_derivatives_by_their_transforms", "",
            "y(0) = " + numStr(y0) + ", y'(0) = " + numStr(v0));
    addStepRaw(r, "step.title.match_a_table_entry", g, rule);
    addStep(r, "step.title.form_the_transform_equation", transformEquation,
            "step.note.substitute_the_transform_into_the_equation");
    addStep(r, "step.title.solve_for_y_of_s", Mul(Ynum, Pow(Yden, Num(-1))),
            "step.note.solve_the_algebraic_equation_for_y_of_s");
    addStep(r, "step.title.invert_with_partial_fractions", r.solution,
            "step.note.decompose_the_rational_function_into_partial_fractions");

    // Check the initial conditions and the differential equation itself.
    bool y0Ok = false, v0Ok = false;
    const double yAt0 = evalReal(r.solution, {{"t", 0.0}}, &y0Ok);
    Ex yp = simplify(diff(r.solution, "t"));
    const double vAt0 = evalReal(yp, {{"t", 0.0}}, &v0Ok);
    const bool initialOk = y0Ok && v0Ok && std::isfinite(yAt0) && std::isfinite(vAt0) &&
                           std::fabs(yAt0 - y0) <= 1e-7 * (1.0 + std::fabs(y0)) &&
                           std::fabs(vAt0 - v0) <= 1e-7 * (1.0 + std::fabs(v0));
    addCheck(r, "check.initial_conditions", initialOk, "check.initial_conditions_hold", "",
             "y(0) = " + numStr(yAt0) + ", y'(0) = " + numStr(vAt0));

    Ex ypp = simplify(diff(yp, "t"));
    const Ex residual = simplify(Add(std::vector<Ex>{Mul(numEx(a), ypp), Mul(numEx(b), yp),
                                                     Mul(numEx(c), r.solution), Mul(Num(-1), g)}));
    bool substituted = true;
    double worst = 0.0;
    for (double probe : {0.13, 0.37, 0.71, 1.19}) {
        bool pointOk = false;
        const double value = evalReal(residual, {{"t", probe}}, &pointOk);
        if (!pointOk || !std::isfinite(value)) { substituted = false; break; }
        worst = std::max(worst, std::fabs(value));
    }
    addCheck(r, "check.substitution", substituted && worst <= 1e-6,
             "check.solution_satisfies_the_equation", "",
             "max residual = " + numStr(worst));
    return r;
}

Result stepFunctions(const TopicRequest& req, bool en) {
    Result r;
    baseId(r, "topic", "step_functions", "s");
    Ex f;
    try {
        f = parseExpr(req.text("f", "t"));
    } catch (const std::exception& e) {
        failFrom(r, e, "step functions");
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
    const double shift = req.number("shift", 1.0);
    if (!std::isfinite(shift) || shift < 0.0) {
        failCode(r, "bad_shift");
        return r;
    }
    std::string rule;
    bool ok = true;
    Ex F = laplaceOf(f, "t", rule, ok);
    if (!ok || !F) {
        failCode(r, "unsupported_form");
        return r;
    }
    const Ex S = Sym("s");
    const Ex timeShift = Mul(expEx(Mul(numEx(-shift), S)), F);
    const Ex freqShift = substitute(F, "s", Add(S, numEx(-shift)));
    r.solution = simplify(timeShift);

    addStep(r, "step.title.write_the_step_function",
            Mul(Fn("u", {Add(Sym("t"), numEx(-shift))}),
                substitute(f, "t", Add(Sym("t"), numEx(-shift)))),
            "step.note.a_step_switches_the_forcing_on_at_t_equals_a", "",
            "a = " + numStr(shift));
    addStepRaw(r, "step.title.match_a_table_entry", f, rule);
    // Boyce, Section 6.3 pairs the two translation theorems.  The delayed copy
    // is what the step function produces; the frequency shift is shown as the
    // companion identity before the final answer is written.
    addStep(r, "step.title.apply_the_frequency_shift", freqShift,
            "step.note.the_frequency_shift_replaces_s_by_s_minus_a");
    addStep(r, "step.title.apply_the_time_shift", r.solution,
            "step.note.the_time_shift_multiplies_by_e_to_the_minus_as");
    addStep(r, "step.title.write_the_transform", r.solution,
            "step.note.the_result_is_a_function_of_s", "",
            "a = " + numStr(shift));

    const Ex delayed = delayedCopy(f, shift);
    double probeS = 0.0, probeGot = 0.0, probeWant = 0.0;
    if (laplaceSampleMatches(delayed, r.solution, probeS, probeGot, probeWant)) {
        addCheck(r, "check.time_shift", true, "check.transform_pair_valid", "",
                 "s = " + numStr(probeS) + ": integral = " + numStr(probeGot) +
                     ", e^(-as)F(s) = " + numStr(probeWant));
    } else {
        addCheck(r, "check.time_shift", false, "check.transform_pair_valid");
    }
    return r;
}

// The Laplace table only lists sin(bt), cos(bt) and e^(at) with no additive
// constant inside the argument.  After substituting t -> t + a the forcing can
// carry such an offset, so expand it with the addition formulas first:
//   sin(A+B) = sin A cos B + cos A sin B
//   cos(A+B) = cos A cos B - sin A sin B
//   e^(A+B)  = e^A e^B
// This keeps the lookup inside the table instead of declaring the input
// unsupported.
Ex expandPhaseShift(const Ex& e) {
    if (!e) return e;
    if (e->isAdd() || e->isMul()) {
        std::vector<Ex> args;
        for (const auto& arg : e->args) args.push_back(expandPhaseShift(arg));
        return e->isAdd() ? Add(args) : Mul(args);
    }
    if (e->isPow()) {
        return Pow(expandPhaseShift(e->args[0]), expandPhaseShift(e->args[1]));
    }
    if (!e->isFunc() || e->args.size() != 1) return e;
    Ex arg = expandPhaseShift(e->args[0]);
    if (e->name != "sin" && e->name != "cos" && e->name != "exp")
        return Fn(e->name, {arg});
    // A constant phase has no base to split off; leave it in place.
    if (!dependsOn(arg, "t")) return Fn(e->name, {arg});
    Ex base = Num(0), offset = Num(0);
    if (arg->isAdd()) {
        for (const auto& term : arg->args) {
            if (dependsOn(term, "t")) base = Add(base, term);
            else offset = Add(offset, term);
        }
    } else if (dependsOn(arg, "t")) {
        base = arg;
    } else {
        offset = arg;
    }
    if (equals(offset, Num(0))) return Fn(e->name, {arg});
    if (e->name == "exp")
        return Mul(Fn("exp", {base}), simplify(Fn("exp", {offset})));
    const Ex sinBase = Fn("sin", {base});
    const Ex cosBase = Fn("cos", {base});
    const Ex sinOffset = simplify(Fn("sin", {offset}));
    const Ex cosOffset = simplify(Fn("cos", {offset}));
    if (e->name == "sin")
        return Add(Mul(sinBase, cosOffset), Mul(cosBase, sinOffset));
    return Add(Mul(cosBase, cosOffset), Mul(Num(-1), Mul(sinBase, sinOffset)));
}

Result discontinuousForcing(const TopicRequest& req, bool en) {
    Result r;
    baseId(r, "topic", "discontinuous_forcing", "s");
    const double a = req.number("a", 1.0);
    const double b = req.number("b", 3.0);
    const double c = req.number("c", 2.0);
    const double shift = req.number("shift", 1.0);
    const double y0 = req.number("y0", 0.0);
    const double v0 = req.number("v0", 0.0);
    if (!std::isfinite(a) || !std::isfinite(b) || !std::isfinite(c) ||
        !std::isfinite(y0) || !std::isfinite(v0)) {
        failCode(r, "unsupported_form");
        return r;
    }
    if (std::fabs(a) < 1e-14) {
        failCode(r, "unsupported_form");
        return r;
    }
    if (!std::isfinite(shift) || shift < 0.0) {
        failCode(r, "bad_shift");
        return r;
    }
    Ex f;
    try {
        f = parseExpr(req.text("f", "1"));
    } catch (const std::exception& e) {
        failFrom(r, e, "discontinuous forcing");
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
    std::string rule, shiftedRule;
    bool ok = true, shiftedOk = true;
    Ex F = laplaceOf(f, "t", rule, ok);
    const Ex fShifted = expand(expandPhaseShift(substitute(f, "t", Add(Sym("t"), numEx(shift)))));
    Ex Fa = laplaceOf(fShifted, "t", shiftedRule, shiftedOk);
    if (!ok || !F || !shiftedOk || !Fa) {
        failCode(r, "unsupported_form");
        return r;
    }
    Ex Fnum, Fden, Fanum, Faden;
    if (!splitRationalParts(F, Fnum, Fden) || !splitRationalParts(Fa, Fanum, Faden)) {
        failCode(r, "unsupported_form");
        return r;
    }
    const Ex S = Sym("s");
    const Ex characteristic = Add(Mul(numEx(a), Pow(S, Num(2))), Mul(numEx(b), S), numEx(c));
    const Ex initial = Add(Mul(numEx(a), Add(Mul(S, numEx(y0)), numEx(v0))), Mul(numEx(b), numEx(y0)));
    const Ex Y0num = expand(Add(Fnum, Mul(initial, Fden)));
    const Ex Y0den = expand(Mul(Fden, characteristic));
    const Ex Y1num = expand(Fanum);
    const Ex Y1den = expand(Mul(Faden, characteristic));
    Ex y0part = inverseLaplaceWithConstants(Y0num, Y0den, "s", "t");
    Ex y1part = inverseLaplaceWithConstants(Y1num, Y1den, "s", "t");
    if (!y0part || !y1part) {
        failCode(r, "unsupported_form");
        return r;
    }
    r.solution = simplify(Add(y0part, Mul(Num(-1), delayedCopy(y1part, shift))));

    const Ex gate = Add(Num(1), Mul(Num(-1), Fn("u", {Add(Sym("t"), numEx(-shift))})));
    const Ex model = Add(std::vector<Ex>{
        Mul(numEx(a), Deriv(Sym("y"), "t", 2)), Mul(numEx(b), Deriv(Sym("y"), "t", 1)),
        Mul(numEx(c), Sym("y")), Mul(Num(-1), Mul(f, gate))});
    addStep(r, "step.title.classify_the_equation", model,
            "step.note.constant_coefficients_allow_the_laplace_method");
    addStep(r, "step.title.split_the_forcing", Add(f, Mul(Num(-1), Mul(f, Fn("u", {Add(Sym("t"), numEx(-shift))})))),
            "step.note.a_step_switches_the_forcing_off_at_t_equals_a", "",
            "a = " + numStr(shift));
    const Ex Y = Sym("Y");
    const Ex firstTransform = Add(Mul(S, Y), numEx(-y0));
    const Ex secondTransform =
        Add(Mul(Pow(S, Num(2)), Y), Mul(Num(-1), Mul(S, numEx(y0))), numEx(-v0));
    const Ex transformedLeft =
        Add(std::vector<Ex>{Mul(numEx(a), secondTransform), Mul(numEx(b), firstTransform),
                            Mul(numEx(c), Y)});
    addStep(r, "step.title.apply_the_initial_conditions", transformedLeft,
            "step.note.replace_y_and_its_derivatives_by_their_transforms", "",
            "y(0) = " + numStr(y0) + ", y'(0) = " + numStr(v0));
    addStepRaw(r, "step.title.match_a_table_entry", f, rule);
    addStep(r, "step.title.form_the_transform_equation",
            Add(std::vector<Ex>{F, Mul(Num(-1), Mul(expEx(Mul(numEx(-shift), S)), Fa)), initial}),
            "step.note.substitute_the_transform_into_the_equation");
    addStep(r, "step.title.solve_for_y_of_s", Add(Mul(Y0num, Pow(Y0den, Num(-1))),
                                                   Mul(Num(-1), Mul(expEx(Mul(numEx(-shift), S)),
                                                                    Mul(Y1num, Pow(Y1den, Num(-1)))))),
            "step.note.solve_the_algebraic_equation_for_y_of_s");
    addStep(r, "step.title.invert_with_partial_fractions", r.solution,
            "step.note.decompose_the_rational_function_into_partial_fractions");
    addStep(r, "step.title.apply_the_time_shift", r.solution,
            "step.note.the_time_shift_multiplies_by_e_to_the_minus_as");

    const Ex Yexpr = Add(Mul(Y0num, Pow(Y0den, Num(-1))),
                         Mul(Num(-1), Mul(expEx(Mul(numEx(-shift), S)),
                                          Mul(Y1num, Pow(Y1den, Num(-1))))));
    double probeS = 0.0, probeGot = 0.0, probeWant = 0.0;
    if (laplaceSampleMatches(r.solution, Yexpr, probeS, probeGot, probeWant)) {
        addCheck(r, "check.transform_pair", true, "check.transform_pair_valid", "",
                 "s = " + numStr(probeS) + ": integral = " + numStr(probeGot) +
                     ", Y(s) = " + numStr(probeWant));
    } else {
        addCheck(r, "check.transform_pair", false, "check.transform_pair_valid");
    }

    // Substitute the answer back into the differential equation away from the
    // switch at t = a, where the step function is smooth.
    Ex yp = simplify(diff(r.solution, "t"));
    Ex ypp = simplify(diff(yp, "t"));
    const Ex forcing = Mul(f, gate);
    const Ex residual = simplify(Add(std::vector<Ex>{
        Mul(numEx(a), ypp), Mul(numEx(b), yp), Mul(numEx(c), r.solution),
        Mul(Num(-1), forcing)}));
    bool substituted = true;
    double worst = 0.0;
    for (double probe : {0.13, 0.41, shift + 0.27, shift + 0.63}) {
        if (std::fabs(probe - shift) < 1e-3) continue;
        bool pointOk = false;
        const double value = evalReal(residual, {{"t", probe}}, &pointOk);
        if (!pointOk || !std::isfinite(value)) { substituted = false; break; }
        worst = std::max(worst, std::fabs(value));
    }
    addCheck(r, "check.substitution", substituted && worst <= 1e-6,
             "check.solution_satisfies_the_equation", "",
             "max residual = " + numStr(worst));
    return r;
}

Result impulse(const TopicRequest& req, bool en) {
    Result r;
    baseId(r, "topic", "impulse", "s");
    const double a = req.number("a", 1.0);
    const double b = req.number("b", 0.0);
    const double c = req.number("c", 4.0);
    const double k = req.number("k", 1.0);
    const double shift = req.number("shift", 1.0);
    const double y0 = req.number("y0", 0.0);
    const double v0 = req.number("v0", 0.0);
    if (!std::isfinite(a) || !std::isfinite(b) || !std::isfinite(c) ||
        !std::isfinite(k) || !std::isfinite(y0) || !std::isfinite(v0)) {
        failCode(r, "unsupported_form");
        return r;
    }
    if (std::fabs(a) < 1e-14) {
        failCode(r, "unsupported_form");
        return r;
    }
    if (!std::isfinite(shift) || shift < 0.0) {
        failCode(r, "bad_shift");
        return r;
    }
    const Ex S = Sym("s");
    const Ex characteristic = Add(Mul(numEx(a), Pow(S, Num(2))), Mul(numEx(b), S), numEx(c));
    const Ex initial = Add(Mul(numEx(a), Add(Mul(S, numEx(y0)), numEx(v0))), Mul(numEx(b), numEx(y0)));
    Ex homogeneous = inverseLaplaceRational(initial, characteristic, "s", "t");
    Ex response = inverseLaplaceRational(Num(1), characteristic, "s", "t");
    if (!homogeneous || !response) {
        failCode(r, "unsupported_form");
        return r;
    }
    r.solution = simplify(Add(homogeneous, Mul(numEx(k), delayedCopy(response, shift))));

    const Ex Y = Sym("Y");
    const Ex firstTransform = Add(Mul(S, Y), numEx(-y0));
    const Ex secondTransform =
        Add(Mul(Pow(S, Num(2)), Y), Mul(Num(-1), Mul(S, numEx(y0))), numEx(-v0));
    const Ex transformedLeft =
        Add(std::vector<Ex>{Mul(numEx(a), secondTransform), Mul(numEx(b), firstTransform),
                            Mul(numEx(c), Y)});
    const Ex model = Add(std::vector<Ex>{
        Mul(numEx(a), Deriv(Sym("y"), "t", 2)), Mul(numEx(b), Deriv(Sym("y"), "t", 1)),
        Mul(numEx(c), Sym("y")),
        Mul(Num(-1), Mul(numEx(k), Fn("delta", {Add(Sym("t"), numEx(-shift))})))});
    addStep(r, "step.title.classify_the_equation", model,
            "step.note.constant_coefficients_allow_the_laplace_method");
    addStep(r, "step.title.use_the_impulse_transform", expEx(Mul(numEx(-shift), S)),
            "step.note.the_impulse_contributes_e_to_the_minus_as", "",
            "a = " + numStr(shift) + ", k = " + numStr(k));
    addStep(r, "step.title.apply_the_initial_conditions", transformedLeft,
            "step.note.the_second_derivative_brings_in_both_initial_values");
    addStep(r, "step.title.solve_for_y_of_s",
            Add(Mul(initial, Pow(characteristic, Num(-1))),
                Mul(numEx(k), Mul(expEx(Mul(numEx(-shift), S)), Pow(characteristic, Num(-1))))),
            "step.note.solve_the_algebraic_equation_for_y_of_s");
    addStep(r, "step.title.invert_with_partial_fractions", r.solution,
            "step.note.decompose_the_rational_function_into_partial_fractions");
    addStep(r, "step.title.apply_the_time_shift", r.solution,
            "step.note.the_time_shift_multiplies_by_e_to_the_minus_as");

    const Ex Yexpr = Add(Mul(initial, Pow(characteristic, Num(-1))),
                         Mul(numEx(k), Mul(expEx(Mul(numEx(-shift), S)), Pow(characteristic, Num(-1)))));
    double probeS = 0.0, probeGot = 0.0, probeWant = 0.0;
    if (laplaceSampleMatches(r.solution, Yexpr, probeS, probeGot, probeWant)) {
        addCheck(r, "check.impulse_response", true, "check.transform_pair_valid", "",
                 "s = " + numStr(probeS) + ": integral = " + numStr(probeGot) +
                     ", Y(s) = " + numStr(probeWant));
    } else {
        addCheck(r, "check.impulse_response", false, "check.transform_pair_valid");
    }

    // Away from the impulse the equation is homogeneous, so substitution is a
    // direct check of the response between impulses.
    Ex yp = simplify(diff(r.solution, "t"));
    Ex ypp = simplify(diff(yp, "t"));
    const Ex residual = simplify(Add(std::vector<Ex>{
        Mul(numEx(a), ypp), Mul(numEx(b), yp), Mul(numEx(c), r.solution)}));
    bool substituted = true;
    double worst = 0.0;
    for (double probe : {0.13, 0.41, shift + 0.27, shift + 0.63}) {
        if (std::fabs(probe - shift) < 1e-3) continue;
        bool pointOk = false;
        const double value = evalReal(residual, {{"t", probe}}, &pointOk);
        if (!pointOk || !std::isfinite(value)) { substituted = false; break; }
        worst = std::max(worst, std::fabs(value));
    }
    addCheck(r, "check.substitution", substituted && worst <= 1e-6,
             "check.solution_satisfies_the_equation", "",
             "max residual = " + numStr(worst));
    return r;
}

} // namespace topics_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
