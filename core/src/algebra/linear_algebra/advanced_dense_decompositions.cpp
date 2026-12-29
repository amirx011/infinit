// infinit — advanced linear algebra: dense numeric decompositions and topics.
// SPDX-License-Identifier: Apache-2.0

#include "algebra/linear_algebra/internal.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numeric>
#include <string>
#include <utility>
#include <vector>

namespace ode {
namespace linalg_detail {

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

bool parseNumericMatrixText(const std::string& raw, DMat& A, std::string& code,
                            int maxN) {
    if (raw.size() > kMaxMatrixInput) {
        code = "linalg_too_large";
        return false;
    }
    SMat M;
    if (!parseMatrixText(raw, M, code, maxN)) return false;
    if (M.empty() || M.front().empty()) {
        code = "linalg_bad_matrix";
        return false;
    }
    A.assign(M.size(), DVec(M.front().size(), 0.0));
    for (size_t i = 0; i < M.size(); ++i) {
        for (size_t j = 0; j < M[i].size(); ++j) {
            if (hasSymbols(M[i][j])) {
                code = "linalg_numeric_required";
                return false;
            }
            bool ok = false;
            const double v = evalReal(M[i][j], {}, &ok);
            if (!ok || !std::isfinite(v)) {
                code = "linalg_numeric_required";
                return false;
            }
            A[i][j] = v;
        }
    }
    code.clear();
    return true;
}

bool parseNumericVectorText(const std::string& raw, DVec& v, std::string& code,
                            int maxN) {
    std::string s = trimText(raw);
    replaceAll(s, "\xE2\x88\x92", "-");
    replaceAll(s, "\xE2\x8B\x85", "*");
    replaceAll(s, "\xC2\xB7", "*");
    if (s.size() >= 2 &&
        ((s.front() == '[' && s.back() == ']') ||
         (s.front() == '(' && s.back() == ')'))) {
        int depth = 0;
        bool wraps = true;
        for (size_t i = 0; i < s.size(); ++i) {
            if (s[i] == '[' || s[i] == '(')
                ++depth;
            else if (s[i] == ']' || s[i] == ')') {
                --depth;
                if (depth == 0 && i + 1 != s.size()) {
                    wraps = false;
                    break;
                }
            }
        }
        if (wraps && depth == 0) s = trimText(s.substr(1, s.size() - 2));
    }

    std::vector<std::string> tokens;
    if (s.find(',') != std::string::npos || s.find(';') != std::string::npos ||
        s.find('\n') != std::string::npos ||
        s.find('\r') != std::string::npos) {
        std::string cur;
        int paren = 0, bracket = 0;
        for (char c : s) {
            if (c == '(')
                ++paren;
            else if (c == ')')
                --paren;
            else if (c == '[')
                ++bracket;
            else if (c == ']')
                --bracket;
            if (paren < 0 || bracket < 0) {
                code = "linalg_bad_rhs";
                return false;
            }
            if ((c == ',' || c == ';' || c == '\n' || c == '\r') &&
                paren == 0 && bracket == 0) {
                const std::string t = trimText(cur);
                if (!t.empty()) tokens.push_back(t);
                cur.clear();
            } else {
                cur.push_back(c);
            }
        }
        if (paren != 0 || bracket != 0) {
            code = "linalg_bad_rhs";
            return false;
        }
        const std::string t = trimText(cur);
        if (!t.empty()) tokens.push_back(t);
    } else {
        std::string cur;
        int paren = 0;
        for (char c : s) {
            if (c == '(')
                ++paren;
            else if (c == ')')
                --paren;
            if (paren < 0) {
                code = "linalg_bad_rhs";
                return false;
            }
            if (std::isspace(static_cast<unsigned char>(c)) && paren == 0) {
                if (!cur.empty()) {
                    tokens.push_back(cur);
                    cur.clear();
                }
            } else {
                cur.push_back(c);
            }
        }
        if (paren != 0) {
            code = "linalg_bad_rhs";
            return false;
        }
        if (!cur.empty()) tokens.push_back(cur);
    }

    v.clear();
    if (tokens.empty()) {
        code = "linalg_bad_rhs";
        return false;
    }
    if ((int)tokens.size() > maxN) {
        code = "linalg_too_large";
        return false;
    }
    v.reserve(tokens.size());
    for (const auto& tok : tokens) {
        if (!tok.empty() && tok.front() == '[') {
            code = "linalg_bad_rhs";
            return false;
        }
        Ex e;
        try {
            e = parseExpr(tok);
        } catch (...) {
            e = nullptr;
        }
        if (!e) {
            code = "linalg_bad_rhs";
            return false;
        }
        if (hasSymbols(e)) {
            code = "linalg_numeric_required";
            return false;
        }
        bool ok = false;
        const double x = evalReal(e, {}, &ok);
        if (!ok || !std::isfinite(x)) {
            code = "linalg_numeric_required";
            return false;
        }
        v.push_back(x);
    }
    code.clear();
    return true;
}

std::string numericMatrixText(const DMat& A, int digits) {
    if (A.empty()) return "[]";
    const size_t entries = A.size() * A.front().size();
    const size_t maxEntries = 400;
    std::string s = "[";
    size_t printed = 0;
    for (size_t i = 0; i < A.size(); ++i) {
        if (i) s += "; ";
        s += "[";
        for (size_t j = 0; j < A[i].size(); ++j) {
            if (printed >= maxEntries) {
                if (i + 1 == A.size() && j + 1 == A[i].size()) {
                    s += ", ...";
                } else {
                    s += " ...";
                }
                printed = entries;
                break;
            }
            if (j) s += ", ";
            s += numStr(A[i][j], digits);
            ++printed;
        }
        s += "]";
    }
    return s + "]";
}

std::string numericVectorText(const DVec& v, int digits,
                              size_t maxEntries) {
    std::string s = "(";
    const size_t n = std::min(v.size(), maxEntries);
    for (size_t i = 0; i < n; ++i) {
        if (i) s += ", ";
        s += numStr(v[i], digits);
    }
    if (v.size() > n) {
        if (n) s += ", ";
        s += "...";
    }
    s += ")";
    return s;
}

double denseMaxAbs(const DMat& A) {
    double m = 0.0;
    for (const auto& row : A)
        for (double v : row) m = std::max(m, std::fabs(v));
    return m;
}

double vectorNorm2(const DVec& v) {
    long double s = 0.0;
    for (double x : v) s += (long double)x * x;
    return std::sqrt((double)s);
}

bool denseSymmetric(const DMat& A, double tol) {
    if (A.empty() || A.size() != A.front().size()) return false;
    const double scale = denseMaxAbs(A);
    for (size_t i = 0; i < A.size(); ++i)
        for (size_t j = i + 1; j < A.size(); ++j)
            if (std::fabs(A[i][j] - A[j][i]) > tol * scale) return false;
    return true;
}

void fillApproxVector(Result& r, const std::string& name, const DVec& v) {
    r.functions.push_back(name + " = " + numericVectorText(v));
}

namespace {

DMat denseIdentity(int n) {
    DMat I(n, DVec(n, 0.0));
    for (int i = 0; i < n; ++i) I[i][i] = 1.0;
    return I;
}

DMat denseTranspose(const DMat& A) {
    if (A.empty()) return {};
    DMat T(A.front().size(), DVec(A.size(), 0.0));
    for (size_t i = 0; i < A.size(); ++i)
        for (size_t j = 0; j < A[i].size(); ++j) T[j][i] = A[i][j];
    return T;
}

DMat denseMultiply(const DMat& A, const DMat& B) {
    if (A.empty() || B.empty() || A.front().size() != B.size()) return {};
    const int m = (int)A.size(), k = (int)B.size(), n = (int)B.front().size();
    DMat C(m, DVec(n, 0.0));
    for (int i = 0; i < m; ++i)
        for (int t = 0; t < k; ++t) {
            const double a = A[i][t];
            if (a == 0.0) continue;
            for (int j = 0; j < n; ++j) C[i][j] += a * B[t][j];
        }
    return C;
}

DVec denseMultiplyVector(const DMat& A, const DVec& x) {
    DVec y(A.size(), 0.0);
    for (size_t i = 0; i < A.size(); ++i) {
        double s = 0.0;
        for (size_t j = 0; j < A[i].size() && j < x.size(); ++j)
            s += A[i][j] * x[j];
        y[i] = s;
    }
    return y;
}


double vectorResidualNorm(const DMat& A, const DVec& x, const DVec& b) {
    DVec y = denseMultiplyVector(A, x);
    DVec r(b.size(), 0.0);
    for (size_t i = 0; i < b.size(); ++i) r[i] = y[i] - b[i];
    return vectorNorm2(r);
}

bool denseClose(const DMat& A, const DMat& B, double tol) {
    if (A.size() != B.size()) return false;
    double scale = 0.0;
    for (const auto& row : A)
        for (double v : row) {
            if (!std::isfinite(v)) return false;
            scale = std::max(scale, std::fabs(v));
        }
    for (const auto& row : B)
        for (double v : row) {
            if (!std::isfinite(v)) return false;
            scale = std::max(scale, std::fabs(v));
        }
    const double ref = std::max(1e-300, scale);
    for (size_t i = 0; i < A.size(); ++i) {
        if (A[i].size() != B[i].size()) return false;
        for (size_t j = 0; j < A[i].size(); ++j)
            if (std::fabs(A[i][j] - B[i][j]) > tol * ref) return false;
    }
    return true;
}

// ---------------------------------------------------------------- dense LU
struct DenseLu {
    DMat L, U, P;
    std::vector<int> perm;
    bool singular = false;
};

DenseLu denseLuFactor(const DMat& A, double tol = 1e-14) {
    DenseLu out;
    const int n = (int)A.size();
    out.L = denseIdentity(n);
    out.U = A;
    out.P = denseIdentity(n);
    out.perm.resize(n);
    std::iota(out.perm.begin(), out.perm.end(), 0);
    const double scale = denseMaxAbs(A);
    for (int k = 0; k < n; ++k) {
        int pivot = k;
        double best = std::fabs(out.U[k][k]);
        for (int i = k + 1; i < n; ++i) {
            const double v = std::fabs(out.U[i][k]);
            if (v > best) {
                best = v;
                pivot = i;
            }
        }
        if (best <= tol * scale) {
            out.singular = true;
            continue;
        }
        if (pivot != k) {
            std::swap(out.U[pivot], out.U[k]);
            std::swap(out.P[pivot], out.P[k]);
            std::swap(out.perm[pivot], out.perm[k]);
            for (int j = 0; j < k; ++j) std::swap(out.L[pivot][j], out.L[k][j]);
        }
        for (int i = k + 1; i < n; ++i) {
            const double f = out.U[i][k] / out.U[k][k];
            out.L[i][k] = f;
            out.U[i][k] = 0.0;
            if (f == 0.0) continue;
            for (int j = k + 1; j < n; ++j) out.U[i][j] -= f * out.U[k][j];
        }
    }
    return out;
}

bool denseLuSolve(const DenseLu& lu, const DVec& b, DVec& x) {
    const int n = (int)lu.U.size();
    if ((int)b.size() != n || lu.singular) return false;
    DVec y(n, 0.0);
    for (int i = 0; i < n; ++i) {
        double s = b[lu.perm[i]];
        for (int j = 0; j < i; ++j) s -= lu.L[i][j] * y[j];
        if (!std::isfinite(s)) return false;
        y[i] = s;
    }
    x.assign(n, 0.0);
    for (int i = n - 1; i >= 0; --i) {
        if (std::fabs(lu.U[i][i]) < 1e-300) return false;
        double s = y[i];
        for (int j = i + 1; j < n; ++j) s -= lu.U[i][j] * x[j];
        if (!std::isfinite(s)) return false;
        x[i] = s / lu.U[i][i];
        if (!std::isfinite(x[i])) return false;
    }
    return true;
}

DMat denseInverse(const DMat& A, bool& ok) {
    ok = false;
    const int n = (int)A.size();
    DenseLu lu = denseLuFactor(A);
    if (lu.singular) return {};
    DMat inv(n, DVec(n, 0.0));
    for (int j = 0; j < n; ++j) {
        DVec e(n, 0.0), col;
        e[j] = 1.0;
        if (!denseLuSolve(lu, e, col)) return {};
        for (int i = 0; i < n; ++i) inv[i][j] = col[i];
    }
    ok = true;
    return inv;
}

// ---------------------------------------------------------------- dense QR
bool denseQrHouseholder(const DMat& A, DMat& Q, DMat& R) {
    if (A.empty() || A.front().empty()) return false;
    const int m = (int)A.size();
    const int n = (int)A.front().size();
    R = A;
    Q = denseIdentity(m);
    for (int k = 0; k < std::min(m, n); ++k) {
        double norm = 0.0;
        for (int i = k; i < m; ++i) norm += R[i][k] * R[i][k];
        norm = std::sqrt(norm);
        if (norm < 1e-300) continue;
        std::vector<double> v(m - k, 0.0);
        for (int i = k; i < m; ++i) v[i - k] = R[i][k];
        const double alpha = v[0] >= 0.0 ? -norm : norm;
        v[0] -= alpha;
        double vv = 0.0;
        for (double t : v) vv += t * t;
        if (vv < 1e-300) continue;
        // R <- (I - 2 v v^T / vv) R
        for (int j = k; j < n; ++j) {
            double d = 0.0;
            for (int i = k; i < m; ++i) d += v[i - k] * R[i][j];
            const double c = 2.0 * d / vv;
            for (int i = k; i < m; ++i) R[i][j] -= c * v[i - k];
        }
        for (int i = k + 1; i < m; ++i) R[i][k] = 0.0;
        // Q <- Q (I - 2 v v^T / vv)
        for (int i = 0; i < m; ++i) {
            double d = 0.0;
            for (int t = k; t < m; ++t) d += Q[i][t] * v[t - k];
            const double c = 2.0 * d / vv;
            for (int t = k; t < m; ++t) Q[i][t] -= c * v[t - k];
        }
    }
    return true;
}

bool denseQrReduced(const DMat& A, DMat& Q, DMat& R) {
    const int m = (int)A.size();
    const int n = (int)A.front().size();
    DMat Qf, Rf;
    if (!denseQrHouseholder(A, Qf, Rf)) return false;
    Q.assign(m, DVec(n, 0.0));
    for (int i = 0; i < m; ++i)
        for (int j = 0; j < n; ++j) Q[i][j] = Qf[i][j];
    R.assign(n, DVec(n, 0.0));
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j) R[i][j] = Rf[i][j];
    return true;
}

bool denseCholesky(const DMat& A, DMat& L) {
    const int n = (int)A.size();
    L.assign(n, DVec(n, 0.0));
    double maxDiag = 0.0;
    for (int i = 0; i < n; ++i) maxDiag = std::max(maxDiag, std::fabs(A[i][i]));
    for (int i = 0; i < n; ++i) {
        for (int j = 0; j <= i; ++j) {
            double s = A[i][j];
            for (int k = 0; k < j; ++k) s -= L[i][k] * L[j][k];
            if (i == j) {
                if (!std::isfinite(s) || !(s > 1e-14 * std::max(1e-300, maxDiag)))
                    return false;
                L[i][j] = std::sqrt(s);
            } else {
                if (L[j][j] <= 1e-300) return false;
                L[i][j] = s / L[j][j];
            }
        }
    }
    return true;
}

} // namespace

// ================================================================ dense numeric topics
Result linalgNumericSolve(const TopicRequest& req) {
    Result r;
    baseId(r, "linalg_numeric_solve", "x");
    DMat A;
    DVec b;
    std::string code;
    if (!parseNumericMatrixText(req.matrixText("matrix", "4, 1; 1, 3"),
                                A, code)) {
        failCode(r, code);
        return r;
    }
    if (A.size() != A.front().size()) {
        failCode(r, "linalg_not_square");
        return r;
    }
    if (!parseNumericVectorText(req.text("rhs", "1, 2"), b, code,
                                kNumericMax)) {
        failCode(r, code == "linalg_counter_invalid" ? "linalg_bad_rhs" : code);
        return r;
    }
    const int n = (int)A.size();
    if ((int)b.size() != n) {
        failCode(r, "linalg_dimension_mismatch");
        return r;
    }
    addStep(r, "step.title.write_the_matrix",
            Sym("A = " + numericMatrixText(A) + ",   b = " +
                numericVectorText(b)));
    const DenseLu lu = denseLuFactor(A);
    if (lu.singular) {
        failCode(r, "linalg_singular_matrix");
        return r;
    }
    addStep(r, "step.title.build_l_and_u",
            Sym("P A = L U,   L = " + numericMatrixText(lu.L) +
                ",   U = " + numericMatrixText(lu.U)));
    DVec x;
    if (!denseLuSolve(lu, b, x)) {
        failCode(r, "linalg_singular_matrix");
        return r;
    }
    const double residual = vectorResidualNorm(A, x, b);
    const double scale = std::max(1.0, vectorNorm2(b));
    addStep(r, "step.title.solve_the_linear_equation",
            Sym("x = " + numericVectorText(x)));
    addStep(r, "step.title.compute_the_residual",
            Sym("||A x - b|| = " + numStr(residual, 8)));
    addCheck(r, "check.linear_system_solution_satisfies_every_equation",
             residual <= 1e-8 * scale, "", "",
             "||A x - b|| = " + numStr(residual, 6));
    r.hasNumeric = true;
    r.numericValue = residual;
    r.solution = Sym("x = " + numericVectorText(x) +
                     ",   ||A x - b|| = " + numStr(residual, 6));
    fillApproxVector(r, "x", x);
    return r;
}

Result linalgNumericInverse(const TopicRequest& req) {
    Result r;
    baseId(r, "linalg_numeric_inverse", "A^{-1}");
    DMat A;
    std::string code;
    if (!parseNumericMatrixText(req.matrixText("matrix", "2, 1; 1, 1"),
                                A, code)) {
        failCode(r, code);
        return r;
    }
    if (A.size() != A.front().size()) {
        failCode(r, "linalg_not_square");
        return r;
    }
    addStep(r, "step.title.write_the_matrix", Sym("A = " + numericMatrixText(A)));
    bool ok = false;
    const DMat inv = denseInverse(A, ok);
    if (!ok) {
        failCode(r, "linalg_singular_matrix");
        return r;
    }
    addStep(r, "step.title.invert_the_matrix",
            Sym("A^{-1} = " + numericMatrixText(inv)));
    const DMat I = denseIdentity((int)A.size());
    const bool identityOk = denseClose(denseMultiply(A, inv), I, 1e-8);
    addCheck(r, "check.inverse_times_the_matrix_is_the_identity", identityOk,
             "", "", "A A^{-1} = I");
    r.solution = Sym("A^{-1} = " + numericMatrixText(inv));
    r.functions.push_back("A^{-1} = " + numericMatrixText(inv));
    return r;
}

Result linalgNumericLu(const TopicRequest& req) {
    Result r;
    baseId(r, "linalg_numeric_lu", "LU");
    DMat A;
    std::string code;
    if (!parseNumericMatrixText(req.matrixText("matrix", "4, 3; 6, 3"),
                                A, code)) {
        failCode(r, code);
        return r;
    }
    if (A.size() != A.front().size()) {
        failCode(r, "linalg_not_square");
        return r;
    }
    addStep(r, "step.title.write_the_matrix", Sym("A = " + numericMatrixText(A)));
    const DenseLu lu = denseLuFactor(A);
    addStep(r, "step.title.build_l_and_u",
            Sym("L = " + numericMatrixText(lu.L) + ",   U = " +
                numericMatrixText(lu.U) + ",   P = " +
                numericMatrixText(lu.P)));
    // Partial-pivot LU updates stop only at an exactly zero remaining pivot
    // column, so P A = L U still holds for a singular matrix; the certificate
    // is computed for both cases and the singular case also carries a warning.
    const DMat PA = denseMultiply(lu.P, A);
    const DMat LU = denseMultiply(lu.L, lu.U);
    const bool reconstructs = denseClose(PA, LU, 1e-8);
    addCheck(r, "check.lu_reconstructs_the_matrix", reconstructs, "", "",
             "P A = L U");
    if (lu.singular) r.warnings.push_back("warning.singular_matrix");
    r.solution = Sym("P A = L U,   L = " + numericMatrixText(lu.L) +
                     ",   U = " + numericMatrixText(lu.U));
    r.functions.push_back("L = " + numericMatrixText(lu.L));
    r.functions.push_back("U = " + numericMatrixText(lu.U));
    r.functions.push_back("P = " + numericMatrixText(lu.P));
    return r;
}

Result linalgNumericQr(const TopicRequest& req) {
    Result r;
    baseId(r, "linalg_numeric_qr", "QR");
    DMat A;
    std::string code;
    if (!parseNumericMatrixText(req.matrixText("matrix", "1, 1; 1, 0; 0, 1"),
                                A, code)) {
        failCode(r, code);
        return r;
    }
    const int m = (int)A.size(), n = (int)A.front().size();
    if (m < n) {
        failCode(r, "linalg_requires_tall_matrix");
        return r;
    }
    addStep(r, "step.title.write_the_matrix", Sym("A = " + numericMatrixText(A)));
    DMat Q, R;
    if (!denseQrReduced(A, Q, R)) {
        failCode(r, "linalg_unavailable");
        return r;
    }
    addStep(r, "step.title.build_q_and_r",
            Sym("Q = " + numericMatrixText(Q) + ",   R = " +
                numericMatrixText(R)));
    const bool reconstructs = denseClose(denseMultiply(Q, R), A, 1e-8);
    const DMat QtQ = denseMultiply(denseTranspose(Q), Q);
    const bool orthonormal = denseClose(QtQ, denseIdentity(n), 1e-8);
    addCheck(r, "check.qr_reconstructs_the_matrix", reconstructs, "", "",
             "Q R = A");
    addCheck(r, "check.q_has_orthonormal_columns", orthonormal, "", "",
             "Q^T Q = I");
    r.solution = Sym("Q = " + numericMatrixText(Q) + ",   R = " +
                     numericMatrixText(R));
    r.functions.push_back("Q = " + numericMatrixText(Q));
    r.functions.push_back("R = " + numericMatrixText(R));
    return r;
}

Result linalgNumericCholesky(const TopicRequest& req) {
    Result r;
    baseId(r, "linalg_numeric_cholesky", "L");
    DMat A;
    std::string code;
    if (!parseNumericMatrixText(req.matrixText("matrix", "4, 2; 2, 3"),
                                A, code)) {
        failCode(r, code);
        return r;
    }
    if (A.size() != A.front().size()) {
        failCode(r, "linalg_not_square");
        return r;
    }
    if (!denseSymmetric(A)) {
        failCode(r, "linalg_not_symmetric");
        return r;
    }
    addStep(r, "step.title.write_the_matrix", Sym("A = " + numericMatrixText(A)));
    DMat L;
    if (!denseCholesky(A, L)) {
        failCode(r, "linalg_not_positive_definite");
        return r;
    }
    addStep(r, "step.title.build_cholesky",
            Sym("A = L L^T,   L = " + numericMatrixText(L)));
    const DMat rebuilt = denseMultiply(L, denseTranspose(L));
    addCheck(r, "check.cholesky_reconstructs_the_matrix",
             denseClose(rebuilt, A, 1e-8), "", "", "L L^T = A");
    bool lower = true;
    for (size_t i = 0; i < L.size(); ++i)
        for (size_t j = i + 1; j < L[i].size(); ++j)
            if (std::fabs(L[i][j]) > 1e-14) lower = false;
    addCheck(r, "check.cholesky_is_lower_triangular", lower, "", "",
             "L is lower triangular");
    r.solution = Sym("L = " + numericMatrixText(L));
    r.functions.push_back("L = " + numericMatrixText(L));
    return r;
}

Result linalgNumericSvd(const TopicRequest& req) {
    Result r;
    baseId(r, "linalg_numeric_svd", "U");
    DMat A;
    std::string code;
    if (!parseNumericMatrixText(req.matrixText("matrix", "3, 0; 0, 2"),
                                A, code)) {
        failCode(r, code);
        return r;
    }
    addStep(r, "step.title.write_the_matrix", Sym("A = " + numericMatrixText(A)));
    const SvdData svd = computeSvd(A);
    std::string svText;
    for (size_t i = 0; i < svd.sv.size(); ++i) {
        if (i) svText += ",   ";
        svText += "sigma_" + std::to_string(i + 1) + " = " +
                  numStr(svd.sv[i], 8);
    }
    addStep(r, "step.title.compute_the_singular_values", Sym(svText),
            "step.note.the_singular_values_are_the_square_roots_of_the_eigenvalues_of_a_t_a");
    addStep(r, "step.title.build_u_and_v",
            Sym("A = U Sigma V^T,   U = " + numericMatrixText(svd.U) +
                ",   V = " + numericMatrixText(svd.V)));
    const DMat rebuilt =
        denseMultiply(denseMultiply(svd.U, svd.S), denseTranspose(svd.V));
    addCheck(r, "check.svd_reconstructs_the_matrix",
             denseClose(rebuilt, A, 1e-7), "", "", "U Sigma V^T = A");
    // Pseudoinverse via the nonzero singular directions.
    const int m = (int)A.size(), n = (int)A.front().size();
    DMat pinv(n, DVec(m, 0.0));
    for (size_t k = 0; k < svd.sv.size(); ++k) {
        if (svd.sv[k] <= 0.0) continue;
        const double inv = 1.0 / svd.sv[k];
        for (int i = 0; i < n; ++i)
            for (int j = 0; j < m; ++j)
                pinv[i][j] += svd.V[i][k] * inv * svd.U[j][k];
    }
    addStep(r, "step.title.compute_the_pseudoinverse",
            Sym("A^+ = " + numericMatrixText(pinv)),
            "step.note.the_pseudoinverse_inverts_only_the_nonzero_singular_directions");
    const DMat penrose = denseMultiply(denseMultiply(A, pinv), A);
    addCheck(r, "check.pseudoinverse_satisfies_the_penrose_identity",
             denseClose(penrose, A, 1e-6), "", "", "A A^+ A = A");
    const double smax = svd.sv.empty() ? 0.0 : svd.sv.front();
    const double smin = svd.sv.empty() ? 0.0 : svd.sv.back();
    const double cond = smin > 0.0 ? smax / smin : std::numeric_limits<double>::infinity();
    addStep(r, "step.title.compute_the_condition_number",
            Sym("cond_2(A) = " +
                (std::isfinite(cond) ? numStr(cond, 8) : "infinity")),
            "step.note.the_condition_number_measures_error_amplification");
    r.solution = Sym("sigma = " + svText + ",   rank = " +
                     std::to_string(svd.rank));
    r.functions.push_back("U = " + numericMatrixText(svd.U));
    r.functions.push_back("S = " + numericMatrixText(svd.S));
    r.functions.push_back("V = " + numericMatrixText(svd.V));
    r.functions.push_back("A^+ = " + numericMatrixText(pinv));
    r.functions.push_back("singular_values = " + vectorText([&] {
        std::vector<Ex> v;
        for (double s : svd.sv) v.push_back(approxEx(s));
        return v;
    }()));
    return r;
}

Result linalgNumericLeastSquares(const TopicRequest& req) {
    Result r;
    baseId(r, "linalg_numeric_least_squares", "x");
    DMat A;
    DVec b;
    std::string code;
    if (!parseNumericMatrixText(req.matrixText("matrix", "1, 0; 0, 1; 1, 1"),
                                A, code)) {
        failCode(r, code);
        return r;
    }
    if (!parseNumericVectorText(req.text("rhs", "1, 2, 3"), b, code,
                                kNumericMax)) {
        failCode(r, code == "linalg_counter_invalid" ? "linalg_bad_rhs" : code);
        return r;
    }
    const int m = (int)A.size(), n = (int)A.front().size();
    if (m < n) {
        failCode(r, "linalg_requires_tall_matrix");
        return r;
    }
    if ((int)b.size() != m) {
        failCode(r, "linalg_dimension_mismatch");
        return r;
    }
    addStep(r, "step.title.write_the_matrix",
            Sym("A = " + numericMatrixText(A) + ",   b = " +
                numericVectorText(b)));
    DMat Q, R;
    if (!denseQrReduced(A, Q, R)) {
        failCode(r, "linalg_unavailable");
        return r;
    }
    // Solve R x = Q^T b by back substitution.
    DVec qtb(n, 0.0);
    for (int j = 0; j < n; ++j) {
        for (int i = 0; i < m; ++i) qtb[j] += Q[i][j] * b[i];
    }
    DVec x(n, 0.0);
    bool fullRank = true;
    for (int i = n - 1; i >= 0; --i) {
        double s = qtb[i];
        for (int j = i + 1; j < n; ++j) s -= R[i][j] * x[j];
        if (std::fabs(R[i][i]) <
            1e-12 * std::max(1e-300, denseMaxAbs(A))) {
            fullRank = false;
            break;
        }
        x[i] = s / R[i][i];
    }
    if (!fullRank) {
        failCode(r, "linalg_not_full_column_rank");
        return r;
    }
    DVec ax = denseMultiplyVector(A, x);
    DVec residual(m, 0.0);
    for (int i = 0; i < m; ++i) residual[i] = b[i] - ax[i];
    DVec atr(n, 0.0);
    for (int j = 0; j < n; ++j)
        for (int i = 0; i < m; ++i) atr[j] += A[i][j] * residual[i];
    const double normalResidual = vectorNorm2(atr);
    long double frob2 = 0.0;
    for (const auto& row : A)
        for (double v : row) frob2 += (long double)v * v;
    const double aFrob = (double)std::sqrt(frob2);
    const double bNorm = vectorNorm2(b);
    const double xNorm = vectorNorm2(x);
    const double scale =
        std::max(1e-300, aFrob * (bNorm + aFrob * xNorm));
    addStep(r, "step.title.solve_the_normal_equations",
            Sym("x = " + numericVectorText(x)));
    addStep(r, "step.title.compute_the_residual",
            Sym("b - A x = " + numericVectorText(residual)));
    addCheck(r, "check.normal_equations_hold",
             normalResidual <= 1e-7 * scale, "", "",
             "A^T (b - A x) = 0");
    addCheck(r, "check.residual_is_orthogonal_to_the_columns",
             normalResidual <= 1e-7 * scale, "", "", "||A^T r|| = " +
             numStr(normalResidual, 6));
    r.solution = Sym("x = " + numericVectorText(x) +
                     ",   ||b - A x|| = " + numStr(vectorNorm2(residual), 6));
    fillApproxVector(r, "x", x);
    return r;
}

Result linalgNumericNorm(const TopicRequest& req) {
    Result r;
    baseId(r, "linalg_numeric_norm", "||A||");
    DMat A;
    std::string code;
    if (!parseNumericMatrixText(req.matrixText("matrix", "1, -2; 3, 4"),
                                A, code)) {
        failCode(r, code);
        return r;
    }
    addStep(r, "step.title.write_the_matrix", Sym("A = " + numericMatrixText(A)));
    const int m = (int)A.size(), n = (int)A.front().size();
    double n1 = 0.0, ninf = 0.0, nfro = 0.0;
    if (m == 1 || n == 1) {
        // A row or column vector uses the vector norms: ||x||_1 is the sum
        // of the magnitudes and ||x||_inf is the largest magnitude.
        for (int i = 0; i < m; ++i)
            for (int j = 0; j < n; ++j) {
                const double a = std::fabs(A[i][j]);
                n1 += a;
                ninf = std::max(ninf, a);
                nfro += A[i][j] * A[i][j];
            }
        nfro = std::sqrt(nfro);
    } else {
        for (int j = 0; j < n; ++j) {
            double s = 0.0;
            for (int i = 0; i < m; ++i) s += std::fabs(A[i][j]);
            n1 = std::max(n1, s);
        }
        for (int i = 0; i < m; ++i) {
            double s = 0.0;
            for (int j = 0; j < n; ++j) {
                s += std::fabs(A[i][j]);
                nfro += A[i][j] * A[i][j];
            }
            ninf = std::max(ninf, s);
        }
        nfro = std::sqrt(nfro);
    }
    const SvdData svd = computeSvd(A);
    const double n2 = svd.sv.empty() ? 0.0 : svd.sv.front();
    const double smin = svd.sv.empty() ? 0.0 : svd.sv.back();
    const double cond = smin > 0.0 ? n2 / smin : std::numeric_limits<double>::infinity();
    addStep(r, "step.title.compute_the_norms",
            Sym("||A||_1 = " + numStr(n1, 8) + ",   ||A||_inf = " +
                numStr(ninf, 8) + ",   ||A||_F = " + numStr(nfro, 8) +
                ",   ||A||_2 = " + numStr(n2, 8)),
            "step.note.the_one_and_infinity_norms_are_maximum_column_and_row_sums");
    addStep(r, "step.title.compute_the_condition_number",
            Sym("cond_2(A) = " + (std::isfinite(cond) ? numStr(cond, 8) : "infinity")),
            "step.note.the_condition_number_measures_error_amplification");
    addCheck(r, "check.norm_two_is_at_most_the_geometric_mean",
             n2 <= std::sqrt(n1 * ninf) * (1.0 + 1e-9), "", "",
             "||A||_2 <= sqrt(||A||_1 ||A||_inf)");
    r.solution = Sym("||A||_1 = " + numStr(n1, 8) + ",   ||A||_inf = " +
                     numStr(ninf, 8) + ",   ||A||_F = " + numStr(nfro, 8) +
                     ",   ||A||_2 = " + numStr(n2, 8) +
                     ",   cond_2 = " +
                     (std::isfinite(cond) ? numStr(cond, 8) : "infinity"));
    r.functions.push_back("norm_1 = " + numStr(n1, 8));
    r.functions.push_back("norm_inf = " + numStr(ninf, 8));
    r.functions.push_back("norm_F = " + numStr(nfro, 8));
    r.functions.push_back("norm_2 = " + numStr(n2, 8));
    r.functions.push_back("cond_2 = " +
                          (std::isfinite(cond) ? numStr(cond, 8) : "infinity"));
    return r;
}

} // namespace linalg_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
