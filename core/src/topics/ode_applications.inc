// Fragment of topics.cpp — compiled in the same translation unit and
// anonymous namespace, so internal linkage and behavior are unchanged.
// ---------------------------------------------------------------- growth/decay
// Evaluate a time-dependent answer at a single instant.
bool valueAtTime(const Ex& e, double t, double& out) {
    bool ok = false;
    out = evalReal(e, {{"t", t}}, &ok);
    return ok && std::isfinite(out);
}

Result growthDecay(const TopicRequest& req, bool en) {
    Result r;
    baseId(r, "topic", "growth_decay", "t");
    const double k = req.number("k", 0.1);
    const double y0 = req.number("y0", 1.0);
    const double t = req.number("t", 10.0);
    const Ex solution = Mul(numEx(y0), expEx(Mul(numEx(k), Sym("t"))));
    r.solution = solution;
    r.normalized = Add(Mul(numEx(k), Sym("y")), Mul(Num(-1), Sym("y'")));
    r.hasNumeric = true;
    r.numericValue = y0 * std::exp(k * t);
    r.point = "t=" + numStr(t);

    addStep(r, "step.title.state_the_model", Sym("y' = k y"), "step.note.a_quantity_whose_rate_of_change_is_proportional_to_its_current_size");
    addStep(r, "step.title.solve_the_separable_equation", Sym("y = C e^{k t}"), "step.note.separate_dy_y_k_dt_and_integrate_both_sides");
    addStep(r, "step.title.apply_the_initial_condition", Mul(numEx(y0), expEx(Mul(numEx(k), Sym("t")))), "step.note.at_t_0_y_y0_so_c_y0");
    addStep(r, "step.title.evaluate_at_the_requested_time", smartNum(r.numericValue),
            "step.note.substitute_t", "{\"t\":" + numStr(t) + "}");
    double at0 = 0.0;
    const bool initialOk = valueAtTime(solution, 0.0, at0) &&
                           std::fabs(at0 - y0) < 1e-9 * (1.0 + std::fabs(y0));
    addCheck(r, "check.initial_condition", initialOk, "", "",
             "y(0) = " + numStr(at0));
    return r;
}

// ---------------------------------------------------------------- cooling
Result newtonCooling(const TopicRequest& req, bool en) {
    Result r;
    baseId(r, "topic", "cooling", "t");
    const double k = req.number("k", 0.1);
    const double room = req.number("room", 20.0);
    const double t0 = req.number("t0", 90.0);
    const double t = req.number("t", 10.0);
    const Ex solution =
        Add(numEx(room), Mul(numEx(t0 - room), expEx(Mul(Num(-1), numEx(k), Sym("t")))));
    r.solution = solution;
    r.normalized = Add(Mul(Num(-1), numEx(k), Add(Sym("T"), Num(-room))), Sym("T'"));
    r.hasNumeric = true;
    r.numericValue = room + (t0 - room) * std::exp(-k * t);
    r.point = "t=" + numStr(t);

    addStep(r, "step.title.state_the_model", Sym("T' = -k (T - T_m)"), "step.note.the_object_cools_at_a_rate_proportional_to_the_difference_from_the_room");
    addStep(r, "step.title.solve_the_linear_equation", Add(numEx(room), Mul(Sym("C"), expEx(Mul(Num(-1), numEx(k), Sym("t"))))), "step.note.the_general_solution_is_t_tm_c_e_kt");
    addStep(r, "step.title.apply_t_0_t0", Mul(numEx(t0 - room), expEx(Mul(Num(-1), numEx(k), Sym("t")))), "step.note.c_t0_tm_so_the_temperature_difference_decays_exponentially");
    addStep(r, "step.title.substitute_the_data", solution, "", "",
            "T(" + numStr(t) + ") = " + numStr(r.numericValue));
    double limitT = 0.0;
    double tAt0 = 0.0;
    const bool initialOk = valueAtTime(solution, 0.0, tAt0) &&
                           std::fabs(tAt0 - t0) < 1e-9 * (1.0 + std::fabs(t0));
    addCheck(r, "check.initial_condition", initialOk, "", "",
             "T(0) = " + numStr(tAt0));
    // Only a positive cooling constant relaxes towards the room.  With k = 0
    // the temperature is constant, and with k < 0 it moves away from the room;
    // claiming convergence in either case would be a false failure.
    if (k > 0) {
        const double probeT = 50.0 / k;
        const bool limitOk = valueAtTime(solution, probeT, limitT) &&
                             std::fabs(limitT - room) <
                                 1e-6 * (1.0 + std::fabs(room));
        addCheck(r, "check.long_term_temperature", limitOk,
                 "check.approaches_room", "{\"room\":" + numStr(room) + "}",
                 "T(" + numStr(probeT) + ") = " + numStr(limitT));
    }
    return r;
}

