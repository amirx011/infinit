// infinit — tensor products, Hadamard/vectorization operations and matrix
// calculus through forward-mode dual numbers.
// SPDX-License-Identifier: Apache-2.0

#include "algebra/linear_algebra/internal.hpp"
#include "algebra/linear_algebra/advanced_linear.hpp"
#include "algebra/linear_algebra/advanced_linear_detail.hpp"

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstddef>
#include <cstdlib>
#include <limits>
#include <string>
#include <utility>
#include <vector>

namespace ode {

using namespace linalg_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace linalg_detail {

namespace {

using linalg_adv::C;
using linalg_adv::CMat;
using linalg_adv::CVec;
using linalg_adv::DMat;
using linalg_adv::DVec;

std::string lowerText(std::string s) {
    for (char& c : s)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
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
                    const std::string& fallback, DMat& A, std::string& code) {
    if (!linalg_adv::parseRealMatrix(req.matrixText(key, fallback), A, code))
        return false;
    if (A.empty() || A.front().empty()) {
        code = "linalg_bad_matrix";
        return false;
    }
    return true;
}

bool parseSplitInt(const std::string& raw, int& out) {
    const std::string t = trimText(raw);
    if (t.empty()) return false;
    char* endp = nullptr;
    const long v = std::strtol(t.c_str(), &endp, 10);
    if (endp == t.c_str() || *endp != '\0') return false;
    out = static_cast<int>(v);
    return true;
}

double frobC(const CMat& A) { return linalg_adv::frobeniusNorm(A); }

double relativeDifference(const CMat& A, const CMat& B) {
    const double diff = frobC(linalg_adv::subtractC(A, B));
    const double scale = std::max({frobC(A), frobC(B), 1e-300});
    return diff / scale;
}

CMat kron(const CMat& A, const CMat& B) {
    const int ma = (int)A.size(), na = ma ? (int)A.front().size() : 0;
    const int mb = (int)B.size(), nb = mb ? (int)B.front().size() : 0;
    CMat K(static_cast<std::size_t>(ma) * mb,
           std::vector<C>(static_cast<std::size_t>(na) * nb, C(0.0, 0.0)));
    for (int i = 0; i < ma; ++i)
        for (int j = 0; j < na; ++j)
            for (int p = 0; p < mb; ++p)
                for (int q = 0; q < nb; ++q)
                    K[i * mb + p][j * nb + q] = A[i][j] * B[p][q];
    return K;
}

CMat hadamard(const CMat& A, const CMat& B) {
    CMat H = A;
    for (size_t i = 0; i < A.size(); ++i)
        for (size_t j = 0; j < A[i].size(); ++j) H[i][j] = A[i][j] * B[i][j];
    return H;
}

CVec vecCol(const CMat& A) {
    const int m = (int)A.size();
    const int n = m ? (int)A.front().size() : 0;
    CVec v;
    v.reserve((size_t)m * n);
    for (int j = 0; j < n; ++j)
        for (int i = 0; i < m; ++i) v.push_back(A[i][j]);
    return v;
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

// ---------------------------------------------------------------- dual numbers
struct Dual {
    double val = 0.0;
    double der = 0.0;
};

inline Dual operator+(const Dual& a, const Dual& b) {
    return {a.val + b.val, a.der + b.der};
}
inline Dual operator-(const Dual& a, const Dual& b) {
    return {a.val - b.val, a.der - b.der};
}
inline Dual operator-(const Dual& a) { return {-a.val, -a.der}; }
inline Dual operator*(const Dual& a, const Dual& b) {
    return {a.val * b.val, a.der * b.val + a.val * b.der};
}

using DualMat = std::vector<std::vector<Dual>>;

DualMat toDual(const DMat& A, const DMat& B, double x0) {
    const int n = (int)A.size();
    const int m = n ? (int)A[0].size() : 0;
    DualMat M(n, std::vector<Dual>(m));
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < m; ++j)
            M[i][j] = {A[i][j] + x0 * B[i][j], B[i][j]};
    return M;
}

DualMat dualIdentity(int n) {
    DualMat I(n, std::vector<Dual>(n, Dual{0.0, 0.0}));
    for (int i = 0; i < n; ++i) I[i][i] = {1.0, 0.0};
    return I;
}

bool dualMultiply(const DualMat& A, const DualMat& B, DualMat& out) {
    if (A.empty() || B.empty() || A.front().size() != B.size()) return false;
    const int m = (int)A.size(), k = (int)B.size(), n = (int)B.front().size();
    out.assign(m, std::vector<Dual>(n, Dual{0.0, 0.0}));
    for (int i = 0; i < m; ++i)
        for (int p = 0; p < k; ++p) {
            const Dual a = A[i][p];
            if (a.val == 0.0 && a.der == 0.0) continue;
            for (int j = 0; j < n; ++j) out[i][j] = out[i][j] + a * B[p][j];
        }
    return true;
}

bool dualDet(DualMat M, Dual& det) {
    const int n = (int)M.size();
    if (n == 0 || (int)M.front().size() != n) return false;
    Dual result{1.0, 0.0};
    for (int k = 0; k < n; ++k) {
        int pivot = k;
        double best = std::fabs(M[k][k].val);
        for (int r = k + 1; r < n; ++r) {
            const double a = std::fabs(M[r][k].val);
            if (a > best) {
                best = a;
                pivot = r;
            }
        }
        if (best <= 1e-300) {
            det = {0.0, 0.0};
            return true;
        }
        if (pivot != k) {
            std::swap(M[pivot], M[k]);
            result = -result;
        }
        const Dual lead = M[k][k];
        result = result * lead;
        for (int r = k + 1; r < n; ++r) {
            Dual factor;
            factor.val = M[r][k].val / lead.val;
            factor.der = (M[r][k].der * lead.val -
                          M[r][k].val * lead.der) / (lead.val * lead.val);
            if (factor.val == 0.0 && factor.der == 0.0) continue;
            for (int j = k + 1; j < n; ++j)
                M[r][j] = M[r][j] - factor * M[k][j];
        }
    }
    det = result;
    return std::isfinite(det.val) && std::isfinite(det.der);
}

double realDet(const DMat& A) {
    CMat Mc(A.size(), std::vector<C>(A.size(), C(0.0, 0.0)));
    for (size_t i = 0; i < A.size(); ++i)
        for (size_t j = 0; j < A.size(); ++j)
            Mc[i][j] = C(A[i][j], 0.0);
    C det(0.0, 0.0);
    std::string code;
    if (!linalg_adv::detail::complexDet(Mc, det, &code)) return 0.0;
    return det.real();
}

Dual tracePowerDual(const DMat& A, const DMat& B, double x0, int power) {
    const int n = (int)A.size();
    DualMat base = toDual(A, B, x0);
    DualMat acc = dualIdentity(n);
    for (int k = 0; k < power; ++k) {
        DualMat next;
        if (!dualMultiply(acc, base, next)) return {0.0, 0.0};
        acc.swap(next);
    }
    Dual tr{0.0, 0.0};
    for (int i = 0; i < n; ++i) tr = tr + acc[i][i];
    return tr;
}

double tracePowerValue(const DMat& A, const DMat& B, double x, int power) {
    const int n = (int)A.size();
    std::vector<double> M((size_t)n * n, 0.0);
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j)
            M[(size_t)i * n + j] = A[i][j] + x * B[i][j];
    std::vector<double> acc((size_t)n * n, 0.0);
    for (int i = 0; i < n; ++i) acc[(size_t)i * n + i] = 1.0;
    for (int k = 0; k < power; ++k) {
        std::vector<double> next((size_t)n * n, 0.0);
        for (int i = 0; i < n; ++i)
            for (int p = 0; p < n; ++p) {
                const double a = acc[(size_t)i * n + p];
                if (a == 0.0) continue;
                for (int j = 0; j < n; ++j)
                    next[(size_t)i * n + j] += a * M[(size_t)p * n + j];
            }
        acc.swap(next);
    }
    double tr = 0.0;
    for (int i = 0; i < n; ++i) tr += acc[(size_t)i * n + i];
    return tr;
}

bool tracePowerClosedForm(const DMat& A, const DMat& B, double x0, int power,
                          double& expected) {
    const int n = (int)A.size();
    DMat M(n, std::vector<double>(n, 0.0));
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j) M[i][j] = A[i][j] + x0 * B[i][j];
    DMat acc(n, std::vector<double>(n, 0.0));
    for (int i = 0; i < n; ++i) acc[i][i] = 1.0;
    for (int k = 0; k < power - 1; ++k) {
        DMat next(n, std::vector<double>(n, 0.0));
        for (int i = 0; i < n; ++i)
            for (int p = 0; p < n; ++p)
                for (int j = 0; j < n; ++j)
                    next[i][j] += acc[i][p] * M[p][j];
        acc.swap(next);
    }
    double tr = 0.0;
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j) tr += acc[i][j] * B[j][i];
    expected = power * tr;
    return std::isfinite(expected);
}

