// infinit — linear algebra workbenches: core_topics implementation.
// SPDX-License-Identifier: Apache-2.0

#include "algebra/linear_algebra/internal.hpp"

namespace ode {

using namespace linalg_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace linalg_detail {

// ---------------------------------------------------------------- topics
Result linalgRank(const TopicRequest& req) {
    Result r;
    baseId(r, "linalg_rank", "r");
    SMat A;
    std::string code;
    if (!parseMatrixText(req.matrixText("matrix", "1, 2, 3; 2, 4, 6; 1, 1, 1"),
                         A, code, 8)) {
        failCode(r, code);
        return r;
    }
    const int rows = (int)A.size();
    const int cols = (int)A.front().size();
    r.normalized = Sym("A = " + matText(A));

    addStep(r, "step.title.write_the_matrix", Sym("A = " + matText(A)));
    const Rref g = rowReduce(A, true);
    for (const auto& op : g.ops) addStep(r, "step.title.eliminate", Sym(op));
    addStep(r, "step.title.row_reduce", Sym(matText(g.m)),
            "step.note.row_operations_do_not_change_the_row_space");

    const int rank = (int)g.pivots.size();
    std::string pivotList;
    for (int p : g.pivots) {
        if (!pivotList.empty()) pivotList += ", ";
        pivotList += std::to_string(p + 1);
    }
    if (pivotList.empty()) pivotList = "none";
    addStep(r, "step.title.identify_the_pivots", Sym("pivot columns: " + pivotList),
            "step.note.pivot_columns_name_the_independent_columns");

    addStep(r, "step.title.read_the_rank",
            Sym("rank(A) = " + std::to_string(rank)));

    // Null space: one basis vector per free column.
    std::vector<int> freeCols;
    for (int c = 0; c < cols; ++c)
        if (std::find(g.pivots.begin(), g.pivots.end(), c) == g.pivots.end())
            freeCols.push_back(c);
    std::vector<std::vector<Ex>> nullBasis;
    for (int f : freeCols) {
        std::vector<Ex> v(cols, Num(0));
        v[f] = Num(1);
        for (int i = 0; i < rank; ++i)
            v[g.pivots[i]] = simp(Mul(Num(-1), g.m[i][f]));
        nullBasis.push_back(std::move(v));
    }
    std::string nullText;
    if (nullBasis.empty()) {
        nullText = "{0}";
    } else {
        for (size_t i = 0; i < nullBasis.size(); ++i) {
            if (i) nullText += ",  ";
            nullText += "v_" + std::to_string(i + 1) + " = " +
                        vectorText(nullBasis[i]);
        }
    }
    addStep(r, "step.title.find_the_null_space", Sym(nullText),
            "step.note.the_null_space_vectors_solve_a_v_0");

    std::string colText;
    for (int p : g.pivots) {
        std::vector<Ex> col;
        for (int i = 0; i < rows; ++i) col.push_back(A[i][p]);
        if (!colText.empty()) colText += ",  ";
        colText += vectorText(col);
    }
    if (colText.empty()) colText = "{0}";
    addStep(r, "step.title.find_the_column_space", Sym("{" + colText + "}"),
            "step.note.the_column_space_is_spanned_by_the_pivot_columns");

    std::string rowText;
    for (int i = 0; i < rank; ++i) {
        if (!rowText.empty()) rowText += ",  ";
        rowText += rowVectorText(g.m[i]);
    }
    if (rowText.empty()) rowText = "{0}";
    addStep(r, "step.title.find_the_row_space", Sym("{" + rowText + "}"),
            "step.note.the_row_space_is_spanned_by_the_nonzero_rows_of_the_rref");

    addStep(r, "step.title.check_the_dimension_theorem",
            Sym("rank + nullity = " + std::to_string(rank) + " + " +
                std::to_string(cols - rank) + " = " + std::to_string(cols)),
            "step.note.rank_plus_nullity_equals_the_number_of_columns");

    r.solution = Sym("rank(A) = " + std::to_string(rank) +
                     ",  nullity(A) = " + std::to_string(cols - rank));
    for (size_t i = 0; i < nullBasis.size(); ++i)
        r.functions.push_back("v_" + std::to_string(i + 1) + " = " +
                              vectorText(nullBasis[i]));

    bool nullOk = true;
    for (auto& v : nullBasis) {
        const std::vector<Ex> prod = multiplyMatrixVector(A, v);
        for (auto& e : prod)
            if (!zeroEx(e)) nullOk = false;
    }
    addCheck(r, "check.null_space_vector_satisfies_a_v_0", nullOk, "", "",
             "A v_j = 0");

    // Independent certificate for the rank: the pivot columns themselves must
    // be linearly independent, so their submatrix has full column rank.
    SMat pivotSub(rows, std::vector<Ex>(rank, Num(0)));
    for (int i = 0; i < rows; ++i)
        for (int j = 0; j < rank; ++j)
            pivotSub[i][j] = A[i][g.pivots[j]];
    const Rref pivotRank = rowReduce(pivotSub, false);
    addCheck(r, "check.pivot_columns_are_independent",
             (int)pivotRank.pivots.size() == rank, "", "",
             "rank = " + std::to_string(rank));

    if (rank < std::min(rows, cols)) r.warnings.push_back("warning.rank_deficient");
    if (g.symbolic) r.assumptions.push_back("assumption.generic_symbolic_pivots");
    return r;
}

Result linalgDet(const TopicRequest& req) {
    Result r;
    baseId(r, "linalg_det", "det");
    SMat A;
    std::string code;
    if (!parseMatrixText(req.matrixText("matrix", "1, 2; 3, 4"), A, code, 8)) {
        failCode(r, code);
        return r;
    }
    if (A.size() != A.front().size()) {
        failCode(r, "linalg_not_square");
        return r;
    }
    r.normalized = Sym("A = " + matText(A));
    addStep(r, "step.title.write_the_matrix", Sym("A = " + matText(A)));

    const Determinant d = determinantByElimination(A);
    for (const auto& op : d.ops) addStep(r, "step.title.eliminate", Sym(op));
    addStep(r, "step.title.compute_the_determinant",
            Sym("det(A) = " + plain(d.value)),
            d.singular
                ? "step.note.a_zero_determinant_means_the_rows_are_dependent"
                : "step.note.a_nonzero_determinant_means_the_matrix_is_invertible");

    const Ex cofactor = determinantByCofactors(A);
    const bool match = zeroEx(Add(d.value, Mul(Num(-1), cofactor)));
    addCheck(r, "check.determinant_matches_cofactor_expansion", match, "", "",
             "det(A) = " + plain(cofactor));

    r.solution = Sym("det(A) = " + plain(d.value));
    if (d.singular) r.warnings.push_back("warning.singular_matrix");

    double numeric = 0.0;
    const bool alreadyExactInteger =
        d.value->isNum() && d.value->num.isInt();
    if (!alreadyExactInteger && numericValue(d.value, numeric)) {
        r.hasNumeric = true;
        r.numericValue = numeric;
        addStep(r, "step.title.numeric_value",
                Sym("det(A) = " + numStr(numeric)),
                "step.note.the_numeric_value_is_an_approximation");
    }
    if (d.symbolic) r.assumptions.push_back("assumption.generic_symbolic_pivots");
    return r;
}

Result linalgInverse(const TopicRequest& req) {
    Result r;
    baseId(r, "linalg_inverse", "A");
    SMat A;
    std::string code;
    if (!parseMatrixText(req.matrixText("matrix", "2, 1; 1, 1"), A, code, 8)) {
        failCode(r, code);
        return r;
    }
    if (A.size() != A.front().size()) {
        failCode(r, "linalg_not_square");
        return r;
    }
    const int n = (int)A.size();
    r.normalized = Sym("A = " + matText(A));
    addStep(r, "step.title.write_the_matrix", Sym("A = " + matText(A)));

    const Determinant d = determinantByElimination(A);
    addStep(r, "step.title.compute_the_determinant",
            Sym("det(A) = " + plain(d.value)));
    if (isProvablyZero(d.value)) {
        addStep(r, "step.title.invert_the_matrix",
                Sym("A is singular, so A^{-1} does not exist"),
                "step.note.a_singular_matrix_has_no_inverse");
        // A zero determinant alone says nothing about how much of the space
        // survives.  The rank and a kernel basis turn the refusal into a
        // lesson: there are n - rank independent directions collapsed to 0.
        const Rref g = rowReduce(A, false);
        const int rank = (int)g.pivots.size();
        addStep(r, "step.title.read_the_rank",
                Sym("rank(A) = " + std::to_string(rank) + " < " +
                    std::to_string(n)));
        std::vector<std::vector<Ex>> nullBasis;
        for (int c = 0; c < n; ++c) {
            if (std::find(g.pivots.begin(), g.pivots.end(), c) !=
                g.pivots.end())
                continue;
            std::vector<Ex> v(n, Num(0));
            v[c] = Num(1);
            for (int i = 0; i < rank; ++i)
                v[g.pivots[i]] = simp(Mul(Num(-1), g.m[i][c]));
            nullBasis.push_back(std::move(v));
        }
        std::string kernelText;
        for (size_t i = 0; i < nullBasis.size(); ++i) {
            if (i) kernelText += ",  ";
            kernelText += "v_" + std::to_string(i + 1) + " = " +
                          vectorText(nullBasis[i]);
        }
        addStep(r, "step.title.find_the_null_space", Sym(kernelText),
                "step.note.the_null_space_vectors_solve_a_v_0");
        r.solution = Sym("A^{-1} does not exist");
        r.warnings.push_back("warning.singular_matrix");
        return r;
    }

    const Ex det = tidy(d.value);
    bool symbolicInput = false;
    for (auto& row : A)
        for (auto& e : row)
            if (hasSymbols(e)) symbolicInput = true;

    SMat inverseMatrix;
    std::string invText;

    if (symbolicInput && n <= 4) {
        // Cofactor route: one common denominator reads better than the nested
        // fractions that symbolic row operations produce.  It stays affordable
        // up to 4x4 because every entry is a 3x3 determinant.
        SMat cof(n, std::vector<Ex>(n, Num(0)));
        for (int i = 0; i < n; ++i)
            for (int j = 0; j < n; ++j) {
                SMat minor(n - 1, std::vector<Ex>(n - 1, Num(0)));
                int r2 = 0;
                for (int r = 0; r < n; ++r) {
                    if (r == i) continue;
                    int c2 = 0;
                    for (int c = 0; c < n; ++c) {
                        if (c == j) continue;
                        minor[r2][c2++] = A[r][c];
                    }
                    ++r2;
                }
                Ex value = tidy(determinantByCofactors(minor));
                if ((i + j) % 2) value = tidy(Mul(Num(-1), value));
                cof[i][j] = value;
            }
        SMat adj(n, std::vector<Ex>(n, Num(0)));
        for (int i = 0; i < n; ++i)
            for (int j = 0; j < n; ++j) adj[i][j] = cof[j][i];
        addStep(r, "step.title.find_the_cofactors",
                Sym("adj(A) = " + matText(adj)),
                "step.note.the_adjugate_transposes_the_cofactor_matrix");
        inverseMatrix.assign(n, std::vector<Ex>(n, Num(0)));
        for (int i = 0; i < n; ++i)
            for (int j = 0; j < n; ++j)
                inverseMatrix[i][j] =
                    tidy(Mul(adj[i][j], Pow(det, Num(-1))));
        if (det->isOne())
            invText = matText(adj);
        else if (det->isMinusOne())
            invText = "-" + matText(adj);
        else
            invText = reciprocalFactor(det) + " * " + matText(adj);
        r.assumptions.push_back("assumption.generic_symbolic_pivots");
    } else {
        addStep(r, "step.title.augment_with_the_identity",
                Sym("A = " + matText(A) + ",  I = " +
                    matText(identityMatrix(n))));
        const Inverse inv = inverseByGaussJordan(A, true);
        for (const auto& op : inv.ops)
            addStep(r, "step.title.eliminate", Sym(op));
        if (!inv.ok) {
            addStep(r, "step.title.invert_the_matrix",
                    Sym("A is singular, so A^{-1} does not exist"),
                    "step.note.a_singular_matrix_has_no_inverse");
            r.solution = Sym("A^{-1} does not exist");
            r.warnings.push_back("warning.singular_matrix");
            return r;
        }
        inverseMatrix = inv.value;
        invText = matText(inv.value);
        // 4x4 symbolic: factor the determinant out when the adjugate stays
        // polynomial; otherwise the Gauss-Jordan form is the honest one.
        SMat adj(n, std::vector<Ex>(n, Num(0)));
        bool factored = true;
        for (int i = 0; i < n; ++i)
            for (int j = 0; j < n; ++j) {
                adj[i][j] = tidy(Mul(det, inv.value[i][j]));
                if (hasDivision(adj[i][j])) factored = false;
            }
        if (factored && hasSymbols(det) && !det->isOne())
            invText = reciprocalFactor(det) + " * " + matText(adj);
        if (d.symbolic || inv.symbolic)
            r.assumptions.push_back("assumption.generic_symbolic_pivots");
    }

    addStep(r, "step.title.invert_the_matrix",
            Sym("A^{-1} = " + invText),
            "step.note.the_inverse_is_read_off_the_right_half");
    const SMat product = multiplyMatrices(A, inverseMatrix);
    const bool identity = isIdentity(product);
    addCheck(r, "check.inverse_times_the_matrix_is_the_identity", identity, "", "",
             "A A^{-1} = I");

    r.solution = Sym("A^{-1} = " + invText);

    bool allInteger = true;
    for (auto& row : inverseMatrix)
        for (auto& e : row)
            if (!e->isNum() || !e->num.isInt()) allInteger = false;
    std::vector<std::vector<double>> numeric;
    if (!allInteger && numericMatrix(inverseMatrix, numeric)) {
        std::string text = "[";
        for (size_t i = 0; i < numeric.size(); ++i) {
            if (i) text += "; ";
            text += "[";
            for (size_t j = 0; j < numeric[i].size(); ++j) {
                if (j) text += ", ";
                text += numStr(numeric[i][j], 6);
            }
            text += "]";
        }
        text += "]";
        addStep(r, "step.title.numeric_value", Sym("A^{-1} = " + text),
                "step.note.the_numeric_value_is_an_approximation");
    }
    return r;
}

Result linalgLu(const TopicRequest& req) {
    Result r;
    baseId(r, "linalg_lu", "L");
    SMat A;
    std::string code;
    if (!parseMatrixText(req.matrixText("matrix", "4, 3; 6, 3"), A, code, 8)) {
        failCode(r, code);
        return r;
    }
    if (A.size() != A.front().size()) {
        failCode(r, "linalg_not_square");
        return r;
    }
    r.normalized = Sym("A = " + matText(A));
    addStep(r, "step.title.write_the_matrix", Sym("A = " + matText(A)));

    const Lu lu = luDecompose(A);
    for (const auto& op : lu.ops) addStep(r, "step.title.eliminate", Sym(op));
    addStep(r, "step.title.build_l_and_u",
            Sym("L = " + matText(lu.L) + ",  U = " + matText(lu.U)),
            "step.note.l_is_unit_lower_triangular_and_u_is_upper_triangular");
    addStep(r, "step.title.choose_the_pivot", Sym("P = " + matText(lu.P)),
            "step.note.the_permutation_records_the_row_swaps");

    const SMat PA = multiplyMatrices(lu.P, A);
    const SMat LU = multiplyMatrices(lu.L, lu.U);
    addCheck(r, "check.lu_reconstructs_the_matrix", matricesEqual(PA, LU), "", "",
             "P A = L U");

    r.solution = Sym("L = " + matText(lu.L) + ",  U = " + matText(lu.U) +
                     ",  P = " + matText(lu.P));
    r.functions.push_back("L = " + matText(lu.L));
    r.functions.push_back("U = " + matText(lu.U));
    r.functions.push_back("P = " + matText(lu.P));

    if (lu.zeroPivot) {
        r.warnings.push_back("warning.lu_with_zero_pivot");
        r.warnings.push_back("warning.singular_matrix");
    }
    if (lu.symbolic) r.assumptions.push_back("assumption.generic_symbolic_pivots");
    return r;
}

// ---------------------------------------------------------------- vector sets
// The rows of V are the vectors; the columns of the returned matrix are the
// same vectors, the shape row reduction wants.
SMat columnMatrix(const SMat& V) {
    if (V.empty()) return {};
    const int m = (int)V.size();
    const int n = (int)V.front().size();
    SMat A(n, std::vector<Ex>(m, Num(0)));
    for (int i = 0; i < m; ++i)
        for (int j = 0; j < n; ++j) A[j][i] = V[i][j];
    return A;
}

int vectorSetRank(const SMat& V) {
    if (V.empty()) return 0;
    return (int)rowReduce(columnMatrix(V), false).pivots.size();
}

std::string vectorListText(const SMat& V, const std::string& prefix) {
    std::string s;
    for (size_t i = 0; i < V.size(); ++i) {
        if (i) s += ",   ";
        s += prefix + std::to_string(i + 1) + " = " + vectorText(V[i]);
    }
    return s;
}

std::string basisText(const std::vector<std::vector<Ex>>& basis) {
    if (basis.empty()) return "{ }";
    std::string s = "{";
    for (size_t i = 0; i < basis.size(); ++i) {
        if (i) s += ", ";
        s += vectorText(basis[i]);
    }
    return s + "}";
}

// c_1 v_1 + ... + c_m v_m with the signs folded into the text.
std::string combinationText(const std::vector<Ex>& c, const std::string& prefix) {
    std::string out;
    for (size_t i = 0; i < c.size(); ++i) {
        Ex v = simp(c[i]);
        if (zeroEx(v)) continue;
        bool neg = false;
        Ex mag = v;
        if (v->isNum() && v->num.isNeg()) {
            neg = true;
            mag = Num(v->num.abs());
        } else if (v->isMul() && v->args.size() == 2 && v->args[0]->isNum() &&
                   v->args[0]->isMinusOne()) {
            neg = true;
            mag = v->args[1];
        }
        std::string term;
        if (!mag->isOne()) {
            std::string m = toPlain(mag);
            if (!mag->isNum() && !mag->isSym()) m = "(" + m + ")";
            term = m + " ";
        }
        term += prefix + std::to_string(i + 1);
        if (out.empty())
            out = (neg ? "-" : "") + term;
        else
            out += (neg ? " - " : " + ") + term;
    }
    return out.empty() ? "0" : out;
}

std::vector<Ex> linearCombination(const SMat& V, const std::vector<Ex>& c) {
    std::vector<Ex> out(V.front().size(), Num(0));
    for (size_t i = 0; i < V.size() && i < c.size(); ++i) {
        if (zeroEx(c[i])) continue;
        for (size_t j = 0; j < out.size(); ++j)
            out[j] = simp(Add(out[j], Mul(c[i], V[i][j])));
    }
    return out;
}

Combination combineToTarget(const SMat& V, const std::vector<Ex>& b) {
    Combination out;
    const SMat A = columnMatrix(V);
    const int n = (int)A.size();
    const int m = (int)A.front().size();
    SMat aug(n, std::vector<Ex>(m + 1, Num(0)));
    for (int i = 0; i < n; ++i) {
        for (int j = 0; j < m; ++j) aug[i][j] = A[i][j];
        aug[i][m] = b[i];
    }
    out.augmented = aug;
    const Rref g = rowReduce(aug, true);
    out.rref = g.m;
    out.pivots = g.pivots;
    out.ops = g.ops;
    for (int i = 0; i < n; ++i) {
        bool zeroCoeffs = true;
        for (int j = 0; j < m; ++j)
            if (!isProvablyZero(out.rref[i][j])) zeroCoeffs = false;
        if (zeroCoeffs && !isProvablyZero(out.rref[i][m])) return out;
    }
    for (int p : out.pivots)
        if (p == m) return out;
    out.found = true;
    out.coeffs.assign(m, Num(0));
    for (size_t i = 0; i < out.pivots.size() && (int)i < n; ++i) {
        const int p = out.pivots[i];
        if (p < m) out.coeffs[p] = out.rref[i][m];
    }
    return out;
}

// Numeric read-out for a coordinate vector when it is not made of integers.
void addNumericVectorStep(Result& r, const std::vector<Ex>& v,
                          const std::string& label) {
    std::vector<double> values;
    bool allInteger = true;
    for (const auto& e : v) {
        if (!e->isNum() || !e->num.isInt()) allInteger = false;
        if (hasSymbols(e)) return;
        bool ok = false;
        const double x = evalReal(e, {}, &ok);
        if (!ok || !std::isfinite(x)) return;
        values.push_back(x);
    }
    if (allInteger) return;
    std::string text = "(";
    for (size_t i = 0; i < values.size(); ++i) {
        if (i) text += ", ";
        text += numStr(values[i], 6);
    }
    text += ")";
    addStep(r, "step.title.numeric_value", Sym(label + " = " + text),
            "step.note.the_numeric_value_is_an_approximation");
}

std::string vectorNamesText(int count) {
    if (count <= 0) return "no vectors";
    if (count == 1) return "v_1";
    if (count == 2) return "v_1, v_2";
    return "v_1, ..., v_" + std::to_string(count);
}

std::string spanNameText(int count) {
    if (count <= 0) return "span{ }";
    if (count == 1) return "span{v_1}";
    if (count == 2) return "span{v_1, v_2}";
    return "span{v_1, ..., v_" + std::to_string(count) + "}";
}

bool isIndependentSet(const std::vector<std::vector<Ex>>& basis) {
    SMat V(basis.begin(), basis.end());
    return vectorSetRank(V) == (int)basis.size();
}

// ---------------------------------------------------------------- span
Result linalgSpan(const TopicRequest& req) {
    Result r;
    baseId(r, "linalg_span", "c");
    SMat V;
    std::string code;
    if (!parseMatrixText(req.text("vectors", "1, 0; 0, 1"), V, code, 8)) {
        failCode(r, code);
        return r;
    }
    const int count = (int)V.size();
    const int dim = (int)V.front().size();
    addStep(r, "step.title.write_the_vectors", Sym(vectorListText(V, "v_")),
            "step.note.the_columns_of_the_matrix_are_the_vectors");

    const SMat A = columnMatrix(V);
    const Rref g = rowReduce(A, false);
    const int rank = (int)g.pivots.size();
    std::vector<std::vector<Ex>> basis;
    for (int p : g.pivots) basis.push_back(V[p]);
    if (g.symbolic) r.assumptions.push_back("assumption.generic_symbolic_pivots");

    addStep(r, "step.title.build_the_column_matrix", Sym("B = " + matText(A)),
            "step.note.the_columns_of_the_matrix_are_the_vectors");
    addStep(r, "step.title.extract_a_basis", Sym("basis = " + basisText(basis)),
            "step.note.the_pivot_vectors_are_a_maximal_independent_subset");
    addStep(r, "step.title.read_the_rank",
            Sym("dim span = " + std::to_string(rank)));

    const std::string spanName = spanNameText(count);
    const std::string targetText = req.text("target", "");
    if (targetText.empty()) {
        r.solution = Sym(spanName + " has dimension " +
                         std::to_string(rank) +
                         ",  basis = " + basisText(basis));
        addCheck(r, "check.span_basis_is_independent",
                 vectorSetRank(basis) == rank, "", "",
                 "rank = " + std::to_string(rank));
        return r;
    }

    std::vector<Ex> b;
    if (!parseVectorText(targetText, b, code)) {
        failCode(r, code);
        return r;
    }
    if ((int)b.size() != dim) {
        failCode(r, "linalg_dimension_mismatch");
        return r;
    }

    const Combination c = combineToTarget(V, b);
    addStep(r, "step.title.augment_with_the_target",
            Sym(matText(c.augmented)),
            "step.note.the_augmented_system_tests_membership");
    for (const auto& op : c.ops) addStep(r, "step.title.eliminate", Sym(op));
    addStep(r, "step.title.row_reduce", Sym(matText(c.rref)));

    if (!c.found) {
        addStep(r, "step.title.decide_membership",
                Sym("b is not in " + spanName),
                "step.note.a_pivot_in_the_last_column_means_no_solution");
        r.solution = Sym("b is not in " + spanName +
                         ",  dim span = " + std::to_string(rank));
        r.warnings.push_back("warning.not_in_the_span");
    } else {
        addStep(r, "step.title.solve_for_the_coefficients",
                Sym("b = " + combinationText(c.coeffs, "v_")),
                "step.note.free_coordinates_are_set_to_zero");
        const std::vector<Ex> rebuilt = linearCombination(V, c.coeffs);
        bool ok = true;
        for (int j = 0; j < dim; ++j)
            if (!zeroEx(Add(rebuilt[j], Mul(Num(-1), b[j])))) ok = false;
        addCheck(r, "check.the_combination_reproduces_the_target", ok, "", "",
                 "b = " + combinationText(c.coeffs, "v_"));
        addNumericVectorStep(r, c.coeffs, "c");
        r.solution = Sym("b = " + combinationText(c.coeffs, "v_") +
                         "  lies in " + spanName +
                         ",  dim span = " + std::to_string(rank));
    }
    addCheck(r, "check.span_basis_is_independent",
             vectorSetRank(basis) == rank, "", "",
             "rank = " + std::to_string(rank));
    return r;
}

// ---------------------------------------------------------------- independence
Result linalgIndependence(const TopicRequest& req) {
    Result r;
    baseId(r, "linalg_independence", "c");
    SMat V;
    std::string code;
    if (!parseMatrixText(req.text("vectors", "1, 2; 2, 4"), V, code, 8)) {
        failCode(r, code);
        return r;
    }
    const int count = (int)V.size();
    const int dim = (int)V.front().size();
    addStep(r, "step.title.write_the_vectors", Sym(vectorListText(V, "v_")),
            "step.note.the_columns_of_the_matrix_are_the_vectors");

    const SMat A = columnMatrix(V);
    const Rref g = rowReduce(A, true);
    for (const auto& op : g.ops) addStep(r, "step.title.eliminate", Sym(op));
    addStep(r, "step.title.row_reduce", Sym(matText(g.m)));
    const int rank = (int)g.pivots.size();
    if (g.symbolic) r.assumptions.push_back("assumption.generic_symbolic_pivots");
    addStep(r, "step.title.read_the_rank",
            Sym("rank = " + std::to_string(rank) + ",  vectors = " +
                std::to_string(count)));

    std::vector<std::vector<Ex>> basis;
    for (int p : g.pivots) basis.push_back(V[p]);

    if (rank == count) {
        addStep(r, "step.title.decide_independence",
                Sym("the vectors are linearly independent"),
                "step.note.the_pivot_vectors_are_a_maximal_independent_subset");
        r.solution = Sym(vectorNamesText(count) + " are linearly independent");
    } else {
        int freeCol = -1;
        for (int c = 0; c < count; ++c)
            if (std::find(g.pivots.begin(), g.pivots.end(), c) ==
                g.pivots.end()) {
                freeCol = c;
                break;
            }
        std::vector<Ex> relation(count, Num(0));
        relation[freeCol] = Num(1);
        for (int i = 0; i < rank; ++i)
            relation[g.pivots[i]] = simp(Mul(Num(-1), g.m[i][freeCol]));
        const std::string rel = combinationText(relation, "v_") + " = 0";
        addStep(r, "step.title.find_a_dependence_relation", Sym(rel),
                "step.note.a_free_column_gives_a_dependence_relation");

        const std::vector<Ex> rebuilt = linearCombination(V, relation);
        bool ok = true;
        for (int j = 0; j < dim; ++j)
            if (!zeroEx(rebuilt[j])) ok = false;
        addCheck(r, "check.dependence_relation_vanishes", ok, "", "", rel);
        r.solution = Sym(vectorNamesText(count) + " are linearly dependent: " +
                         rel);
        r.warnings.push_back("warning.linearly_dependent");
    }
    addCheck(r, "check.span_basis_is_independent",
             vectorSetRank(basis) == rank, "", "",
             "rank = " + std::to_string(rank));
    return r;
}

// ---------------------------------------------------------------- basis
Result linalgBasis(const TopicRequest& req) {
    Result r;
    baseId(r, "linalg_basis", "b");
    SMat V;
    std::string code;
    if (!parseMatrixText(req.text("vectors", "1, 2, 3; 2, 4, 6; 1, 1, 1"), V,
                         code, 8)) {
        failCode(r, code);
        return r;
    }
    const int count = (int)V.size();
    addStep(r, "step.title.write_the_vectors", Sym(vectorListText(V, "v_")),
            "step.note.the_columns_of_the_matrix_are_the_vectors");

    const SMat A = columnMatrix(V);
    const Rref g = rowReduce(A, true);
    for (const auto& op : g.ops) addStep(r, "step.title.eliminate", Sym(op));
    addStep(r, "step.title.row_reduce", Sym(matText(g.m)));
    const int rank = (int)g.pivots.size();
    if (g.symbolic) r.assumptions.push_back("assumption.generic_symbolic_pivots");
    std::string pivotNames;
    for (int p : g.pivots) {
        if (!pivotNames.empty()) pivotNames += ", ";
        pivotNames += "v_" + std::to_string(p + 1);
    }
    if (pivotNames.empty()) pivotNames = "none";
    addStep(r, "step.title.identify_the_pivots",
            Sym("pivot vectors: " + pivotNames),
            "step.note.pivot_columns_name_the_independent_columns");

    std::vector<std::vector<Ex>> basis;
    for (int p : g.pivots) basis.push_back(V[p]);
    addStep(r, "step.title.extract_a_basis", Sym("basis = " + basisText(basis)),
            "step.note.the_pivot_vectors_are_a_maximal_independent_subset");

    // Spanning: adding every original vector as a column cannot raise the rank.
    SMat all = columnMatrix(basis);
    if (all.empty()) all.assign((size_t)V.front().size(), {});
    for (int i = 0; i < count; ++i)
        for (int j = 0; j < (int)all.size(); ++j) all[j].push_back(V[i][j]);
    const int withAll = (int)rowReduce(all, false).pivots.size();

    addCheck(r, "check.basis_vectors_are_independent", isIndependentSet(basis),
             "", "", "rank = " + std::to_string(rank));
    addCheck(r, "check.basis_spans_the_vectors", withAll == rank, "", "",
             "rank = " + std::to_string(rank));

    if (rank == 0) {
        addStep(r, "step.title.describe_the_subspace",
                Sym("every vector is zero, so the span is {0}"));
        r.solution = Sym("basis = { },  dim = 0");
    } else {
        addStep(r, "step.title.describe_the_subspace",
                Sym("dim = " + std::to_string(rank) + ",  basis = " +
                    basisText(basis)));
        r.solution = Sym("basis = " + basisText(basis) + ",  dim = " +
                         std::to_string(rank));
    }
    for (size_t i = 0; i < basis.size(); ++i)
        r.functions.push_back("b_" + std::to_string(i + 1) + " = " +
                              vectorText(basis[i]));
    return r;
}

// ---------------------------------------------------------------- coordinates
Result linalgCoordinates(const TopicRequest& req) {
    Result r;
    baseId(r, "linalg_coordinates", "c");
    SMat B;
    std::string code;
    if (!parseMatrixText(req.text("basis", "1, 0; 0, 1"), B, code, 8)) {
        failCode(r, code);
        return r;
    }
    const int n = (int)B.size();
    if ((int)B.front().size() != n) {
        failCode(r, "linalg_not_a_basis");
        return r;
    }
    std::vector<Ex> v;
    if (!parseVectorText(req.text("vector", "3, 5"), v, code)) {
        failCode(r, code);
        return r;
    }
    if ((int)v.size() != n) {
        failCode(r, "linalg_dimension_mismatch");
        return r;
    }

    addStep(r, "step.title.write_the_basis", Sym(vectorListText(B, "b_")),
            "step.note.coordinates_solve_b_c_equals_v");
    const SMat Bc = columnMatrix(B);
    const Determinant d = determinantByElimination(Bc);
    if (isProvablyZero(d.value)) {
        failCode(r, "linalg_not_a_basis");
        return r;
    }
    if (d.symbolic) r.assumptions.push_back("assumption.generic_symbolic_pivots");

    const Combination c = combineToTarget(B, v);
    addStep(r, "step.title.augment_with_the_target",
            Sym(matText(c.augmented)),
            "step.note.coordinates_solve_b_c_equals_v");
    for (const auto& op : c.ops) addStep(r, "step.title.eliminate", Sym(op));
    addStep(r, "step.title.row_reduce", Sym(matText(c.rref)));
    if (!c.found) {
        failCode(r, "linalg_not_a_basis");
        return r;
    }
    addStep(r, "step.title.read_the_coordinates",
            Sym("[v]_B = " + tupleText(c.coeffs)),
            "step.note.coordinates_solve_b_c_equals_v");

    const std::vector<Ex> rebuilt = linearCombination(B, c.coeffs);
    bool ok = true;
    for (int j = 0; j < n; ++j)
        if (!zeroEx(Add(rebuilt[j], Mul(Num(-1), v[j])))) ok = false;
    addCheck(r, "check.coordinates_rebuild_the_vector", ok, "", "",
             "v = " + combinationText(c.coeffs, "b_"));
    addNumericVectorStep(r, c.coeffs, "[v]_B");
    r.solution = Sym("[v]_B = " + tupleText(c.coeffs));
    for (int i = 0; i < n; ++i)
        r.functions.push_back("c_" + std::to_string(i + 1) + " = " +
                              toPlain(tidy(c.coeffs[i])));
    return r;
}

// ---------------------------------------------------------------- change of basis
Result linalgChangeBasis(const TopicRequest& req) {
    Result r;
    baseId(r, "linalg_change_basis", "P");
    SMat B, C;
    std::string code;
    if (!parseMatrixText(req.text("basis_b", "1, 0; 0, 1"), B, code, 8)) {
        failCode(r, code);
        return r;
    }
    if (!parseMatrixText(req.text("basis_c", "1, 1; 0, 1"), C, code, 8)) {
        failCode(r, code);
        return r;
    }
    const int n = (int)B.size();
    if ((int)B.front().size() != n || (int)C.size() != n ||
        (int)C.front().size() != n) {
        failCode(r, "linalg_not_a_basis");
        return r;
    }
    addStep(r, "step.title.write_the_basis",
            Sym("B: " + vectorListText(B, "b_") + ",   C: " +
                vectorListText(C, "c_")),
            "step.note.coordinates_solve_b_c_equals_v");

    const SMat Bc = columnMatrix(B), Cc = columnMatrix(C);
    const Determinant db = determinantByElimination(Bc);
    const Determinant dc = determinantByElimination(Cc);
    if (isProvablyZero(db.value) || isProvablyZero(dc.value)) {
        failCode(r, "linalg_not_a_basis");
        return r;
    }
    if (db.symbolic || dc.symbolic)
        r.assumptions.push_back("assumption.generic_symbolic_pivots");

    // [C | B] reduces to [I | C^{-1} B], so the right half is the transition
    // matrix without a separate inversion.
    SMat aug(n, std::vector<Ex>(2 * n, Num(0)));
    for (int i = 0; i < n; ++i) {
        for (int j = 0; j < n; ++j) {
            aug[i][j] = Cc[i][j];
            aug[i][n + j] = Bc[i][j];
        }
    }
    const Rref g = rowReduce(aug, true);
    bool basisOk = (int)g.pivots.size() == n;
    for (int i = 0; i < n && basisOk; ++i)
        if (g.pivots[i] != i) basisOk = false;
    if (!basisOk) {
        failCode(r, "linalg_not_a_basis");
        return r;
    }
    for (const auto& op : g.ops) addStep(r, "step.title.eliminate", Sym(op));
    addStep(r, "step.title.build_the_transition_matrix", Sym(matText(g.m)),
            "step.note.the_transition_matrix_columns_are_c_coordinates");

    SMat P(n, std::vector<Ex>(n, Num(0)));
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j) P[i][j] = g.m[i][n + j];

    addCheck(r, "check.transition_matrix_maps_b_to_c",
             matricesEqual(multiplyMatrices(Cc, P), Bc), "", "", "C P = B");
    r.solution = Sym("P_{C<-B} = " + matText(P));
    r.functions.push_back("P = " + matText(P));
    return r;
}

// ---------------------------------------------------------------- subspace
Result linalgSubspace(const TopicRequest& req) {
    Result r;
    baseId(r, "linalg_subspace", "W");
    SMat V;
    std::string code;
    if (!parseMatrixText(req.text("vectors", "1, 0; 0, 1"), V, code, 8)) {
        failCode(r, code);
        return r;
    }
    const int count = (int)V.size();
    const int dim = (int)V.front().size();
    addStep(r, "step.title.write_the_vectors", Sym(vectorListText(V, "v_")),
            "step.note.the_columns_of_the_matrix_are_the_vectors");

    const SMat A = columnMatrix(V);
    const Rref g = rowReduce(A, false);
    const int rank = (int)g.pivots.size();
    std::vector<std::vector<Ex>> basis;
    for (int p : g.pivots) basis.push_back(V[p]);
    if (g.symbolic) r.assumptions.push_back("assumption.generic_symbolic_pivots");

    // 0 = 0 v_1 + ... + 0 v_m.
    addStep(r, "step.title.show_the_zero_vector",
            Sym("0 = 0 v_1 + ... + 0 v_" + std::to_string(count)),
            "step.note.a_subspace_contains_zero_and_is_closed_under_both_operations");
    const std::vector<Ex> zero(dim, Num(0));
    addCheck(r, "check.zero_is_in_the_subspace",
             combineToTarget(V, zero).found, "", "", "0 = 0 v_1 + ... + 0 v_m");

    // Closure under addition with u = v_1 and w = v_2 (or v_1 when there is
    // only one vector).
    std::vector<Ex> ucoef(count, Num(0)), wcoef(count, Num(0));
    ucoef[0] = Num(1);
    wcoef[count > 1 ? 1 : 0] = Num(1);
    std::vector<Ex> sumcoef(count, Num(0));
    for (int i = 0; i < count; ++i) sumcoef[i] = Add(ucoef[i], wcoef[i]);
    const std::vector<Ex> u = linearCombination(V, ucoef);
    const std::vector<Ex> w = linearCombination(V, wcoef);
    std::vector<Ex> sum(dim, Num(0));
    for (int j = 0; j < dim; ++j) sum[j] = simp(Add(u[j], w[j]));
    addStep(r, "step.title.show_closure_under_addition",
            Sym("u + w = " + combinationText(sumcoef, "v_")),
            "step.note.closure_follows_by_adding_the_coefficients");
    addCheck(r, "check.closed_under_addition", combineToTarget(V, sum).found,
             "", "", "u + w = " + combinationText(sumcoef, "v_"));

    // Closure under scalar multiplication with c = 2.
    std::vector<Ex> scaledcoef(count, Num(0));
    for (int i = 0; i < count; ++i) scaledcoef[i] = Mul(Num(2), ucoef[i]);
    const std::vector<Ex> scaled = linearCombination(V, scaledcoef);
    addStep(r, "step.title.show_closure_under_scalar_multiplication",
            Sym("2 u = " + combinationText(scaledcoef, "v_")),
            "step.note.scaling_multiplies_the_coefficients");
    addCheck(r, "check.closed_under_scalar_multiplication",
             combineToTarget(V, scaled).found, "", "",
             "2 u = " + combinationText(scaledcoef, "v_"));

    addStep(r, "step.title.extract_a_basis", Sym("basis = " + basisText(basis)),
            "step.note.the_pivot_vectors_are_a_maximal_independent_subset");
    addStep(r, "step.title.describe_the_subspace",
            Sym("dim W = " + std::to_string(rank) + ",  basis = " +
                basisText(basis)));
    r.solution = Sym("W is a subspace,  dim W = " + std::to_string(rank) +
                     ",  basis = " + basisText(basis));
    for (size_t i = 0; i < basis.size(); ++i)
        r.functions.push_back("b_" + std::to_string(i + 1) + " = " +
                              vectorText(basis[i]));
    return r;
}

} // namespace linalg_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
