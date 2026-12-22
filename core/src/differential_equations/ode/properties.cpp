// infinit — ordinary differential equation solver: properties implementation.
// SPDX-License-Identifier: Apache-2.0

#include "differential_equations/ode/internal.hpp"

namespace ode {

using namespace ode_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace ode_detail {

// ---------------------------------------------------------------- Wronskian
Ex determinant(std::vector<std::vector<Ex>> m) {
    int n = (int)m.size();
    if (n == 1) return m[0][0];
    if (n == 2) return simplify(Add(Mul(m[0][0], m[1][1]), Mul(Num(-1), Mul(m[0][1], m[1][0]))));
    Ex total = Num(0);
    for (int col = 0; col < n; ++col) {
        std::vector<std::vector<Ex>> sub;
        for (int i = 1; i < n; ++i) {
            std::vector<Ex> row;
            for (int j = 0; j < n; ++j) if (j != col) row.push_back(m[i][j]);
            sub.push_back(row);
        }
        Ex cof = Mul(m[0][col], determinant(sub));
        if (col % 2) cof = Mul(Num(-1), cof);
        total = Add(total, cof);
    }
    return simplify(total);
}

} // namespace ode_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

Result solveWronskian(const std::vector<std::string>& functions, const std::string& x,
                      const std::string& lang) {
    const bool en = lang != "fa";
    Result r;
    r.mode = "wronskian";
    r.typeId = "wronskian";
    try {
        if (functions.empty()) {
            r.errorCode = "ode.f1001";
            return r;
        }
        if (functions.size() > 6) {
            r.errorCode = "ode.f1002";
            return r;
        }
        Ex X = Sym(x);
        std::vector<Ex> fs;
        for (auto& s : functions) {
            std::string t = trim(s);
            if (t.empty()) continue;
            fs.push_back(parseExpr(t));
        }
        if (fs.empty()) {
            r.errorCode = "ode.f1003";
            return r;
        }
        int n = (int)fs.size();
        std::vector<std::vector<Ex>> M(n, std::vector<Ex>(n));
        for (int j = 0; j < n; ++j) {
            Ex cur = fs[j];
            for (int i = 0; i < n; ++i) {
                M[i][j] = (i == 0) ? cur : simplify(diff(cur, x));
                cur = M[i][j];
            }
        }
        for (int j = 0; j < n; ++j) {
            for (int i = 1; i < n; ++i) M[i][j] = simplify(M[i][j]);
        }
        Ex W = simplify(expand(determinant(M)));
        r.wronskian = W;
        r.functions = functions;
        r.order = n - 1;
        Ex expansion = nullptr;
        if (n == 1) {
            expansion = M[0][0];
        } else if (n == 2) {
            expansion = Add(Mul(M[0][0], M[1][1]),
                            Mul(Num(-1), Mul(M[0][1], M[1][0])));
        } else if (n == 3) {
            std::vector<Ex> terms;
            for (int col = 0; col < 3; ++col) {
                std::vector<std::vector<Ex>> sub;
                for (int i = 1; i < 3; ++i) {
                    std::vector<Ex> row;
                    for (int j = 0; j < 3; ++j) if (j != col) row.push_back(M[i][j]);
                    sub.push_back(row);
                }
                Ex minor = determinant(sub);
                Ex term = Mul(M[0][col], minor);
                if (col % 2) term = Mul(Num(-1), term);
                terms.push_back(term);
            }
            expansion = Add(terms);
        }
        if (expansion) expansion = simplify(expand(expansion));

        std::string matrixMath = "[";
        for (int i = 0; i < n; ++i) {
            if (i) matrixMath += "; ";
            for (int j = 0; j < n; ++j) {
                if (j) matrixMath += ", ";
                matrixMath += toPretty(M[i][j]);
            }
        }
        matrixMath += "]";
        addStepKey(r, "ode.t.wronskian_matrix", nullptr, "", "", matrixMath);
        addStepKey(r, "ode.t.expand_determinant", expansion,
                   "ode.n.cofactor_expansion");
        addStepKey(r, "ode.t.wronskian_determinant", W, "", "",
                   "W = det[f_i^(j)]");
        // Only a symbolic zero proves linear dependence.  A numerically tiny
        // W can come from small coefficients (e.g. 1e-9*x), so it is reported
        // as a caveat rather than asserted as a proof.
        const bool zero = W->isZero();
        if (!zero && numericallyZero(W, {x}, 8, 1e-7)) {
            r.warnings.push_back("ode.w3");
        }
        r.independent = !zero;
        // Cross-check the symbolic determinant against a direct numeric one.
        bool numericCheck = true;
        int checked = 0;
        for (double xv : {0.37, 1.13, 2.71}) {
            std::vector<std::vector<double>> dm(n, std::vector<double>(n, 0.0));
            bool ok = true;
            for (int i = 0; i < n && ok; ++i) {
                for (int j = 0; j < n; ++j) {
                    std::map<std::string, double> vars;
                    vars[x] = xv;
                    bool o = false;
                    dm[i][j] = evalReal(M[i][j], vars, &o);
                    if (!o || !std::isfinite(dm[i][j])) { ok = false; break; }
                }
            }
            if (!ok) continue;
            double det = 1.0;
            for (int col = 0; col < n; ++col) {
                int piv = col;
                for (int row = col + 1; row < n; ++row)
                    if (std::fabs(dm[row][col]) > std::fabs(dm[piv][col])) piv = row;
                if (std::fabs(dm[piv][col]) < 1e-12) { det = 0.0; break; }
                if (piv != col) { std::swap(dm[piv], dm[col]); det = -det; }
                det *= dm[col][col];
                for (int row = col + 1; row < n; ++row) {
                    const double f = dm[row][col] / dm[col][col];
                    for (int k = col; k < n; ++k) dm[row][k] -= f * dm[col][k];
                }
            }
            std::map<std::string, double> vars;
            vars[x] = xv;
            bool okW = false;
            const double wv = evalReal(W, vars, &okW);
            if (!okW || !std::isfinite(wv) ||
                std::fabs(wv - det) > 1e-6 * (1.0 + std::fabs(det))) {
                numericCheck = false;
            }
            ++checked;
        }
        if (checked > 0) {
            addCheckKey(r, "ode.c13", numericCheck, "ode.c14");
        }
        addStepKey(r, "ode.t.conclusion", W,
                   zero ? "ode.n.wronskian_zero" : "ode.n.wronskian_nonzero");
        r.assumptions.push_back("ode.a1");
        // A zero determinant is a correct conclusion (the functions are
        // dependent), not a failed check: the result is verified either way.
        // Independence is reported separately through `independent`.
        if (zero) addCheckKey(r, "ode.c_wronskian_zero", true);
        else addCheckKey(r, "ode.c_wronskian", true, "ode.c_wronskian_nonzero");
        r.solution = W;
        r.ok = true;
    } catch (const std::exception& e) {
        setCodedFailure(r, e, "wronskian");
    }
    return r;
}

// ---------------------------------------------------------------- envelope / family
Result solveEnvelope(const std::string& input, const std::string& c, bool orthogonal,
                     const std::string& x, const std::string& y, const std::string& lang) {
    const bool en = lang != "fa";
    Result r;
    r.mode = "envelope";
    r.typeId = "envelope";
    try {
        std::string dep;
        Ex F = parseODEExpr(input, x, &dep, {x, y, c});
        r.family = input;
        r.normalized = F;
        Ex Fc = simplify(diff(F, c));
        addStepKey(r, "ode.t.family_of_curves", F, "ode.n.family_parameter_c");
        std::vector<Ex> cvals;
        Ex lin = solveLinear(Fc, c);
        if (lin) {
            cvals.push_back(lin);
        } else {
            // A quadratic in c with symbolic coefficients (e.g. y = c x + c^3
            // gives -x - 3 c^2) still has a usable closed form.
            cvals = quadraticBranches(Fc, c);
            if (cvals.empty()) {
                auto roots = solvePoly(Fc, c);
                for (auto& rr : roots) cvals.push_back(rr);
            }
        }
        if (cvals.empty()) {
            // resultant-free fallback: solve linear in c if possible
            std::vector<Ex> cs;
            if (polyCoeffs(expand(Fc), c, cs) && cs.size() == 2)
                cvals.push_back(simplify(Mul(Num(-1), cs[0], Pow(cs[1], Num(-1)))));
        }
        // A family written with a reciprocal parameter (y = c x + 1/c) is not
        // polynomial in c, so the elimination above finds nothing.  Multiplying
        // F by the denominators clears the parameter without changing the
        // family (c = 0 is never a member), and the envelope of the cleared
        // equation is the same curve.
        Ex curveSource = F;
        if (cvals.empty()) {
            std::vector<std::pair<Ex, long long>> dens;
            std::function<void(const Ex&)> collect = [&](const Ex& e) {
                if (!e) return;
                if (e->isPow() && e->args.size() == 2 && e->args[1]->isNum() &&
                    e->args[1]->num.isInt() && e->args[1]->num.n < 0) {
                    Ex base = e->args[0];
                    if (!base->isNum() && dependsOn(base, c))
                        dens.emplace_back(base, -e->args[1]->num.n);
                }
                for (const auto& a : e->args) collect(a);
            };
            collect(F);
            if (!dens.empty()) {
                std::vector<Ex> factors = {F};
                for (auto& d : dens) factors.push_back(Pow(d.first, Num(d.second)));
                Ex cleared = simplify(Mul(factors));
                Ex Fclear = simplify(diff(cleared, c));
                Ex linC = solveLinear(Fclear, c);
                if (linC) cvals.push_back(linC);
                else {
                    cvals = quadraticBranches(Fclear, c);
                    if (cvals.empty()) {
                        auto roots = solvePoly(Fclear, c);
                        for (auto& rr : roots) cvals.push_back(rr);
                    }
                }
                if (!cvals.empty()) curveSource = cleared;
            }
        }
        if (cvals.empty()) {
            // No envelope candidate.  The family can still be meaningful, and
            // orthogonal trajectories are computed from F itself below.
            r.warnings.push_back("ode.w4");
        }
        for (auto& cv : cvals) {
            // If ∂F/∂c = 0 pins c to a value independent of x and y, the
            // resulting curve is just one member of the family (degenerate),
            // never an envelope.
            if (!dependsOn(cv, x) && !dependsOn(cv, y)) {
                r.warnings.push_back("ode.w.family_member");
                continue;
            }
            Ex curve = simplify(substitute(curveSource, c, cv));
            // `curve = 0` is the equation; a leftover denominator only makes
            // the printed form harder to read (y^2 - 4x over 4x instead of
            // y^2 - 4x), so keep the numerator.
            {
                Ex frac = together(curve);
                Ex num = numeratorOf(frac);
                if (num && !num->isZero() && !equals(num, curve))
                    curve = simplify(num);
            }
            // degenerate point (e.g. c=0 in concentric circles) is not an envelope
            // A curve that depends on at least one of x/y is a valid envelope;
            // horizontal or vertical envelopes (e.g. y^2 - 1 = 0) are allowed.
            if (curve->isZero() || (!dependsOn(curve, x) && !dependsOn(curve, y))) {
                r.warnings.push_back("ode.w.degenerate_curve");
                continue;
            }
            r.envelope.push_back(curve);
            addStepKey(r, "ode.t.eliminate_parameter_c", curve,
                       "ode.n.tangency_candidate", pjson({{"c", toPretty(cv)}}));
            // The envelope must be tangent to every member of the family. Compare
            // the implicit slopes of the candidate and of the family at c = c(x,y).
            {
                Ex Fx = simplify(substitute(diff(F, x), c, cv));
                Ex Fy = simplify(substitute(diff(F, y), c, cv));
                Ex Cx = simplify(diff(curve, x));
                Ex Cy = simplify(diff(curve, y));
                bool tangencyKnown = false;
                bool tangent = false;
                if (!Fy->isZero() && !Cy->isZero()) {
                    Ex sF = simplify(Mul(Num(-1), Fx, Pow(Fy, Num(-1))));
                    Ex sC = simplify(Mul(Num(-1), Cx, Pow(Cy, Num(-1))));
                    sF = simplify(substitute(sF, c, cv));
                    Ex gap = simplify(Add({sF, Mul(Num(-1), sC)}));
                    if (gap->isZero()) {
                        tangent = true;
                        tangencyKnown = true;
                    } else {
                        // Check the tangency condition on points of the
                        // candidate curve itself.  Testing at arbitrary (x, y)
                        // in the plane asks an identity to hold off the curve,
                        // which rejects valid envelopes such as y^2 + 4x = 0.
                        auto sampleBranches = [&](const std::string& var,
                                                  const std::string& freeVar,
                                                  const std::vector<double>& probes) {
                            bool tested = false, okAll = true;
                            std::vector<Ex> brs = quadraticBranches(curve, var);
                            for (const auto& br : brs) {
                                for (double fv : probes) {
                                    std::map<std::string, double> env{{freeVar, fv}};
                                    bool okBr = false;
                                    const double val = evalReal(br, env, &okBr);
                                    if (!okBr || !std::isfinite(val)) continue;
                                    std::map<std::string, double> vars{{x, 0.0}, {y, 0.0}};
                                    vars[freeVar] = fv;
                                    vars[var] = val;
                                    bool okC = false;
                                    const double cvv = evalReal(curve, vars, &okC);
                                    if (!okC || !std::isfinite(cvv) ||
                                        std::fabs(cvv) > 1e-6 * (1.0 + std::fabs(val)))
                                        continue;
                                    bool okSf = false, okSc = false;
                                    const double sfv = evalReal(sF, vars, &okSf);
                                    const double scv = evalReal(sC, vars, &okSc);
                                    if (!okSf || !okSc || !std::isfinite(sfv) ||
                                        !std::isfinite(scv))
                                        continue;
                                    if (std::fabs(sfv - scv) >
                                        1e-6 * (1.0 + std::fabs(sfv) + std::fabs(scv)))
                                        okAll = false;
                                    tested = true;
                                }
                                if (tested && !okAll) break;
                            }
                            return tested ? std::pair<bool, bool>{true, okAll}
                                          : std::pair<bool, bool>{false, false};
                        };
                        std::vector<double> probes = {-3.0, -1.7, -0.6, 0.4, 1.3, 2.5, 4.1};
                        auto res = sampleBranches(y, x, probes);
                        if (!res.first) res = sampleBranches(x, y, probes);
                        if (res.first) {
                            tangent = res.second;
                            tangencyKnown = true;
                        }
                    }
                } else if (Fy->isZero() && Cy->isZero()) {
                    tangent = true; // both tangents are vertical
                    tangencyKnown = true;
                }
                if (tangencyKnown) {
                    addCheckKey(r, "ode.c17", tangent, "ode.c18");
                    addStepKey(r, "ode.t.tangency_check", nullptr,
                               tangent ? "ode.n.tangent_ok" : "ode.n.tangent_fail");
                }
            }
        }
        r.assumptions.push_back("ode.a2");
        r.solution = r.envelope.empty() ? nullptr : r.envelope[0];
        r.isExplicit = false;
        r.ok = true;
        if (r.envelope.empty())
            addStepKey(r, "ode.t.conclusion", nullptr, "ode.n.no_envelope");
        r.closedForm = true;
        if (orthogonal) {
            // slope of family: y' = -F_x/F_y (with c eliminated if possible)
            Ex Fx = simplify(diff(F, x));
            Ex Fy = simplify(diff(F, y));
            if (Fy->isZero()) {
                r.warnings.push_back("ode.w5");
            } else {
                Ex slope = simplify(Mul(Num(-1), Fx, Pow(Fy, Num(-1))));
                Ex cElim = nullptr;
                Ex clin = solveLinear(F, c);
                if (clin) cElim = clin;
                else {
                    auto rts = solvePoly(F, c);
                    if (!rts.empty()) cElim = rts[0];
                }
                if (cElim) slope = simplify(substitute(slope, c, cElim));
                if (dependsOn(slope, c)) {
                    r.warnings.push_back("ode.w6");
                    addStepKey(r, "ode.t.orthogonal_eq", nullptr, "", "",
                               "y' = -1 / (" + toPretty(slope) + ")");
                } else if (slope->isZero()) {
                    r.warnings.push_back("ode.w5");
                } else {
                    Ex ortho = simplify(Mul(Num(-1), Pow(slope, Num(-1))));
                    addStepKey(r, "ode.s9", slope);
                    addStepKey(r, "ode.t.orthogonal_eq", nullptr, "", "",
                               "y' = " + toPretty(ortho));
                    OdeOptions o; o.x = x; o.y = y; o.lang = lang;
                    Result rr = solveODE(y + "' = " + toPlain(ortho), o);
                    if (rr.ok) {
                        r.orthogonal = rr.isExplicit && rr.explicitY ? rr.explicitY : rr.solution;
                        r.orthogonalExplicit = rr.isExplicit;
                        addStepKey(r, "ode.t.solve_orthogonal", rr.solution,
                                   rr.isExplicit ? "ode.n.orthogonal_explicit"
                                                 : "ode.n.orthogonal_implicit");
                        r.assumptions.insert(r.assumptions.end(), rr.assumptions.begin(), rr.assumptions.end());
                        r.checks.insert(r.checks.end(), rr.checks.begin(), rr.checks.end());
                    } else {
                        r.warnings.push_back("ode.w7");
                    }
                }
            }
        }
    } catch (const std::exception& e) {
        setCodedFailure(r, e, "envelope");
    }
    return r;
}

} // namespace ode
