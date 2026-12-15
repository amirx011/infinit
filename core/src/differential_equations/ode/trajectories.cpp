// Infinit Lab — ordinary differential equation solver: trajectories implementation.
// SPDX-License-Identifier: Apache-2.0

#include "differential_equations/ode/internal.hpp"

namespace ode {

using namespace ode_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace ode_detail {

// ---------------------------------------------------------------- orthogonal
// Solve F(x,y,c) = 0 for a variable when F is at most quadratic in it. The
// coefficients may depend on the other symbols, which covers families such as
// (y-c)^2 = x and x^2 + y^2 = c^2 that the rational-root solver rejects because
// its coefficients are not numeric.
std::vector<Ex> quadraticBranches(const Ex& F, const std::string& var) {
    std::vector<Ex> out;
    std::vector<Ex> a;
    if (!polyCoeffs(expand(F), var, a)) return out;
    while (a.size() > 1 && a.back()->isZero()) a.pop_back();
    if (a.size() == 2 && !a[1]->isZero()) {
        out.push_back(simplify(Mul(Num(-1), a[0], Pow(a[1], Num(-1)))));
        return out;
    }
    if (a.size() == 3 && !a[2]->isZero()) {
        if (a[0]->isNum() && a[1]->isNum() && a[2]->isNum())
            return solveQuadraticExact(a[2]->num, a[1]->num, a[0]->num);
        Ex disc = simplify(Add(Pow(a[1], Num(2)), Mul(Num(-4), a[2], a[0])));
        Ex den = Mul(Num(2), a[2]);
        if (disc->isZero()) {
            // A repeated root: sqrt(0) has no inverse to divide by.
            out.push_back(simplify(Mul(Num(-1), a[1], Pow(den, Num(-1)))));
            return out;
        }
        Ex sq = Sqrt(disc);
        Ex linear = Mul(Num(-1), a[1], Pow(den, Num(-1)));
        Ex coeff = Mul(sq, Pow(den, Num(-1)));
        Ex shift = simplify(Mul(linear, Pow(coeff, Num(-1))));
        Ex r1 = simplify(Mul(coeff, Add(shift, Num(1))));
        Ex r2 = simplify(Mul(coeff, Add(shift, Num(-1))));
        out.push_back(r1);
        if (!equals(r1, r2)) out.push_back(r2);
    }
    return out;
}

// ---------------------------------------------------------------- trajectories
// tan(alpha) as an exact expression for the common angles and a bounded
// rational approximation otherwise.  Exact 30/45/60 keep the derivation
// readable; arbitrary angles still solve numerically through the same engine.
Ex tanDegrees(double angleDeg) {
    const double rad = angleDeg * 3.14159265358979323846 / 180.0;
    const double t = std::tan(rad);
    if (std::fabs(t) < 1e-14) return Num(0);
    if (std::fabs(t - 1.0) < 1e-12) return Num(1);
    if (std::fabs(t + 1.0) < 1e-12) return Num(-1);
    const double s3 = std::sqrt(3.0);
    if (std::fabs(t - s3) < 1e-10) return Sqrt(Num(3));
    if (std::fabs(t + s3) < 1e-10) return Mul(Num(-1), Sqrt(Num(3)));
    if (std::fabs(t - 1.0 / s3) < 1e-10) {
        return simplify(Mul(Sqrt(Num(3)), Pow(Num(3), Num(-1))));
    }
    if (std::fabs(t + 1.0 / s3) < 1e-10) {
        return Mul(Num(-1), simplify(Mul(Sqrt(Num(3)), Pow(Num(3), Num(-1)))));
    }
    return Num(Rational::fromDouble(t, 1000));
}

// Slope of the trajectory family from the family slope m.  A 90° crossing is
// the orthogonal case y′ = −1/m; otherwise tan α = (m_t − m)/(1 + m_t m)
// gives m_t = (m + tan α)/(1 − m tan α).
Ex trajectorySlopeFrom(const Ex& familySlope, double angleDeg, bool orthogonal,
                              bool& vertical) {
    vertical = false;
    const bool rightAngle = orthogonal || std::fabs(angleDeg - 90.0) < 1e-9;
    if (rightAngle) {
        if (familySlope->isZero()) {
            vertical = true;
            return nullptr;
        }
        return simplify(Mul(Num(-1), Pow(familySlope, Num(-1))));
    }
    if (std::fabs(angleDeg) < 1e-9) return familySlope;
    Ex t = tanDegrees(angleDeg);
    Ex denom = simplify(Add(Num(1), Mul(Num(-1), familySlope, t)));
    if (denom->isZero()) {
        vertical = true;
        return nullptr;
    }
    return simplify(Mul(Add(familySlope, t), Pow(denom, Num(-1))));
}

Result solveTrajectory(const std::string& input, const std::string& c,
                              double angleDeg, const std::string& x,
                              const std::string& y, const std::string& lang,
                              bool orthogonal) {
    const bool en = lang != "fa";
    // A crossing angle is only defined modulo 180 degrees, and odd multiples
    // of 90 are the orthogonal case.  Normalising first keeps tan() away from
    // the huge floating-point values it returns next to a pole, which used to
    // leak slopes such as -1.6e16 into the answer at -90 and 270 degrees.
    double angle = std::fmod(angleDeg, 180.0);
    if (angle <= -90.0) angle += 180.0;
    if (angle > 90.0) angle -= 180.0;
    if (std::fabs(angle) < 1e-9) angle = 0.0;
    if (std::fabs(std::fabs(angle) - 90.0) < 1e-6) angle = 90.0;
    const bool rightAngle = orthogonal || std::fabs(angle - 90.0) < 1e-9;
    Result r;
    r.mode = orthogonal ? "orthogonal" : "oblique";
    r.typeId = r.mode;
    r.trajectoryMode = r.mode;
    r.trajectoryAngle = rightAngle ? 90.0 : angle;
    r.family = input;

    const std::string eqTitle =
        orthogonal ? "ode.t.orthogonal_eq" : "ode.t.oblique_eq";
    const std::string familyTitle =
        orthogonal ? "ode.t.orthogonal_family" : "ode.t.oblique_family";
    const std::string trajTitle =
        orthogonal ? "ode.t.orthogonal_traj" : "ode.t.oblique_traj";
    auto familyNote = [&](bool explicitY) -> std::string {
        if (orthogonal) {
            return explicitY ? "ode.n.orthogonal_explicit"
                             : "ode.n.orthogonal_implicit";
        }
        return explicitY ? "ode.n.oblique_explicit" : "ode.n.oblique_implicit";
    };
    auto publish = [&]() {
        if (rightAngle) {
            r.orthogonal = r.trajectory;
            r.orthogonalExplicit = r.trajectoryExplicit;
            r.orthogonalSlope = r.trajectorySlope;
        }
    };
    auto finishWith = [&](const Ex& traj, bool explicitY, const Ex& slope) {
        r.trajectory = traj;
        r.trajectoryExplicit = explicitY;
        r.trajectorySlope = slope;
        r.solution = traj;
        r.ok = true;
        r.closedForm = true;
        publish();
    };

    try {
        std::string dep;
        Ex F = parseODEExpr(input, x, &dep, {x, y, c});
        r.normalized = F;
        // Explicit y(x,c) branches let the UI overlay the original family on
        // the trajectory direction field. Linear and quadratic families are
        // covered; a vertical family has no y-branch and is simply skipped.
        r.familyBranches = quadraticBranches(F, y);
        Ex Fx = simplify(diff(F, x));
        Ex Fy = simplify(diff(F, y));

        if (Fy->isZero()) {
            if (Fx->isZero()) {
                r.errorCode = "ode.f1004";
                return r;
            }
            addStepKey(r, "ode.t.vertical_family", F,
                       "ode.n.vertical_family_no_slope");
            if (rightAngle) {
                addStepKey(r, trajTitle, Sym(y), "ode.n.vertical_to_horizontal");
                finishWith(Sym(y), false, Num(0));
                return r;
            }
            if (std::fabs(angle) < 1e-9) {
                addStepKey(r, trajTitle, Sym(x), "ode.n.zero_angle_vertical");
                finishWith(Sym(x), false, nullptr);
                return r;
            }
            Ex cot = simplify(Pow(tanDegrees(angle), Num(-1)));
            addStepKey(r, eqTitle, Add({Deriv(Sym(y), x, 1), Mul(Num(-1), cot)}),
                       "ode.n.vertical_slope_cot");
            OdeOptions o;
            o.x = x;
            o.y = y;
            o.lang = lang;
            Result rr = solveODE(y + "' = " + toPlain(cot), o);
            if (!rr.ok) {
                // Do not report a successful triangle with no trajectory: the
                // answer would be blank.  Surface the inner failure instead.
                r.warnings.push_back("ode.w8");
                r.ok = false;
                r.closedForm = false;
                r.errorCode = rr.errorCode.empty() ? "unsupported_form" : rr.errorCode;
                r.errorDetail = rr.errorDetail;
                return r;
            }
            bool renamedFinal = false;
            if (!rr.steps.empty()) {
                Step& last = rr.steps.back();
                last.titleKey = familyTitle;
                last.noteKey = familyNote(rr.isExplicit);
                last.note.clear();
                renamedFinal = true;
            }
            for (auto& s : rr.steps) r.steps.push_back(s);
            r.assumptions.insert(r.assumptions.end(), rr.assumptions.begin(), rr.assumptions.end());
            r.checks.insert(r.checks.end(), rr.checks.begin(), rr.checks.end());
            Ex traj = rr.isExplicit && rr.explicitY ? rr.explicitY : rr.solution;
            if (!renamedFinal) addStepKey(r, familyTitle, traj, familyNote(rr.isExplicit));
            r.trajectory = traj;
            r.trajectoryExplicit = rr.isExplicit;
            r.trajectorySlope = cot;
            r.solution = traj;
            r.closedForm = rr.closedForm;
            r.ok = true;
            publish();
            return r;
        }

        Ex slope = simplify(Mul(Num(-1), Fx, Pow(Fy, Num(-1))));

        Ex cElim = nullptr;
        if (dependsOn(slope, c)) {
            std::vector<Ex> branches = quadraticBranches(F, c);
            if (branches.empty()) {
                Ex clin = solveLinear(F, c);
                if (clin) branches.push_back(clin);
            }
            // Keep only branches that actually remove c from the slope. A branch
            // that leaves c behind cannot describe a single trajectory family.
            std::vector<Ex> usable;
            for (auto& br : branches) {
                Ex cand = simplify(substitute(slope, c, br));
                if (!dependsOn(cand, c)) usable.push_back(br);
            }
            if (usable.empty()) {
                addStepKey(r, eqTitle, nullptr, "", "",
                           orthogonal
                               ? "y' = -1 / (" + toPretty(slope) + ")"
                               : "y' = (" + toPretty(slope) +
                                     " + tan(a)) / (1 - " + toPretty(slope) +
                                     " tan(a))");
                r.warnings.push_back("ode.w9");
                r.ok = false;
                r.closedForm = false;
                r.errorCode = "unsupported_form";
                r.errorDetail = "c could not be eliminated from the family slope";
                return r;
            }
            if (usable.size() > 1) {
                r.warnings.push_back("ode.w10");
            }
            cElim = usable.front();
            slope = simplify(substitute(slope, c, cElim));
        }

        if (dependsOn(slope, c)) {
            addStepKey(r, eqTitle, nullptr, "", "",
                       orthogonal
                           ? "y' = -1 / (" + toPretty(slope) + ")"
                           : "y' = (" + toPretty(slope) +
                                 " + tan(a)) / (1 - " + toPretty(slope) +
                                 " tan(a))");
            r.warnings.push_back("ode.w11");
            r.ok = false;
            r.closedForm = false;
            r.errorCode = "unsupported_form";
            r.errorDetail = "the trajectory equation still contains c";
            return r;
        }

        const std::string elimTitle = "ode.t.eliminate_c";
        if (cElim) {
            addStepKey(r, elimTitle, Add({Deriv(Sym(y), x, 1), Mul(Num(-1), slope)}),
                       "ode.n.eliminate_c_value", pjson({{"c", toPretty(cElim)}}));
        } else {
            addStepKey(r, elimTitle, Add({Deriv(Sym(y), x, 1), Mul(Num(-1), slope)}),
                       "ode.n.eliminate_c_direct");
        }

        if (slope->isZero()) {
            if (rightAngle) {
                addStepKey(r, trajTitle, Sym(x), "ode.n.horizontal_family");
                finishWith(Sym(x), false, nullptr);
                return r;
            }
            if (std::fabs(angle) < 1e-9) {
                addStepKey(r, trajTitle, Sym(y), "ode.n.zero_angle_horizontal");
                finishWith(Sym(y), false, Num(0));
                return r;
            }
        }

        bool vertical = false;
        Ex trajSlope = trajectorySlopeFrom(slope, angle, orthogonal, vertical);
        if (vertical) {
            addStepKey(r, trajTitle, Sym(x), "ode.n.infinite_trajectory_slope");
            finishWith(Sym(x), false, nullptr);
            return r;
        }
        r.trajectorySlope = trajSlope;

        if (orthogonal || rightAngle) {
            addStepKey(r, eqTitle, Add({Deriv(Sym(y), x, 1), Mul(Num(-1), trajSlope)}),
                       "ode.n.perpendicular_slopes_ode");
        } else {
            addStepKey(r, eqTitle, Add({Deriv(Sym(y), x, 1), Mul(Num(-1), trajSlope)}),
                       "ode.n.oblique_angle_ode",
                       pjson({{"tan", toPretty(tanDegrees(angle))}}));
        }

        OdeOptions o;
        o.x = x;
        o.y = y;
        o.lang = lang;
        Result rr = solveODE(y + "' = " + toPlain(trajSlope), o);
        if (!rr.ok) {
            // An unsolved trajectory must not masquerade as a finished answer.
            r.warnings.push_back("ode.w12");
            r.ok = false;
            r.closedForm = false;
            r.errorCode = rr.errorCode.empty() ? "unsupported_form" : rr.errorCode;
            r.errorDetail = rr.errorDetail;
            return r;
        }
        bool renamedFinal = false;
        if (!rr.steps.empty()) {
            Step& last = rr.steps.back();
            last.titleKey = familyTitle;
            last.noteKey = familyNote(rr.isExplicit);
            last.note.clear();
            renamedFinal = true;
        }
        for (auto& s : rr.steps) r.steps.push_back(s);
        r.assumptions.insert(r.assumptions.end(), rr.assumptions.begin(), rr.assumptions.end());
        r.checks.insert(r.checks.end(), rr.checks.begin(), rr.checks.end());
        Ex traj = rr.isExplicit && rr.explicitY ? rr.explicitY : rr.solution;
        if (!renamedFinal) r.steps.push_back({familyTitle, traj, familyNote(rr.isExplicit)});
        r.trajectory = traj;
        r.trajectoryExplicit = rr.isExplicit;
        r.trajectorySlope = trajSlope;
        r.solution = traj;
        r.closedForm = rr.closedForm;
        r.ok = true;
        publish();
        r.assumptions.push_back("ode.a3");
    } catch (const std::exception& e) {
        setCodedFailure(r, e, "trajectory");
    }
    return r;
}

} // namespace ode_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

Result solveOrthogonal(const std::string& input, const std::string& c,
                       const std::string& x, const std::string& y,
                       const std::string& lang) {
    return solveTrajectory(input, c, 90.0, x, y, lang, true);
}

Result solveOblique(const std::string& input, const std::string& c, double angleDeg,
                    const std::string& x, const std::string& y,
                    const std::string& lang) {
    return solveTrajectory(input, c, angleDeg, x, y, lang, false);
}

} // namespace ode
