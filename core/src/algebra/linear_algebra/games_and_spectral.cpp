// Infinit Lab — linear algebra workbenches: games_and_spectral implementation.
// SPDX-License-Identifier: Apache-2.0

#include "algebra/linear_algebra/internal.hpp"

namespace ode {

using namespace linalg_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace linalg_detail {

// ---------------------------------------------------------------- spectral theorem
Result linalgSymmetric(const TopicRequest& req) {
    Result r;
    baseId(r, "linalg_symmetric", "Q");
    SMat A;
    std::string code;
    if (!parseMatrixText(req.matrixText("matrix", "2, 1; 1, 2"), A, code, 6)) {
        failCode(r, code);
        return r;
    }
    if (A.size() != A.front().size()) {
        failCode(r, "linalg_not_square");
        return r;
    }
    if (!symmetricMatrix(A)) {
        failCode(r, "linalg_not_symmetric");
        return r;
    }
    const int n = (int)A.size();
    addStep(r, "step.title.write_the_matrix", Sym("A = " + matText(A)));
    std::vector<std::vector<double>> N;
    if (!numericMatrix(A, N)) {
        failCode(r, "linalg_numeric_required");
        return r;
    }
    std::vector<double> values;
    std::vector<std::vector<double>> vectors;
    jacobiEigen(N, values, vectors);
    std::vector<std::vector<double>> Q(n, std::vector<double>(n, 0.0));
    std::vector<std::vector<double>> D(n, std::vector<double>(n, 0.0));
    for (int i = 0; i < n; ++i) {
        D[i][i] = values[i];
        for (int j = 0; j < n; ++j) Q[i][j] = vectors[i][j];
    }
    std::string eigenText;
    for (int i = 0; i < n; ++i) {
        if (i) eigenText += ",   ";
        eigenText += "lambda_" + std::to_string(i + 1) + " = " +
                     numStr(values[i], 8);
    }
    addStep(r, "step.title.find_the_eigenvalues", Sym(eigenText),
            "step.note.a_symmetric_matrix_has_real_eigenvalues");
    addStep(r, "step.title.build_the_orthogonal_diagonalization",
            Sym("A = Q D Q^T,   Q = " + matText(approxMatrix(Q)) +
                ",   D = " + matText(approxMatrix(D))),
            "step.note.the_spectral_theorem_uses_orthonormal_eigenvectors");
    const std::vector<std::vector<double>> QtQ =
        multiplyNumeric(transposeNumeric(Q), Q);
    bool orthonormal = true;
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j) {
            const double want = (i == j) ? 1.0 : 0.0;
            if (std::fabs(QtQ[i][j] - want) > 1e-7) orthonormal = false;
        }
    addCheck(r, "check.q_has_orthonormal_columns", orthonormal, "", "",
             "Q^T Q = I");
    const std::vector<std::vector<double>> rebuilt = multiplyNumeric(
        multiplyNumeric(Q, D), transposeNumeric(Q));
    addCheck(r, "check.spectral_factorization_reconstructs_the_matrix",
             closeMatrix(rebuilt, N), "", "", "Q D Q^T = A");
    r.solution = Sym("A = Q D Q^T,   " + eigenText);
    r.functions.push_back("Q = " + matText(approxMatrix(Q)));
    r.functions.push_back("D = " + matText(approxMatrix(D)));
    r.assumptions.push_back("assumption.generic_symbolic_pivots");
    return r;
}

} // namespace linalg_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