// ---------------------------------------------------------------- logistic
Result logistic(const TopicRequest& req, bool en) {
    Result r;
    baseId(r, "topic", "logistic", "t");
    const double rate = req.number("r", 0.5);
    const double carry = req.number("K", 1000.0);
    const double p0 = req.number("p0", 50.0);
    const double t = req.number("t", 10.0);
    if (std::fabs(carry) < 1e-12 || std::fabs(p0) < 1e-12) {
        failCode(r, "bad_capacity");
        return r;
    }
    const double ratio = (carry - p0) / p0;
    const Ex denom = Add(Num(1), Mul(numEx(ratio), expEx(Mul(Num(-1), numEx(rate), Sym("t")))));
    const Ex solution = Mul(numEx(carry), Pow(denom, Num(-1)));
    r.solution = solution;
    r.normalized = Add(Sym("P'"), Mul(Num(-1), numEx(rate), Sym("P"),
                                     Add(Num(1), Mul(Num(-1), Pow(numEx(carry), Num(-1)), Sym("P")))));
    r.hasNumeric = true;
    r.numericValue = carry / (1.0 + ratio * std::exp(-rate * t));
    r.point = "t=" + numStr(t);

    addStep(r, "step.title.state_the_logistic_model", Sym("P' = r P (1 - P/K)"), "step.note.growth_slows_as_the_population_approaches_the_carrying_capacity_k");
    addStep(r, "step.title.separate_and_integrate", Add(numEx(carry), Mul(Sym("C"), expEx(Mul(Num(-1), numEx(rate), Sym("t"))))), "step.note.partial_fractions_give_the_general_solution");
    addStep(r, "step.title.apply_p_0_p0", solution, "step.note.the_constant_is_fixed_by_the_initial_population");
    addStep(r, "step.title.evaluate", smartNum(r.numericValue), "", "",
            "P(" + numStr(t) + ") = " + numStr(r.numericValue));
    double pAt0 = 0.0, pLimit = 0.0;
    const bool initialOk = valueAtTime(solution, 0.0, pAt0) &&
                           std::fabs(pAt0 - p0) < 1e-9 * (1.0 + std::fabs(p0));
    addCheck(r, "check.initial_condition", initialOk, "", "",
             "P(0) = " + numStr(pAt0));
    // A positive growth rate approaches K.  With r = 0 nothing changes and
    // with r < 0 the population decays to zero, so the capacity limit is not
    // the right statement there.
    if (rate > 0) {
        const double probeT = 50.0 / rate;
        const bool capacityOk = valueAtTime(solution, probeT, pLimit) &&
                                std::fabs(pLimit - carry) <
                                    1e-6 * (1.0 + std::fabs(carry));
        addCheck(r, "check.carrying_capacity", capacityOk,
                 "check.below_capacity", "{\"k\":" + numStr(carry) + "}",
                 "P(" + numStr(probeT) + ") = " + numStr(pLimit));
    }
    return r;
}

// ---------------------------------------------------------------- mixing
Result mixing(const TopicRequest& req, bool en) {
    Result r;
    baseId(r, "topic", "mixing", "t");
    const double volume0 = req.number("V0", 100.0);
    const double q0 = req.number("q0", 10.0);
    const double rateIn = req.number("rin", 5.0);
    const double rateOut = req.number("rout", 5.0);
    const double concIn = req.number("cin", 0.2);
    const double t = req.number("t", 10.0);
    if (volume0 <= 0) {
        failCode(r, "bad_initial_volume");
        return r;
    }
    const double a = rateIn - rateOut;
    // When the outflow outruns the inflow the tank empties at a finite time;
    // beyond that point the model has no positive volume.
    if (a < 0 && t >= -volume0 / a) {
        r.ok = false;
        r.verified = false;
        r.errorCode = "tank_empties";
        r.errorDetail = "the tank empties at t = " + numStr(-volume0 / a);
        return r;
    }
    Ex solution;
    double numeric = 0.0;
    if (std::fabs(a) < 1e-12) {
        const double cInf = concIn;
        solution = Add(numEx(cInf * volume0),
                       Mul(numEx(q0 - cInf * volume0),
                           expEx(Mul(Num(-1), numEx(rateOut / volume0), Sym("t")))));
        numeric = cInf * volume0 + (q0 - cInf * volume0) * std::exp(-rateOut * t / volume0);
        addStep(r, "step.title.constant_volume", Sym("V(t) = V_0"), "step.note.the_inflow_and_outflow_rates_are_equal_so_the_volume_stays_constant");
        addStep(r, "step.title.write_the_balance_law", Sym("Q' = r c_in - (r/V_0) Q"), "step.note.salt_enters_at_r_cin_and_leaves_at_r_v0_q");
        addStep(r, "step.title.solve_the_linear_equation", solution, "", "",
                 "Q(t) = c_in V_0 + (Q_0 - c_in V_0) e^(-r t / V_0)");
    } else {
        const double exponent = -rateOut / a;
        const Ex volume = Add(numEx(volume0), Mul(numEx(a), Sym("t")));
        // Keep the (V/V0) ratio inside the power: the raw coefficient
        // (Q0 - cin V0) V0^(-e) can be tiny enough to round to zero.
        const Ex ratio = Mul(Pow(numEx(volume0), Num(-1)), volume);
        solution = Add(Mul(numEx(concIn), volume),
                       Mul(numEx(q0 - concIn * volume0), Pow(ratio, numEx(exponent))));
        const double vt = volume0 + a * t;
        numeric = concIn * vt + (q0 - concIn * volume0) * std::pow(vt / volume0, exponent);
        addStep(r, "step.title.variable_volume", volume, "step.note.the_volume_changes_linearly_because_the_rates_differ");
        addStep(r, "step.title.write_the_balance_law", Sym("Q' + (r_out/V(t)) Q = r_in c_in"), "step.note.the_outflow_concentration_is_q_v_t");
        addStep(r, "step.title.solve_with_an_integrating_factor", solution, "step.note.the_integrating_factor_is_v_rout_a");
    }
    r.solution = solution;
    r.normalized = Sym("Q' = r_in c_in - r_out Q/V");
    r.hasNumeric = true;
    r.numericValue = numeric;
    r.point = "t=" + numStr(t);
    addStep(r, "step.title.evaluate_the_amount", smartNum(numeric), "", "",
            "Q(" + numStr(t) + ") = " + numStr(numeric));
    double qAt0 = 0.0;
    const bool initialOk = valueAtTime(solution, 0.0, qAt0) &&
                           std::fabs(qAt0 - q0) < 1e-9 * (1.0 + std::fabs(q0));
    addCheck(r, "check.initial_amount", initialOk, "", "",
             "Q(0) = " + numStr(qAt0));
    return r;
}