double dualDetValue(const DMat& A, const DMat& B, double x) {
    const int n = (int)A.size();
    DMat M(n, std::vector<double>(n, 0.0));
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j) M[i][j] = A[i][j] + x * B[i][j];
    return realDet(M);
}

bool jacobiDerivative(const DMat& A, const DMat& B, double x0, double& detVal,
                      double& expected) {
    const int n = (int)A.size();
    CMat M(n, std::vector<C>(n, C(0.0, 0.0)));
    CMat Bc(n, std::vector<C>(n, C(0.0, 0.0)));
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j) {
            M[i][j] = C(A[i][j] + x0 * B[i][j], 0.0);
            Bc[i][j] = C(B[i][j], 0.0);
        }
    C det(0.0, 0.0);
    std::string code;
    if (!linalg_adv::detail::complexDet(M, det, &code)) return false;
    CMat Minv;
    if (!linalg_adv::detail::complexInverseGj(M, Minv)) return false;
    const CMat prod = linalg_adv::multiplyC(Minv, Bc);
    C trc(0.0, 0.0);
    for (int i = 0; i < n; ++i) trc += prod[i][i];
    detVal = det.real();
    expected = (det * trc).real();
    return std::isfinite(detVal) && std::isfinite(expected);
}

} // namespace

// ================================================================ tensor ops
Result linalgTensorOps(const TopicRequest& req) {
    Result r;
    baseId(r, "linalg_tensor_ops", "K");
    r.closedForm = false;
    const std::string op = lowerText(req.text("operation", "kronecker"));
    CMat A;
    std::string code;
    if (!parseComplexField(req, "matrix_a", "1, 2; 3, 4", A, code)) {
        failCode(r, code);
        return r;
    }
    const double scaleA = std::max(1e-300, linalg_adv::maxAbs(A));
    addStep(r, "step.title.write_the_matrix",
            Sym("A = " + linalg_adv::complexMatrixText(A, 6, scaleA)));

    if (op == "kronecker") {
        CMat B;
        if (!parseComplexField(req, "matrix_b", "0, 5; 6, 7", B, code)) {
            failCode(r, code);
            return r;
        }
        const double scale = std::max({scaleA, linalg_adv::maxAbs(B), 1e-300});
        addStep(r, "step.title.build_the_kronecker_product",
                Sym("B = " + linalg_adv::complexMatrixText(B, 6, scale)));
        const int ma = (int)A.size(), na = (int)A.front().size();
        const int mb = (int)B.size(), nb = (int)B.front().size();
        const CMat K = kron(A, B);
        const bool dimsOk = (int)K.size() == ma * mb &&
                            (!K.empty() && (int)K.front().size() == na * nb);
        const CMat Kh = linalg_adv::adjoint(K);
        const CMat kronH = kron(linalg_adv::adjoint(A), linalg_adv::adjoint(B));
        const double adjRes = relativeDifference(Kh, kronH);
        bool square = ma == na && mb == nb;
        C trK(0.0, 0.0), trA(0.0, 0.0), trB(0.0, 0.0);
        if (square) {
            for (int i = 0; i < ma; ++i) trA += A[i][i];
            for (int i = 0; i < mb; ++i) trB += B[i][i];
            for (int i = 0; i < ma * mb; ++i) trK += K[i][i];
        }
        const double traceRes =
            square ? std::abs(trK - trA * trB) /
                         std::max({1e-300, std::abs(trK), std::abs(trA * trB)})
                   : 0.0;
        addStep(r, "step.title.build_the_kronecker_product",
                Sym("A \\otimes B = " +
                    linalg_adv::complexMatrixText(K, 6, scale)));
        addCheck(r, "check.kronecker_dimensions_match", dimsOk, "", "",
                 "dim = " + std::to_string(K.size()) + " x " +
                     std::to_string(K.empty() ? 0 : K.front().size()));
        addCheck(r, "check.kronecker_trace_identity",
                 square && traceRes <= 1e-8, "", "",
                 "|tr(A\\otimes B) - tr(A) tr(B)| / scale = " +
                     numStr(traceRes, 6));
        addCheck(r, "check.kronecker_adjoint_identity", adjRes <= 1e-8, "", "",
                 "||(A\\otimes B)^H - A^H\\otimes B^H|| / scale = " +
                     numStr(adjRes, 6));
        addComplexMatrixFunction(r, "K", K, scale);
        r.functions.push_back("tr(K) = " +
                              linalg_adv::complexNumberText(trK, 6, scale));
        r.solution = Sym("A \\otimes B = " +
                         linalg_adv::complexMatrixText(K, 6, scale));
        return r;
    }

    if (op == "hadamard") {
        CMat B;
        if (!parseComplexField(req, "matrix_b", "5, 6; 7, 8", B, code)) {
            failCode(r, code);
            return r;
        }
        const bool dimsOk = A.size() == B.size() &&
                            (A.empty() || A.front().size() == B.front().size());
        if (!dimsOk) {
            failCode(r, "linalg_dimension_mismatch");
            return r;
        }
        const double scale = std::max({scaleA, linalg_adv::maxAbs(B), 1e-300});
        addStep(r, "step.title.compute_the_hadamard_product",
                Sym("B = " + linalg_adv::complexMatrixText(B, 6, scale)));
        const CMat H = hadamard(A, B);
        const CMat HB = hadamard(B, A);
        const double commRes = relativeDifference(H, HB);
        const CMat Ht = linalg_adv::transposeC(H);
        const CMat Hhat = linalg_adv::adjoint(H);
        const CMat AtBt = hadamard(linalg_adv::transposeC(A),
                                   linalg_adv::transposeC(B));
        const CMat AhBh = hadamard(linalg_adv::adjoint(A),
                                   linalg_adv::adjoint(B));
        const double transRes = std::max(relativeDifference(Ht, AtBt),
                                         relativeDifference(Hhat, AhBh));
        double maxH = 0.0, maxA = 0.0, maxB = 0.0;
        for (const auto& row : H)
            for (const C& z : row) maxH = std::max(maxH, std::abs(z));
        for (const auto& row : A)
            for (const C& z : row) maxA = std::max(maxA, std::abs(z));
        for (const auto& row : B)
            for (const C& z : row) maxB = std::max(maxB, std::abs(z));
        const bool normBound = maxH <= maxA * maxB + 1e-9 * (1.0 + maxH);
        addCheck(r, "check.hadamard_dimensions_match", dimsOk, "", "",
                 "rows = " + std::to_string(A.size()) + ", cols = " +
                     std::to_string(A.empty() ? 0 : A.front().size()));
        addCheck(r, "check.hadamard_product_is_commutative",
                 commRes <= 1e-9, "", "",
                 "||A\\circ B - B\\circ A|| / scale = " + numStr(commRes, 6));
        addCheck(r, "check.hadamard_transpose_adjoint_identities",
                 transRes <= 1e-9, "", "",
                 "transpose/adjoint residual = " + numStr(transRes, 6));
        addCheck(r, "check.hadamard_max_norm_bound", normBound, "", "",
                 "max|A\\circ B| <= max|A| max|B|");
        addComplexMatrixFunction(r, "A\\circ B", H, scale);
        r.solution = Sym("A \\circ B = " +
                         linalg_adv::complexMatrixText(H, 6, scale));
        return r;
    }

    if (op == "vec") {
        const CVec v = vecCol(A);
        const double scale = scaleA;
        addStep(r, "step.title.vectorize_the_matrix",
                Sym("vec(A) = " + complexVectorText(v, 6, scale)));
        if (req.text("matrix_b", "").empty() || req.text("matrix_c", "").empty()) {
            addCheck(r, "check.vec_has_column_major_order",
                     v.size() == A.size() * A.front().size(), "", "",
                     "vec length = " + std::to_string(v.size()));
            r.functions.push_back("vec(A) = " + complexVectorText(v, 6, scale));
            r.solution = Sym("vec(A) = " + complexVectorText(v, 6, scale));
            return r;
        }
        CMat X, B;
        if (!parseComplexField(req, "matrix_b", "1, 0; 0, 1", X, code) ||
            !parseComplexField(req, "matrix_c", "1, 0; 0, 1", B, code)) {
            failCode(r, code);
            return r;
        }
        if (A.front().size() != X.size() ||
            (X.empty() || X.front().size() != B.size())) {
            failCode(r, "linalg_dimension_mismatch");
            return r;
        }
        const double scaleAll = std::max({scale, linalg_adv::maxAbs(X),
                                          linalg_adv::maxAbs(B), 1e-300});
        addStep(r, "step.title.write_the_matrix",
                Sym("A = " + linalg_adv::complexMatrixText(A, 6, scaleAll) +
                    ",   X = " + linalg_adv::complexMatrixText(X, 6, scaleAll) +
                    ",   B = " + linalg_adv::complexMatrixText(B, 6, scaleAll)));
        const CMat AXB = linalg_adv::multiplyC(
            linalg_adv::multiplyC(A, X), B);
        const CVec lhsVec = vecCol(AXB);
        const CMat Bt = linalg_adv::transposeC(B);
        const CMat K = kron(Bt, A);
        const CVec rhsVec = linalg_adv::multiplyC(K, vecCol(X));
        double diff = 0.0, norm = 0.0;
        for (size_t i = 0; i < lhsVec.size() && i < rhsVec.size(); ++i) {
            diff += std::norm(lhsVec[i] - rhsVec[i]);
            norm += std::norm(lhsVec[i]);
        }
        const double res = std::sqrt(diff) / std::max(1e-300, std::sqrt(norm));
        addStep(r, "step.title.vectorize_the_matrix",
                Sym("vec(A X B) = (B^T \\otimes A) vec(X)"));
        addCheck(r, "check.vec_axb_identity", res <= 1e-7, "", "",
                 "||vec(AXB) - (B^T\\otimes A)vec(X)|| / norm = " +
                     numStr(res, 6));
        r.functions.push_back("vec(A X B) = " + complexVectorText(lhsVec, 6, scaleAll));
        r.solution = Sym("vec(A X B) = " + complexVectorText(lhsVec, 6, scaleAll) +
                         ",   residual = " + numStr(res, 6));
        return r;
    }

    failCode(r, "linalg_bad_method");
    return r;
}

