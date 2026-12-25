// infinit — advanced linear algebra workbench topics.
//
// These topics are the public face of the complex, Schur/polar, Jordan,
// Krylov, preconditioning, regularization, matrix-equation and matrix-function
// routines.  Every topic reports its numerical certificates through addCheck;
// the public wrappers pass the result through syncVerified.
// SPDX-License-Identifier: Apache-2.0

#include "algebra/linear_algebra/internal.hpp"
#include "algebra/linear_algebra/advanced_linear.hpp"
#include "algebra/linear_algebra/advanced_linear_detail.hpp"

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdlib>
#include <limits>
#include <string>
#include <vector>

namespace ode {
namespace linalg_detail {

namespace {

using linalg_adv::C;
using linalg_adv::CMat;
using linalg_adv::CVec;

std::string lowerText(std::string s) {
    for (char& c : s)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

double frobC(const CMat& A) { return linalg_adv::frobeniusNorm(A); }

double relativeDifference(const CMat& A, const CMat& B) {
    const double diff = frobC(linalg_adv::subtractC(A, B));
    const double scale = std::max({frobC(A), frobC(B), 1e-300});
    return diff / scale;
}

CMat realToComplex(const linalg_adv::DMat& A) {
    CMat out(A.size());
    for (size_t i = 0; i < A.size(); ++i) {
        out[i].resize(A[i].size());
        for (size_t j = 0; j < A[i].size(); ++j)
            out[i][j] = C(A[i][j], 0.0);
    }
    return out;
}

bool parseComplexField(const TopicRequest& req, const std::string& key,
                       const std::string& fallback, CMat& A, std::string& code) {
    if (!linalg_adv::parseComplexMatrix(req.matrixText(key, fallback), A, code))
        return false;
    if (A.empty() || A.front().empty()) {
        code = "linalg_bad_matrix";
        return false;
    }
    return true;
}

bool parseRealField(const TopicRequest& req, const std::string& key,
                    const std::string& fallback, linalg_adv::DMat& A,
                    std::string& code) {
    if (!linalg_adv::parseRealMatrix(req.matrixText(key, fallback), A, code))
        return false;
    if (A.empty() || A.front().empty()) {
        code = "linalg_bad_matrix";
        return false;
    }
    return true;
}

bool parseVectorField(const TopicRequest& req, const std::string& key,
                      const std::string& fallback, CVec& v, std::string& code) {
    return linalg_adv::parseComplexVector(req.matrixText(key, fallback), v, code);
}

bool isSquare(const CMat& A) {
    if (A.empty()) return false;
    for (const auto& row : A)
        if (row.size() != A.size()) return false;
    return true;
}

std::string complexVectorText(const CVec& v, int digits, double scale) {
    std::string s = "[";
    for (size_t i = 0; i < v.size(); ++i) {
        if (i) s += "; ";
        s += linalg_adv::complexNumberText(v[i], digits, scale);
    }
    return s + "]";
}

void addComplexMatrixFunction(Result& r, const std::string& name, const CMat& A,
                              double scale) {
    r.functions.push_back(name + " = " +
                          linalg_adv::complexMatrixText(A, 8, scale));
}

void addComplexVectorFunction(Result& r, const std::string& name, const CVec& v,
                              double scale) {
    r.functions.push_back(name + " = " +
                          complexVectorText(v, 8, scale));
}

} // namespace

// ================================================================ phase 1 topic
Result linalgComplexHermitian(const TopicRequest& req) {
    Result r;
    baseId(r, "linalg_complex_hermitian", "A^H");
    CMat A;
    std::string code;
    if (!parseComplexField(req, "matrix", "1, i; -i, 2", A, code)) {
        failCode(r, code);
        return r;
    }
    const double scale = std::max(1e-300, linalg_adv::maxAbs(A));
    addStep(r, "step.title.write_the_matrix",
            Sym("A = " + linalg_adv::complexMatrixText(A, 6, scale)));
    const CMat AH = linalg_adv::adjoint(A);
    addStep(r, "step.title.conjugate_transpose",
            Sym("A^H = " + linalg_adv::complexMatrixText(AH, 6, scale)));
    const bool square = isSquare(A);
    double hres = 0.0, ures = 0.0, nres = 0.0;
    bool herm = false, unit = false, normal = false;
    if (square) {
        herm = linalg_adv::isHermitian(A, &hres);
        unit = linalg_adv::isUnitary(A, &ures);
        const CMat AAH = linalg_adv::multiplyC(A, linalg_adv::adjoint(A));
        const CMat AHA = linalg_adv::multiplyC(linalg_adv::adjoint(A), A);
        const double ndiff = frobC(linalg_adv::subtractC(AAH, AHA));
        const double nscale = std::max({1e-300, frobC(AAH), frobC(AHA)});
        nres = ndiff / nscale;
        normal = ndiff <= 1e-8 * nscale;
    }
    const bool involutive =
        relativeDifference(linalg_adv::adjoint(AH), A) <= 1e-8;
    addCheck(r, "check.conjugate_transpose_is_involutive", involutive, "", "",
             "(A^H)^H = A");
    if (square) {
        const bool defectsFinite = std::isfinite(hres) && std::isfinite(ures) &&
                                   hres >= 0.0 && ures >= 0.0;
        addCheck(r, "check.hermitian_and_unitary_defects_measured",
                 defectsFinite, "", "",
                 "||A - A^H|| / ||A|| = " + numStr(hres, 6) +
                 ",   ||A^H A - I|| = " + numStr(ures, 6));
        r.functions.push_back("||A - A^H||_F / ||A||_F = " + numStr(hres, 6));
        r.functions.push_back("||A^H A - I||_F = " + numStr(ures, 6));
        if (normal) {
            addCheck(r, "check.normal_commutator_is_zero", true, "", "",
                     "||A A^H - A^H A|| / scale = " + numStr(nres, 6));
        }
        r.functions.push_back("||A A^H - A^H A|| / scale = " +
                              numStr(nres, 6));
    }

    std::string solution = "A^H = " + linalg_adv::complexMatrixText(AH, 6, scale) +
                           ",   Hermitian = " + (herm ? "true" : "false") +
                           ",   unitary = " + (unit ? "true" : "false") +
                           ",   normal = " + (normal ? "true" : "false");
    addComplexMatrixFunction(r, "A^H", AH, scale);

    if (herm) {
        CVec values;
        CMat vectors;
        if (!linalg_adv::hermitianEigen(A, values, vectors, &code)) {
            failCode(r, code.empty() ? "linalg_eigenvalues_unavailable" : code);
            return r;
        }
        const int n = static_cast<int>(A.size());
        CMat diag(n, std::vector<C>(n, C(0.0, 0.0)));
        for (int i = 0; i < n; ++i) diag[i][i] = values[i];
        const CMat residual = linalg_adv::subtractC(
            linalg_adv::multiplyC(A, vectors),
            linalg_adv::multiplyC(vectors, diag));
        const double res = frobC(residual) /
                           std::max({1e-300, frobC(A), frobC(vectors),
                                     linalg_adv::maxAbs(A)});
        addCheck(r, "check.hermitian_factorization_holds", res <= 1e-7, "", "",
                 "||A V - V Lambda||_F = " + numStr(frobC(residual), 6));
        addComplexVectorFunction(r, "eigenvalues", values, scale);
        r.functions.push_back("||A V - V Lambda||_F = " +
                              numStr(frobC(residual), 6));
        std::string vals;
        for (size_t i = 0; i < values.size(); ++i) {
            if (i) vals += ", ";
            vals += linalg_adv::complexNumberText(values[i], 6, scale);
        }
        solution += ",   eigenvalues = (" + vals + ")";
    }
    if (unit) {
        const double orth = linalg_adv::frobeniusNorm(linalg_adv::subtractC(
            linalg_adv::multiplyC(linalg_adv::adjoint(A), A),
            linalg_adv::detail::identityC(static_cast<int>(A.size()))));
        addCheck(r, "check.unitary_factor_is_unitary",
                 orth <= 1e-7, "", "",
                 "||A^H A - I||_F = " + numStr(orth, 6));
    }
    if (normal && !herm && !unit) {
        CMat Q, T;
        std::string ncode;
        if (!linalg_adv::complexSchur(A, Q, T, &ncode)) {
            failCode(r, ncode.empty() ? "linalg_schur_not_converged" : ncode);
            return r;
        }
        CVec values;
        CMat vectors;
        if (!linalg_adv::detail::triangularEigenvectors(T, Q, values, vectors)) {
            failCode(r, "linalg_eigenvalues_unavailable");
            return r;
        }
        const int n = static_cast<int>(A.size());
        CMat diag(n, std::vector<C>(n, C(0.0, 0.0)));
        for (int i = 0; i < n; ++i) diag[i][i] = values[i];
        const CMat residual = linalg_adv::subtractC(
            linalg_adv::multiplyC(A, vectors),
            linalg_adv::multiplyC(vectors, diag));
        const double res = frobC(residual) /
                           std::max({1e-300, frobC(A), frobC(vectors),
                                     linalg_adv::maxAbs(A)});
        addCheck(r, "check.normal_spectral_factorization_holds",
                 res <= 1e-7, "", "",
                 "||A V - V Lambda||_F = " + numStr(frobC(residual), 6));
        addComplexVectorFunction(r, "eigenvalues", values, scale);
        r.functions.push_back("||A V - V Lambda||_F = " +
                              numStr(frobC(residual), 6));
        std::string vals;
        for (size_t i = 0; i < values.size(); ++i) {
            if (i) vals += ", ";
            vals += linalg_adv::complexNumberText(values[i], 6, scale);
        }
        solution += ",   eigenvalues = (" + vals + ")";
    }
    addStep(r, "step.title.verify_the_factorization", Sym(solution));
    r.solution = Sym(solution);
    return r;
}

// ================================================================ phase 2 topics
Result linalgSchurPolar(const TopicRequest& req) {
    Result r;
    baseId(r, "linalg_schur_polar", "T");
    const std::string mode = lowerText(req.text("operation", "schur"));
    CMat A;
    std::string code;
    if (!parseComplexField(req, "matrix", "1, 2; 3, 4", A, code)) {
        failCode(r, code);
        return r;
    }
    if (!isSquare(A)) {
        failCode(r, "linalg_not_square");
        return r;
    }
    const double scale = std::max(1e-300, linalg_adv::maxAbs(A));
    addStep(r, "step.title.write_the_matrix",
            Sym("A = " + linalg_adv::complexMatrixText(A, 6, scale)));
    if (mode == "schur") {
        CMat Q, T;
        if (!linalg_adv::complexSchur(A, Q, T, &code)) {
            failCode(r, code.empty() ? "linalg_schur_not_converged" : code);
            return r;
        }
        const CMat rec = linalg_adv::multiplyC(
            linalg_adv::multiplyC(Q, T), linalg_adv::adjoint(Q));
        const double res = relativeDifference(rec, A);
        const double orth = linalg_adv::frobeniusNorm(linalg_adv::subtractC(
            linalg_adv::multiplyC(linalg_adv::adjoint(Q), Q),
            linalg_adv::detail::identityC(static_cast<int>(A.size()))));
        addStep(r, "step.title.decompose_the_matrix",
                Sym("A = Q T Q^H"));
        addCheck(r, "check.schur_reconstructs_the_matrix", res <= 1e-7, "", "",
                 "||Q T Q^H - A|| / ||A|| = " + numStr(res, 6));
        addCheck(r, "check.unitary_factor_is_unitary",
                 orth <= 1e-7, "", "",
                 "||Q^H Q - I||_F = " + numStr(orth, 6));
        addComplexMatrixFunction(r, "Q", Q, scale);
        addComplexMatrixFunction(r, "T", T, scale);
        r.functions.push_back("||Q T Q^H - A|| / ||A|| = " + numStr(res, 6));
        r.solution = Sym("T = " + linalg_adv::complexMatrixText(T, 6, scale) +
                         ",   ||Q T Q^H - A|| / ||A|| = " + numStr(res, 6));
        return r;
    }
    if (mode == "block_complement") {
        r.closedForm = false;
        const int n = static_cast<int>(A.size());
        const std::string splitText = req.text("split", std::to_string(n / 2));
        char* endp = nullptr;
        const long splitLong = std::strtol(splitText.c_str(), &endp, 10);
        if (endp == splitText.c_str() || *endp != '\0' || splitLong < 1 ||
            splitLong >= n) {
            failCode(r, "linalg_bad_matrix");
            return r;
        }
        const int s = static_cast<int>(splitLong);
        const int m = n - s;
        CMat B(s, std::vector<C>(m, C(0.0, 0.0)));
        CMat Cblock(m, std::vector<C>(s, C(0.0, 0.0)));
        CMat D(m, std::vector<C>(m, C(0.0, 0.0)));
        CMat A11(s, std::vector<C>(s, C(0.0, 0.0)));
        for (int i = 0; i < s; ++i)
            for (int j = 0; j < s; ++j) A11[i][j] = A[i][j];
        for (int i = 0; i < s; ++i)
            for (int j = 0; j < m; ++j) B[i][j] = A[i][s + j];
        for (int i = 0; i < m; ++i)
            for (int j = 0; j < s; ++j) Cblock[i][j] = A[s + i][j];
        for (int i = 0; i < m; ++i)
            for (int j = 0; j < m; ++j) D[i][j] = A[s + i][s + j];
        addStep(r, "step.title.partition_the_block_matrix",
                Sym("M = [A B; C D],   A is " + std::to_string(s) + "x" +
                    std::to_string(s)));
        CMat Ainv;
        if (!linalg_adv::detail::complexInverseGj(A11, Ainv)) {
            failCode(r, "linalg_singular_matrix");
            return r;
        }
        const CMat S = linalg_adv::subtractC(
            D, linalg_adv::multiplyC(linalg_adv::multiplyC(Cblock, Ainv), B));
        addStep(r, "step.title.form_the_schur_complement",
                Sym("S = D - C A^{-1} B = " +
                    linalg_adv::complexMatrixText(S, 6, scale)));
        C detM, detA, detS;
        std::string dcode;
        if (!linalg_adv::detail::complexDet(A, detM, &dcode) ||
            !linalg_adv::detail::complexDet(A11, detA, &dcode) ||
            !linalg_adv::detail::complexDet(S, detS, &dcode)) {
            failCode(r, dcode.empty() ? "linalg_unavailable" : dcode);
            return r;
        }
        const C detProduct = detA * detS;
        const double detRes = std::abs(detM - detProduct) /
                              std::max({1e-300, std::abs(detM),
                                        std::abs(detProduct)});
        addCheck(r, "check.block_schur_determinant_identity",
                 std::isfinite(detRes) && detRes <= 1e-7, "", "",
                 "|det(M) - det(A) det(S)| / scale = " +
                     linalg_adv::complexNumberText(C(detRes, 0.0), 6, 1.0));
        addComplexMatrixFunction(r, "S", S, scale);
        r.functions.push_back("det(M) = " +
                              linalg_adv::complexNumberText(detM, 6, scale));
        r.functions.push_back("det(A) det(S) = " +
                              linalg_adv::complexNumberText(detProduct, 6, scale));
        r.solution = Sym(
            "S = " + linalg_adv::complexMatrixText(S, 6, scale) +
            ",   det(M) = " + linalg_adv::complexNumberText(detM, 6, scale) +
            ",   det(A) det(S) = " +
            linalg_adv::complexNumberText(detProduct, 6, scale));
        return r;
    }
    if (mode == "polar") {
        CMat U, P;
        if (!linalg_adv::polarDecomposition(A, U, P, &code)) {
            failCode(r, code.empty() ? "linalg_svd_unavailable" : code);
            return r;
        }
        const CMat rec = linalg_adv::multiplyC(U, P);
        const double res = relativeDifference(rec, A);
        const double orth = linalg_adv::frobeniusNorm(linalg_adv::subtractC(
            linalg_adv::multiplyC(linalg_adv::adjoint(U), U),
            linalg_adv::detail::identityC(static_cast<int>(A.size()))));
        bool psd = linalg_adv::isHermitian(P);
        double minEig = 0.0;
        if (psd) {
            CVec vals;
            CMat vecs;
            std::string ecode;
            if (linalg_adv::hermitianEigen(P, vals, vecs, &ecode) && !vals.empty()) {
                minEig = vals.front().real();
                for (const C& z : vals) minEig = std::min(minEig, z.real());
                psd = minEig >= -1e-8 * std::max(linalg_adv::detail::kTiny, scale);
            } else {
                psd = false;
            }
        }
        addStep(r, "step.title.decompose_the_matrix",
                Sym("A = U P,   U^H U = I,   P = P^H >= 0"));
        addCheck(r, "check.polar_factors_satisfy_a_equals_up", res <= 1e-7,
                 "", "", "||U P - A|| / ||A|| = " + numStr(res, 6));
        addCheck(r, "check.polar_factor_is_unitary",
                 orth <= 1e-7, "", "",
                 "||U^H U - I||_F = " + numStr(orth, 6));
        addCheck(r, "check.polar_factor_is_positive_semidefinite", psd, "", "",
                 "min eig(P) = " + numStr(minEig, 6));
        addComplexMatrixFunction(r, "U", U, scale);
        addComplexMatrixFunction(r, "P", P, scale);
        r.functions.push_back("||U P - A|| / ||A|| = " + numStr(res, 6));
        r.solution = Sym("U = " + linalg_adv::complexMatrixText(U, 6, scale) +
                         ",   P = " + linalg_adv::complexMatrixText(P, 6, scale) +
                         ",   ||U P - A|| / ||A|| = " + numStr(res, 6));
        return r;
    }
    failCode(r, "linalg_bad_method");
    return r;
}

Result linalgGeneralizedEigen(const TopicRequest& req) {
    Result r;
    baseId(r, "linalg_generalized_eigen", "lambda");
    CMat A, B;
    std::string code;
    if (!parseComplexField(req, "matrix_a", "1, 0; 0, 2", A, code) ||
        !parseComplexField(req, "matrix_b", "2, 1; 0, 1", B, code)) {
        failCode(r, code);
        return r;
    }
    if (!isSquare(A) || !isSquare(B) || A.size() != B.size()) {
        failCode(r, "linalg_dimension_mismatch");
        return r;
    }
    const double scale = std::max({1e-300, linalg_adv::maxAbs(A),
                                   linalg_adv::maxAbs(B)});
    addStep(r, "step.title.write_the_matrix",
            Sym("A = " + linalg_adv::complexMatrixText(A, 6, scale) +
                ",   B = " + linalg_adv::complexMatrixText(B, 6, scale)));
    CMat Q, Z, S, T;
    if (!linalg_adv::qzDecomposition(A, B, Q, Z, S, T, &code)) {
        failCode(r, code.empty() ? "linalg_qz_not_converged" : code);
        return r;
    }
    addStep(r, "step.title.decompose_the_matrix",
            Sym("A = Q S Z^H,   B = Q T Z^H"));
    const CMat recA = linalg_adv::multiplyC(
        linalg_adv::multiplyC(Q, S), linalg_adv::adjoint(Z));
    const CMat recB = linalg_adv::multiplyC(
        linalg_adv::multiplyC(Q, T), linalg_adv::adjoint(Z));
    const double resA = relativeDifference(recA, A);
    const double resB = relativeDifference(recB, B);
    const int n = static_cast<int>(A.size());
    const double orthQ = linalg_adv::frobeniusNorm(linalg_adv::subtractC(
        linalg_adv::multiplyC(linalg_adv::adjoint(Q), Q),
        linalg_adv::detail::identityC(n)));
    const double orthZ = linalg_adv::frobeniusNorm(linalg_adv::subtractC(
        linalg_adv::multiplyC(linalg_adv::adjoint(Z), Z),
        linalg_adv::detail::identityC(n)));
    addCheck(r, "check.qz_reconstructs_both_matrices",
             resA <= 1e-7 && resB <= 1e-7, "", "",
             "residual(A) = " + numStr(resA, 6) +
             ", residual(B) = " + numStr(resB, 6));
    addCheck(r, "check.unitary_factor_is_unitary",
             orthQ <= 1e-7 && orthZ <= 1e-7,
             "", "", "||Q^H Q - I|| = " + numStr(orthQ, 6) +
             ", ||Z^H Z - I|| = " + numStr(orthZ, 6));
    const double diagScale = std::max(1e-300, std::max(linalg_adv::maxAbs(S),
                                                       linalg_adv::maxAbs(T)));
    const double infTol = 1e-13 * diagScale;
    std::string eigText;
    for (int i = 0; i < n; ++i) {
        if (i) eigText += ",   ";
        if (std::abs(T[i][i]) <= infTol) {
            eigText += "infinity";
        } else {
            eigText += linalg_adv::complexNumberText(S[i][i] / T[i][i], 8,
                                                     diagScale);
        }
    }
    addCheck(r, "check.generalized_eigenvalues_are_measured",
             !eigText.empty(), "", "", "lambda_i = S_ii / T_ii");
    addComplexMatrixFunction(r, "Q", Q, scale);
    addComplexMatrixFunction(r, "Z", Z, scale);
    addComplexMatrixFunction(r, "S", S, diagScale);
    addComplexMatrixFunction(r, "T", T, diagScale);
    r.functions.push_back("lambda = (" + eigText + ")");
    r.functions.push_back("||Q S Z^H - A|| / max(||A||,1) = " +
                          numStr(resA, 6));
    r.solution = Sym("lambda = (" + eigText + ")");
    return r;
}

Result linalgJordan(const TopicRequest& req) {
    Result r;
    baseId(r, "linalg_jordan", "J");
    CMat A;
    std::string code;
    if (!parseComplexField(req, "matrix", "2, 1; 0, 2", A, code)) {
        failCode(r, code);
        return r;
    }
    if (!isSquare(A)) {
        failCode(r, "linalg_not_square");
        return r;
    }
    const double scale = std::max(1e-300, linalg_adv::maxAbs(A));
    addStep(r, "step.title.write_the_matrix",
            Sym("A = " + linalg_adv::complexMatrixText(A, 6, scale)));
    CMat P, J;
    if (!linalg_adv::jordanDecomposition(A, P, J, &code)) {
        failCode(r, code.empty() ? "linalg_jordan_not_converged" : code);
        return r;
    }
    addStep(r, "step.title.decompose_the_matrix",
            Sym("A = P J P^{-1}"));
    CMat Pinv;
    double ires = 0.0;
    double res = 1.0;
    if (linalg_adv::detail::complexInverseGj(P, Pinv, &ires)) {
        const CMat rec = linalg_adv::multiplyC(
            linalg_adv::multiplyC(P, J), Pinv);
        res = relativeDifference(rec, A);
    } else {
        res = relativeDifference(linalg_adv::multiplyC(A, P),
                                 linalg_adv::multiplyC(P, J));
    }
    addCheck(r, "check.jordan_reconstructs_the_matrix", res <= 1e-6, "", "",
             "residual = " + numStr(res, 6));
    addComplexMatrixFunction(r, "P", P, scale);
    addComplexMatrixFunction(r, "J", J, scale);
    r.functions.push_back("||A P - P J|| / scale = " + numStr(res, 6));
    r.solution = Sym("J = " + linalg_adv::complexMatrixText(J, 6, scale) +
                     ",   residual = " + numStr(res, 6));
    return r;
}

// ================================================================ phase 3 topics
Result linalgPreconditioning(const TopicRequest& req) {
    Result r;
    baseId(r, "linalg_preconditioning", "x");
    linalg_adv::DMat Ad;
    std::string code;
    if (!parseRealField(req, "matrix", "4, 1; 1, 3", Ad, code)) {
        failCode(r, code);
        return r;
    }
    if (Ad.size() != Ad.front().size()) {
        failCode(r, "linalg_not_square");
        return r;
    }
    CVec b;
    if (!parseVectorField(req, "rhs", "5, 4", b, code)) {
        failCode(r, code);
        return r;
    }
    const int n = static_cast<int>(Ad.size());
    if (static_cast<int>(b.size()) != n) {
        failCode(r, "linalg_dimension_mismatch");
        return r;
    }
    CMat A = realToComplex(Ad);
    const double scale = std::max(1e-300, linalg_adv::maxAbs(A));
    addStep(r, "step.title.write_the_matrix",
            Sym("A = " + linalg_adv::complexMatrixText(A, 6, scale) +
                ",   b = " + complexVectorText(b, 6, scale)));
    const linalg_adv::ComplexSvd svdBefore = linalg_adv::complexSvd(A);
    if (!svdBefore.ok || svdBefore.sv.empty()) {
        failCode(r, svdBefore.code.empty() ? "linalg_svd_unavailable"
                                           : svdBefore.code);
        return r;
    }
    const double smaxBefore = svdBefore.sv.front().real();
    const double sminBefore = svdBefore.sv.back().real();
    if (!(sminBefore > 0.0) || !std::isfinite(sminBefore)) {
        failCode(r, "linalg_singular_matrix");
        return r;
    }
    const double condBefore = smaxBefore / sminBefore;
    linalg_adv::DVec diag(n, 1.0);
    linalg_adv::DVec invDiag(n, 1.0);
    bool positive = true;
    double minDiag = std::numeric_limits<double>::infinity();
    for (int i = 0; i < n; ++i) {
        const double d = std::fabs(Ad[i][i]);
        if (!(d > 1e-15 * scale) || !std::isfinite(d)) {
            positive = false;
            break;
        }
        minDiag = std::min(minDiag, d);
        diag[i] = std::sqrt(d);
        invDiag[i] = 1.0 / diag[i];
    }
    if (!positive) {
        failCode(r, "linalg_not_positive_definite");
        return r;
    }
    CMat P = A;
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j)
            P[i][j] = A[i][j] * invDiag[i] * invDiag[j];
    const linalg_adv::ComplexSvd svdAfter = linalg_adv::complexSvd(P);
    if (!svdAfter.ok || svdAfter.sv.empty() || !(svdAfter.sv.back().real() > 0.0)) {
        failCode(r, "linalg_unavailable");
        return r;
    }
    const double condAfter = svdAfter.sv.front().real() /
                             svdAfter.sv.back().real();
    addStep(r, "step.title.form_the_preconditioner",
            Sym("M^{-1/2} = diag(1/sqrt(|a_ii|))"));
    CVec x;
    if (!linalg_adv::tikhonovSolve(A, b, 0.0, x, &code)) {
        failCode(r, code.empty() ? "linalg_unavailable" : code);
        return r;
    }
    const CVec Ax = linalg_adv::multiplyC(A, x);
    CVec residual = Ax;
    for (int i = 0; i < n; ++i) residual[i] -= b[i];
    double bnorm = 0.0;
    for (const C& z : b) bnorm += std::norm(z);
    bnorm = std::sqrt(bnorm);
    const double rnorm = std::sqrt([&] {
        double s = 0.0;
        for (const C& z : residual) s += std::norm(z);
        return s;
    }());
    const double residualScale =
        std::max({1e-300, frobC(A) * std::sqrt([&] {
            double s = 0.0;
            for (const C& z : x) s += std::norm(z);
            return s;
        }()), bnorm});
    addStep(r, "step.title.run_the_algorithm",
            Sym("cond_2(A) = " + numStr(condBefore, 6) +
                ",   cond_2(M^{-1/2} A M^{-1/2}) = " + numStr(condAfter, 6)));
    addCheck(r, "check.preconditioner_diagonal_is_positive",
             positive && std::isfinite(condAfter) &&
                 condAfter <= condBefore * (1.0 + 1e-8),
             "", "", "min_i |a_ii| = " + numStr(minDiag, 6) +
             ",   cond_2(A) = " + numStr(condBefore, 6) +
             ",   cond_2(preconditioned) = " + numStr(condAfter, 6));
    addCheck(r, "check.preconditioned_residual_is_small",
             std::isfinite(rnorm) && rnorm <= 1e-7 * residualScale, "", "",
             "||A x - b|| / scale = " +
             numStr(rnorm / std::max(1e-300, residualScale), 6));
    addComplexVectorFunction(r, "x", x, std::max({1e-300, scale, bnorm}));
    r.functions.push_back("preconditioner = (1/sqrt(|a_11|), ...)");
    r.functions.push_back("cond_2(A) = " + numStr(condBefore, 6));
    r.functions.push_back("cond_2(preconditioned) = " + numStr(condAfter, 6));
    r.functions.push_back("||A x - b|| = " + numStr(rnorm, 6));
    r.solution = Sym("x = " + complexVectorText(
                                x, 6, std::max({1e-300, scale, bnorm})) +
                     ",   cond_2(A) = " + numStr(condBefore, 6) +
                     ",   cond_2(preconditioned) = " + numStr(condAfter, 6));
    return r;
}

Result linalgKrylov(const TopicRequest& req) {
    Result r;
    baseId(r, "linalg_krylov", "lambda");
    CMat A;
    std::string code;
    if (!parseComplexField(req, "matrix", "4, 1; 1, 3", A, code)) {
        failCode(r, code);
        return r;
    }
    if (!isSquare(A)) {
        failCode(r, "linalg_not_square");
        return r;
    }
    const std::string method = lowerText(req.text("method", "lanczos"));
    if (method != "lanczos" && method != "arnoldi") {
        failCode(r, "linalg_bad_method");
        return r;
    }
    const int n = static_cast<int>(A.size());
    const int maxSteps = clampedInt(req.number("max_iter", 50), 1, std::max(1, n));
    const double tol = std::max(1e-14, std::min(1e-2, req.number("tol", 1e-10)));
    const double scale = std::max(1e-300, linalg_adv::maxAbs(A));
    addStep(r, "step.title.write_the_matrix",
            Sym("A = " + linalg_adv::complexMatrixText(A, 6, scale)));
    const linalg_adv::KrylovResult kr =
        method == "lanczos" ? linalg_adv::lanczosEigen(A, maxSteps, tol)
                            : linalg_adv::arnoldiEigen(A, maxSteps, tol);
    if (!kr.ok) {
        failCode(r, kr.code.empty() ? "linalg_krylov_not_converged" : kr.code);
        return r;
    }
    double eigScale = 0.0;
    for (const C& z : kr.values) eigScale = std::max(eigScale, std::abs(z));
    const double residualScale = std::max(1e-300, scale + eigScale);
    const double relativeResidual = kr.residual / residualScale;
    addStep(r, "step.title.run_the_krylov_iteration",
            Sym("iterations = " + std::to_string(kr.iterations) +
                ",   ||A v - lambda v|| = " + numStr(kr.residual, 6)),
            "step.note.iterative_methods_trade_storage_for_iterations");
    addCheck(r, "check.krylov_residual_is_small",
             std::isfinite(kr.residual) && relativeResidual <= 1e-7, "", "",
             "||A v - lambda v|| / scale = " +
             numStr(relativeResidual, 6));
    addComplexVectorFunction(r, "eigenvalues", kr.values, scale);
    addComplexMatrixFunction(r, "eigenvectors", kr.vectors, scale);
    r.functions.push_back("iterations = " + std::to_string(kr.iterations));
    r.functions.push_back("residual = " + numStr(kr.residual, 8));
    std::string vals;
    for (size_t i = 0; i < kr.values.size(); ++i) {
        if (i) vals += ", ";
        vals += linalg_adv::complexNumberText(kr.values[i], 6, scale);
    }
    r.solution = Sym("eigenvalues = (" + vals +
                     "),   residual = " + numStr(kr.residual, 6));
    return r;
}

Result linalgLowRank(const TopicRequest& req) {
    Result r;
    baseId(r, "linalg_low_rank", "U");
    CMat A;
    std::string code;
    if (!parseComplexField(req, "matrix", "1, 2, 3; 4, 5, 6; 7, 8, 9",
                           A, code)) {
        failCode(r, code);
        return r;
    }
    const int m = static_cast<int>(A.size());
    const int n = static_cast<int>(A.front().size());
    const int rankMax = std::min(m, n);
    const int target = clampedInt(req.number("target_rank", 2), 1, rankMax);
    const int oversample = clampedInt(req.number("oversample", 2), 0,
                                     std::min(20, rankMax));
    const int power = clampedInt(req.number("power_iterations", 1), 0, 6);
    const double scale = std::max(1e-300, linalg_adv::maxAbs(A));
    addStep(r, "step.title.write_the_matrix",
            Sym("A = " + linalg_adv::complexMatrixText(A, 6, scale)));
    const linalg_adv::RandomizedSvd rs =
        linalg_adv::randomizedSvd(A, target, oversample, power, 2024u);
    if (!rs.ok) {
        failCode(r, rs.code.empty() ? "linalg_svd_unavailable" : rs.code);
        return r;
    }
    const CMat approx = linalg_adv::multiplyC(
        linalg_adv::multiplyC(rs.U, rs.S), linalg_adv::adjoint(rs.V));
    const double independentError =
        frobC(linalg_adv::subtractC(A, approx)) /
        std::max(linalg_adv::detail::kTiny, frobC(A));
    addStep(r, "step.title.build_the_low_rank_factors",
            Sym("A ~ U S V^H,   rank = " + std::to_string(rs.rank)));
    addCheck(r, "check.low_rank_error_within_bound",
             std::isfinite(rs.error) && std::isfinite(independentError) &&
                 rs.error <= 1.0 + 1e-12 &&
                 std::fabs(rs.error - independentError) <= 1e-8,
             "", "", "||A - U S V^H|| / ||A|| = " +
             numStr(rs.error, 6));
    addComplexMatrixFunction(r, "U", rs.U, scale);
    addComplexMatrixFunction(r, "S", rs.S, scale);
    addComplexMatrixFunction(r, "V", rs.V, scale);
    r.functions.push_back("rank = " + std::to_string(rs.rank));
    r.functions.push_back("approximation_error = " + numStr(rs.error, 6));
    r.solution = Sym("U S V^H with rank " + std::to_string(rs.rank) +
                     ",   error = " + numStr(rs.error, 6));
    return r;
}

// ================================================================ phase 4 topics
Result linalgRegularization(const TopicRequest& req) {
    Result r;
    baseId(r, "linalg_regularization", "x");
    CMat A;
    std::string code;
    if (!parseComplexField(req, "matrix", "1, 0; 0, 0.01; 0, 0", A, code)) {
        failCode(r, code);
        return r;
    }
    CVec b;
    if (!parseVectorField(req, "rhs", "1, 1, 0", b, code)) {
        failCode(r, code);
        return r;
    }
    if (static_cast<int>(b.size()) != static_cast<int>(A.size())) {
        failCode(r, "linalg_dimension_mismatch");
        return r;
    }
    const std::string method = lowerText(req.text("method", "tikhonov"));
    if (method != "tikhonov" && method != "tsvd") {
        failCode(r, "linalg_bad_method");
        return r;
    }
    const double scale = std::max({1e-300, linalg_adv::maxAbs(A),
                                   [&] {
                                       double s = 0.0;
                                       for (const C& z : b)
                                           s = std::max(s, std::abs(z));
                                       return s;
                                   }()});
    addStep(r, "step.title.write_the_matrix",
            Sym("A = " + linalg_adv::complexMatrixText(A, 6, scale) +
                ",   b = " + complexVectorText(b, 6, scale)));
    CVec x;
    int rank = 0;
    std::string methodText;
    if (method == "tikhonov") {
        const double lambda = req.number("lambda", 0.1);
        if (!std::isfinite(lambda) || lambda < 0.0) {
            failCode(r, "linalg_entry_invalid");
            return r;
        }
        if (!linalg_adv::tikhonovSolve(A, b, lambda, x, &code)) {
            failCode(r, code.empty() ? "linalg_unavailable" : code);
            return r;
        }
        methodText = "lambda = " + numStr(lambda, 6);
    } else {
        const double relTol = req.number("rel_tol", 1e-2);
        if (!std::isfinite(relTol) || relTol < 0.0) {
            failCode(r, "linalg_entry_invalid");
            return r;
        }
        if (!linalg_adv::tsvdSolve(A, b, relTol, x, rank, &code)) {
            failCode(r, code.empty() ? "linalg_unavailable" : code);
            return r;
        }
        methodText = "cutoff = " + numStr(relTol, 6) +
                     ",   rank = " + std::to_string(rank);
    }
    const CVec Ax = linalg_adv::multiplyC(A, x);
    CVec residual = Ax;
    for (size_t i = 0; i < b.size() && i < residual.size(); ++i)
        residual[i] -= b[i];
    double r2 = 0.0, x2 = 0.0;
    for (const C& z : residual) r2 += std::norm(z);
    for (const C& z : x) x2 += std::norm(z);
    const double rnorm = std::sqrt(r2);
    const double xnorm = std::sqrt(x2);
    addStep(r, "step.title.regularize_the_system",
            Sym(methodText + ",   ||A x - b|| = " + numStr(rnorm, 6) +
                ",   ||x|| = " + numStr(xnorm, 6)));
    const bool finite = linalg_adv::detail::finiteV(x) &&
                        std::isfinite(rnorm) && std::isfinite(xnorm);
    addCheck(r, "check.regularized_solution_is_finite", finite, "", "",
             "||A x - b|| = " + numStr(rnorm, 6) +
             ",   ||x|| = " + numStr(xnorm, 6));
    addComplexVectorFunction(r, "x", x, scale);
    r.functions.push_back("residual_norm = " + numStr(rnorm, 6));
    r.functions.push_back("solution_norm = " + numStr(xnorm, 6));
    r.functions.push_back(methodText);
    r.solution = Sym("x = " + complexVectorText(x, 6, scale) +
                     ",   ||A x - b|| = " + numStr(rnorm, 6) +
                     ",   ||x|| = " + numStr(xnorm, 6));
    return r;
}

Result linalgMatrixEquations(const TopicRequest& req) {
    Result r;
    baseId(r, "linalg_matrix_equations", "X");
    const std::string mode = lowerText(req.text("method", "sylvester"));
    if (mode != "sylvester" && mode != "lyapunov" && mode != "riccati") {
        failCode(r, "linalg_bad_method");
        return r;
    }
    const bool sylvester = mode == "sylvester";
    const bool lyapunov = mode == "lyapunov";
    CMat A, B, Q;
    std::string code;
    const std::string aDefault = sylvester ? "1, 2; 0, 3"
                                 : (lyapunov ? "0.5, 0; 0, 0.25"
                                             : "-1, 1; 0, -2");
    if (!parseComplexField(req, "matrix_a", aDefault, A, code)) {
        failCode(r, code);
        return r;
    }
    if (!isSquare(A)) {
        failCode(r, "linalg_dimension_mismatch");
        return r;
    }
    if (!lyapunov) {
        if (!parseComplexField(req, "matrix_b",
                               sylvester ? "-2, 1; 0, -4" : "1, 0; 0, 1",
                               B, code)) {
            failCode(r, code);
            return r;
        }
        if (!isSquare(B) || A.size() != B.size()) {
            failCode(r, "linalg_dimension_mismatch");
            return r;
        }
    }
    if (lyapunov) {
        std::string qText = req.matrixText("matrix_q", "");
        if (qText.empty()) qText = req.matrixText("matrix_c", "");
        if (qText.empty()) qText = "1, 0; 0, 1";
        if (!linalg_adv::parseComplexMatrix(qText, Q, code)) {
            failCode(r, code);
            return r;
        }
        if (Q.empty() || Q.front().empty()) {
            failCode(r, "linalg_bad_matrix");
            return r;
        }
        if (!isSquare(Q) || Q.size() != A.size()) {
            failCode(r, "linalg_dimension_mismatch");
            return r;
        }
    }
    const double scale =
        lyapunov ? std::max({1e-300, linalg_adv::maxAbs(A),
                             linalg_adv::maxAbs(Q)})
                 : std::max({1e-300, linalg_adv::maxAbs(A),
                             linalg_adv::maxAbs(B)});
    addStep(r, "step.title.write_the_matrix",
            Sym("A = " + linalg_adv::complexMatrixText(A, 6, scale) +
                (lyapunov
                     ? ",   Q = " + linalg_adv::complexMatrixText(Q, 6, scale)
                     : ",   B = " + linalg_adv::complexMatrixText(B, 6, scale))));
    CMat X;
    if (lyapunov) {
        if (!linalg_adv::solveDiscreteLyapunov(A, Q, X, &code)) {
            failCode(r, code.empty() ? "linalg_lyapunov_singular" : code);
            return r;
        }
        const CMat AX = linalg_adv::multiplyC(A, X);
        const CMat AXAH = linalg_adv::multiplyC(AX, linalg_adv::adjoint(A));
        const CMat lhs = linalg_adv::detail::addC(
            linalg_adv::subtractC(AXAH, X), Q);
        const double residual =
            frobC(lhs) / std::max({1e-300, frobC(AXAH), frobC(X), frobC(Q)});
        addStep(r, "step.title.solve_the_matrix_equation",
                Sym("A X A^H - X + Q = 0"));
        addCheck(r, "check.lyapunov_residual_is_small", residual <= 1e-7,
                 "", "", "||A X A^H - X + Q|| / scale = " +
                 numStr(residual, 6));
        addCheck(r, "check.lyapunov_solution_is_hermitian",
                 linalg_adv::isHermitian(X), "", "",
                 "X = X^H");
        addComplexMatrixFunction(r, "X", X, scale);
        r.functions.push_back("||A X A^H - X + Q|| / scale = " +
                              numStr(residual, 6));
        r.solution = Sym("X = " + linalg_adv::complexMatrixText(X, 6, scale) +
                         ",   residual = " + numStr(residual, 6));
        return r;
    }
    if (sylvester) {
        CMat C;
        if (!parseComplexField(req, "matrix_c", "1, 0; 0, 1", C, code)) {
            failCode(r, code);
            return r;
        }
        if (!isSquare(C) || C.size() != A.size()) {
            failCode(r, "linalg_dimension_mismatch");
            return r;
        }
        if (!linalg_adv::solveSylvester(A, B, C, X, &code)) {
            failCode(r, code.empty() ? "linalg_sylvester_singular" : code);
            return r;
        }
        const CMat lhs = linalg_adv::detail::addC(
            linalg_adv::multiplyC(A, X), linalg_adv::multiplyC(X, B));
        const double residual =
            frobC(linalg_adv::subtractC(lhs, C)) /
            std::max({1e-300, frobC(lhs), frobC(C)});
        addStep(r, "step.title.solve_the_matrix_equation",
                Sym("A X + X B = C"));
        addCheck(r, "check.sylvester_residual_is_small", residual <= 1e-7,
                 "", "", "||A X + X B - C|| / scale = " +
                 numStr(residual, 6));
        addComplexMatrixFunction(r, "X", X, scale);
        r.functions.push_back("||A X + X B - C|| / scale = " +
                              numStr(residual, 6));
        r.solution = Sym("X = " + linalg_adv::complexMatrixText(X, 6, scale) +
                         ",   residual = " + numStr(residual, 6));
        return r;
    }
    CMat R;
    if (!parseComplexField(req, "matrix_q", "1, 0; 0, 1", Q, code) ||
        !parseComplexField(req, "matrix_r", "1, 0; 0, 1", R, code)) {
        failCode(r, code);
        return r;
    }
    if (!isSquare(Q) || !isSquare(R) || Q.size() != A.size() ||
        R.size() != A.size()) {
        failCode(r, "linalg_dimension_mismatch");
        return r;
    }
    if (!linalg_adv::solveRiccatiCare(A, B, Q, R, X, &code)) {
        failCode(r, code.empty() ? "linalg_riccati_not_converged" : code);
        return r;
    }
    CMat Rinv;
    double ires = 0.0;
    if (!linalg_adv::detail::complexInverseGj(R, Rinv, &ires)) {
        failCode(r, "linalg_singular_matrix");
        return r;
    }
    const CMat quad = linalg_adv::multiplyC(
        linalg_adv::multiplyC(
            linalg_adv::multiplyC(
                linalg_adv::multiplyC(X, B), Rinv),
            linalg_adv::adjoint(B)),
        X);
    const CMat first = linalg_adv::multiplyC(linalg_adv::adjoint(A), X);
    const CMat second = linalg_adv::multiplyC(X, A);
    const CMat lhs = linalg_adv::detail::addC(
        linalg_adv::detail::addC(first, second),
        linalg_adv::subtractC(Q, quad));
    const double lhsScale = std::max(
        {1e-300, frobC(first), frobC(second), frobC(quad), frobC(Q)});
    const double residual = frobC(lhs) / lhsScale;
    addStep(r, "step.title.solve_the_matrix_equation",
            Sym("A^H X + X A - X B R^{-1} B^H X + Q = 0"));
    addCheck(r, "check.riccati_residual_is_small", residual <= 1e-6,
             "", "", "Riccati residual / scale = " +
             numStr(residual, 6));
    addComplexMatrixFunction(r, "X", X, scale);
    r.functions.push_back("riccati_residual = " + numStr(residual, 6));
    r.solution = Sym("X = " + linalg_adv::complexMatrixText(X, 6, scale) +
                     ",   residual = " + numStr(residual, 6));
    return r;
}

Result linalgMatrixFunctions(const TopicRequest& req) {
    Result r;
    baseId(r, "linalg_matrix_functions", "S");
    const std::string mode = lowerText(req.text("method", "sqrt"));
    if (mode != "sqrt" && mode != "log" && mode != "exp" &&
        mode != "sin" && mode != "cos") {
        failCode(r, "linalg_bad_method");
        return r;
    }
    CMat A;
    std::string code;
    if (!parseComplexField(req, "matrix", "4, 1; 1, 3", A, code)) {
        failCode(r, code);
        return r;
    }
    if (!isSquare(A)) {
        failCode(r, "linalg_not_square");
        return r;
    }
    const double scale = std::max(1e-300, linalg_adv::maxAbs(A));
    addStep(r, "step.title.write_the_matrix",
            Sym("A = " + linalg_adv::complexMatrixText(A, 6, scale)));
    if (mode == "sqrt") {
        CMat S;
        if (!linalg_adv::matrixSqrt(A, S, &code)) {
            failCode(r, code.empty() ? "linalg_matrix_sqrt_unavailable" : code);
            return r;
        }
        const CMat sq = linalg_adv::multiplyC(S, S);
        const double residual = frobC(linalg_adv::subtractC(sq, A)) /
                                std::max({1e-300, frobC(A), frobC(sq)});
        addStep(r, "step.title.evaluate_the_matrix_function",
                Sym("S^2 = A"));
        addCheck(r, "check.matrix_square_root_reconstructs_the_matrix",
                 residual <= 1e-7, "", "",
                 "||S^2 - A|| / scale = " + numStr(residual, 6));
        addComplexMatrixFunction(r, "S", S, scale);
        r.functions.push_back("||S^2 - A|| / scale = " + numStr(residual, 6));
        r.solution = Sym("S = " + linalg_adv::complexMatrixText(S, 6, scale) +
                         ",   residual = " + numStr(residual, 6));
        return r;
    }
    if (mode == "exp") {
        CMat E;
        std::string ecode;
        if (!linalg_adv::detail::matrixExp(A, E, &ecode)) {
            failCode(r, ecode.empty() ? "linalg_matrix_exp_overflow" : ecode);
            return r;
        }
        const int n = static_cast<int>(A.size());
        CMat negA = A;
        for (auto& row : negA)
            for (C& z : row) z = -z;
        CMat Eneg;
        if (!linalg_adv::detail::matrixExp(negA, Eneg, &ecode)) {
            failCode(r, ecode.empty() ? "linalg_matrix_exp_overflow" : ecode);
            return r;
        }
        const double invRes = relativeDifference(
            linalg_adv::multiplyC(E, Eneg),
            linalg_adv::detail::identityC(n));
        CMat halfA = A;
        for (auto& row : halfA)
            for (C& z : row) z *= 0.5;
        CMat Ehalf;
        if (!linalg_adv::detail::matrixExp(halfA, Ehalf, &ecode)) {
            failCode(r, ecode.empty() ? "linalg_matrix_exp_overflow" : ecode);
            return r;
        }
        const double semiRes = relativeDifference(
            linalg_adv::multiplyC(Ehalf, Ehalf), E);
        CMat At = linalg_adv::transposeC(A);
        CMat Eat;
        if (!linalg_adv::detail::matrixExp(At, Eat, &ecode)) {
            failCode(r, ecode.empty() ? "linalg_matrix_exp_overflow" : ecode);
            return r;
        }
        const double transRes = relativeDifference(
            Eat, linalg_adv::transposeC(E));
        addStep(r, "step.title.evaluate_the_matrix_function",
                Sym("exp(A) = " + linalg_adv::complexMatrixText(E, 8, scale)));
        addCheck(r, "check.matrix_exponential_group_holds",
                 invRes <= 1e-7, "", "",
                 "||exp(A) exp(-A) - I|| / scale = " +
                     numStr(invRes, 6));
        addCheck(r, "check.matrix_exponential_semigroup_holds",
                 semiRes <= 1e-7, "", "",
                 "||exp(A/2)^2 - exp(A)|| / scale = " +
                     numStr(semiRes, 6));
        addCheck(r, "check.matrix_exponential_transpose_holds",
                 transRes <= 1e-7, "", "",
                 "||exp(A^T) - exp(A)^T|| / scale = " +
                     numStr(transRes, 6));
        addComplexMatrixFunction(r, "exp(A)", E, scale);
        r.functions.push_back("||exp(A/2)^2 - exp(A)|| / scale = " +
                              numStr(semiRes, 6));
        r.functions.push_back("||exp(A^T) - exp(A)^T|| / scale = " +
                              numStr(transRes, 6));
        r.solution = Sym("exp(A) = " +
                         linalg_adv::complexMatrixText(E, 8, scale) +
                         ",   residual = " + numStr(semiRes, 6));
        return r;
    }
    if (mode == "sin" || mode == "cos") {
        r.closedForm = false;
        CMat Sin, Cos;
        std::string fcode;
        if (!linalg_adv::matrixSin(A, Sin, &fcode) ||
            !linalg_adv::matrixCos(A, Cos, &fcode)) {
            failCode(r, fcode.empty() ? "linalg_unavailable" : fcode);
            return r;
        }
        const int n = static_cast<int>(A.size());
        const CMat I = linalg_adv::detail::identityC(n);
        const CMat pyth = linalg_adv::detail::addC(
            linalg_adv::multiplyC(Sin, Sin), linalg_adv::multiplyC(Cos, Cos));
        const double residual = relativeDifference(pyth, I);
        const CMat& chosen = mode == "sin" ? Sin : Cos;
        addStep(r, "step.title.evaluate_the_matrix_function",
                Sym(mode + "(A) = " +
                    linalg_adv::complexMatrixText(chosen, 8, scale)));
        addCheck(r, "check.matrix_sin_cos_pythagorean_identity",
                 residual <= 1e-7, "", "",
                 "||sin(A)^2 + cos(A)^2 - I|| / scale = " +
                     numStr(residual, 6));
        addComplexMatrixFunction(r, mode + "(A)", chosen, scale);
        r.functions.push_back("||sin(A)^2 + cos(A)^2 - I|| / scale = " +
                              numStr(residual, 6));
        r.solution = Sym(mode + "(A) = " +
                         linalg_adv::complexMatrixText(chosen, 8, scale) +
                         ",   residual = " + numStr(residual, 6));
        return r;
    }
    CMat L;
    if (!linalg_adv::matrixLog(A, L, &code)) {
        failCode(r, code.empty() ? "linalg_matrix_log_unavailable" : code);
        return r;
    }
    CMat E;
    std::string ecode;
    if (!linalg_adv::detail::matrixExp(L, E, &ecode)) {
        failCode(r, ecode.empty() ? "linalg_matrix_exp_overflow" : ecode);
        return r;
    }
    const double residual = frobC(linalg_adv::subtractC(E, A)) /
                            std::max({1e-300, frobC(A), frobC(E)});
    addStep(r, "step.title.evaluate_the_matrix_function",
            Sym("exp(L) = A"));
    addCheck(r, "check.matrix_log_round_trip_holds", residual <= 1e-7, "", "",
             "||exp(L) - A|| / scale = " + numStr(residual, 6));
    addComplexMatrixFunction(r, "L", L, scale);
    r.functions.push_back("||exp(L) - A|| / scale = " + numStr(residual, 6));
    r.solution = Sym("L = " + linalg_adv::complexMatrixText(L, 6, scale) +
                     ",   residual = " + numStr(residual, 6));
    return r;
}

} // namespace linalg_detail
} // namespace ode