// ---------------------------------------------------------------- spring/circuit
struct Oscillator {
    double m = 1, c = 0, k = 1, f0 = 0, w = 1, y0 = 1, v0 = 0;
    double r1 = 0, r2 = 0, alpha = 0, beta = 0;
    double a = 0, b = 0;       // particular coefficients
    double c1 = 0, c2 = 0;     // homogeneous constants
    bool resonance = false;
    bool quadratic = false;    // constant forcing with no spring and no damping
    bool linear = false;       // constant forcing with no spring but damping
    int kind = 0;              // 0 distinct real, 1 repeated, 2 complex
};

Oscillator solveOscillator(const TopicRequest& req) {
    Oscillator o;
    o.m = req.number("m", 1.0);
    o.c = req.number("c", 0.0);
    o.k = req.number("k", 1.0);
    o.f0 = req.number("f0", 0.0);
    o.w = req.number("w", 1.0);
    o.y0 = req.number("y0", 1.0);
    o.v0 = req.number("v0", 0.0);
    if (std::fabs(o.m) < 1e-12) o.m = 1.0;
    const double disc = o.c * o.c - 4.0 * o.m * o.k;
    if (disc > 1e-12) {
        o.kind = 0;
        const double s = std::sqrt(disc);
        o.r1 = (-o.c + s) / (2.0 * o.m);
        o.r2 = (-o.c - s) / (2.0 * o.m);
    } else if (std::fabs(disc) <= 1e-12) {
        o.kind = 1;
        o.r1 = o.r2 = -o.c / (2.0 * o.m);
    } else {
        o.kind = 2;
        o.alpha = -o.c / (2.0 * o.m);
        o.beta = std::sqrt(-disc) / (2.0 * o.m);
    }
    const double d = (o.k - o.m * o.w * o.w) * (o.k - o.m * o.w * o.w) +
                     (o.c * o.w) * (o.c * o.w);
    const bool forcing = std::fabs(o.f0) > 1e-14;
    if (!forcing) {
        // No forcing term, so the particular solution is zero; the resonance
        // formula would otherwise divide by a vanishing denominator.
        o.a = 0;
        o.b = 0;
    } else if (d > 1e-12) {
        o.a = o.f0 * (o.k - o.m * o.w * o.w) / d;
        o.b = o.f0 * o.c * o.w / d;
    } else if (std::fabs(o.w) < 1e-12) {
        // Constant forcing with no spring: a cos(wt) ansatz at w = 0 is just
        // a constant and cannot absorb t or t^2 growth.
        if (std::fabs(o.c) < 1e-12) {
            o.quadratic = true;
        } else {
            o.linear = true;
        }
    } else {
        o.resonance = true;
        o.a = 0;
        o.b = o.f0 / (2.0 * o.m * o.w);
    }
    const double yp0 = o.a;
    // y_p'(0): zero for a cos/sin particular and for the resonant t sin(wt)
    // term, f0/c for the linear term and zero for the quadratic one.
    double yp1 = 0.0;
    if (o.linear) {
        yp1 = o.f0 / o.c;
    } else if (!o.resonance && !o.quadratic && !o.linear) {
        yp1 = o.b * o.w;
    }
    if (o.kind == 0) {
        // c1 + c2 = y0 - yp0 ; r1 c1 + r2 c2 = v0 - yp1
        const double det = o.r2 - o.r1;
        o.c1 = ((o.y0 - yp0) * o.r2 - (o.v0 - yp1)) / det;
        o.c2 = ((o.v0 - yp1) - (o.y0 - yp0) * o.r1) / det;
    } else if (o.kind == 1) {
        o.c1 = o.y0 - yp0;
        o.c2 = (o.v0 - yp1) - o.r1 * o.c1;
    } else {
        o.c1 = o.y0 - yp0;
        o.c2 = ((o.v0 - yp1) - o.alpha * o.c1) / o.beta;
    }
    return o;
}

