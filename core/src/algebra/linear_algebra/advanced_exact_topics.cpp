// infinit — advanced linear algebra: exact matrix arithmetic topics.
// SPDX-License-Identifier: Apache-2.0

#include "algebra/linear_algebra/internal.hpp"

#include <algorithm>
#include <string>
#include <vector>

namespace ode {
namespace linalg_detail {

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace {

bool parseExactMatrixField(const TopicRequest& req, const std::string& key,
                           const std::string& fallback,
                           const std::string& altKey,
                           SMat& A, std::string& code) {
    std::string raw = req.matrixText(key, "");
    if (raw.empty() && !altKey.empty()) raw = req.matrixText(altKey, "");
    if (raw.empty()) raw = fallback;
    if (raw.size() > kMaxMatrixInput) {
        code = "linalg_too_large";
        return false;
    }
    return parseMatrixText(raw, A, code, kExactMax);
}

Ex parseScalarOrZero(const std::string& raw, bool& ok) {
    ok = false;
    if (raw.empty()) return Num(0);
    try {
        Ex e = parseExpr(raw);
        if (!e) return Num(0);
        ok = true;
        return e;
    } catch (...) {
        return Num(0);
    }
}

std::string exactMatrixUnbracketed(const SMat& A) {
    return matText(A);
}

} // namespace

// ================================================================ exact topics
Result linalgMatrixAdd(const TopicRequest& req) {
    Result r;
    baseId(r, "linalg_matrix_add", "C");
    SMat A, B;
    std::string code;
    if (!parseExactMatrixField(req, "matrix_a", "1, 2; 3, 4", "matrix",
                               A, code) ||
        !parseExactMatrixField(req, "matrix_b", "5, 6; 7, 8", "second",
                               B, code)) {
        failCode(r, code);
        return r;
    }
    if (A.size() != B.size() || A.front().size() != B.front().size()) {
        failCode(r, "linalg_dimension_mismatch");
        return r;
    }
    const bool subtract = req.text("operation", "add") == "subtract";
    const int m = (int)A.size(), n = (int)A.front().size();
    addStep(r, "step.title.write_the_matrix",
            Sym("A = " + matText(A) + ",   B = " + matText(B)));
    SMat C(m, std::vector<Ex>(n, Num(0)));
    for (int i = 0; i < m; ++i)
        for (int j = 0; j < n; ++j)
            C[i][j] = tidy(subtract
                               ? Add(A[i][j], Mul(Num(-1), B[i][j]))
                               : Add(A[i][j], B[i][j]));
    const std::string op = subtract ? "A - B" : "A + B";
    addStep(r, "step.title.result", Sym(op + " = " + matText(C)));
    bool roundTrip = false;
    if (subtract) {
        SMat back(m, std::vector<Ex>(n, Num(0)));
        for (int i = 0; i < m; ++i)
            for (int j = 0; j < n; ++j)
                back[i][j] = tidy(Add(C[i][j], B[i][j]));
        roundTrip = matricesEqual(back, A);
    } else {
        bool commutative = true;
        for (int i = 0; i < m; ++i)
            for (int j = 0; j < n; ++j)
                if (!zeroEx(Add(C[i][j], Mul(Num(-1),
                                 tidy(Add(B[i][j], A[i][j]))))))
                    commutative = false;
        roundTrip = commutative;
        SMat back(m, std::vector<Ex>(n, Num(0)));
        for (int i = 0; i < m; ++i)
            for (int j = 0; j < n; ++j)
                back[i][j] = tidy(Add(C[i][j], Mul(Num(-1), B[i][j])));
        roundTrip = roundTrip && matricesEqual(back, A);
    }
    addCheck(r, "check.left_equals_right", roundTrip, "", "",
             subtract ? "C + B = A" : "C - B = A and A + B = B + A");
    r.solution = Sym(op + " = " + matText(C));
    r.functions.push_back("C = " + matText(C));
    return r;
}

Result linalgMatrixSubtract(const TopicRequest& req) {
    TopicRequest copy = req;
    copy.strs["operation"] = "subtract";
    return linalgMatrixAdd(copy);
}

Result linalgMatrixScalar(const TopicRequest& req) {
    Result r;
    baseId(r, "linalg_matrix_scalar", "cA");
    SMat A;
    std::string code;
    if (!parseExactMatrixField(req, "matrix", "1, 2; 3, 4", "matrix_a",
                               A, code)) {
        failCode(r, code);
        return r;
    }
    bool ok = false;
    const Ex scalar = parseScalarOrZero(req.text("scalar", "2"), ok);
    if (!ok) {
        failCode(r, "linalg_entry_invalid");
        return r;
    }
    addStep(r, "step.title.write_the_matrix",
            Sym("A = " + matText(A) + ",   c = " + plain(scalar)));
    SMat C(A.size(), std::vector<Ex>(A.front().size(), Num(0)));
    for (size_t i = 0; i < A.size(); ++i)
        for (size_t j = 0; j < A[i].size(); ++j)
            C[i][j] = tidy(Mul(scalar, A[i][j]));
    addStep(r, "step.title.result", Sym("c A = " + matText(C)));
    bool scalarCheck = false;
    std::string scalarCheckText;
    if (isProvablyZero(scalar)) {
        // A zero scalar has no reciprocal; certify the actual identity 0 A = 0
        // instead of presenting a vacuous (1/0)(0 A) = A check.
        scalarCheck = true;
        for (size_t i = 0; i < C.size(); ++i)
            for (size_t j = 0; j < C[i].size(); ++j)
                if (!zeroEx(C[i][j])) scalarCheck = false;
        scalarCheckText = "0 A = 0";
    } else {
        SMat scaledBack(C.size(), std::vector<Ex>(C.front().size(), Num(0)));
        for (size_t i = 0; i < C.size(); ++i)
            for (size_t j = 0; j < C[i].size(); ++j)
                scaledBack[i][j] = tidy(Mul(C[i][j], Pow(scalar, Num(-1))));
        scalarCheck = matricesEqual(scaledBack, A);
        scalarCheckText = "(1/c)(cA) = A";
        if (hasSymbols(scalar))
            r.assumptions.push_back("assumption.generic_symbolic_pivots");
    }
    addCheck(r, "check.left_equals_right", scalarCheck, "", "",
             scalarCheckText);
    r.solution = Sym("c A = " + matText(C));
    r.functions.push_back("cA = " + matText(C));
    return r;
}

Result linalgMatrixMultiply(const TopicRequest& req) {
    Result r;
    baseId(r, "linalg_matrix_multiply", "AB");
    SMat A, B;
    std::string code;
    if (!parseExactMatrixField(req, "matrix_a", "1, 2; 3, 4", "matrix",
                               A, code) ||
        !parseExactMatrixField(req, "matrix_b", "5, 6; 7, 8", "second",
                               B, code)) {
        failCode(r, code);
        return r;
    }
    if (A.front().size() != B.size()) {
        failCode(r, "linalg_dimension_mismatch");
        return r;
    }
    addStep(r, "step.title.write_the_matrix",
            Sym("A = " + matText(A) + ",   B = " + matText(B)));
    const SMat C = multiplyMatrices(A, B);
    addStep(r, "step.title.multiply_the_matrix", Sym("A B = " + matText(C)));
    const SMat lhs = transposeMatrix(C);
    const SMat rhs = multiplyMatrices(transposeMatrix(B), transposeMatrix(A));
    addCheck(r, "check.left_equals_right", matricesEqual(lhs, rhs), "", "",
             "(AB)^T = B^T A^T");
    r.solution = Sym("A B = " + matText(C));
    r.functions.push_back("AB = " + matText(C));
    return r;
}

Result linalgTranspose(const TopicRequest& req) {
    Result r;
    baseId(r, "linalg_transpose", "A^T");
    SMat A;
    std::string code;
    if (!parseExactMatrixField(req, "matrix", "1, 2, 3; 4, 5, 6", "matrix_a",
                               A, code)) {
        failCode(r, code);
        return r;
    }
    addStep(r, "step.title.write_the_matrix", Sym("A = " + matText(A)));
    const SMat T = transposeMatrix(A);
    addStep(r, "step.title.result", Sym("A^T = " + matText(T)));
    addCheck(r, "check.left_equals_right",
             matricesEqual(transposeMatrix(T), A), "", "", "(A^T)^T = A");
    r.solution = Sym("A^T = " + matText(T));
    r.functions.push_back("A^T = " + matText(T));
    return r;
}

Result linalgTrace(const TopicRequest& req) {
    Result r;
    baseId(r, "linalg_trace", "tr");
    SMat A;
    std::string code;
    if (!parseExactMatrixField(req, "matrix", "1, 2; 3, 4", "matrix_a",
                               A, code)) {
        failCode(r, code);
        return r;
    }
    if (A.size() != A.front().size()) {
        failCode(r, "linalg_not_square");
        return r;
    }
    addStep(r, "step.title.write_the_matrix", Sym("A = " + matText(A)));
    Ex tr = Num(0);
    for (size_t i = 0; i < A.size(); ++i) tr = Add(tr, A[i][i]);
    tr = tidy(tr);
    addStep(r, "step.title.result", Sym("tr(A) = " + plain(tr)));
    Ex trT = Num(0);
    const SMat T = transposeMatrix(A);
    for (size_t i = 0; i < T.size(); ++i) trT = Add(trT, T[i][i]);
    addCheck(r, "check.left_equals_right",
             zeroEx(Add(tr, Mul(Num(-1), tidy(trT)))), "", "",
             "tr(A) = tr(A^T)");
    r.solution = Sym("tr(A) = " + plain(tr));
    r.functions.push_back("tr(A) = " + plain(tr));
    return r;
}

Result linalgRref(const TopicRequest& req) {
    Result r;
    baseId(r, "linalg_rref", "R");
    SMat A;
    std::string code;
    if (!parseExactMatrixField(req, "matrix", "1, 2, 3; 2, 4, 6; 1, 1, 1",
                               "matrix_a", A, code)) {
        failCode(r, code);
        return r;
    }
    addStep(r, "step.title.write_the_matrix", Sym("A = " + matText(A)));
    const Rref g = rowReduce(A, true);
    for (const auto& op : g.ops) addStep(r, "step.title.eliminate", Sym(op));
    addStep(r, "step.title.row_reduce", Sym("R = " + matText(g.m)));
    const Rref again = rowReduce(g.m, false);
    addCheck(r, "check.left_equals_right", matricesEqual(again.m, g.m), "", "",
             "rref(R) = R");
    r.solution = Sym("rref(A) = " + matText(g.m));
    r.functions.push_back("R = " + matText(g.m));
    if (g.symbolic) r.assumptions.push_back("assumption.generic_symbolic_pivots");
    return r;
}

Result linalgGaussian(const TopicRequest& req) {
    Result r;
    baseId(r, "linalg_gaussian", "x");
    SMat A;
    std::vector<Ex> b;
    std::string code;
    if (!parseExactMatrixField(req, "matrix", "2, 1; 1, -1", "matrix_a",
                               A, code)) {
        failCode(r, code);
        return r;
    }
    if (!parseVectorText(req.text("rhs", "5; 1"), b, code)) {
        failCode(r, "linalg_bad_rhs");
        return r;
    }
    const int m = (int)A.size(), n = (int)A.front().size();
    if ((int)b.size() != m) {
        failCode(r, "linalg_dimension_mismatch");
        return r;
    }
    addStep(r, "step.title.write_the_augmented_matrix",
            Sym("A = " + matText(A) + ",   b = " + vectorText(b)));
    SMat aug(m, std::vector<Ex>(n + 1, Num(0)));
    for (int i = 0; i < m; ++i) {
        for (int j = 0; j < n; ++j) aug[i][j] = A[i][j];
        aug[i][n] = b[i];
    }
    const Rref g = rowReduce(aug, true);
    for (const auto& op : g.ops) addStep(r, "step.title.eliminate", Sym(op));
    addStep(r, "step.title.row_reduce", Sym(matText(g.m)));
    bool inconsistent = false;
    for (int i = 0; i < m; ++i) {
        bool zeroRow = true;
        for (int j = 0; j < n; ++j)
            if (!isProvablyZero(g.m[i][j])) zeroRow = false;
        if (zeroRow && !isProvablyZero(g.m[i][n])) inconsistent = true;
    }
    if (inconsistent) {
        failCode(r, "linalg_inconsistent_system");
        return r;
    }
    std::vector<Ex> x(n, Num(0));
    for (int i = 0; i < (int)g.pivots.size(); ++i) {
        const int p = g.pivots[i];
        if (p < n) x[p] = g.m[i][n];
    }
    const bool unique = (int)g.pivots.size() == n;
    std::vector<int> freeCols;
    if (!unique) {
        for (int c = 0; c < n; ++c)
            if (std::find(g.pivots.begin(), g.pivots.end(), c) ==
                g.pivots.end())
                freeCols.push_back(c);
    }
    std::string generalText;
    if (unique) {
        generalText = "x = " + tupleText(x);
    } else {
        std::string freeText;
        for (size_t j = 0; j < freeCols.size(); ++j) {
            if (!freeText.empty()) freeText += ",   ";
            freeText += "x_" + std::to_string(freeCols[j] + 1) + " = t_" +
                        std::to_string(j + 1);
        }
        if (!freeText.empty())
            addStep(r, "step.title.free_variables", Sym(freeText),
                    "step.note.free_variables_are_set_to_zero_for_the_particular_solution");
        generalText = "x = " + tupleText(x);
        for (size_t j = 0; j < freeCols.size(); ++j) {
            std::vector<Ex> v(n, Num(0));
            v[freeCols[j]] = Num(1);
            for (int i = 0; i < (int)g.pivots.size(); ++i) {
                const int p = g.pivots[i];
                if (p < n)
                    v[p] = simp(Mul(Num(-1), g.m[i][freeCols[j]]));
            }
            generalText += " + t_" + std::to_string(j + 1) + " " +
                           vectorText(v);
        }
    }
    addStep(r, "step.title.solve_the_linear_equation", Sym(generalText));
    const std::vector<Ex> ax = multiplyMatrixVector(A, x);
    bool residualOk = true;
    for (int i = 0; i < m; ++i)
        if (!zeroEx(Add(ax[i], Mul(Num(-1), b[i])))) residualOk = false;
    addCheck(r, "check.linear_system_solution_satisfies_every_equation",
             residualOk, "", "", "A x = b");
    if (!unique) r.warnings.push_back("warning.linear_system_infinite_solutions");
    r.solution = Sym(generalText);
    for (int i = 0; i < n; ++i)
        r.functions.push_back("x_" + std::to_string(i + 1) + " = " +
                              toPlain(tidy(x[i])));
    if (g.symbolic) r.assumptions.push_back("assumption.generic_symbolic_pivots");
    return r;
}

} // namespace linalg_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
