// infinit — linear algebra workbenches: numeric_methods implementation.
// SPDX-License-Identifier: Apache-2.0

#include "algebra/linear_algebra/internal.hpp"

#include <limits>

namespace ode {

using namespace linalg_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace linalg_detail {

// ---------------------------------------------------------------- iterative solvers
Result linalgIterative(const TopicRequest& req) {
    Result r;
    baseId(r, "linalg_iterative", "x");
    SMat A;
    std::string code;
    if (!parseMatrixText(req.matrixText("matrix", "4, 1; 1, 3"), A, code, 8)) {
        failCode(r, code);
        return r;
    }
    std::vector<Ex> b;
    if (!parseVectorText(req.text("rhs", "1, 2"), b, code)) {
        failCode(r, "linalg_bad_rhs");
        return r;
    }
    const int n = (int)A.size();
    if (A.size() != A.front().size() || (int)b.size() != n) {
        failCode(r, "linalg_dimension_mismatch");
        return r;
    }
    const std::string method = req.text("method", "jacobi");
    if (method != "jacobi" && method != "gauss_seidel" && method != "gs") {
        failCode(r, "linalg_bad_method");
        return r;
    }
    addStep(r, "step.title.write_the_matrix",
            Sym("A = " + matText(A) + ",   b = " + tupleText(b)));
    std::vector<std::vector<double>> N;
    if (!numericMatrix(A, N)) {
        failCode(r, "linalg_numeric_required");
        return r;
    }
    std::vector<double> rhs(n, 0.0);
    for (int i = 0; i < n; ++i) {
        if (hasSymbols(b[i])) {
            failCode(r, "linalg_numeric_required");
            return r;
        }
        bool ok = false;
        rhs[i] = evalReal(b[i], {}, &ok);
        if (!ok) {
            failCode(r, "linalg_numeric_required");
            return r;
        }
    }
    double aScale = 0.0;
    for (const auto& row : N)
        for (double v : row) aScale = std::max(aScale, std::fabs(v));
    const double aRef = std::max(1e-300, aScale);
    for (int i = 0; i < n; ++i)
        if (!std::isfinite(N[i][i]) || std::fabs(N[i][i]) < 1e-14 * aRef) {
            failCode(r, "linalg_singular_matrix");
            return r;
        }
    const bool gaussSeidel =
        method == "gauss_seidel" || method == "gs";
    std::vector<double> x(n, 0.0);
    std::vector<double> old(n, 0.0);
    double initialResidual = 0.0;
    for (int i = 0; i < n; ++i) initialResidual += rhs[i] * rhs[i];
    initialResidual = std::sqrt(initialResidual);
    const double bNorm = initialResidual;
    const double xBlowupLimit =
        1e8 * std::max(1.0, bNorm / std::max(aRef, 1e-300));
    int lastIteration = 0;
    bool blewUp = false;
    for (int iter = 1; iter <= 1000; ++iter) {
        lastIteration = iter;
        old = x;
        for (int i = 0; i < n; ++i) {
            double s = rhs[i];
            for (int j = 0; j < n; ++j) {
                if (j == i) continue;
                s -= N[i][j] * (gaussSeidel ? x[j] : old[j]);
            }
            x[i] = s / N[i][i];
        }
        double change = 0.0;
        for (int i = 0; i < n; ++i)
            change = std::max(change, std::fabs(x[i] - old[i]));
        double magnitude = 0.0;
        bool nonFinite = false;
        for (double v : x) {
            if (!std::isfinite(v)) nonFinite = true;
            else magnitude = std::max(magnitude, std::fabs(v));
        }
        if (nonFinite || !std::isfinite(magnitude) ||
            magnitude > xBlowupLimit) {
            blewUp = true;
            break;
        }
        const double xRef = std::max(1e-300, magnitude);
        if (iter == 1 || iter % 4 == 0 || change < 1e-14 * xRef) {
            addStep(r, "step.title.iterate",
                    Sym("k = " + std::to_string(iter) + ",   x = " +
                        tupleText([&] {
                            std::vector<Ex> v(n, Num(0));
                            for (int i = 0; i < n; ++i) v[i] = approxEx(x[i]);
                            return v;
                        }())),
                    "step.note.jacobi_and_gauss_seidel_trade_storage_for_iterations");
        }
        if (change < 1e-15 * xRef) break;
    }
    std::vector<double> ax(n, 0.0);
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j) ax[i] += N[i][j] * x[j];
    double residual = 0.0;
    for (int i = 0; i < n; ++i) residual += (ax[i] - rhs[i]) * (ax[i] - rhs[i]);
    residual = std::sqrt(residual);
    // A residual is meaningful only relative to the size of b.  The plan
    // forbids presenting an unverified iterate as the answer, so a divergence
    // or a residual above 1e-5 relative is an error, not a warning.
    const double tolerance = 1e-5 * std::max(1e-300, initialResidual);
    const bool diverged =
        blewUp || !std::isfinite(residual) ||
        (initialResidual > 0.0 && residual > initialResidual);
    addCheck(r, "check.iterative_residual_is_small",
             std::isfinite(residual) && residual <= tolerance, "", "",
             "||A x - b|| = " + numStr(residual, 4));
    if (diverged || !std::isfinite(residual) || residual > tolerance) {
        r.ok = false;
        r.verified = false;
        r.errorCode = diverged ? "linalg_iterative_diverged"
                               : "linalg_iterative_not_converged";
        r.errorDetail = "||A x - b|| = " + numStr(residual, 6) +
                        ", tolerance = " + numStr(tolerance, 6);
        return r;
    }
    std::vector<Ex> xEx(n, Num(0));
    for (int i = 0; i < n; ++i) xEx[i] = approxEx(x[i]);
    r.solution = Sym("x = " + tupleText(xEx) +
                     ",   ||A x - b|| = " + numStr(residual, 8));
    r.functions.push_back("x = " + tupleText(xEx));
    return r;
}

// ---------------------------------------------------------------- linear programming
Result linalgLp(const TopicRequest& req) {
    Result r;
    baseId(r, "linalg_lp", "z");
    std::vector<Ex> c;
    std::string code;
    if (!parseVectorText(req.text("objective", "3, 2"), c, code) ||
        c.empty()) {
        failCode(r, "linalg_dimension_mismatch");
        return r;
    }
    const int n = (int)c.size();
    SMat A;
    if (!parseMatrixText(req.text("constraints", "1, 1; 1, 0; 0, 1"), A,
                         code, 8) ||
        A.empty() || (int)A.front().size() != n) {
        failCode(r, "linalg_dimension_mismatch");
        return r;
    }
    std::vector<Ex> b;
    if (!parseVectorText(req.text("bounds", "4, 2, 3"), b, code) ||
        b.size() != A.size()) {
        failCode(r, "linalg_bad_rhs");
        return r;
    }
    const int m = (int)A.size();
    addStep(r, "step.title.write_the_problem",
            Sym("max " + tupleText(c) + " . x   s.t.   A x <= b,   x >= 0"),
            "step.note.the_simplex_method_walks_between_vertices");
    addStep(r, "step.title.write_the_matrix",
            Sym("A = " + matText(A) + ",   b = " + tupleText(b) +
                ",   c = " + tupleText(c)));

    std::vector<std::vector<double>> Ad(m, std::vector<double>(n, 0.0));
    std::vector<double> bd(m, 0.0), cd(n, 0.0);
    for (int i = 0; i < m; ++i) {
        if (hasSymbols(b[i])) {
            failCode(r, "linalg_numeric_required");
            return r;
        }
        bool ok = false;
        bd[i] = evalReal(b[i], {}, &ok);
        if (!ok) {
            failCode(r, "linalg_numeric_required");
            return r;
        }
        if (bd[i] < -1e-12) {
            failCode(r, "linalg_lp_negative_rhs");
            return r;
        }
        for (int j = 0; j < n; ++j) {
            if (hasSymbols(A[i][j])) {
                failCode(r, "linalg_numeric_required");
                return r;
            }
            Ad[i][j] = evalReal(A[i][j], {}, &ok);
            if (!ok) {
                failCode(r, "linalg_numeric_required");
                return r;
            }
        }
    }
    for (int j = 0; j < n; ++j) {
        if (hasSymbols(c[j])) {
            failCode(r, "linalg_numeric_required");
            return r;
        }
        bool ok = false;
        cd[j] = evalReal(c[j], {}, &ok);
        if (!ok) {
            failCode(r, "linalg_numeric_required");
            return r;
        }
    }

    const int cols = n + m + 1;
    std::vector<std::vector<double>> T(m + 1,
                                       std::vector<double>(cols, 0.0));
    for (int i = 0; i < m; ++i) {
        for (int j = 0; j < n; ++j) T[i][j] = Ad[i][j];
        T[i][n + i] = 1.0;
        T[i][cols - 1] = bd[i];
    }
    for (int j = 0; j < n; ++j) T[m][j] = -cd[j];
    std::vector<int> basis(m, 0);
    for (int i = 0; i < m; ++i) basis[i] = n + i;
    addStep(r, "step.title.build_the_tableau",
            Sym("T = " + matText(approxMatrix(T))),
            "step.note.the_tableau_holds_the_slacks_and_the_reduced_costs");

    double cScale = 0.0;
    for (double v : cd) cScale = std::max(cScale, std::fabs(v));
    cScale = std::max(1e-300, cScale);
    double aScale = 0.0;
    for (int i = 0; i < m; ++i)
        for (int j = 0; j < n; ++j)
            aScale = std::max(aScale, std::fabs(Ad[i][j]));
    const double costTol = 1e-10 * cScale;
    const double pivTol = 1e-12 * std::max(1e-300, aScale);

    bool optimal = false, unbounded = false;
    for (int iter = 0; iter < 500; ++iter) {
        int enter = -1;
        // Bland's rule (smallest index with negative reduced cost) prevents
        // cycling and terminates on degenerate vertices.
        for (int j = 0; j < cols - 1; ++j) {
            if (T[m][j] < -costTol) {
                enter = j;
                break;
            }
        }
        if (enter < 0) {
            optimal = true;
            break;
        }
        int leave = -1;
        double bestRatio = std::numeric_limits<double>::infinity();
        for (int i = 0; i < m; ++i) {
            if (T[i][enter] > pivTol) {
                const double ratio = T[i][cols - 1] / T[i][enter];
                const double tieTol =
                    leave < 0 ? 0.0 : 1e-12 * (1.0 + std::fabs(bestRatio));
                if (leave < 0 || ratio < bestRatio - tieTol ||
                    (std::fabs(ratio - bestRatio) <= tieTol &&
                     basis[i] < basis[leave])) {
                    bestRatio = ratio;
                    leave = i;
                }
            }
        }
        if (leave < 0) {
            unbounded = true;
            break;
        }
        const double pivot = T[leave][enter];
        if (!std::isfinite(pivot) || std::fabs(pivot) <= pivTol) {
            unbounded = true;
            break;
        }
        for (int j = 0; j < cols; ++j) T[leave][j] /= pivot;
        for (int i = 0; i <= m; ++i) {
            if (i == leave) continue;
            const double factor = T[i][enter];
            const double rowZeroTol = (i == m) ? 1e-15 * cScale : pivTol;
            if (std::fabs(factor) <= rowZeroTol) continue;
            for (int j = 0; j < cols; ++j) T[i][j] -= factor * T[leave][j];
        }
        basis[leave] = enter;
        addStep(r, "step.title.eliminate",
                Sym("pivot row " + std::to_string(leave + 1) + ", column " +
                    std::to_string(enter + 1)),
                "step.note.the_simplex_method_walks_between_vertices");
    }
    if (unbounded) {
        failCode(r, "linalg_lp_unbounded");
        return r;
    }
    if (!optimal) {
        failCode(r, "linalg_lp_not_converged");
        return r;
    }
    std::vector<double> x(n, 0.0);
    for (int i = 0; i < m; ++i)
        if (basis[i] < n) x[basis[i]] = T[i][cols - 1];
    double value = 0.0;
    double xMag = 0.0;
    for (int j = 0; j < n; ++j) {
        value += cd[j] * x[j];
        xMag += std::fabs(x[j]);
        if (!std::isfinite(x[j])) {
            failCode(r, "linalg_lp_not_converged");
            return r;
        }
    }
    if (!std::isfinite(value)) {
        failCode(r, "linalg_lp_not_converged");
        return r;
    }
    bool feasible = true;
    for (int i = 0; i < m; ++i) {
        double lhs = 0.0;
        for (int j = 0; j < n; ++j) lhs += Ad[i][j] * x[j];
        const double scale =
            std::max({1e-300, std::fabs(bd[i]), std::fabs(lhs),
                      aScale * xMag});
        if (lhs > bd[i] + 1e-7 * scale) feasible = false;
    }
    if (!feasible) {
        failCode(r, "linalg_lp_infeasible");
        return r;
    }
    std::string xText;
    for (int j = 0; j < n; ++j) {
        if (j) xText += ", ";
        xText += numStr(x[j], 8);
    }
    std::string solutionXText;
    for (int j = 0; j < n; ++j) {
        if (j) solutionXText += ", ";
        solutionXText += numStr(x[j], 6);
    }
    addCheck(r, "check.simplex_vertex_is_feasible", feasible, "", "",
             "A x <= b, x >= 0");
    addStep(r, "step.title.read_the_optimum",
            Sym("x = (" + xText + "),   z = " + numStr(value, 8)),
            "step.note.the_optimum_is_attained_at_a_vertex");
    r.solution = Sym("x = (" + solutionXText + "),   z = " +
                     numStr(value, 8));
    return r;
}

// ---------------------------------------------------------------- matrix games
Result linalgGame(const TopicRequest& req) {
    Result r;
    baseId(r, "linalg_game", "v");
    SMat A;
    std::string code;
    if (!parseMatrixText(req.matrixText("matrix", "3, 0; 0, 2"), A, code, 8)) {
        failCode(r, code);
        return r;
    }
    if (A.size() != 2 || A.front().size() != 2) {
        failCode(r, "linalg_dimension_mismatch");
        return r;
    }
    addStep(r, "step.title.write_the_matrix", Sym("A = " + matText(A)));
    double a[2][2];
    for (int i = 0; i < 2; ++i)
        for (int j = 0; j < 2; ++j) {
            if (hasSymbols(A[i][j])) {
                failCode(r, "linalg_numeric_required");
                return r;
            }
            bool ok = false;
            a[i][j] = evalReal(A[i][j], {}, &ok);
            if (!ok) {
                failCode(r, "linalg_numeric_required");
                return r;
            }
        }
    double aScale = 0.0;
    for (int i = 0; i < 2; ++i)
        for (int j = 0; j < 2; ++j)
            aScale = std::max(aScale, std::fabs(a[i][j]));
    const double aRef = std::max(1e-300, aScale);
    const double rowMin0 = std::min(a[0][0], a[0][1]);
    const double rowMin1 = std::min(a[1][0], a[1][1]);
    const double maximin = std::max(rowMin0, rowMin1);
    const double colMax0 = std::max(a[0][0], a[1][0]);
    const double colMax1 = std::max(a[0][1], a[1][1]);
    const double minimax = std::min(colMax0, colMax1);

    if (std::fabs(maximin - minimax) < 1e-9 * aRef) {
        const int row = rowMin0 >= rowMin1 ? 0 : 1;
        const int col = colMax0 <= colMax1 ? 0 : 1;
        addStep(r, "step.title.find_the_saddle_point",
                Sym("maximin = minimax = " + numStr(maximin, 8) +
                    ",   row " + std::to_string(row + 1) + ", column " +
                    std::to_string(col + 1)),
                "step.note.a_saddle_point_is_a_pure_strategy_equilibrium");
        // Report the pure equilibrium in the same strategy-vector shape as
        // the mixed case, so the answer always has one readable form.
        const std::string rowStrategy = row == 0 ? "(1, 0)" : "(0, 1)";
        const std::string colStrategy = col == 0 ? "(1, 0)" : "(0, 1)";
        r.solution = Sym("value = " + numStr(maximin, 8) +
                         ",   row strategy = " + rowStrategy +
                         ",   column strategy = " + colStrategy);
        return r;
    }

    const double denom = a[0][0] + a[1][1] - a[0][1] - a[1][0];
    if (std::fabs(denom) < 1e-12 * aRef) {
        failCode(r, "linalg_game_degenerate");
        return r;
    }
    const double value =
        (a[0][0] * a[1][1] - a[0][1] * a[1][0]) / denom;
    const double p = (a[1][1] - a[1][0]) / denom;
    const double q = (a[1][1] - a[0][1]) / denom;
    addStep(r, "step.title.solve_the_mixed_game",
            Sym("p = " + numStr(p, 8) + ",   q = " + numStr(q, 8) +
                ",   value = " + numStr(value, 8)),
            "step.note.mixed_strategies_equalize_the_expected_payoffs");
    const double rowPayoff = p * (q * a[0][0] + (1.0 - q) * a[0][1]) +
                             (1.0 - p) * (q * a[1][0] + (1.0 - q) * a[1][1]);
    addCheck(r, "check.mixed_strategies_attain_the_value",
             std::fabs(rowPayoff - value) <
                 1e-7 * std::max(aRef, std::fabs(value)),
             "", "", "expected payoff = " + numStr(rowPayoff, 8));
    r.solution = Sym("value = " + numStr(value, 8) + ",   row strategy = (" +
                     numStr(p, 6) + ", " + numStr(1.0 - p, 6) +
                     "),   column strategy = (" + numStr(q, 6) + ", " +
                     numStr(1.0 - q, 6) + ")");
    return r;
}

} // namespace linalg_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