Ex oscillatorSolution(const Oscillator& o, bool circuit, bool en) {
    (void)en;
    const char* var = circuit ? "q" : "y";
    Ex homogeneous;
    if (o.kind == 0) {
        homogeneous = linearCombine(o.c1, expEx(Mul(smartNum(o.r1), Sym("t"))), o.c2,
                                    expEx(Mul(smartNum(o.r2), Sym("t"))));
    } else if (o.kind == 1) {
        homogeneous = Mul(expEx(Mul(smartNum(o.r1), Sym("t"))),
                          Add(smartNum(o.c1), Mul(smartNum(o.c2), Sym("t"))));
    } else {
        homogeneous = Mul(expEx(Mul(smartNum(o.alpha), Sym("t"))),
                          Add(Mul(smartNum(o.c1), cosEx(Mul(smartNum(o.beta), Sym("t")))),
                              Mul(smartNum(o.c2), sinEx(Mul(smartNum(o.beta), Sym("t"))))));
    }
    Ex particular;
    if (o.quadratic) {
        particular = Mul(smartNum(o.f0 / (2.0 * o.m)), Pow(Sym("t"), Num(2)));
    } else if (o.linear) {
        particular = Mul(smartNum(o.f0 / o.c), Sym("t"));
    } else if (o.resonance) {
        particular = Mul(smartNum(o.b), Sym("t"), sinEx(Mul(numEx(o.w), Sym("t"))));
    } else {
        particular = Add(Mul(smartNum(o.a), cosEx(Mul(numEx(o.w), Sym("t")))),
                         Mul(smartNum(o.b), sinEx(Mul(numEx(o.w), Sym("t")))));
    }
    (void)var;
    return Add(homogeneous, particular);
}

Result oscillator(const TopicRequest& req, bool en, bool circuit) {
    Result r;
    baseId(r, "topic", circuit ? "circuit" : "spring_mass", "t");
    const Oscillator o = solveOscillator(req);
    const Ex solution = oscillatorSolution(o, circuit, en);
    r.solution = solution;
    r.normalized = circuit ? Sym("L q'' + R q' + q/C = E(t)")
                           : Sym("m y'' + c y' + k y = F(t)");
    r.order = 2;
    r.closedForm = true;

    const std::string mName = circuit ? "L" : "m";
    const std::string cName = circuit ? "R" : "c";
    const std::string kName = circuit ? "1/C" : "k";
    addStep(r, "step.title.write_the_model",
            circuit ? Sym("L q'' + R q' + q/C = E_0 cos(w t)")
                    : Sym("m y'' + c y' + k y = F_0 cos(w t)"),
            circuit ? "step.note.kirchhoff_voltage_law"
                    : "step.note.newton_second_law");
    addStep(r, "step.title.solve_the_homogeneous_equation",
            Add(Mul(numEx(o.m), Pow(Sym("r"), Num(2))), Mul(numEx(o.c), Sym("r")),
                numEx(o.k)),
            "step.note.characteristic_equation", "",
            mName + " r^2 + " + cName + " r + " + kName + " = 0");
    if (o.kind == 0) {
        addStep(r, "step.title.real_distinct_roots", Sym("r_1 = " + numStr(o.r1) + ",  r_2 = " + numStr(o.r2)), "step.note.the_response_is_a_sum_of_two_exponentials");
    } else if (o.kind == 1) {
        addStep(r, "step.title.repeated_root", Sym("r = " + numStr(o.r1)), "step.note.critical_damping_the_response_is_c1_c2_t_e_rt");
    } else {
        addStep(r, "step.title.complex_roots", Sym("alpha = " + numStr(o.alpha) + ",  beta = " + numStr(o.beta)), "step.note.the_response_oscillates_inside_a_decaying_envelope");
    }
    if (o.resonance) {
        addStep(r, "step.title.resonance", Sym("y_p = (F_0/(2 m w)) t sin(w t)"), "step.note.the_forcing_frequency_equals_the_natural_frequency_so_the_amplitude_grows");
    } else if (o.quadratic) {
        addStep(r, "step.title.particular_solution",
                Mul(smartNum(o.f0 / (2.0 * o.m)), Pow(Sym("t"), Num(2))),
                "step.note.substitute_a_cos_wt_b_sin_wt_and_match_coefficients");
    } else if (o.linear) {
        addStep(r, "step.title.particular_solution",
                Mul(smartNum(o.f0 / o.c), Sym("t")),
                "step.note.substitute_a_cos_wt_b_sin_wt_and_match_coefficients");
    } else {
        addStep(r, "step.title.particular_solution", Add(Mul(smartNum(o.a), cosEx(Mul(numEx(o.w), Sym("t")))), Mul(smartNum(o.b), sinEx(Mul(numEx(o.w), Sym("t"))))), "step.note.substitute_a_cos_wt_b_sin_wt_and_match_coefficients");
    }
    addStep(r, "step.title.apply_the_initial_conditions", Sym("C_1 = " + numStr(o.c1) + ",  C_2 = " + numStr(o.c2)), "step.note.use_the_initial_displacement_and_velocity_to_fix_the_two_constants");
    addStep(r, "step.title.write_the_complete_response", solution, "step.note.the_solution_is_the_sum_of_the_transient_and_steady_state_parts");

    const Ex velocity = diff(solution, "t");
    double at0 = 0.0, vAt0 = 0.0;
    const bool posOk = valueAtTime(solution, 0.0, at0) &&
                       std::fabs(at0 - o.y0) < 1e-9 * (1.0 + std::fabs(o.y0));
    const bool velOk = valueAtTime(velocity, 0.0, vAt0) &&
                       std::fabs(vAt0 - o.v0) < 1e-9 * (1.0 + std::fabs(o.v0));
    addCheck(r, "check.initial_displacement", posOk && velOk,
             "", "",
             "y(0) = " + numStr(at0) + ", y'(0) = " + numStr(vAt0));
    return r;
}