// ================================================================ matrix calculus
Result linalgMatrixCalculus(const TopicRequest& req) {
    Result r;
    baseId(r, "linalg_matrix_calculus", "d");
    r.closedForm = false;
    const std::string op = lowerText(req.text("operation", "trace_power"));
    DMat A, B;
    std::string code;
    if (!parseRealField(req, "matrix_a", "2, 1; 1, 3", A, code) ||
        !parseRealField(req, "matrix_b", "1, 0; 0, 2", B, code)) {
        failCode(r, code);
        return r;
    }
    if (A.size() != A.front().size() || B.size() != B.front().size() ||
        A.size() != B.size()) {
        failCode(r, "linalg_not_square");
        return r;
    }
    const int n = (int)A.size();
    double x0 = req.number("x0", 0.0);
    if (!std::isfinite(x0)) x0 = 0.0;
    double maxA = 0.0, maxB = 0.0;
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j) {
            maxA = std::max(maxA, std::fabs(A[i][j]));
            maxB = std::max(maxB, std::fabs(B[i][j]));
        }
    const double scale = std::max({1e-300, maxA, maxB});

    if (op == "trace_power") {
        int power = 2;
        const std::string rawPower = req.text("power", "2");
        if (!parseSplitInt(rawPower, power) || power < 1 || power > 12) {
            failCode(r, "linalg_entry_invalid");
            return r;
        }
        const Dual tr = tracePowerDual(A, B, x0, power);
        double expected = 0.0;
        const bool closedOk =
            tracePowerClosedForm(A, B, x0, power, expected);
        const double h = 1e-6;
        const double central =
            (tracePowerValue(A, B, x0 + h, power) -
             tracePowerValue(A, B, x0 - h, power)) /
            (2.0 * h);
        const double closedErr =
            std::fabs(tr.der - expected) / std::max(1.0, std::fabs(expected));
        const double centralErr =
            std::fabs(tr.der - central) / std::max(1.0, std::fabs(central));
        addStep(r, "step.title.differentiate_with_dual_numbers",
                Sym("f(x) = tr((A + x B)^" + std::to_string(power) +
                    "),   f(" + numStr(x0, 6) + ") = " + numStr(tr.val, 8) +
                    ",   f'(" + numStr(x0, 6) + ") = " + numStr(tr.der, 8)));
        addCheck(r, "check.trace_power_closed_form_matches_autodiff",
                 closedOk && closedErr <= 1e-8, "", "",
                 "|f' - k tr((A+xB)^{k-1}B)| / scale = " +
                     numStr(closedErr, 6));
        addCheck(r, "check.trace_power_central_difference_matches",
                 centralErr <= 1e-5, "", "",
                 "|f' - central difference| / scale = " +
                     numStr(centralErr, 6));
        r.functions.push_back("f(" + numStr(x0, 6) + ") = " + numStr(tr.val, 8));
        r.functions.push_back("f'(" + numStr(x0, 6) + ") = " +
                              numStr(tr.der, 8));
        r.solution = Sym("d/dx tr((A + x B)^" + std::to_string(power) +
                         ") at x = " + numStr(x0, 6) + " is " +
                         numStr(tr.der, 8));
        return r;
    }

    if (op == "det_jacobi") {
        const DualMat M = toDual(A, B, x0);
        Dual det;
        if (!dualDet(M, det)) {
            failCode(r, "linalg_singular_matrix");
            return r;
        }
        double detVal = 0.0, expected = 0.0;
        if (!jacobiDerivative(A, B, x0, detVal, expected)) {
            failCode(r, "linalg_singular_matrix");
            return r;
        }
        const double h = 1e-6;
        const double central =
            (dualDetValue(A, B, x0 + h) - dualDetValue(A, B, x0 - h)) /
            (2.0 * h);
        const double closedErr =
            std::fabs(det.der - expected) / std::max(1.0, std::fabs(expected));
        const double centralErr =
            std::fabs(det.der - central) / std::max(1.0, std::fabs(central));
        addStep(r, "step.title.differentiate_with_dual_numbers",
                Sym("g(x) = det(A + x B),   g(" + numStr(x0, 6) + ") = " +
                    numStr(det.val, 8) + ",   g'(" + numStr(x0, 6) + ") = " +
                    numStr(det.der, 8)));
        addStep(r, "step.title.apply_jacobi_formula",
                Sym("d/dx det(A + x B) = det(M) tr(M^{-1} B),   M = A + x B"));
        addCheck(r, "check.det_jacobi_closed_form_matches_autodiff",
                 closedErr <= 1e-7, "", "",
                 "|g' - det(M)tr(M^{-1}B)| / scale = " +
                     numStr(closedErr, 6));
        addCheck(r, "check.det_jacobi_central_difference_matches",
                 centralErr <= 1e-5, "", "",
                 "|g' - central difference| / scale = " +
                     numStr(centralErr, 6));
        r.functions.push_back("g(" + numStr(x0, 6) + ") = " +
                              numStr(det.val, 8));
        r.functions.push_back("g'(" + numStr(x0, 6) + ") = " +
                              numStr(det.der, 8));
        r.solution = Sym("d/dx det(A + x B) at x = " + numStr(x0, 6) +
                         " is " + numStr(det.der, 8));
        return r;
    }

    failCode(r, "linalg_bad_method");
    return r;
}

} // namespace linalg_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
