// infinit — ordinary differential equation solver: api implementation.
// SPDX-License-Identifier: Apache-2.0

#include "differential_equations/ode/internal.hpp"

namespace ode {

using namespace ode_detail;

// ---------------------------------------------------------------- API
Ex parseODE(const std::string& input, const std::string& x, std::string* dep) {
    return parseODEExpr(input, x, dep, {x, "y", "c"});
}

bool isClosedForm(const Ex& e) { return !hasUnevaluatedIntegral(e); }

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace ode_detail {

const TypeName* findTypeName(const std::string& id) {
    for (const TypeName& entry : kTypeNames)
        if (id == entry.id) return &entry;
    return nullptr;
}

} // namespace ode_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

std::string typeNameFa(const std::string& id) {
    // The engine is language-free: Persian labels ship in the app catalogue
    // (`ui.type.*`), which the UI consults before falling back to these names.
    (void)id;
    return std::string();
}

std::string typeNameEn(const std::string& id) {
    const TypeName* entry = findTypeName(id);
    return entry ? std::string(entry->en) : std::string();
}

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace ode_detail {

std::vector<std::string> splitTopLevelCommas(const std::string& s) {
    std::vector<std::string> out;
    std::string cur;
    int depth = 0;
    for (char c : s) {
        if (c == '(' || c == '[' || c == '{') ++depth;
        else if (c == ')' || c == ']' || c == '}') --depth;
        if (c == ',' && depth == 0) {
            out.push_back(trim(cur));
            cur.clear();
        } else {
            cur += c;
        }
    }
    out.push_back(trim(cur));
    return out;
}

// `y(0) = 1`, `y'(0) = -4`, `y''(1) = 2`.  The condition is parsed by hand so
// `y(0)` is never mistaken for a function call.
bool parseInitialCondition(const std::string& raw, const std::string& y,
                           InitialCondition& ic) {
    const std::string s = trim(raw);
    const size_t lp = s.find('(');
    if (lp == std::string::npos) return false;
    std::string head = trim(s.substr(0, lp));
    if (head.empty() || head.rfind(y, 0) != 0) return false;
    size_t pos = y.size();
    int order = 0;
    while (pos < head.size() && head[pos] == '\'') { ++order; ++pos; }
    if (pos < head.size() && head[pos] == '^') {
        // y^(3)(0) is also accepted.
        ++pos;
        if (pos >= head.size() || head[pos] != '(') return false;
        size_t close = head.find(')', pos);
        if (close == std::string::npos) return false;
        const std::string digits = head.substr(pos + 1, close - pos - 1);
        if (digits.empty() || digits.size() > 2) return false;
        for (char c : digits) if (!std::isdigit((unsigned char)c)) return false;
        order = std::stoi(digits);
        if (order > 10) return false;
        pos = close + 1;
    }
    if (pos != head.size()) return false;
    int depth = 0;
    size_t rp = std::string::npos;
    for (size_t i = lp; i < s.size(); ++i) {
        if (s[i] == '(') ++depth;
        else if (s[i] == ')' && --depth == 0) { rp = i; break; }
    }
    if (rp == std::string::npos) return false;
    const size_t eq = s.find('=', rp);
    if (eq == std::string::npos) return false;
    ic.order = order;
    ic.pointText = trim(s.substr(lp + 1, rp - lp - 1));
    ic.valueText = trim(s.substr(eq + 1));
    if (ic.pointText.empty() || ic.valueText.empty()) return false;
    try {
        ic.point = parseExpr(ic.pointText);
        ic.value = parseExpr(ic.valueText);
    } catch (...) {
        return false;
    }
    return true;
}

std::vector<std::string> constantNames(const Ex& e) {
    std::vector<std::string> syms, out;
    collectSymbols(e, syms);
    auto isIntegrationConst = [](const std::string& s) {
        if (s == "C") return true;
        if (s.size() < 2 || s[0] != 'C') return false;
        return std::all_of(s.begin() + 1, s.end(),
                           [](unsigned char c) { return std::isdigit(c); });
    };
    for (auto& s : syms)
        if (isIntegrationConst(s)) out.push_back(s);
    std::sort(out.begin(), out.end(), [](const std::string& a, const std::string& b) {
        if (a == "C") return b != "C";
        if (b == "C") return false;
        return a.size() != b.size() ? a.size() < b.size() : a < b;
    });
    out.erase(std::unique(out.begin(), out.end()), out.end());
    return out;
}

// The applied curve must pass through every initial condition.  A linear
// solve of a nonlinear constant, or a branch choice, can otherwise produce a
// curve that misses the point.
bool explicitInitialConditionsHold(const Ex& y,
                                   const std::vector<InitialCondition>& ics,
                                   const std::string& x) {
    for (const auto& ic : ics) {
        try {
            Ex lhs = substitute(diffN(y, x, ic.order), x, ic.point);
            bool okL = false, okR = false;
            const double a = evalReal(simplify(lhs), {}, &okL);
            const double b = evalReal(ic.value, {}, &okR);
            if (!okL || !okR || !std::isfinite(a) || !std::isfinite(b)) return false;
            const double scale = std::max(1.0, std::fabs(b));
            if (std::fabs(a - b) > 1e-8 * scale) return false;
        } catch (...) {
            return false;
        }
    }
    return true;
}

// Substitute the integration constants into a general solution so that the
// inline initial conditions hold.  Every equation is affine in the constants,
// so three exact evaluations recover its coefficients.
bool applyInitialConditions(Result& base, const std::vector<InitialCondition>& ics,
                            const std::string& x, const std::string& y, Ex& solOut,
                            Ex& explicitOut, bool& isExplicitOut) {
    if (!base.ok || !base.solution) return false;

    // Compare a solved curve with one initial value at its point.
    auto holds = [&](const Ex& cand, const InitialCondition& ic) -> bool {
        try {
            bool ok = false;
            const double v =
                evalReal(simplify(substitute(cand, x, ic.point)), {}, &ok);
            bool okI = false;
            const double target = evalReal(ic.value, {}, &okI);
            if (!ok || !okI || !std::isfinite(v) || !std::isfinite(target)) {
                return false;
            }
            return std::fabs(v - target) <= 1e-6 * std::max(1.0, std::fabs(target));
        } catch (...) {
            return false;
        }
    };

    // Explicit branch: for linear equations the constants enter linearly, so
    // a few exact evaluations recover them.  A separable branch such as
    // -1/(x + C) or tan(x + C) is not linear in C; the numeric check at the
    // end rejects that attempt and the implicit family below handles it.
    auto tryApplied = [&]() -> bool {
        if (!(base.isExplicit && base.explicitY)) return false;
        const Ex yExpr = base.explicitY;
        std::vector<std::string> names = constantNames(yExpr);
        if (names.empty()) {
            for (const auto& ic : ics) {
                if (!holds(diffN(yExpr, x, ic.order), ic)) return false;
            }
            solOut = yExpr;
            explicitOut = yExpr;
            isExplicitOut = true;
            return true;
        }
        std::vector<std::vector<Ex>> M;
        std::vector<Ex> rhs;
        for (const auto& ic : ics) {
            auto evalAt = [&](const std::map<std::string, Ex>& subs) -> Ex {
                Ex e = diffN(yExpr, x, ic.order);
                e = substitute(e, x, ic.point);
                for (const auto& kv : subs) e = substitute(e, kv.first, kv.second);
                return simplify(e);
            };
            auto hasAnyConstant = [&](const Ex& expr) {
                for (const auto& name : names)
                    if (dependsOn(expr, name)) return true;
                return false;
            };
            std::map<std::string, Ex> zero;
            for (const auto& n : names) zero[n] = Num(0);
            Ex g0 = evalAt(zero);
            if (!g0 || dependsOn(g0, x) || hasAnyConstant(g0)) return false;
            std::vector<Ex> row;
            for (const auto& n : names) {
                auto unit = zero;
                unit[n] = Num(1);
                Ex v = evalAt(unit);
                if (!v || dependsOn(v, x) || hasAnyConstant(v)) return false;
                row.push_back(simplify(Add(v, Mul(Num(-1), g0))));
            }
            M.push_back(row);
            rhs.push_back(simplify(Add(ic.value, Mul(Num(-1), g0))));
        }
        if (M.size() != names.size()) return false;
        std::vector<Ex> values;
        if (!solveRationalSystem(M, rhs, values) || values.size() != names.size()) {
            return false;
        }
        Ex sol = base.solution;
        Ex ex = base.explicitY;
        for (size_t i = 0; i < names.size(); ++i) {
            sol = substitute(sol, names[i], values[i]);
            if (ex) ex = substitute(ex, names[i], values[i]);
        }
        Ex grown = simplify(ex);
        if (!explicitInitialConditionsHold(grown, ics, x)) return false;
        solOut = simplify(sol);
        explicitOut = grown;
        isExplicitOut = true;
        return true;
    };
    // A branch such as 1/(-x - C) is singular at the initial point, so the
    // coefficient probe can divide by zero.  Treat that as "not linear in the
    // constants" and let the implicit family below answer.
    bool applied = false;
    try { applied = tryApplied(); } catch (...) { applied = false; }
    if (applied) return true;

    // Implicit family u(x, y) = C: with one initial value the constant is
    // u(x0, y0), which is exact even when the solved branch is nonlinear in C.
    if (!base.solution || ics.size() != 1) return false;
    const InitialCondition& ic = ics.front();
    if (ic.order != 0) return false;
    try {
        Ex u0 = simplify(substitute(substitute(base.solution, x, ic.point), y, ic.value));
        Ex family = simplify(Add(base.solution, Mul(Num(-1), u0)));
        Ex ex = tryExplicit(family, x, y, true, true);
        if (ex) {
            Ex neg = simplify(Mul(Num(-1), ex));
            if (holds(ex, ic)) {
                solOut = ex;
            } else if (holds(neg, ic)) {
                solOut = neg;
            } else {
                ex = nullptr;
            }
            if (ex) {
                explicitOut = solOut;
                isExplicitOut = true;
                return true;
            }
        }
        for (const auto& cand :
             explicitLogFormulaCandidates(family, x, y, true)) {
            if (holds(cand, ic)) {
                solOut = cand;
                explicitOut = cand;
                isExplicitOut = true;
                return true;
            }
        }
    } catch (...) {
        // A singular family (for example -1/y at y = 0) falls through to the
        // constant branch below.
    }

    // The constant curve y = y0 is a solution exactly when it satisfies the
    // equation; that also covers points where the family is singular.
    if (holds(ic.value, ic)) {
        try {
            Ex res = base.normalized;
            for (int k = 1; k <= 8 && res; ++k) {
                res = substituteSubexpr(res, Deriv(Sym(y), x, k), Num(0));
            }
            res = simplify(substitute(res, y, ic.value));
            if (res && res->isZero()) {
                solOut = ic.value;
                explicitOut = ic.value;
                isExplicitOut = true;
                return true;
            }
        } catch (...) {
        }
    }
    return false;
}

// Decimal literals with many digits parse to exact rationals whose
// denominators overflow during symbolic differentiation/simplification.  Keep
// moderately precise rationals exact, but replace very long terminating
// decimals with a nearby bounded-denominator rational.  This preserves more
// than enough numeric accuracy for ODE trajectories while avoiding spurious
// overflow failures.
bool isDecimalDenominator(long long d) {
    if (d <= 1) return false;
    while (d % 2 == 0) d /= 2;
    while (d % 5 == 0) d /= 5;
    return d == 1;
}

Ex compactDecimalExpr(const Ex& e) {
    if (!e) return e;
    if (e->isNum()) {
        if (!e->num.isInt() && e->num.d > 1000000 &&
            isDecimalDenominator(e->num.d)) {
            try {
                return Num(Rational::fromDouble(e->num.toDouble(), 10000));
            } catch (...) {
                return e;
            }
        }
        return e;
    }
    if (e->isSym() || e->args.empty()) return e;
    std::vector<Ex> args;
    args.reserve(e->args.size());
    for (const auto& a : e->args) args.push_back(compactDecimalExpr(a));
    switch (e->kind) {
        case Kind::Add: return Add(args);
        case Kind::Mul: return Mul(args);
        case Kind::Pow: return Pow(args[0], args[1]);
        case Kind::Func: return Fn(e->name, args);
        default: return e;
    }
}

// Numeric answer for an initial value problem with no supported closed form.
// The highest derivative is isolated, the resulting first-order system is
// integrated inside the C++ core with adaptive DOPRI5 (or BDF2 when stiffness
// is detected), and the full trajectory is exposed for plotting and checks.
// Only called when the input actually carries initial conditions, so ordinary
// unsupported equations keep their honest symbolic error.
bool tryNumericIVP(Builder& b, const std::string& equation,
                   const std::vector<InitialCondition>& ics) {
    Ex F;
    try {
        F = compactDecimalExpr(parseODEExprCompact(equation, b.x, nullptr, {b.x, b.y, "c"}));
    } catch (...) {
        return false;
    }
    const int order = maxOrderOf(F, b.x);
    if (order < 1 || order > 10) return false;
    Ex marker = Sym("__q");
    Ex G = substituteSubexpr(F, Deriv(Sym(b.y), b.x, order), marker);
    std::vector<Ex> cs;
    if (!polyCoeffs(expand(G), "__q", cs) || cs.size() != 2 || cs[1]->isZero()) return false;
    Ex rhs = simplify(expand(Mul(Num(-1), cs[0], Pow(cs[1], Num(-1)))));
    if (!rhs) return false;
    bool badDeriv = false;
    std::function<void(const Ex&)> scanDeriv = [&](const Ex& e) {
        if (!e || badDeriv) return;
        if (isDeriv(e) && e->args.size() == 3 && e->args[0]->isSym(b.y) &&
            e->args[1]->isSym(b.x) && derivOrder(e) >= order)
            badDeriv = true;
        for (auto& c : e->args) scanDeriv(c);
    };
    scanDeriv(rhs);
    if (badDeriv) return false;

    // Collect the numeric initial state from the parsed conditions.
    if (ics.empty()) return false;
    double x0 = 0.0;
    bool havePoint = false;
    std::vector<double> y0(order, 0.0);
    std::vector<bool> haveOrder(order, false);
    bool assumedZero = false;
    for (const auto& ic : ics) {
        if (ic.order < 0 || ic.order >= order) continue;
        bool okP = false, okV = false;
        const double p = evalReal(ic.point, {}, &okP);
        const double v = evalReal(ic.value, {}, &okV);
        if (!okP || !okV || !std::isfinite(p) || !std::isfinite(v)) return false;
        if (!havePoint) {
            x0 = p;
            havePoint = true;
        } else if (std::fabs(p - x0) > 1e-9 * std::max(1.0, std::fabs(x0))) {
            return false; // two-point boundary conditions are not an IVP
        }
        y0[ic.order] = v;
        haveOrder[ic.order] = true;
    }
    if (!havePoint) return false;
    for (int k = 0; k < order; ++k)
        if (!haveOrder[k]) assumedZero = true;

    numeric::OdeNumOptions nopt;
    nopt.rtol = b.opt.numericRtol > 0 ? b.opt.numericRtol : 1e-6;
    nopt.atol = b.opt.numericAtol > 0 ? b.opt.numericAtol : 1e-9;
    nopt.denseSamples = 80;
    double xEnd = b.opt.numericEnd;
    if (!std::isfinite(xEnd) || xEnd == x0) xEnd = x0 + 1.0;
    numeric::OdeTrajectory traj;
    const bool integrated =
        numeric::integrateSymbolicRhs(rhs, b.x, b.y, order, x0, y0, xEnd, traj, nopt);

    b.r.ok = integrated;
    b.r.order = order;
    b.r.normalized = F;
    b.r.typeId = order == 1 ? "numeric_first_order"
                            : (order == 2 ? "numeric_second_order" : "numeric_higher_order");
    b.r.method = "runge_kutta";
    b.r.closedForm = false;
    b.r.verified = false;
    b.r.numericOnly = true;
    b.r.numericRhs = toPlain(rhs);
    b.r.numericNote = order == 1 ? "ode.n.numeric_first_order"
                                 : (order == 2 ? "ode.n.numeric_second_order"
                                               : "ode.n.numeric_higher_order");
    b.r.numericNoteParams = pjson({{"rhs", toPlain(rhs)}});
    b.r.errorCode.clear();
    b.r.errorParams.clear();
    b.r.errorDetail.clear();
    b.r.steps.clear();
    b.r.checks.clear();
    b.r.warnings.clear();
    if (!traj.sampleT.empty() && traj.sampleT.size() == traj.sampleY.size()) {
        b.r.trajectoryX = traj.sampleT;
        b.r.trajectoryY = traj.sampleY;
    } else {
        b.r.trajectoryX = traj.t;
        b.r.trajectoryY = traj.y;
    }
    b.r.eventX = traj.eventT;
    b.r.eventY = traj.eventY;
    b.r.eventName = traj.eventName;
    b.r.numericMethod = traj.method;
    b.r.numericSteps = traj.steps;
    b.r.numericRejected = traj.rejected;
    b.r.numericError = traj.errorEstimate;
    b.r.numericStiff = traj.stiff;
    if (!integrated) {
        b.r.errorCode = traj.errorCode.empty() ? "integration_failed" : traj.errorCode;
        b.r.errorDetail = traj.errorDetail;
        return true;
    }
    b.step("ode.t.numeric_ivp", F, "ode.n.numeric_ivp",
           pjson({{"order", std::to_string(order)}, {"rhs", toPlain(rhs)}}));
    addCheckKey(b.r, "ode.c11", true, "ode.c12");
    // Independent numerical checks: the trajectory starts at the requested
    // state and its endpoint/initial state are finite.
    bool initialOk = !traj.y.empty() && (int)traj.y.front().size() == order;
    if (initialOk) {
        for (int k = 0; k < order; ++k)
            if (std::fabs(traj.y.front()[k] - y0[k]) >
                1e-12 * std::max(1.0, std::fabs(y0[k])))
                initialOk = false;
    }
    bool finiteOk = !traj.t.empty() && std::isfinite(traj.t.back());
    if (finiteOk) {
        for (double v : traj.y.back())
            if (!std::isfinite(v)) finiteOk = false;
    }
    Check ci;
    ci.name = "initial state reproduced";
    ci.ok = initialOk;
    ci.detail = initialOk ? "trajectory starts at the requested initial state"
                          : "trajectory start does not match the initial state";
    b.r.checks.push_back(ci);
    Check cf;
    cf.name = "trajectory is finite";
    cf.ok = finiteOk;
    cf.detail = finiteOk ? "trajectory endpoint is finite"
                         : "trajectory contains a non-finite value";
    b.r.checks.push_back(cf);
    if (assumedZero) {
        Check cw;
        cw.name = "missing initial derivatives";
        cw.ok = true;
        cw.detail = "missing higher-order initial conditions were taken as zero";
        b.r.checks.push_back(cw);
    }
    if (initialOk && finiteOk) {
        b.r.verified = true;
        for (const auto& c : b.r.checks)
            if (!c.ok) b.r.verified = false;
    } else {
        b.r.verified = false;
    }
    b.r.warnings.push_back("ode.w2");
    return true;
}

} // namespace ode_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

Result solveODE(const std::string& input, const OdeOptions& opt) {
    auto t0 = std::chrono::steady_clock::now();
    Result r;
    r.mode = "ode";
    r.engine = "native";
    Builder b(r, opt);
    try {
        // Inline initial conditions: "y' + 2*y = 4, y(0) = 1".  The app's ODE
        // page has no separate initial-value fields, so the conditions arrive
        // in the same string as the equation.
        std::vector<InitialCondition> ics;
        std::string odeText = input;
        std::string icDep = opt.y;
        {
            const auto parts = splitTopLevelCommas(input);
            if (parts.size() > 1) {
                std::string detected;
                try {
                    parseODEExpr(parts[0], opt.x, &detected, {opt.x, opt.y, "c"});
                } catch (...) {
                    detected.clear();
                }
                if (!detected.empty() && detected != "dx" && detected != "dy")
                    icDep = detected;
                std::vector<InitialCondition> parsed;
                bool ok = true;
                for (size_t i = 1; i < parts.size(); ++i) {
                    InitialCondition ic;
                    if (!parseInitialCondition(parts[i], icDep, ic)) { ok = false; break; }
                    ic.point = compactDecimalExpr(ic.point);
                    ic.value = compactDecimalExpr(ic.value);
                    parsed.push_back(ic);
                }
                if (ok && !parsed.empty()) {
                    odeText = parts[0];
                    ics = std::move(parsed);
                }
            }
        }
        if (!ics.empty()) {
            OdeOptions childOpt = opt;
            childOpt.y = icDep;
            Result base = solveODE(odeText, childOpt);
            base.timeMs = std::chrono::duration_cast<std::chrono::milliseconds>(
                              std::chrono::steady_clock::now() - t0).count();
            if (!base.ok || base.numericOnly) {
                Result numeric;
                numeric.mode = "ode";
                numeric.engine = "native";
                Builder nb(numeric, childOpt);
                if (tryNumericIVP(nb, odeText, ics)) {
                    numeric.timeMs = std::chrono::duration_cast<std::chrono::milliseconds>(
                                         std::chrono::steady_clock::now() - t0).count();
                    return numeric;
                }
                return base;
            }
            Ex sol, ex;
            bool expl = false;
            if (applyInitialConditions(base, ics, opt.x, icDep, sol, ex, expl)) {
                base.solution = sol;
                base.explicitY = expl ? ex : nullptr;
                base.isExplicit = expl;
                addCheckKey(base, "check.initial_conditions_hold", true);
            } else {
                base.warnings.push_back("ode.w.initial_conditions_unapplied");
            }
            return base;
        }
        std::string dep;
        Ex F = compactDecimalExpr(parseODEExprCompact(input, opt.x, &dep, {opt.x, opt.y, "c"}));
        if (!dep.empty() && dep != opt.y && dep != "dx" && dep != "dy") {
            b.y = dep;
            b.Y = Sym(b.y);
            b.P = Deriv(b.Y, b.x, 1);
        }
        r.normalized = F;
        std::vector<std::string> syms;
        collectSymbols(F, syms);
        bool diffForm = false;
        for (auto& s : syms) if (s == "dx" || s == "dy") diffForm = true;

        Ex M, N;
        if (diffForm) {
            if (!extractMN(F, b.x, b.y, M, N)) {
                b.fail("ode.f11");
                r.timeMs = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
                return r;
            }
            b.step("ode.t.differential_form", nullptr, "ode.n.differential_form",
                   pjson({{"M", toPretty(M)}, {"N", toPretty(N)}}));
            r.order = 1;
            Ex yp = simplify(Mul(Num(-1), M, Pow(N, Num(-1))));
            b.r.alsoForms = firstOrderForms(yp, &M, &N, b.x, b.y);
            // Catalogue step 2: an exact differential form is solved by its
            // potential function.  The integrating-factor search is step 6,
            // so it must not run before the explicit families get a chance.
            if (tryExact(b, F, M, N, true, false)) {
                r.timeMs = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
                return r;
            }
            // Not exact: run the full explicit first-order pipeline on
            // y' = -M/N, which applies the catalogue in its canonical order
            // (separable → linear → Bernoulli → homogeneous → integrating
            // factor → Riccati → substitution).
            try {
                Result rr = solveODE(b.y + "' = " + toPlain(yp), opt);
                if (rr.ok) {
                    Step form;
                    form.titleKey = "ode.t.differential_form";
                    form.noteKey = "ode.n.differential_form_not_exact";
                    rr.steps.insert(rr.steps.begin(), form);
                    rr.timeMs = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
                    rr.normalized = F;
                    return rr;
                }
            } catch (...) {}
            b.fail("ode.f12");
            r.timeMs = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
            return r;
        }

        // derivative order
        int maxOrder = 0;
        std::function<void(const Ex&)> scan = [&](const Ex& e) {
            if (!e) return;
            if (isDeriv(e) && e->args[1]->isSym(b.x)) maxOrder = std::max(maxOrder, derivOrder(e));
            for (auto& c : e->args) scan(c);
        };
        scan(F);
        if (maxOrder == 0) {
            b.fail("ode.f13");
            r.timeMs = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
            return r;
        }
        r.order = maxOrder;

        if (maxOrder >= 2) {
            if (solveHigherOrder(b, F)) {
                // The symbolic route may have reported an honest failure. For a
                // second-order equation the numeric fallback still gives a real
                // answer, so replace the error instead of stopping there.
                if (!r.ok && maxOrder == 2 && tryNumericSecondOrder(b, F)) {
                    r.timeMs = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
                    return r;
                }
                r.timeMs = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
                return r;
            }
            // A second-order equation outside the symbolic catalogue still has
            // a real, checkable answer: numeric RK4 trajectories.
            if (maxOrder == 2 && tryNumericSecondOrder(b, F)) {
                r.timeMs = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
                return r;
            }
            // y'' = f(x)
            std::vector<Ex> cs;
            if (maxOrder == 2 && polyCoeffs(expand(F), "__p2", cs)) {
                // not applicable; try direct: F is linear in y''
            }
            r.ok = false;
            b.fail("ode.f14");
            r.timeMs = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
            return r;
        }

        // ---- order 1
        Ex p = Deriv(b.Y, b.x, 1);
        Ex t = Sym("__p");
        Ex G = substituteSubexpr(F, p, t);
        std::vector<Ex> cs;
        const bool polynomialInP = polyCoeffs(expand(G), "__p", cs);
        // Clairaut/Lagrange are parametric in y′ and must be recognized before
        // y′ is isolated.  Otherwise a Lagrange equation such as
        // (y′)³ − y·y′ = 0 would be split into quadratic sign branches and
        // reported as separable, losing its parametric answer.  An equation
        // that is linear in y′ is left to the ordinary catalogue.
        if (!(polynomialInP && cs.size() <= 2) && tryClairautLagrange(b, F, p)) {
            r.timeMs = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
            return r;
        }
        // solve for y'
        Ex yp;
        if (polynomialInP && cs.size() >= 2) {
            // A factor of p means y' = 0 is one branch; drop it so higher
            // degree equations such as (y')^3 - y y' = 0 reduce to a
            // solvable quadratic in y'.
            while (cs.size() > 3 && cs[0]->isZero()) cs.erase(cs.begin());
            if (cs.size() == 2 && !cs[1]->isZero()) {
                yp = simplify(Mul(Num(-1), cs[0], Pow(cs[1], Num(-1))));
            } else if (cs.size() == 3 && !cs[2]->isZero()) {
                // nonlinear in y' (quadratic) — try the exact quadratic formula
                Ex root1, root2;
                if (cs[0]->isNum() && cs[1]->isNum() && cs[2]->isNum()) {
                    const auto exact = solveQuadraticExact(cs[2]->num, cs[1]->num,
                                                           cs[0]->num);
                    if (exact.empty()) {
                        yp = nullptr;
                        b.fail("ode.f15");
                        r.timeMs = std::chrono::duration_cast<std::chrono::milliseconds>(
                                       std::chrono::steady_clock::now() - t0).count();
                        return r;
                    }
                    root1 = exact[0];
                    root2 = exact.size() > 1 ? exact[1] : exact[0];
                } else {
                    Ex disc = simplify(Add(Pow(cs[1], Num(2)),
                                           Mul(Num(-4), cs[2], cs[0])));
                    Ex sq = Sqrt(disc);
                    Ex den = Mul(Num(2), cs[2]);
                    Ex linear = Mul(Num(-1), cs[1], Pow(den, Num(-1)));
                    if (disc->isZero()) {
                        root1 = simplify(linear);
                        root2 = root1;
                    } else {
                        Ex coeff = Mul(sq, Pow(den, Num(-1)));
                        Ex shift = simplify(Mul(linear, Pow(coeff, Num(-1))));
                        root1 = simplify(Mul(coeff, Add(shift, Num(1))));
                        root2 = simplify(Mul(coeff, Add(shift, Num(-1))));
                    }
                }
                // solve each branch independently (without steps duplication)
                const bool twoBranches = !equals(root1, root2);
                Result best;
                for (auto& br : {root1, root2}) {
                    OdeOptions o2 = opt;
                    o2.steps = opt.steps;
                    Result rr = solveODE(b.y + "' = " + toPlain(br), o2);
                    if (rr.ok) { best = rr; break; }
                }
                if (best.ok) {
                    if (twoBranches) {
                        best.warnings.push_back("ode.w.two_branches");
                    }
                    best.engine = "native";
                    best.timeMs = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
                    return best;
                }
                yp = nullptr;
            } else {
                yp = nullptr;
            }
        }
        if (!yp) {
            b.fail("ode.f15");
            r.timeMs = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
            return r;
        }
        r.normalized = F;

        std::vector<TermPow> ts;
        if (!powerTerms(yp, b.y, ts)) ts.clear();
        const Ex* formM = cs.size() == 2 ? &cs[0] : nullptr;
        const Ex* formN = cs.size() == 2 ? &cs[1] : nullptr;
        b.r.alsoForms = !dependsOn(yp, b.y)
                            ? std::vector<std::string>()
                            : firstOrderForms(yp, formM, formN, b.x, b.y);
        // Canonical first-order catalogue, simplest and most specific first
        // (docs/engine/classification_order.md): separable → exact → linear →
        // Bernoulli → homogeneous → exact via integrating factor → Riccati →
        // linear substitution.  The first family that matches owns the answer.
        //
        // Separation goes first because an equation such as
        // y′ = 4xy/(x²+1) is both linear and separable, and the separation
        // steps are the shorter, more natural explanation.
        if (trySeparable(b, yp)) {
            r.timeMs = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
            return r;
        }
        // Exact M(x,y) + N(x,y)y′ = 0 is solved by its potential function,
        // not by the linear integrating factor (which often leaves a needlessly
        // complicated integral).  A pure quadrature y′ = f(x) is trivially
        // exact; it is left to the dedicated quadrature step at the end so it
        // keeps that label.
        if (cs.size() == 2) {
            Ex M0 = cs[0], N0 = cs[1];
            if ((dependsOn(M0, b.y) || dependsOn(N0, b.y)) &&
                tryExact(b, F, M0, N0, false, false)) {
                r.timeMs = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
                return r;
            }
        }
        if (!ts.empty() && tryLinear(b, yp, ts)) {
            r.timeMs = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
            return r;
        }
        if (!ts.empty() && tryBernoulli(b, yp, ts)) {
            r.timeMs = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
            return r;
        }
        if (tryHomogeneous(b, yp)) {
            r.timeMs = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
            return r;
        }
        // Exact equations that were not exact as written: search for an
        // integrating factor (catalogue step 6).
        if (cs.size() == 2) {
            Ex M = cs[0], N = cs[1];
            if (tryExact(b, F, M, N, false)) {
                r.timeMs = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
                return r;
            }
        }
        if (!ts.empty()) {
            if (tryRiccati(b, yp, ts)) {
                r.timeMs = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
                return r;
            }
        }
        // Affine shift y′ = (ax+by+c)/(dx+ey+f) and y′ = f(ax+by+c) are the
        // most general reductions, so they come last (catalogue step 9).
        if (tryAffineHomogeneous(b, yp)) {
            r.timeMs = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
            return r;
        }
        if (tryLinearSub(b, yp)) {
            r.timeMs = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
            return r;
        }
        // pure quadrature
        if (!dependsOn(yp, b.y)) {
            Ex sol = Add(integrate(yp, b.x), Cst(1));
            b.step("ode.t71", sol, "ode.n68");
            setSolution(b.r, "quadrature", sol, true, sol);
            b.r.normalized = F;
            return b.r;
        }
        {
            Result simplified = trySimplifiedFallback(F, opt);
            if (simplified.ok) {
                simplified.timeMs = std::chrono::duration_cast<std::chrono::milliseconds>(
                    std::chrono::steady_clock::now() - t0).count();
                return simplified;
            }
        }
        r.ok = false;
        // A Riccati equation is recognisable but not always solvable: without
        // a particular solution the reduction cannot continue, so say that
        // instead of the generic "no supported form" message.
        bool riccatiShape = false;
        if (!ts.empty()) {
            bool shape = true;
            for (auto& t : ts) {
                if (!t.exp->isNum() || !t.exp->num.isInt() || t.exp->num.n < 0 ||
                    t.exp->num.n > 2) {
                    shape = false;
                    break;
                }
            }
            riccatiShape = shape && !coeffOf(ts, 2)->isZero();
        }
        b.fail(riccatiShape ? "ode.f19" : "ode.f16");
        r.normalized = F;
    } catch (const OverflowError& e) {
        b.fail("ode.f17", pjson({{"p0", e.what()}}));
    } catch (const EngineError& e) {
        // A coded refusal from the parser or a helper ("too_complex" for a
        // deeply nested expression, for instance) keeps its own code instead
        // of becoming the generic analysis error.
        b.fail(e.code.empty() ? "ode.f18" : e.code, pjson({{"p0", e.detail}}));
    } catch (const std::exception& e) {
        b.fail("ode.f18", pjson({{"p0", e.what()}}));
    }
    r.timeMs = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
    return r;
}

} // namespace ode