// ---------------------------------------------------------------- falling body
Result fallingBody(const TopicRequest& req, bool en) {
    Result r;
    baseId(r, "topic", "falling_body", "t");
    const double m = req.number("m", 1.0);
    const double k = req.number("k", 0.5);
    const double g = req.number("g", 9.81);
    const double v0 = req.number("v0", 0.0);
    const double t = req.number("t", 5.0);
    if (std::fabs(m) < 1e-12) {
        failCode(r, "bad_mass");
        return r;
    }
    Ex solution;
    double numeric = 0.0;
    if (std::fabs(k) < 1e-12) {
        solution = Add(numEx(v0), Mul(numEx(g), Sym("t")));
        numeric = v0 + g * t;
        addStep(r, "step.title.no_drag", Sym("v' = g"), "step.note.the_velocity_grows_linearly");
    } else {
        const double terminal = m * g / k;
        // v(t) = mg/k + (v0 - mg/k) e^(-kt/m)
        const Ex decay = expEx(Mul(Num(-1), numEx(k / m), Sym("t")));
        solution = Add(Mul(numEx(terminal), Add(Num(1), Mul(Num(-1), decay))),
                       Mul(numEx(v0), decay));
        numeric = terminal * (1.0 - std::exp(-k * t / m)) + v0 * std::exp(-k * t / m);
        addStep(r, "step.title.state_the_model", Sym("m v' = m g - k v"), "step.note.gravity_pulls_down_drag_opposes_the_motion");
        addStep(r, "step.title.solve_the_linear_equation", Add(numEx(terminal), Mul(Sym("C"), expEx(Mul(Num(-1), numEx(k / m), Sym("t"))))), "step.note.the_terminal_velocity_is_mg_k");
        addStep(r, "step.title.apply_v_0_v0", solution, "step.note.the_constant_is_v0_mg_k");
    }
    r.solution = solution;
    r.normalized = Sym("m v' = m g - k v");
    r.hasNumeric = true;
    r.numericValue = numeric;
    r.point = "t=" + numStr(t);
    addStep(r, "step.title.evaluate", smartNum(numeric), "", "",
            "v(" + numStr(t) + ") = " + numStr(numeric) + " m/s");
    double vAt0 = 0.0;
    const bool startOk = valueAtTime(solution, 0.0, vAt0) &&
                         std::fabs(vAt0 - v0) < 1e-9 * (1.0 + std::fabs(v0));
    if (std::fabs(k) < 1e-12) {
        const Ex accel = diff(solution, "t");
        double aValue = 0.0;
        const bool accelOk = valueAtTime(accel, t, aValue) &&
                             std::fabs(aValue - g) < 1e-9 * (1.0 + std::fabs(g));
        addCheck(r, "check.initial_velocity", startOk && accelOk, "", "",
                 "v(0) = " + numStr(vAt0) + ", v' = " + numStr(aValue));
    } else {
        const double terminal = m * g / k;
        const double probeT = 50.0 * std::fabs(m / k);
        double limitV = 0.0;
        const bool limitOk = valueAtTime(solution, probeT, limitV) &&
                             std::fabs(limitV - terminal) <
                                 1e-6 * (1.0 + std::fabs(terminal));
        if (k > 0) {
            addCheck(r, "check.terminal_velocity", startOk && limitOk, "", "",
                     "v(0) = " + numStr(vAt0) + ", v(" + numStr(probeT) +
                         ") = " + numStr(limitV));
        } else {
            // Negative drag is unphysical, so there is no terminal velocity;
            // the initial condition is still a valid check.
            addCheck(r, "check.initial_velocity", startOk, "", "",
                     "v(0) = " + numStr(vAt0));
        }
    }
    return r;
}

// ---------------------------------------------------------------- numerical ODE
enum class NumMethod { Euler, Heun, Rk4 };

Result numericalOde(const TopicRequest& req, bool en, NumMethod method) {
    Result r;
    baseId(r, "topic",
           method == NumMethod::Euler
               ? "euler"
               : (method == NumMethod::Heun ? "heun" : "rk4"),
           "x");
    const std::string input = req.text("f", "x + y");
    const double x0 = req.number("x0", 0.0);
    const double y0 = req.number("y0", 1.0);
    const double h = req.number("h", 0.1);
    int n = (int)std::llround(req.number("n", 10.0));
    if (n < 1) n = 1;
    if (n > 200) n = 200;
    if (std::fabs(h) < 1e-12) {
        failCode(r, "bad_step");
        return r;
    }
    Ex f;
    try {
        f = parseExpr(input);
    } catch (const std::exception& e) {
        failFrom(r, e, "numerical ode");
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
    // A singular right-hand side (for example csc²x at x = 0) is a domain
    // failure, not an unknown function or a generic integration failure.
    {
        std::map<std::string, double> fixed;
        fixed["y"] = y0;
        DomainIssue issue;
        if (checkDomain(f, "x", fixed, x0, x0 + n * h, &issue)) {
            failDomain(r, en, issue);
            return r;
        }
    }
    double x = x0;
    double y = y0;
    std::ostringstream table;
    table << "i\tx\ty\n0\t" << numStr(x) << "\t" << numStr(y) << "\n";
    for (int i = 0; i < n; ++i) {
        bool ok = true;
        const double k1 = evalF(f, "x", x, "y", y, &ok);
        if (!ok || !std::isfinite(k1)) {
            failCode(r, "not_evaluable");
            return r;
        }
        if (method == NumMethod::Euler) {
            y += h * k1;
        } else if (method == NumMethod::Heun) {
            const double k2 = evalF(f, "x", x + h, "y", y + h * k1, &ok);
            if (!ok) {
                failCode(r, "not_evaluable");
                return r;
            }
            y += h * 0.5 * (k1 + k2);
        } else {
            bool ok2 = true, ok3 = true, ok4 = true;
            const double k2 = evalF(f, "x", x + 0.5 * h, "y", y + 0.5 * h * k1, &ok2);
            const double k3 = evalF(f, "x", x + 0.5 * h, "y", y + 0.5 * h * k2, &ok3);
            const double k4 = evalF(f, "x", x + h, "y", y + h * k3, &ok4);
            if (!ok2 || !ok3 || !ok4 || !std::isfinite(k2) || !std::isfinite(k3) ||
                !std::isfinite(k4)) {
                failCode(r, "not_evaluable");
                return r;
            }
            y += h / 6.0 * (k1 + 2.0 * k2 + 2.0 * k3 + k4);
        }
        x = x0 + (i + 1) * h;
        if (i < 24) table << (i + 1) << "\t" << numStr(x) << "\t" << numStr(y) << "\n";
    }
    r.solution = smartNum(y);
    r.hasNumeric = true;
    r.numericValue = y;
    r.point = "x=" + numStr(x);
    addStep(r, "step.title.write_the_update_rule", method == NumMethod::Euler ? Sym("y_{i+1} = y_i + h f(x_i, y_i)") : (method == NumMethod::Heun ? Sym("y_{i+1} = y_i + h/2 (f_i + f(x_i+h, y_i+h f_i))") : Sym("y_{i+1} = y_i + h/6 (k_1 + 2k_2 + 2k_3 + k_4)")), "step.note.start_from_x0_y0_and_advance_one_step_at_a_time");
    addStepRaw(r, "step.title.step_through_the_interval", nullptr, table.str());
    addStep(r, "step.title.read_the_final_value", smartNum(y),
            "step.note.after_steps_y", "{\"n\":" + std::to_string(n) + "}",
            "y(" + numStr(x) + ") \xE2\x89\x88 " + numStr(y));
    addCheck(r, "check.step_count", n > 0,
             "check.table_steps", "{\"n\":" + std::to_string(n) + "}");
    return r;
}

// Integrate y' = f(x, y) with a one-step method.  Returns false when the
// right-hand side stops being finite, so no caller ever reports a value that
// the method could not actually reach.
static bool marchMethod(const Ex& f, double x0, double y0, double h, int n,
                        NumMethod method, double& finalY) {
    double x = x0;
    double y = y0;
    for (int i = 0; i < n; ++i) {
        bool ok = true;
        const double k1 = evalF(f, "x", x, "y", y, &ok);
        if (!ok || !std::isfinite(k1)) return false;
        if (method == NumMethod::Euler) {
            y += h * k1;
        } else if (method == NumMethod::Heun) {
            const double k2 = evalF(f, "x", x + h, "y", y + h * k1, &ok);
            if (!ok || !std::isfinite(k2)) return false;
            y += h * 0.5 * (k1 + k2);
        } else {
            const double k2 = evalF(f, "x", x + 0.5 * h, "y", y + 0.5 * h * k1, &ok);
            const double k3 = evalF(f, "x", x + 0.5 * h, "y", y + 0.5 * h * k2, &ok);
            const double k4 = evalF(f, "x", x + h, "y", y + h * k3, &ok);
            if (!ok || !std::isfinite(k2) || !std::isfinite(k3) || !std::isfinite(k4))
                return false;
            y += h / 6.0 * (k1 + 2.0 * k2 + 2.0 * k3 + k4);
        }
        x = x0 + (i + 1) * h;
        if (!std::isfinite(y)) return false;
    }
    finalY = y;
    return true;
}

// ---------------------------------------------------------------- Adams–Bashforth multistep
Result multistep(const TopicRequest& req, bool en) {
    Result r;
    baseId(r, "topic", "multistep", "x");
    const std::string input = req.text("f", "x + y");
    const double x0 = req.number("x0", 0.0);
    const double y0 = req.number("y0", 1.0);
    const double h = req.number("h", 0.1);
    int n = (int)std::llround(req.number("n", 10.0));
    int order = (int)std::llround(req.number("order", 4.0));
    if (n < 1) n = 1;
    if (n > 500) n = 500;
    if (order < 2) order = 2;
    if (order > 4) order = 4;
    if (std::fabs(h) < 1e-12) {
        failCode(r, "bad_step");
        return r;
    }
    if (n <= order) {
        failCode(r, "too_few_steps");
        return r;
    }
    Ex f;
    try {
        f = parseExpr(input);
    } catch (const std::exception& e) {
        failFrom(r, e, "multistep");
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
    {
        std::map<std::string, double> fixed;
        fixed["y"] = y0;
        DomainIssue issue;
        if (checkDomain(f, "x", fixed, x0, x0 + n * h, &issue)) {
            failDomain(r, en, issue);
            return r;
        }
    }
    // Bootstrap the first order-1 steps with RK4.  Adams–Bashforth needs a
    // history of derivatives, and RK4 supplies it at the same accuracy.
    std::vector<double> fs;
    fs.reserve(n + 1);
    double x = x0;
    double y = y0;
    std::ostringstream table;
    table << "i\tx\ty\n0\t" << numStr(x) << "\t" << numStr(y) << "\n";
    std::string boot;
    for (int i = 0; i < order - 1; ++i) {
        bool ok = true;
        const double k1 = evalF(f, "x", x, "y", y, &ok);
        if (!ok || !std::isfinite(k1)) {
            failCode(r, "not_evaluable");
            return r;
        }
        fs.push_back(k1);
        const double k2 = evalF(f, "x", x + 0.5 * h, "y", y + 0.5 * h * k1, &ok);
        const double k3 = evalF(f, "x", x + 0.5 * h, "y", y + 0.5 * h * k2, &ok);
        const double k4 = evalF(f, "x", x + h, "y", y + h * k3, &ok);
        if (!ok || !std::isfinite(k2) || !std::isfinite(k3) || !std::isfinite(k4)) {
            failCode(r, "not_evaluable");
            return r;
        }
        y += h / 6.0 * (k1 + 2.0 * k2 + 2.0 * k3 + k4);
        x = x0 + (i + 1) * h;
        table << (i + 1) << "\t" << numStr(x) << "\t" << numStr(y) << "\n";
        if (!boot.empty()) boot += ", ";
        boot += "y_" + std::to_string(i + 1) + " = " + numStr(y);
    }
    for (int i = order - 1; i < n; ++i) {
        bool ok = true;
        const double fi = evalF(f, "x", x, "y", y, &ok);
        if (!ok || !std::isfinite(fi)) {
            failCode(r, "not_evaluable");
            return r;
        }
        fs.push_back(fi);
        const size_t m = fs.size();
        double increment = 0.0;
        if (order == 2) {
            increment = h / 2.0 * (3.0 * fs[m - 1] - fs[m - 2]);
        } else if (order == 3) {
            increment = h / 12.0 *
                        (23.0 * fs[m - 1] - 16.0 * fs[m - 2] + 5.0 * fs[m - 3]);
        } else {
            increment = h / 24.0 * (55.0 * fs[m - 1] - 59.0 * fs[m - 2] +
                                    37.0 * fs[m - 3] - 9.0 * fs[m - 4]);
        }
        y += increment;
        if (!std::isfinite(y)) {
            failCode(r, "not_evaluable");
            return r;
        }
        x = x0 + (i + 1) * h;
        if (i < 24) table << (i + 1) << "\t" << numStr(x) << "\t" << numStr(y) << "\n";
    }
    r.solution = smartNum(y);
    r.hasNumeric = true;
    r.numericValue = y;
    r.point = "x=" + numStr(x);
    const Ex rule = order == 2
        ? Sym("y_{i+1} = y_i + h/2 (3f_i - f_{i-1})")
        : (order == 3
               ? Sym("y_{i+1} = y_i + h/12 (23f_i - 16f_{i-1} + 5f_{i-2})")
               : Sym("y_{i+1} = y_i + h/24 (55f_i - 59f_{i-1} + 37f_{i-2} - 9f_{i-3})"));
    addStep(r, "step.title.write_the_multistep_rule", rule,
            "step.note.use_the_previous_derivative_values");
    addStep(r, "step.title.bootstrap_with_rk4",
            Sym(boot.empty() ? "RK4 supplies the starting history" : boot),
            "step.note.a_multistep_method_needs_a_starting_history",
            "{\"k\":" + std::to_string(order) + "}");
    addStepRaw(r, "step.title.step_through_the_interval", nullptr, table.str());
    addStep(r, "step.title.read_the_final_value", smartNum(y),
            "step.note.after_steps_y", "{\"n\":" + std::to_string(n) + "}",
            "y(" + numStr(x) + ") \xE2\x89\x88 " + numStr(y));
    double reference = y;
    if (marchMethod(f, x0, y0, h, n, NumMethod::Rk4, reference)) {
        const double diff = std::fabs(y - reference);
        const bool close = diff <= 5e-2 * (1.0 + std::fabs(reference));
        addCheck(r, "check.multistep_matches_rk4", close,
                 "check.multistep_agrees_with_rk4", "{\"n\":" + std::to_string(n) + "}",
                 "modelled = " + numStr(y) + ", RK4 = " + numStr(reference));
    }
    addCheck(r, "check.step_count", n > 0,
             "check.table_steps", "{\"n\":" + std::to_string(n) + "}");
    return r;
}

// ---------------------------------------------------------------- error and convergence
Result errorConvergence(const TopicRequest& req, bool en) {
    Result r;
    baseId(r, "topic", "error_convergence", "x");
    const std::string input = req.text("f", "x + y");
    const double x0 = req.number("x0", 0.0);
    const double y0 = req.number("y0", 1.0);
    const double h = req.number("h", 0.1);
    int n = (int)std::llround(req.number("n", 10.0));
    int code = (int)std::llround(req.number("method", 3.0));
    if (n < 1) n = 1;
    if (n > 400) n = 400;
    if (code < 1) code = 1;
    if (code > 3) code = 3;
    const NumMethod method =
        code == 1 ? NumMethod::Euler : (code == 2 ? NumMethod::Heun : NumMethod::Rk4);
    const char* methodName = code == 1 ? "Euler" : (code == 2 ? "Heun" : "RK4");
    const int expectedOrder = code == 1 ? 1 : (code == 2 ? 2 : 4);
    if (std::fabs(h) < 1e-12) {
        failCode(r, "bad_step");
        return r;
    }
    Ex f;
    try {
        f = parseExpr(input);
    } catch (const std::exception& e) {
        failFrom(r, e, "error convergence");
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
    const double T = x0 + n * h;
    {
        std::map<std::string, double> fixed;
        fixed["y"] = y0;
        DomainIssue issue;
        if (checkDomain(f, "x", fixed, x0, T, &issue)) {
            failDomain(r, en, issue);
            return r;
        }
    }
    // Reference value: an exact solution when the caller supplies one,
    // otherwise RK4 on a much finer grid (the step is divided by 256).
    double reference = 0.0;
    double exactAtT = 0.0;
    bool haveExact = false;
    const std::string exactText = req.text("exact", "");
    if (!exactText.empty()) {
        try {
            const Ex exact = parseExpr(exactText);
            bool ok = false;
            exactAtT = evalReal(exact, {{"x", T}}, &ok);
            haveExact = ok && std::isfinite(exactAtT);
            if (haveExact) reference = exactAtT;
        } catch (const std::exception&) {
            haveExact = false;
        }
    }
    if (!haveExact) {
        const int fine = std::min<int>(100000, std::max(1024, n * 256));
        const double hf = (T - x0) / (double)fine;
        if (!marchMethod(f, x0, y0, hf, fine, NumMethod::Rk4, reference)) {
            failCode(r, "not_evaluable");
            return r;
        }
    }
    double yFull = 0.0;
    double yHalf = 0.0;
    if (!marchMethod(f, x0, y0, h, n, method, yFull) ||
        !marchMethod(f, x0, y0, h / 2.0, 2 * n, method, yHalf)) {
        failCode(r, "not_evaluable");
        return r;
    }
    const double eFull = std::fabs(yFull - reference);
    const double eHalf = std::fabs(yHalf - reference);
    const double p = (eFull > 0.0 && eHalf > 0.0)
                         ? std::log(eFull / eHalf) / std::log(2.0)
                         : std::numeric_limits<double>::quiet_NaN();
    const bool shrinks = eHalf <= eFull * (1.0 + 1e-9);
    // A method that is exact for this right-hand side (RK4 on a polynomial,
    // for example) has both errors at round-off, where the ratio of two noise
    // values says nothing about the order.  That is a pass, not a failure.
    const bool roundOff = eFull <= 1e-11 * std::max(1.0, std::fabs(reference));
    const bool orderOk = roundOff ||
                         (std::isfinite(p) && std::fabs(p - expectedOrder) <= 1.2);
    r.solution = smartNum(yFull);
    r.hasNumeric = true;
    r.numericValue = yFull;
    r.point = "x=" + numStr(T);
    const Ex formula = code == 1
        ? Sym("y_{i+1} = y_i + h f(x_i, y_i)")
        : (code == 2 ? Sym("y_{i+1} = y_i + h/2 (f_i + f(x_i+h, y_i+h f_i))")
                     : Sym("y_{i+1} = y_i + h/6 (k_1 + 2k_2 + 2k_3 + k_4)"));
    addStep(r, "step.title.choose_method_and_step", formula,
            "step.note.the_method_has_a_known_order", "{\"method\":\"" + std::string(methodName) + "\"}");
    addStep(r, "step.title.compute_with_step_h", smartNum(yFull),
            "step.note.one_run_with_the_requested_step", "{\"n\":" + std::to_string(n) + "}",
            "y_h(" + numStr(T) + ") \xE2\x89\x88 " + numStr(yFull));
    addStep(r, "step.title.compute_with_half_step", smartNum(yHalf),
            "step.note.the_same_interval_with_half_the_step",
            "{\"n\":" + std::to_string(2 * n) + "}",
            "y_{h/2}(" + numStr(T) + ") \xE2\x89\x88 " + numStr(yHalf));
    addStep(r, "step.title.estimate_the_error", smartNum(eFull),
            haveExact ? "step.note.error_against_the_exact_solution"
                      : "step.note.error_against_a_fine_rk4_reference",
            "", "|y_h - y_ref| = " + numStr(eFull) + ", |y_{h/2} - y_ref| = " + numStr(eHalf));
    addStep(r, "step.title.measure_the_convergence_order",
            std::isfinite(p) ? smartNum(p) : nullptr,
            "step.note.halving_the_step_estimates_the_order", "",
            std::isfinite(p) ? "p = log2(e_h / e_{h/2}) = " + numStr(p) : "order not estimable");
    addCheck(r, "check.error_shrinks", shrinks, "check.halving_reduces_the_error", "",
             "e_h = " + numStr(eFull) + ", e_{h/2} = " + numStr(eHalf));
    addCheck(r, "check.convergence_order", orderOk, "check.close_to_the_expected_order",
             "{\"expected\":" + std::to_string(expectedOrder) + "}",
             std::isfinite(p) ? "observed p = " + numStr(p) : "observed p not estimable");
    return r;
}

// ---------------------------------------------------------------- linear system
