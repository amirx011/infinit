// infinit — linear algebra: matrix arithmetic, dense numerical methods and
// sparse iterative solvers.
//
// The exact workbenches in this file use only rational/expression arithmetic;
// doubles appear solely in the clearly named numeric topics, where every answer
// is certified by a residual or reconstruction check before it is reported.
// SPDX-License-Identifier: Apache-2.0

#include "algebra/linear_algebra/internal.hpp"
#include "algebra/linear_algebra/advanced_linear.hpp"

#include <cmath>
#include <complex>
#include <cstdint>
#include <limits>
#include <map>
#include <numeric>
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

constexpr int kExactMax = 8;
constexpr int kNumericMax = 200;
constexpr int kSparseMaxN = 20000;
constexpr size_t kSparseMaxNnz = 400000;
constexpr size_t kMaxMatrixInput = 2'000'000;

using DMat = std::vector<std::vector<double>>;
using DVec = std::vector<double>;
using CMatD = std::vector<std::vector<std::complex<double>>>;
using CVec = std::vector<std::complex<double>>;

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

bool parseNumericMatrixText(const std::string& raw, DMat& A, std::string& code,
                            int maxN = kNumericMax) {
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

std::string numericMatrixText(const DMat& A, int digits = 6) {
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

std::string numericVectorText(const DVec& v, int digits = 6,
                              size_t maxEntries = 40) {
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

bool denseSymmetric(const DMat& A, double tol = 1e-12) {
    if (A.empty() || A.size() != A.front().size()) return false;
    const double scale = denseMaxAbs(A);
    for (size_t i = 0; i < A.size(); ++i)
        for (size_t j = i + 1; j < A.size(); ++j)
            if (std::fabs(A[i][j] - A[j][i]) > tol * scale) return false;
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

// ---------------------------------------------------------------- complex eigen
CMatD toComplex(const DMat& A) {
    CMatD C(A.size(), CVec(A[0].size(), 0.0));
    for (size_t i = 0; i < A.size(); ++i)
        for (size_t j = 0; j < A[i].size(); ++j)
            C[i][j] = std::complex<double>(A[i][j], 0.0);
    return C;
}

void complexHessenberg(CMatD& H) {
    const int n = (int)H.size();
    for (int k = 0; k + 2 < n; ++k) {
        double norm = 0.0;
        for (int i = k + 1; i < n; ++i) norm += std::norm(H[i][k]);
        norm = std::sqrt(norm);
        if (norm < 1e-300) continue;
        const std::complex<double> x0 = H[k + 1][k];
        const std::complex<double> phase =
            std::abs(x0) > 1e-300 ? x0 / std::abs(x0) : std::complex<double>(1.0, 0.0);
        const std::complex<double> alpha = -phase * norm;
        CVec v(n - k - 1, 0.0);
        v[0] = x0 - alpha;
        for (int i = k + 2; i < n; ++i) v[i - k - 1] = H[i][k];
        double vv = 0.0;
        for (const auto& z : v) vv += std::norm(z);
        if (vv < 1e-300) continue;
        for (int j = 0; j < n; ++j) {
            std::complex<double> dot = 0.0;
            for (int i = 0; i < (int)v.size(); ++i)
                dot += std::conj(v[i]) * H[k + 1 + i][j];
            const std::complex<double> c = 2.0 * dot / vv;
            for (int i = 0; i < (int)v.size(); ++i)
                H[k + 1 + i][j] -= v[i] * c;
        }
        for (int i = 0; i < n; ++i) {
            std::complex<double> dot = 0.0;
            for (int j = 0; j < (int)v.size(); ++j)
                dot += H[i][k + 1 + j] * v[j];
            const std::complex<double> c = 2.0 * dot / vv;
            for (int j = 0; j < (int)v.size(); ++j)
                H[i][k + 1 + j] -= c * std::conj(v[j]);
        }
    }
}

bool complexEigenvalues(const DMat& A, CVec& values) {
    const int n = (int)A.size();
    if (n == 0) return false;
    const double matScale = denseMaxAbs(A);
    if (!std::isfinite(matScale)) return false;
    if (matScale == 0.0) {
        values.assign(n, std::complex<double>(0.0, 0.0));
        return true;
    }
    const double eps = std::numeric_limits<double>::epsilon();
    CMatD H = toComplex(A);
    complexHessenberg(H);
    values.clear();
    int hi = n - 1;
    int iter = 0;
    const int maxIter = 200 * n + 1000;
    while (hi >= 0 && iter < maxIter) {
        if (hi == 0) {
            values.push_back(H[0][0]);
            hi = -1;
            break;
        }
        int lo = hi;
        while (lo > 0) {
            const double scale =
                std::abs(H[lo - 1][lo - 1]) + std::abs(H[lo][lo]);
            const double ref = scale > 0.0 ? scale : matScale;
            if (std::abs(H[lo][lo - 1]) <= 10.0 * eps * ref) {
                H[lo][lo - 1] = 0.0;
                break;
            }
            --lo;
        }
        if (lo == hi) {
            values.push_back(H[hi][hi]);
            --hi;
            iter = 0;
            continue;
        }
        std::complex<double> mu;
        if (iter > 0 && iter % 10 == 0) {
            const double s =
                std::abs(H[hi][hi - 1]) +
                (hi - 1 > lo ? std::abs(H[hi - 1][hi - 2]) : 0.0);
            mu = std::complex<double>(0.75 * s, 0.4375 * s);
        } else {
            const std::complex<double> a = H[hi - 1][hi - 1];
            const std::complex<double> b = H[hi - 1][hi];
            const std::complex<double> c = H[hi][hi - 1];
            const std::complex<double> d = H[hi][hi];
            const std::complex<double> tr = a + d;
            const std::complex<double> disc =
                std::sqrt(tr * tr - 4.0 * (a * d - b * c));
            const std::complex<double> l1 = 0.5 * (tr + disc);
            const std::complex<double> l2 = 0.5 * (tr - disc);
            mu = (std::abs(l1 - d) <= std::abs(l2 - d)) ? l1 : l2;
        }
        if (!std::isfinite(mu.real()) || !std::isfinite(mu.imag()))
            return false;
        for (int i = lo; i <= hi; ++i) H[i][i] -= mu;
        struct Rot {
            int i;
            double c;
            std::complex<double> s;
        };
        std::vector<Rot> rots;
        for (int i = lo + 1; i <= hi; ++i) {
            const std::complex<double> p = H[i - 1][i - 1];
            const std::complex<double> q = H[i][i - 1];
            const double r = std::hypot(std::abs(p), std::abs(q));
            double cc = 1.0;
            std::complex<double> ss = 0.0;
            if (r < 1e-300) {
                cc = 1.0;
                ss = 0.0;
            } else if (std::abs(p) < 1e-300) {
                cc = 0.0;
                ss = std::conj(q) / std::abs(q);
            } else {
                cc = std::abs(p) / r;
                ss = (p / std::abs(p)) * std::conj(q) / r;
            }
            for (int j = 0; j < n; ++j) {
                const std::complex<double> x = H[i - 1][j];
                const std::complex<double> y = H[i][j];
                H[i - 1][j] = cc * x + ss * y;
                H[i][j] = -std::conj(ss) * x + cc * y;
            }
            rots.push_back({i, cc, ss});
        }
        // R Q with Q = G_1^H ... G_m^H: apply the right factors in order.
        for (const auto& rot : rots) {
            const int i = rot.i;
            for (int r = 0; r < n; ++r) {
                const std::complex<double> x = H[r][i - 1];
                const std::complex<double> y = H[r][i];
                H[r][i - 1] = rot.c * x + std::conj(rot.s) * y;
                H[r][i] = -rot.s * x + rot.c * y;
            }
        }
        for (int i = lo; i <= hi; ++i) H[i][i] += mu;
        ++iter;
        const double ref = std::max(
            matScale * 1e-12,
            std::abs(H[hi][hi]) + std::abs(H[hi - 1][hi - 1]));
        if (iter > 30 && std::abs(H[hi][hi - 1]) <= 1e-12 * ref) {
            H[hi][hi - 1] = 0.0;
        }
        if (!std::isfinite(H[hi][hi].real()) ||
            !std::isfinite(H[hi][hi].imag()))
            return false;
    }
    if (hi >= 0) return false;
    if ((int)values.size() != n) return false;
    const double sortTol = 1e-10 * matScale;
    std::sort(values.begin(), values.end(), [sortTol](const auto& a,
                                                      const auto& b) {
        if (std::fabs(a.real() - b.real()) > sortTol)
            return a.real() < b.real();
        return a.imag() < b.imag();
    });
    return true;
}

CVec complexEigenvector(const DMat& A, std::complex<double> lambda) {
    const int n = (int)A.size();
    CMatD B = toComplex(A);
    for (int i = 0; i < n; ++i) B[i][i] -= lambda;
    const double tol = 1e-9 * std::max(1e-300, denseMaxAbs(A));
    std::vector<int> pivots;
    CMatD R;
    const int rank = complexRref(B, tol, pivots, R);
    for (int freeCol = 0; freeCol < n; ++freeCol) {
        if (std::find(pivots.begin(), pivots.end(), freeCol) != pivots.end()) continue;
        CVec v(n, 0.0);
        v[freeCol] = 1.0;
        for (int i = 0; i < rank; ++i) v[pivots[i]] = -R[i][freeCol];
        double norm = 0.0;
        for (const auto& z : v) norm += std::norm(z);
        norm = std::sqrt(norm);
        if (norm > 1e-12) {
            for (auto& z : v) z /= norm;
            return v;
        }
    }
    return {};
}

bool complexAvMinusLambdaVSmall(const DMat& A, const CVec& v,
                                std::complex<double> lambda) {
    const int n = (int)A.size();
    if ((int)v.size() != n) return false;
    double scale = std::max(1e-300, denseMaxAbs(A));
    double vnorm = 0.0;
    for (const auto& z : v) vnorm += std::norm(z);
    vnorm = std::sqrt(vnorm);
    if (vnorm < 1e-13) return false;
    double residual = 0.0;
    for (int i = 0; i < n; ++i) {
        std::complex<double> s = -lambda * v[i];
        for (int j = 0; j < n; ++j) s += A[i][j] * v[j];
        residual += std::norm(s);
    }
    residual = std::sqrt(residual);
    return residual <= 1e-6 * scale * vnorm;
}

// ---------------------------------------------------------------- sparse
struct SparseMatrix {
    int n = 0;
    std::vector<int> rowPtr;
    std::vector<int> col;
    std::vector<double> val;
    size_t nnz() const { return val.size(); }
};

DVec sparseMultiply(const SparseMatrix& A, const DVec& x) {
    DVec y(A.n, 0.0);
    for (int i = 0; i < A.n; ++i) {
        double s = 0.0;
        for (int k = A.rowPtr[i]; k < A.rowPtr[i + 1]; ++k)
            s += A.val[k] * x[A.col[k]];
        y[i] = s;
    }
    return y;
}

double sparseResidual(const SparseMatrix& A, const DVec& x, const DVec& b) {
    DVec y = sparseMultiply(A, x);
    DVec r(A.n, 0.0);
    for (int i = 0; i < A.n; ++i) r[i] = y[i] - b[i];
    return vectorNorm2(r);
}

std::string lowerAscii(std::string s) {
    for (char& c : s) c = (char)std::tolower(static_cast<unsigned char>(c));
    return s;
}

bool parseSparseMatrix(const std::string& raw, SparseMatrix& A,
                       std::string& code, bool& hadHeader) {
    hadHeader = false;
    A = SparseMatrix();
    if (raw.size() > kMaxMatrixInput) {
        code = "linalg_too_large";
        return false;
    }
    std::string s = raw;
    replaceAll(s, "\r\n", "\n");
    replaceAll(s, "\xE2\x88\x92", "-");
    // A triple list can be typed on one line with semicolons between entries;
    // MatrixMarket files keep their own line structure.
    if (s.find("%%MatrixMarket") == std::string::npos) {
        for (char& c : s)
            if (c == ';') c = '\n';
    }
    std::vector<std::string> lines;
    {
        std::string cur;
        for (char c : s) {
            if (c == '\n') {
                lines.push_back(cur);
                cur.clear();
            } else {
                cur.push_back(c);
            }
        }
        lines.push_back(cur);
    }
    std::vector<std::string> data;
    bool matrixMarket = raw.find("%%MatrixMarket") != std::string::npos;
    int mmRows = -1, mmCols = -1;
    size_t mmNnz = 0;
    bool expectMmHeader = matrixMarket;
    enum class MmSymmetry { General, Symmetric, SkewSymmetric, Hermitian };
    MmSymmetry mmSym = MmSymmetry::General;
    bool mmPattern = false;
    for (const auto& rawLine : lines) {
        std::string line = trimText(rawLine);
        if (line.empty()) continue;
        if (line.rfind("%%MatrixMarket", 0) == 0) {
            std::istringstream hdr(line);
            std::string banner, obj, fmt, field, sym;
            if (hdr >> banner >> obj >> fmt >> field >> sym) {
                const std::string lowerField = lowerAscii(field);
                const std::string lowerSym = lowerAscii(sym);
                mmPattern = (lowerField == "pattern");
                if (lowerField == "complex") {
                    code = "linalg_numeric_required";
                    return false;
                }
                if (lowerSym == "symmetric")
                    mmSym = MmSymmetry::Symmetric;
                else if (lowerSym == "skew-symmetric")
                    mmSym = MmSymmetry::SkewSymmetric;
                else if (lowerSym == "hermitian")
                    mmSym = MmSymmetry::Hermitian;
            }
            continue;
        }
        if (line[0] == '%' || line[0] == '#') continue;
        if (expectMmHeader) {
            std::istringstream in(line);
            if (!(in >> mmRows >> mmCols >> mmNnz)) {
                code = "linalg_bad_matrix";
                return false;
            }
            expectMmHeader = false;
            continue;
        }
        data.push_back(line);
    }
    if (matrixMarket) {
        if (mmRows <= 0 || mmCols <= 0) {
            code = "linalg_bad_matrix";
            return false;
        }
        if (mmRows != mmCols) {
            code = "linalg_not_square";
            return false;
        }
        if (mmRows > kSparseMaxN || mmNnz > kSparseMaxNnz) {
            code = "linalg_too_large";
            return false;
        }
        hadHeader = true;
        A.n = mmRows;
    } else if (!data.empty()) {
        // Optional plain header: "n n nnz".
        std::istringstream in(data[0]);
        long long a = 0, b = 0, c = 0;
        if ((in >> a >> b >> c) && a > 0 && a == b &&
            c == (long long)data.size() - 1) {
            if (a > kSparseMaxN || c > (long long)kSparseMaxNnz) {
                code = "linalg_too_large";
                return false;
            }
            hadHeader = true;
            A.n = (int)a;
            data.erase(data.begin());
        }
    }
    struct Triplet {
        int i, j;
        double v;
    };
    std::vector<Triplet> trip;
    trip.reserve(data.size());
    int inferred = A.n;
    int lineNo = 0;
    for (const auto& line : data) {
        ++lineNo;
        std::string norm = line;
        for (char& c : norm)
            if (c == ',' || c == ';' || c == '\t') c = ' ';
        std::istringstream in(norm);
        long long i = 0, j = 0;
        bool parsed = (bool)(in >> i >> j);
        if (parsed && !mmPattern) {
            std::string valTok;
            if (!(in >> valTok)) {
                code = "linalg_bad_matrix";
                return false;
            }
            Ex e;
            try {
                e = parseExpr(valTok);
            } catch (...) {
                e = nullptr;
            }
            if (!e || hasSymbols(e)) {
                code = hasSymbols(e ? e : Num(0)) ? "linalg_numeric_required"
                                                   : "linalg_entry_invalid";
                return false;
            }
            bool ok = false;
            const double v = evalReal(e, {}, &ok);
            if (!ok || !std::isfinite(v)) {
                code = "linalg_numeric_required";
                return false;
            }
            if (i < 1 || j < 1 || i > kSparseMaxN || j > kSparseMaxN) {
                code = "linalg_too_large";
                return false;
            }
            if (A.n == 0) inferred = std::max(inferred, (int)std::max(i, j));
            trip.push_back({(int)i - 1, (int)j - 1, v});
            if (mmSym != MmSymmetry::General && i != j) {
                const double mirrored =
                    (mmSym == MmSymmetry::SkewSymmetric) ? -v : v;
                trip.push_back({(int)j - 1, (int)i - 1, mirrored});
            }
        } else if (parsed && mmPattern) {
            if (i < 1 || j < 1 || i > kSparseMaxN || j > kSparseMaxN) {
                code = "linalg_too_large";
                return false;
            }
            if (A.n == 0) inferred = std::max(inferred, (int)std::max(i, j));
            trip.push_back({(int)i - 1, (int)j - 1, 1.0});
            if (mmSym != MmSymmetry::General && i != j) {
                const double mirrored =
                    (mmSym == MmSymmetry::SkewSymmetric) ? -1.0 : 1.0;
                trip.push_back({(int)j - 1, (int)i - 1, mirrored});
            }
        } else {
            code = "linalg_bad_matrix";
            return false;
        }
        if (trip.size() > kSparseMaxNnz) {
            code = "linalg_too_large";
            return false;
        }
    }
    if (A.n == 0) A.n = inferred;
    if (A.n <= 0 || A.n > kSparseMaxN || trip.empty()) {
        code = trip.empty() ? "linalg_bad_matrix" : "linalg_too_large";
        return false;
    }
    if (!hadHeader) {
        // Ensure every row/column of the announced square size exists; the
        // inferred size is the largest index and missing rows stay empty.
    }
    // Merge duplicates and sort by row then column.
    std::vector<std::vector<std::pair<int, double>>> rows(A.n);
    for (const auto& t : trip) {
        if (t.i < 0 || t.j < 0 || t.i >= A.n || t.j >= A.n) {
            code = "linalg_bad_matrix";
            return false;
        }
        rows[t.i].push_back({t.j, t.v});
    }
    A.rowPtr.assign(A.n + 1, 0);
    for (int i = 0; i < A.n; ++i) {
        auto& r = rows[i];
        std::sort(r.begin(), r.end(),
                  [](const auto& a, const auto& b) { return a.first < b.first; });
        for (size_t k = 0; k < r.size();) {
            size_t m = k;
            double sum = 0.0;
            while (m < r.size() && r[m].first == r[k].first) {
                sum += r[m].second;
                ++m;
            }
            if (std::fabs(sum) > 0.0) {
                A.col.push_back(r[k].first);
                A.val.push_back(sum);
            }
            k = m;
        }
        A.rowPtr[i + 1] = (int)A.col.size();
    }
    if (A.nnz() > kSparseMaxNnz) {
        code = "linalg_too_large";
        return false;
    }
    code.clear();
    return true;
}

// ---------------------------------------------------------------- preconditioners
int sparseEntryIndex(const SparseMatrix& A, int row, int col) {
    int lo = A.rowPtr[row], hi = A.rowPtr[row + 1] - 1;
    while (lo <= hi) {
        const int mid = (lo + hi) / 2;
        const int c = A.col[mid];
        if (c == col) return mid;
        if (c < col) lo = mid + 1;
        else hi = mid - 1;
    }
    return -1;
}

struct SparsePrecond {
    enum class Kind { None, IC0, ILU0 };
    Kind kind = Kind::None;
    int n = 0;
    SparseMatrix L;          // IC(0): lower triangular factor incl. diagonal
    SparseMatrix Lt;         // IC(0): transpose of L for the back solve
    SparseMatrix W;          // ILU(0): combined L (unit) and U pattern/values
    std::vector<int> diag;   // IC(0): position of L[i][i] in L.val; ILU(0): U[i][i] in W.val
    std::vector<double> diagVal;  // IC(0): L[i][i]

    bool apply(const DVec& r, DVec& z) const {
        if (kind == Kind::None) {
            z = r;
            return true;
        }
        if (n <= 0 || (int)r.size() != n) return false;
        z.assign(n, 0.0);
        if (kind == Kind::IC0) {
            DVec y(n, 0.0);
            for (int i = 0; i < n; ++i) {
                double s = r[i];
                for (int k = L.rowPtr[i]; k < L.rowPtr[i + 1]; ++k) {
                    const int j = L.col[k];
                    if (j >= i) break;
                    s -= L.val[k] * y[j];
                }
                const double d = diagVal[i];
                if (!(std::fabs(d) > 1e-300) || !std::isfinite(d)) return false;
                y[i] = s / d;
            }
            for (int i = n - 1; i >= 0; --i) {
                double s = y[i];
                for (int k = Lt.rowPtr[i]; k < Lt.rowPtr[i + 1]; ++k) {
                    const int j = Lt.col[k];
                    if (j <= i) continue;
                    s -= Lt.val[k] * z[j];
                }
                const double d = diagVal[i];
                z[i] = s / d;
            }
            return true;
        }
        // ILU(0): forward solve with the unit lower factor, backward with U.
        DVec y(n, 0.0);
        for (int i = 0; i < n; ++i) {
            double s = r[i];
            for (int k = W.rowPtr[i]; k < W.rowPtr[i + 1]; ++k) {
                const int j = W.col[k];
                if (j >= i) break;
                s -= W.val[k] * y[j];
            }
            y[i] = s;
        }
        for (int i = n - 1; i >= 0; --i) {
            double s = y[i];
            for (int k = W.rowPtr[i]; k < W.rowPtr[i + 1]; ++k) {
                const int j = W.col[k];
                if (j <= i) continue;
                s -= W.val[k] * z[j];
            }
            const double d = W.val[diag[i]];
            if (!(std::fabs(d) > 1e-300) || !std::isfinite(d)) return false;
            z[i] = s / d;
        }
        return true;
    }
};

bool buildIC0(const SparseMatrix& A, SparsePrecond& P, std::string& code) {
    const int n = A.n;
    if (n <= 0) {
        code = "linalg_bad_matrix";
        return false;
    }
    double scaleA = 0.0;
    for (double v : A.val) scaleA = std::max(scaleA, std::fabs(v));
    scaleA = std::max(scaleA, 1e-300);
    const double symTol = 256.0 * std::numeric_limits<double>::epsilon() *
                          scaleA * std::max(1, n);
    for (int i = 0; i < n; ++i) {
        for (int k = A.rowPtr[i]; k < A.rowPtr[i + 1]; ++k) {
            const int j = A.col[k];
            const int mirror = sparseEntryIndex(A, j, i);
            const double other = mirror >= 0 ? A.val[mirror] : 0.0;
            if (std::fabs(A.val[k] - other) > symTol) {
                code = "linalg_not_symmetric";
                return false;
            }
        }
    }
    SparseMatrix L;
    L.n = n;
    L.rowPtr.assign(n + 1, 0);
    P.diag.assign(n, -1);
    P.diagVal.assign(n, 0.0);
    for (int i = 0; i < n; ++i) {
        for (int k = A.rowPtr[i]; k < A.rowPtr[i + 1]; ++k) {
            if (A.col[k] <= i) {
                L.col.push_back(A.col[k]);
                L.val.push_back(A.val[k]);
            }
        }
        L.rowPtr[i + 1] = (int)L.col.size();
        const int first = L.rowPtr[i];
        const int last = L.rowPtr[i + 1] - 1;
        if (last < first || L.col[last] != i) {
            code = "linalg_singular_matrix";
            return false;
        }
        P.diag[i] = last;
    }
    const double pivotTol = 128.0 * std::numeric_limits<double>::epsilon() *
                            scaleA * std::max(1, n);
    for (int i = 0; i < n; ++i) {
        const int diagPos = P.diag[i];
        for (int idx = L.rowPtr[i]; idx < diagPos; ++idx) {
            const int kcol = L.col[idx];
            const int kDiag = P.diag[kcol];
            double sum = L.val[idx];
            int a = L.rowPtr[i];
            int b = L.rowPtr[kcol];
            while (a < idx && b < kDiag) {
                const int ca = L.col[a], cb = L.col[b];
                if (ca < cb) ++a;
                else if (cb < ca) ++b;
                else {
                    sum -= L.val[a] * L.val[b];
                    ++a;
                    ++b;
                }
            }
            const double dk = P.diagVal[kcol];
            if (!(std::fabs(dk) > 1e-300) || !std::isfinite(dk)) {
                code = "linalg_singular_matrix";
                return false;
            }
            const double v = sum / dk;
            if (!std::isfinite(v)) {
                code = "linalg_not_positive_definite";
                return false;
            }
            L.val[idx] = v;
        }
        double d = L.val[diagPos];
        for (int idx = L.rowPtr[i]; idx < diagPos; ++idx) {
            const double v = L.val[idx];
            d -= v * v;
        }
        if (!std::isfinite(d) || d <= pivotTol) {
            code = "linalg_not_positive_definite";
            return false;
        }
        const double root = std::sqrt(d);
        P.diagVal[i] = root;
        L.val[diagPos] = root;
    }
    // Transpose of the lower triangular factor.
    std::vector<std::vector<std::pair<int, double>>> rows(n);
    for (int i = 0; i < n; ++i) {
        for (int k = L.rowPtr[i]; k < L.rowPtr[i + 1]; ++k)
            rows[L.col[k]].push_back({i, L.val[k]});
    }
    SparseMatrix Lt;
    Lt.n = n;
    Lt.rowPtr.assign(n + 1, 0);
    for (int i = 0; i < n; ++i) {
        std::sort(rows[i].begin(), rows[i].end(),
                  [](const auto& a, const auto& b) { return a.first < b.first; });
        for (const auto& [c, v] : rows[i]) {
            Lt.col.push_back(c);
            Lt.val.push_back(v);
        }
        Lt.rowPtr[i + 1] = (int)Lt.col.size();
    }
    P.kind = SparsePrecond::Kind::IC0;
    P.n = n;
    P.L = std::move(L);
    P.Lt = std::move(Lt);
    P.W = SparseMatrix();
    code.clear();
    return true;
}

bool buildILU0(const SparseMatrix& A, SparsePrecond& P, std::string& code) {
    const int n = A.n;
    if (n <= 0 || A.nnz() == 0) {
        code = "linalg_bad_matrix";
        return false;
    }
    SparseMatrix W = A;
    double scaleA = 0.0;
    for (double v : W.val) scaleA = std::max(scaleA, std::fabs(v));
    scaleA = std::max(scaleA, 1e-300);
    P.diag.assign(n, -1);
    for (int i = 0; i < n; ++i) {
        const int pos = sparseEntryIndex(W, i, i);
        if (pos < 0) {
            code = "linalg_singular_matrix";
            return false;
        }
        P.diag[i] = pos;
    }
    const double pivotTol = 64.0 * std::numeric_limits<double>::epsilon() *
                            scaleA * std::max(1, n);
    for (int i = 0; i < n; ++i) {
        const int rowEnd = W.rowPtr[i + 1];
        for (int idx = W.rowPtr[i]; idx < rowEnd; ++idx) {
            const int k = W.col[idx];
            if (k >= i) break;
            const int kDiag = P.diag[k];
            const double pivot = W.val[kDiag];
            if (!std::isfinite(pivot) || std::fabs(pivot) <= pivotTol) {
                code = "linalg_singular_matrix";
                return false;
            }
            const double lik = W.val[idx] / pivot;
            if (!std::isfinite(lik)) {
                code = "linalg_singular_matrix";
                return false;
            }
            W.val[idx] = lik;
            for (int kj = kDiag + 1; kj < W.rowPtr[k + 1]; ++kj) {
                const int j = W.col[kj];
                const int ij = sparseEntryIndex(W, i, j);
                if (ij >= 0) W.val[ij] -= lik * W.val[kj];
            }
        }
        const int diagPos = P.diag[i];
        if (!std::isfinite(W.val[diagPos]) ||
            std::fabs(W.val[diagPos]) <= pivotTol) {
            code = "linalg_singular_matrix";
            return false;
        }
    }
    P.kind = SparsePrecond::Kind::ILU0;
    P.n = n;
    P.W = std::move(W);
    P.L = SparseMatrix();
    P.Lt = SparseMatrix();
    P.diagVal.clear();
    code.clear();
    return true;
}

// ---------------------------------------------------------------- iterative methods
struct IterResult {
    bool converged = false;
    bool breakdown = false;
    DVec x;
    int iterations = 0;
    double residual = 0.0;
};

IterResult sparseCg(const SparseMatrix& A, const DVec& b, double tol,
                    int maxIter, const SparsePrecond* pre = nullptr) {
    IterResult out;
    const int n = A.n;
    DVec x(n, 0.0), r = b, p = r, Ap(n, 0.0), z(n, 0.0);
    const bool usePre = pre && pre->kind != SparsePrecond::Kind::None &&
                        pre->kind == SparsePrecond::Kind::IC0;
    const double rawBnorm = vectorNorm2(b);
    if (rawBnorm == 0.0) {
        out.converged = true;
        out.x = x;
        out.residual = 0.0;
        return out;
    }
    const double target = tol * rawBnorm;
    out.residual = vectorNorm2(r);
    if (out.residual <= target) {
        out.converged = true;
        out.x = x;
        return out;
    }
    if (usePre) {
        if (!pre->apply(r, z)) {
            out.breakdown = true;
            return out;
        }
        p = z;
    } else {
        z = r;
    }
    double rr = 0.0;
    for (int i = 0; i < n; ++i) rr += r[i] * z[i];
    for (int it = 1; it <= maxIter; ++it) {
        out.iterations = it;
        Ap = sparseMultiply(A, p);
        double pAp = 0.0;
        for (int i = 0; i < n; ++i) pAp += p[i] * Ap[i];
        if (std::fabs(pAp) < 1e-300) {
            out.breakdown = true;
            break;
        }
        const double alpha = rr / pAp;
        for (int i = 0; i < n; ++i) {
            x[i] += alpha * p[i];
            r[i] -= alpha * Ap[i];
        }
        const double rrNew = [&] {
            double s = 0.0;
            for (double v : r) s += v * v;
            return s;
        }();
        out.residual = std::sqrt(rrNew);
        if (out.residual <= target) {
            out.converged = true;
            out.x = x;
            return out;
        }
        if (rrNew < 1e-300) break;
        if (usePre) {
            if (!pre->apply(r, z)) {
                out.breakdown = true;
                break;
            }
        } else {
            z = r;
        }
        double rzNew = 0.0;
        for (int i = 0; i < n; ++i) rzNew += r[i] * z[i];
        if (std::fabs(rzNew) < 1e-300 || !std::isfinite(rzNew)) {
            out.breakdown = true;
            break;
        }
        const double beta = rzNew / rr;
        for (int i = 0; i < n; ++i) p[i] = z[i] + beta * p[i];
        rr = rzNew;
    }
    out.x = x;
    out.residual = sparseResidual(A, x, b);
    return out;
}

IterResult sparseBiCGStab(const SparseMatrix& A, const DVec& b, double tol,
                          int maxIter, const SparsePrecond* pre = nullptr) {
    IterResult out;
    const int n = A.n;
    DVec x(n, 0.0), r = b, rhat = b, p(n, 0.0), v(n, 0.0), s(n, 0.0), t(n, 0.0);
    const bool usePre = pre && pre->kind != SparsePrecond::Kind::None;
    DVec phat(n, 0.0), shat(n, 0.0);
    const double rawBnorm = vectorNorm2(b);
    if (rawBnorm == 0.0) {
        out.converged = true;
        out.x = x;
        out.residual = 0.0;
        return out;
    }
    const double target = tol * rawBnorm;
    out.residual = vectorNorm2(r);
    if (out.residual <= target) {
        out.converged = true;
        out.x = x;
        return out;
    }
    double rho = 1.0, alpha = 1.0, omega = 1.0;
    for (int it = 1; it <= maxIter; ++it) {
        out.iterations = it;
        double rhoNew = 0.0;
        for (int i = 0; i < n; ++i) rhoNew += rhat[i] * r[i];
        if (std::fabs(rhoNew) < 1e-300) {
            out.breakdown = true;
            break;
        }
        const double beta = (rhoNew / rho) * (alpha / omega);
        for (int i = 0; i < n; ++i)
            p[i] = r[i] + beta * (p[i] - omega * v[i]);
        if (usePre) {
            if (!pre->apply(p, phat)) {
                out.breakdown = true;
                break;
            }
        } else {
            phat = p;
        }
        v = sparseMultiply(A, phat);
        double rhatv = 0.0;
        for (int i = 0; i < n; ++i) rhatv += rhat[i] * v[i];
        if (std::fabs(rhatv) < 1e-300) {
            out.breakdown = true;
            break;
        }
        alpha = rhoNew / rhatv;
        for (int i = 0; i < n; ++i) s[i] = r[i] - alpha * v[i];
        const double snorm = vectorNorm2(s);
        if (snorm <= target) {
            for (int i = 0; i < n; ++i) x[i] += alpha * phat[i];
            out.residual = sparseResidual(A, x, b);
            if (out.residual <= target) {
                out.converged = true;
                out.x = x;
                return out;
            }
            if (!std::isfinite(out.residual)) {
                out.breakdown = true;
                break;
            }
            // The recursive residual fell below the target before the true
            // residual did.  Restart from the measured residual instead of
            // reporting a false convergence (large Laplacian systems lose the
            // recurrence after a few hundred steps).
            for (int i = 0; i < n; ++i) r[i] = b[i];
            DVec Ax = sparseMultiply(A, x);
            for (int i = 0; i < n; ++i) r[i] -= Ax[i];
            std::fill(p.begin(), p.end(), 0.0);
            std::fill(v.begin(), v.end(), 0.0);
            rho = alpha = omega = 1.0;
            continue;
        }
        if (usePre) {
            if (!pre->apply(s, shat)) {
                out.breakdown = true;
                break;
            }
        } else {
            shat = s;
        }
        t = sparseMultiply(A, shat);
        double tt = 0.0, ts = 0.0;
        for (int i = 0; i < n; ++i) {
            tt += t[i] * t[i];
            ts += t[i] * s[i];
        }
        if (tt < 1e-300) {
            out.breakdown = true;
            break;
        }
        omega = ts / tt;
        for (int i = 0; i < n; ++i) {
            x[i] += alpha * phat[i] + omega * shat[i];
            r[i] = s[i] - omega * t[i];
        }
        out.residual = sparseResidual(A, x, b);
        if (out.residual <= target) {
            out.converged = true;
            out.x = x;
            return out;
        }
        if (!std::isfinite(out.residual)) {
            out.breakdown = true;
            break;
        }
        if (std::fabs(omega) < 1e-300) {
            out.breakdown = true;
            break;
        }
        rho = rhoNew;
    }
    out.x = x;
    out.residual = sparseResidual(A, x, b);
    return out;
}

IterResult sparseGmres(const SparseMatrix& A, const DVec& b, double tol,
                       int maxIter, int restart = 30,
                       const SparsePrecond* pre = nullptr) {
    IterResult out;
    const int n = A.n;
    DVec x(n, 0.0);
    const bool usePre = pre && pre->kind != SparsePrecond::Kind::None;
    const double rawBnorm = vectorNorm2(b);
    if (rawBnorm == 0.0) {
        out.converged = true;
        out.x = x;
        out.residual = 0.0;
        return out;
    }
    const double target = tol * rawBnorm;
    int total = 0;
    double residual = vectorNorm2(b);
    if (residual <= target) {
        out.converged = true;
        out.x = x;
        out.residual = residual;
        return out;
    }
    const int m = std::min(std::max(2, restart), n);
    while (total < maxIter && residual > target) {
        DVec r = b;
        DVec Ax = sparseMultiply(A, x);
        for (int i = 0; i < n; ++i) r[i] -= Ax[i];
        const double beta = vectorNorm2(r);
        if (beta <= target) break;
        std::vector<DVec> V(m + 1, DVec(n, 0.0));
        for (int i = 0; i < n; ++i) V[0][i] = r[i] / beta;
        DMat H(m + 1, DVec(m, 0.0));
        DVec cs(m, 0.0), sn(m, 0.0), g(m + 1, 0.0);
        g[0] = beta;
        int k = 0;
        for (; k < m && total < maxIter; ++k) {
            ++total;
            DVec wv = V[k];
            if (usePre && !pre->apply(V[k], wv)) {
                out.breakdown = true;
                break;
            }
            DVec w = sparseMultiply(A, wv);
            for (int j = 0; j <= k; ++j) {
                double h = 0.0;
                for (int i = 0; i < n; ++i) h += w[i] * V[j][i];
                H[j][k] = h;
                for (int i = 0; i < n; ++i) w[i] -= h * V[j][i];
            }
            // Reorthogonalize (CGS2) so loss of orthogonality cannot corrupt
            // the Arnoldi relation after a restart or near convergence.
            for (int j = 0; j <= k; ++j) {
                double h = 0.0;
                for (int i = 0; i < n; ++i) h += w[i] * V[j][i];
                H[j][k] += h;
                for (int i = 0; i < n; ++i) w[i] -= h * V[j][i];
            }
            const double hNext = vectorNorm2(w);
            H[k + 1][k] = hNext;
            if (hNext > 1e-300) {
                for (int i = 0; i < n; ++i) V[k + 1][i] = w[i] / hNext;
            }
            for (int j = 0; j < k; ++j) {
                const double t1 = cs[j] * H[j][k] + sn[j] * H[j + 1][k];
                const double t2 = -sn[j] * H[j][k] + cs[j] * H[j + 1][k];
                H[j][k] = t1;
                H[j + 1][k] = t2;
            }
            const double a = H[k][k], b2 = H[k + 1][k];
            const double r = std::hypot(a, b2);
            if (r < 1e-300) {
                cs[k] = 1.0;
                sn[k] = 0.0;
            } else {
                cs[k] = a / r;
                sn[k] = b2 / r;
            }
            H[k][k] = cs[k] * a + sn[k] * b2;
            H[k + 1][k] = 0.0;
            const double gk = g[k];
            g[k] = cs[k] * gk;
            g[k + 1] = -sn[k] * gk;
            residual = std::fabs(g[k + 1]);
            if (residual <= target) {
                ++k;
                break;
            }
            if (hNext < 1e-300) {
                ++k;
                break;
            }
        }
        if (k == 0) break;
        DVec y(k, 0.0);
        for (int i = k - 1; i >= 0; --i) {
            double s = g[i];
            for (int j = i + 1; j < k; ++j) s -= H[i][j] * y[j];
            if (std::fabs(H[i][i]) < 1e-300) {
                out.breakdown = true;
                break;
            }
            y[i] = s / H[i][i];
        }
        if (out.breakdown) break;
        DVec corr(n, 0.0);
        for (int j = 0; j < k; ++j)
            for (int i = 0; i < n; ++i) corr[i] += V[j][i] * y[j];
        if (usePre && !pre->apply(corr, corr)) {
            out.breakdown = true;
            break;
        }
        for (int i = 0; i < n; ++i) x[i] += corr[i];
        residual = sparseResidual(A, x, b);
    }
    out.x = x;
    out.iterations = total;
    out.residual = sparseResidual(A, x, b);
    out.converged = out.residual <= target;
    return out;
}

IterResult sparseRelaxation(const SparseMatrix& A, const DVec& b, double tol,
                            int maxIter, bool gaussSeidel) {
    IterResult out;
    const int n = A.n;
    double aMax = 0.0;
    for (double v : A.val) aMax = std::max(aMax, std::fabs(v));
    const double aRef = std::max(1e-300, aMax);
    DVec diag(n, 0.0);
    for (int i = 0; i < n; ++i) {
        for (int k = A.rowPtr[i]; k < A.rowPtr[i + 1]; ++k)
            if (A.col[k] == i) diag[i] = A.val[k];
        if (!std::isfinite(diag[i]) || std::fabs(diag[i]) < 1e-14 * aRef) {
            out.breakdown = true;
            return out;
        }
    }
    DVec x(n, 0.0), old(n, 0.0);
    const double rawBnorm = vectorNorm2(b);
    if (rawBnorm == 0.0) {
        out.converged = true;
        out.x = x;
        out.residual = 0.0;
        return out;
    }
    const double xBlowupLimit =
        1e8 * std::max(1.0, rawBnorm / aRef);
    const double target = tol * rawBnorm;
    double lastResidual = sparseResidual(A, x, b);
    for (int it = 1; it <= maxIter; ++it) {
        out.iterations = it;
        old = x;
        for (int i = 0; i < n; ++i) {
            double s = b[i];
            for (int k = A.rowPtr[i]; k < A.rowPtr[i + 1]; ++k) {
                const int j = A.col[k];
                if (j == i) continue;
                s -= A.val[k] * (gaussSeidel ? x[j] : old[j]);
            }
            x[i] = s / diag[i];
        }
        double change = 0.0, magnitude = 0.0;
        bool nonFinite = false;
        for (int i = 0; i < n; ++i) {
            if (!std::isfinite(x[i]))
                nonFinite = true;
            else
                magnitude = std::max(magnitude, std::fabs(x[i]));
            change = std::max(change, std::fabs(x[i] - old[i]));
        }
        const double xRef = std::max(1e-300, magnitude);
        if (nonFinite || !std::isfinite(magnitude) ||
            magnitude > xBlowupLimit) {
            out.breakdown = true;
            break;
        }
        if (it == maxIter || it % 16 == 0 || change <= tol * xRef) {
            lastResidual = sparseResidual(A, x, b);
            if (!std::isfinite(lastResidual)) {
                out.breakdown = true;
                break;
            }
            if (lastResidual <= target) {
                out.converged = true;
                break;
            }
        }
        if (change < 1e-15 * xRef) break;
    }
    out.x = x;
    out.residual = sparseResidual(A, x, b);
    if (!std::isfinite(out.residual)) out.breakdown = true;
    return out;
}


// ---------------------------------------------------------------- complex sparse
bool looksComplexText(const std::string& raw) {
    if (raw.find("%%MatrixMarket") != std::string::npos &&
        raw.find("complex") != std::string::npos)
        return true;
    for (size_t k = 0; k < raw.size(); ++k) {
        const char c = raw[k];
        if (c != 'i' && c != 'I') continue;
        const bool leftAlpha =
            k > 0 && std::isalpha(static_cast<unsigned char>(raw[k - 1]));
        const bool rightAlpha =
            k + 1 < raw.size() &&
            std::isalpha(static_cast<unsigned char>(raw[k + 1]));
        if (!leftAlpha && !rightAlpha) return true;
    }
    return false;
}

struct CSparseMatrix {
    int n = 0;
    std::vector<int> rowPtr;
    std::vector<int> col;
    std::vector<std::complex<double>> val;
    size_t nnz() const { return val.size(); }
};

CVec sparseMultiplyC(const CSparseMatrix& A, const CVec& x) {
    CVec y(A.n, std::complex<double>(0.0, 0.0));
    for (int i = 0; i < A.n; ++i) {
        std::complex<double> s(0.0, 0.0);
        for (int k = A.rowPtr[i]; k < A.rowPtr[i + 1]; ++k)
            s += A.val[k] * x[A.col[k]];
        y[i] = s;
    }
    return y;
}

double complexVectorNorm2(const CVec& v) {
    long double s = 0.0L;
    for (const auto& z : v) s += (long double)std::norm(z);
    return std::sqrt(static_cast<double>(s));
}

std::complex<double> complexConjDot(const CVec& a, const CVec& b) {
    std::complex<double> s(0.0, 0.0);
    const size_t n = std::min(a.size(), b.size());
    for (size_t i = 0; i < n; ++i) s += std::conj(a[i]) * b[i];
    return s;
}

double sparseResidualC(const CSparseMatrix& A, const CVec& x, const CVec& b) {
    CVec y = sparseMultiplyC(A, x);
    CVec r(A.n, std::complex<double>(0.0, 0.0));
    for (int i = 0; i < A.n; ++i) r[i] = y[i] - b[i];
    return complexVectorNorm2(r);
}

bool parseCSparseMatrix(const std::string& raw, CSparseMatrix& A,
                        std::string& code, bool& hadHeader) {
    hadHeader = false;
    A = CSparseMatrix();
    if (raw.size() > kMaxMatrixInput) {
        code = "linalg_too_large";
        return false;
    }
    std::string s = raw;
    replaceAll(s, "\r\n", "\n");
    replaceAll(s, "\xE2\x88\x92", "-");
    const bool matrixMarket = raw.find("%%MatrixMarket") != std::string::npos;
    if (!matrixMarket) {
        for (char& c : s)
            if (c == ';') c = '\n';
    }
    std::vector<std::string> lines;
    {
        std::string cur;
        for (char c : s) {
            if (c == '\n') {
                lines.push_back(cur);
                cur.clear();
            } else {
                cur.push_back(c);
            }
        }
        lines.push_back(cur);
    }
    std::vector<std::string> data;
    int mmRows = -1, mmCols = -1;
    size_t mmNnz = 0;
    bool expectMmHeader = matrixMarket;
    bool mmComplex = false;
    enum class MmSymmetry { General, Symmetric, SkewSymmetric, Hermitian };
    MmSymmetry mmSym = MmSymmetry::General;
    bool mmPattern = false;
    for (const auto& rawLine : lines) {
        std::string line = trimText(rawLine);
        if (line.empty()) continue;
        if (line.rfind("%%MatrixMarket", 0) == 0) {
            std::istringstream hdr(line);
            std::string banner, obj, fmt, field, sym;
            if (hdr >> banner >> obj >> fmt >> field >> sym) {
                const std::string lowerField = lowerAscii(field);
                const std::string lowerSym = lowerAscii(sym);
                mmPattern = (lowerField == "pattern");
                mmComplex = (lowerField == "complex");
                if (lowerSym == "symmetric")
                    mmSym = MmSymmetry::Symmetric;
                else if (lowerSym == "skew-symmetric")
                    mmSym = MmSymmetry::SkewSymmetric;
                else if (lowerSym == "hermitian")
                    mmSym = MmSymmetry::Hermitian;
            }
            continue;
        }
        if (line[0] == '%' || line[0] == '#') continue;
        if (expectMmHeader) {
            std::istringstream in(line);
            if (!(in >> mmRows >> mmCols >> mmNnz)) {
                code = "linalg_bad_matrix";
                return false;
            }
            expectMmHeader = false;
            continue;
        }
        data.push_back(line);
    }
    if (matrixMarket) {
        if (mmRows <= 0 || mmCols <= 0) {
            code = "linalg_bad_matrix";
            return false;
        }
        if (mmRows != mmCols) {
            code = "linalg_not_square";
            return false;
        }
        if (mmRows > kSparseMaxN || mmNnz > kSparseMaxNnz) {
            code = "linalg_too_large";
            return false;
        }
        hadHeader = true;
        A.n = mmRows;
    } else if (!data.empty()) {
        std::istringstream in(data[0]);
        long long a = 0, b = 0, c = 0;
        if ((in >> a >> b >> c) && a > 0 && a == b &&
            c == (long long)data.size() - 1) {
            if (a > kSparseMaxN || c > (long long)kSparseMaxNnz) {
                code = "linalg_too_large";
                return false;
            }
            hadHeader = true;
            A.n = (int)a;
            data.erase(data.begin());
        }
    }
    struct Triplet {
        int i, j;
        std::complex<double> v;
    };
    std::vector<Triplet> trip;
    trip.reserve(data.size());
    int inferred = A.n;
    for (const auto& line : data) {
        std::string norm = line;
        for (char& c : norm)
            if (c == ',' || c == ';' || c == '\t') c = ' ';
        std::istringstream in(norm);
        long long i = 0, j = 0;
        bool parsed = (bool)(in >> i >> j);
        if (!parsed) {
            code = "linalg_bad_matrix";
            return false;
        }
        if (i < 1 || j < 1 || i > kSparseMaxN || j > kSparseMaxN) {
            code = "linalg_too_large";
            return false;
        }
        std::string rest;
        std::getline(in, rest);
        rest = trimText(rest);
        std::complex<double> v(0.0, 0.0);
        if (mmPattern) {
            v = std::complex<double>(1.0, 0.0);
        } else if (mmComplex) {
            std::istringstream rin(rest);
            double re = 0.0, im = 0.0;
            if (!(rin >> re >> im) || !std::isfinite(re) ||
                !std::isfinite(im)) {
                code = "linalg_bad_matrix";
                return false;
            }
            v = std::complex<double>(re, im);
        } else {
            if (rest.empty()) {
                code = "linalg_bad_matrix";
                return false;
            }
            Ex e;
            try {
                e = parseExpr(rest);
            } catch (...) {
                e = nullptr;
            }
            bool ok = false;
            if (!e) {
                code = "linalg_entry_invalid";
                return false;
            }
            try {
                v = evalComplex(e, {}, &ok);
            } catch (...) {
                ok = false;
            }
            if (!ok || !std::isfinite(v.real()) || !std::isfinite(v.imag())) {
                code = "linalg_numeric_required";
                return false;
            }
        }
        if (A.n == 0) inferred = std::max(inferred, (int)std::max(i, j));
        trip.push_back({(int)i - 1, (int)j - 1, v});
        if (mmSym != MmSymmetry::General && i != j) {
            std::complex<double> mirrored = v;
            if (mmSym == MmSymmetry::SkewSymmetric)
                mirrored = -v;
            else if (mmSym == MmSymmetry::Hermitian)
                mirrored = std::conj(v);
            trip.push_back({(int)j - 1, (int)i - 1, mirrored});
        }
        if (trip.size() > kSparseMaxNnz) {
            code = "linalg_too_large";
            return false;
        }
    }
    if (A.n == 0) A.n = inferred;
    if (A.n <= 0 || A.n > kSparseMaxN || trip.empty()) {
        code = trip.empty() ? "linalg_bad_matrix" : "linalg_too_large";
        return false;
    }
    std::vector<std::vector<std::pair<int, std::complex<double>>>> rows(A.n);
    for (const auto& t : trip) {
        if (t.i < 0 || t.j < 0 || t.i >= A.n || t.j >= A.n) {
            code = "linalg_bad_matrix";
            return false;
        }
        rows[t.i].push_back({t.j, t.v});
    }
    A.rowPtr.assign(A.n + 1, 0);
    for (int i = 0; i < A.n; ++i) {
        auto& r = rows[i];
        std::sort(r.begin(), r.end(),
                  [](const auto& a, const auto& b) { return a.first < b.first; });
        for (size_t k = 0; k < r.size();) {
            size_t m = k;
            std::complex<double> sum(0.0, 0.0);
            while (m < r.size() && r[m].first == r[k].first) {
                sum += r[m].second;
                ++m;
            }
            if (std::abs(sum) > 0.0) {
                A.col.push_back(r[k].first);
                A.val.push_back(sum);
            }
            k = m;
        }
        A.rowPtr[i + 1] = (int)A.col.size();
    }
    if (A.nnz() > kSparseMaxNnz) {
        code = "linalg_too_large";
        return false;
    }
    code.clear();
    return true;
}

int sparseEntryIndexC(const CSparseMatrix& A, int row, int col) {
    int lo = A.rowPtr[row], hi = A.rowPtr[row + 1] - 1;
    while (lo <= hi) {
        const int mid = (lo + hi) / 2;
        const int c = A.col[mid];
        if (c == col) return mid;
        if (c < col) lo = mid + 1;
        else hi = mid - 1;
    }
    return -1;
}

struct CSparsePrecond {
    enum class Kind { None, IC0, ILU0 };
    Kind kind = Kind::None;
    int n = 0;
    CSparseMatrix L;
    CSparseMatrix Lt;
    CSparseMatrix W;
    std::vector<int> diag;
    std::vector<double> diagVal;

    bool apply(const CVec& r, CVec& z) const {
        if (kind == Kind::None) {
            z = r;
            return true;
        }
        if (n <= 0 || (int)r.size() != n) return false;
        z.assign(n, std::complex<double>(0.0, 0.0));
        if (kind == Kind::IC0) {
            CVec y(n, std::complex<double>(0.0, 0.0));
            for (int i = 0; i < n; ++i) {
                std::complex<double> s = r[i];
                for (int k = L.rowPtr[i]; k < L.rowPtr[i + 1]; ++k) {
                    const int j = L.col[k];
                    if (j >= i) break;
                    s -= L.val[k] * y[j];
                }
                const double d = diagVal[i];
                if (!(d > 1e-300) || !std::isfinite(d)) return false;
                y[i] = s / d;
            }
            for (int i = n - 1; i >= 0; --i) {
                std::complex<double> s = y[i];
                for (int k = Lt.rowPtr[i]; k < Lt.rowPtr[i + 1]; ++k) {
                    const int j = Lt.col[k];
                    if (j <= i) continue;
                    s -= Lt.val[k] * z[j];
                }
                const double d = diagVal[i];
                z[i] = s / d;
            }
            return true;
        }
        CVec y(n, std::complex<double>(0.0, 0.0));
        for (int i = 0; i < n; ++i) {
            std::complex<double> s = r[i];
            for (int k = W.rowPtr[i]; k < W.rowPtr[i + 1]; ++k) {
                const int j = W.col[k];
                if (j >= i) break;
                s -= W.val[k] * y[j];
            }
            y[i] = s;
        }
        for (int i = n - 1; i >= 0; --i) {
            std::complex<double> s = y[i];
            for (int k = W.rowPtr[i]; k < W.rowPtr[i + 1]; ++k) {
                const int j = W.col[k];
                if (j <= i) continue;
                s -= W.val[k] * z[j];
            }
            const std::complex<double> d = W.val[diag[i]];
            if (!(std::abs(d) > 1e-300) || !std::isfinite(d.real()) ||
                !std::isfinite(d.imag()))
                return false;
            z[i] = s / d;
        }
        return true;
    }
};

bool buildIC0C(const CSparseMatrix& A, CSparsePrecond& P, std::string& code) {
    const int n = A.n;
    if (n <= 0) {
        code = "linalg_bad_matrix";
        return false;
    }
    double scaleA = 0.0;
    for (const auto& v : A.val) scaleA = std::max(scaleA, std::abs(v));
    scaleA = std::max(scaleA, 1e-300);
    const double symTol = 256.0 * std::numeric_limits<double>::epsilon() *
                          scaleA * std::max(1, n);
    for (int i = 0; i < n; ++i) {
        for (int k = A.rowPtr[i]; k < A.rowPtr[i + 1]; ++k) {
            const int j = A.col[k];
            const int mirror = sparseEntryIndexC(A, j, i);
            const std::complex<double> other =
                mirror >= 0 ? std::conj(A.val[mirror])
                            : std::complex<double>(0.0, 0.0);
            if (std::abs(A.val[k] - other) > symTol) {
                code = "linalg_not_hermitian";
                return false;
            }
        }
    }
    CSparseMatrix L;
    L.n = n;
    L.rowPtr.assign(n + 1, 0);
    P.diag.assign(n, -1);
    P.diagVal.assign(n, 0.0);
    for (int i = 0; i < n; ++i) {
        for (int k = A.rowPtr[i]; k < A.rowPtr[i + 1]; ++k) {
            if (A.col[k] <= i) {
                L.col.push_back(A.col[k]);
                L.val.push_back(A.val[k]);
            }
        }
        L.rowPtr[i + 1] = (int)L.col.size();
        const int first = L.rowPtr[i];
        const int last = L.rowPtr[i + 1] - 1;
        if (last < first || L.col[last] != i) {
            code = "linalg_singular_matrix";
            return false;
        }
        P.diag[i] = last;
    }
    const double pivotTol = 128.0 * std::numeric_limits<double>::epsilon() *
                            scaleA * std::max(1, n);
    for (int i = 0; i < n; ++i) {
        const int diagPos = P.diag[i];
        for (int idx = L.rowPtr[i]; idx < diagPos; ++idx) {
            const int kcol = L.col[idx];
            const int kDiag = P.diag[kcol];
            std::complex<double> sum = L.val[idx];
            int a = L.rowPtr[i];
            int b = L.rowPtr[kcol];
            while (a < idx && b < kDiag) {
                const int ca = L.col[a], cb = L.col[b];
                if (ca < cb) ++a;
                else if (cb < ca) ++b;
                else {
                    sum -= L.val[a] * std::conj(L.val[b]);
                    ++a;
                    ++b;
                }
            }
            const double dk = P.diagVal[kcol];
            if (!(dk > 1e-300) || !std::isfinite(dk)) {
                code = "linalg_singular_matrix";
                return false;
            }
            const std::complex<double> v = sum / dk;
            if (!std::isfinite(v.real()) || !std::isfinite(v.imag())) {
                code = "linalg_not_positive_definite";
                return false;
            }
            L.val[idx] = v;
        }
        double d = L.val[diagPos].real();
        for (int idx = L.rowPtr[i]; idx < diagPos; ++idx)
            d -= std::norm(L.val[idx]);
        if (!std::isfinite(d) || d <= pivotTol) {
            code = "linalg_not_positive_definite";
            return false;
        }
        const double root = std::sqrt(d);
        P.diagVal[i] = root;
        L.val[diagPos] = std::complex<double>(root, 0.0);
    }
    std::vector<std::vector<std::pair<int, std::complex<double>>>> rows(n);
    for (int i = 0; i < n; ++i) {
        for (int k = L.rowPtr[i]; k < L.rowPtr[i + 1]; ++k)
            rows[L.col[k]].push_back({i, std::conj(L.val[k])});
    }
    CSparseMatrix Lt;
    Lt.n = n;
    Lt.rowPtr.assign(n + 1, 0);
    for (int i = 0; i < n; ++i) {
        std::sort(rows[i].begin(), rows[i].end(),
                  [](const auto& a, const auto& b) { return a.first < b.first; });
        for (const auto& [c, v] : rows[i]) {
            Lt.col.push_back(c);
            Lt.val.push_back(v);
        }
        Lt.rowPtr[i + 1] = (int)Lt.col.size();
    }
    P.kind = CSparsePrecond::Kind::IC0;
    P.n = n;
    P.L = std::move(L);
    P.Lt = std::move(Lt);
    P.W = CSparseMatrix();
    code.clear();
    return true;
}

bool buildILU0C(const CSparseMatrix& A, CSparsePrecond& P, std::string& code) {
    const int n = A.n;
    if (n <= 0 || A.nnz() == 0) {
        code = "linalg_bad_matrix";
        return false;
    }
    CSparseMatrix W = A;
    double scaleA = 0.0;
    for (const auto& v : W.val) scaleA = std::max(scaleA, std::abs(v));
    scaleA = std::max(scaleA, 1e-300);
    P.diag.assign(n, -1);
    for (int i = 0; i < n; ++i) {
        const int pos = sparseEntryIndexC(W, i, i);
        if (pos < 0) {
            code = "linalg_singular_matrix";
            return false;
        }
        P.diag[i] = pos;
    }
    const double pivotTol = 64.0 * std::numeric_limits<double>::epsilon() *
                            scaleA * std::max(1, n);
    for (int i = 0; i < n; ++i) {
        const int rowEnd = W.rowPtr[i + 1];
        for (int idx = W.rowPtr[i]; idx < rowEnd; ++idx) {
            const int k = W.col[idx];
            if (k >= i) break;
            const int kDiag = P.diag[k];
            const std::complex<double> pivot = W.val[kDiag];
            if (!std::isfinite(pivot.real()) || !std::isfinite(pivot.imag()) ||
                std::abs(pivot) <= pivotTol) {
                code = "linalg_singular_matrix";
                return false;
            }
            const std::complex<double> lik = W.val[idx] / pivot;
            if (!std::isfinite(lik.real()) || !std::isfinite(lik.imag())) {
                code = "linalg_singular_matrix";
                return false;
            }
            W.val[idx] = lik;
            for (int kj = kDiag + 1; kj < W.rowPtr[k + 1]; ++kj) {
                const int j = W.col[kj];
                const int ij = sparseEntryIndexC(W, i, j);
                if (ij >= 0) W.val[ij] -= lik * W.val[kj];
            }
        }
        const int diagPos = P.diag[i];
        if (!std::isfinite(W.val[diagPos].real()) ||
            !std::isfinite(W.val[diagPos].imag()) ||
            std::abs(W.val[diagPos]) <= pivotTol) {
            code = "linalg_singular_matrix";
            return false;
        }
    }
    P.kind = CSparsePrecond::Kind::ILU0;
    P.n = n;
    P.W = std::move(W);
    P.L = CSparseMatrix();
    P.Lt = CSparseMatrix();
    P.diagVal.clear();
    code.clear();
    return true;
}

struct CIterResult {
    bool converged = false;
    bool breakdown = false;
    CVec x;
    int iterations = 0;
    double residual = 0.0;
};

CIterResult sparseCgC(const CSparseMatrix& A, const CVec& b, double tol,
                      int maxIter, const CSparsePrecond* pre = nullptr) {
    CIterResult out;
    const int n = A.n;
    CVec x(n, std::complex<double>(0.0, 0.0));
    CVec r = b, p = r, Ap(n, std::complex<double>(0.0, 0.0)),
         z(n, std::complex<double>(0.0, 0.0));
    const bool usePre = pre && pre->kind == CSparsePrecond::Kind::IC0;
    const double rawBnorm = complexVectorNorm2(b);
    if (rawBnorm == 0.0) {
        out.converged = true;
        out.x = x;
        return out;
    }
    const double target = tol * rawBnorm;
    out.residual = complexVectorNorm2(r);
    if (out.residual <= target) {
        out.converged = true;
        out.x = x;
        return out;
    }
    if (usePre) {
        if (!pre->apply(r, z)) {
            out.breakdown = true;
            return out;
        }
        p = z;
    } else {
        z = r;
    }
    double rr = complexConjDot(r, z).real();
    for (int it = 1; it <= maxIter; ++it) {
        out.iterations = it;
        Ap = sparseMultiplyC(A, p);
        const double pAp = complexConjDot(p, Ap).real();
        if (std::fabs(pAp) < 1e-300) {
            out.breakdown = true;
            break;
        }
        const std::complex<double> alpha(rr / pAp, 0.0);
        for (int i = 0; i < n; ++i) {
            x[i] += alpha * p[i];
            r[i] -= alpha * Ap[i];
        }
        const double rrNew = complexConjDot(r, r).real();
        out.residual = std::sqrt(std::max(0.0, rrNew));
        if (out.residual <= target) {
            out.converged = true;
            out.x = x;
            return out;
        }
        if (rrNew < 1e-300) break;
        if (usePre) {
            if (!pre->apply(r, z)) {
                out.breakdown = true;
                break;
            }
        } else {
            z = r;
        }
        const double rzNew = complexConjDot(r, z).real();
        if (std::fabs(rzNew) < 1e-300 || !std::isfinite(rzNew)) {
            out.breakdown = true;
            break;
        }
        const double beta = rzNew / rr;
        for (int i = 0; i < n; ++i) p[i] = z[i] + beta * p[i];
        rr = rzNew;
    }
    out.x = x;
    out.residual = sparseResidualC(A, x, b);
    return out;
}

CIterResult sparseBiCGStabC(const CSparseMatrix& A, const CVec& b, double tol,
                            int maxIter, const CSparsePrecond* pre = nullptr) {
    using C = std::complex<double>;
    CIterResult out;
    const int n = A.n;
    CVec x(n, C(0.0, 0.0)), r = b, rhat = b, p(n, C(0.0, 0.0)),
         v(n, C(0.0, 0.0)), s(n, C(0.0, 0.0)), t(n, C(0.0, 0.0));
    const bool usePre = pre && pre->kind != CSparsePrecond::Kind::None;
    CVec phat(n, C(0.0, 0.0)), shat(n, C(0.0, 0.0));
    const double rawBnorm = complexVectorNorm2(b);
    if (rawBnorm == 0.0) {
        out.converged = true;
        out.x = x;
        return out;
    }
    const double target = tol * rawBnorm;
    out.residual = complexVectorNorm2(r);
    if (out.residual <= target) {
        out.converged = true;
        out.x = x;
        return out;
    }
    C rho(1.0, 0.0), alpha(1.0, 0.0), omega(1.0, 0.0);
    for (int it = 1; it <= maxIter; ++it) {
        out.iterations = it;
        const C rhoNew = complexConjDot(rhat, r);
        if (std::abs(rhoNew) < 1e-300) {
            out.breakdown = true;
            break;
        }
        const C beta = (rhoNew / rho) * (alpha / omega);
        for (int i = 0; i < n; ++i)
            p[i] = r[i] + beta * (p[i] - omega * v[i]);
        if (usePre) {
            if (!pre->apply(p, phat)) {
                out.breakdown = true;
                break;
            }
        } else {
            phat = p;
        }
        v = sparseMultiplyC(A, phat);
        const C rhatv = complexConjDot(rhat, v);
        if (std::abs(rhatv) < 1e-300) {
            out.breakdown = true;
            break;
        }
        alpha = rhoNew / rhatv;
        for (int i = 0; i < n; ++i) s[i] = r[i] - alpha * v[i];
        const double snorm = complexVectorNorm2(s);
        if (snorm <= target) {
            for (int i = 0; i < n; ++i) x[i] += alpha * phat[i];
            out.residual = sparseResidualC(A, x, b);
            if (out.residual <= target) {
                out.converged = true;
                out.x = x;
                return out;
            }
            if (!std::isfinite(out.residual)) {
                out.breakdown = true;
                break;
            }
            r = b;
            CVec Ax = sparseMultiplyC(A, x);
            for (int i = 0; i < n; ++i) r[i] -= Ax[i];
            std::fill(p.begin(), p.end(), C(0.0, 0.0));
            std::fill(v.begin(), v.end(), C(0.0, 0.0));
            rho = alpha = omega = C(1.0, 0.0);
            continue;
        }
        if (usePre) {
            if (!pre->apply(s, shat)) {
                out.breakdown = true;
                break;
            }
        } else {
            shat = s;
        }
        t = sparseMultiplyC(A, shat);
        const double tt = complexConjDot(t, t).real();
        const C ts = complexConjDot(t, s);
        if (tt < 1e-300) {
            out.breakdown = true;
            break;
        }
        omega = ts / tt;
        for (int i = 0; i < n; ++i) {
            x[i] += alpha * phat[i] + omega * shat[i];
            r[i] = s[i] - omega * t[i];
        }
        out.residual = sparseResidualC(A, x, b);
        if (out.residual <= target) {
            out.converged = true;
            out.x = x;
            return out;
        }
        if (!std::isfinite(out.residual)) {
            out.breakdown = true;
            break;
        }
        if (std::abs(omega) < 1e-300) {
            out.breakdown = true;
            break;
        }
        rho = rhoNew;
    }
    out.x = x;
    out.residual = sparseResidualC(A, x, b);
    return out;
}

CIterResult sparseGmresC(const CSparseMatrix& A, const CVec& b, double tol,
                         int maxIter, int restart = 30,
                         const CSparsePrecond* pre = nullptr) {
    using C = std::complex<double>;
    CIterResult out;
    const int n = A.n;
    CVec x(n, C(0.0, 0.0));
    const bool usePre = pre && pre->kind != CSparsePrecond::Kind::None;
    const double rawBnorm = complexVectorNorm2(b);
    if (rawBnorm == 0.0) {
        out.converged = true;
        out.x = x;
        return out;
    }
    const double target = tol * rawBnorm;
    int total = 0;
    double residual = complexVectorNorm2(b);
    if (residual <= target) {
        out.converged = true;
        out.x = x;
        out.residual = residual;
        return out;
    }
    const int m = std::min(std::max(2, restart), n);
    while (total < maxIter && residual > target) {
        CVec r = b;
        CVec Ax = sparseMultiplyC(A, x);
        for (int i = 0; i < n; ++i) r[i] -= Ax[i];
        const double beta = complexVectorNorm2(r);
        if (beta <= target) break;
        std::vector<CVec> V(m + 1, CVec(n, C(0.0, 0.0)));
        for (int i = 0; i < n; ++i) V[0][i] = r[i] / beta;
        std::vector<std::vector<C>> H(m + 1, std::vector<C>(m, C(0.0, 0.0)));
        int k = 0;
        for (; k < m && total < maxIter; ++k) {
            ++total;
            CVec wv = V[k];
            if (usePre && !pre->apply(V[k], wv)) {
                out.breakdown = true;
                break;
            }
            CVec w = sparseMultiplyC(A, wv);
            for (int j = 0; j <= k; ++j) {
                const C h = complexConjDot(V[j], w);
                H[j][k] = h;
                for (int i = 0; i < n; ++i) w[i] -= h * V[j][i];
            }
            for (int j = 0; j <= k; ++j) {
                const C h = complexConjDot(V[j], w);
                H[j][k] += h;
                for (int i = 0; i < n; ++i) w[i] -= h * V[j][i];
            }
            const double hNext = complexVectorNorm2(w);
            H[k + 1][k] = C(hNext, 0.0);
            if (hNext > 1e-300) {
                for (int i = 0; i < n; ++i) V[k + 1][i] = w[i] / hNext;
            }
            // Compute the least-squares residual by solving the small
            // (k+1)x(k+1) upper triangular system incrementally through a
            // QR factorisation of the Hessenberg columns.
            // We estimate via the norm of the next Arnoldi vector times
            // the smallest singular value through a dense solve below.
            if (hNext < 1e-300) {
                ++k;
                break;
            }
        }
        if (k == 0) break;
        // Solve min ||H y - beta e1|| using QR of H (m = k+1 rows, k cols).
        std::vector<CVec> Q(k, CVec(k + 1, C(0.0, 0.0)));
        std::vector<std::vector<C>> R(k, std::vector<C>(k, C(0.0, 0.0)));
        bool qrOk = true;
        for (int j = 0; j < k; ++j) {
            CVec v(k + 1, C(0.0, 0.0));
            for (int i = 0; i <= k; ++i) v[i] = H[i][j];
            for (int i = 0; i < j; ++i) {
                const C r = complexConjDot(Q[i], v);
                R[i][j] = r;
                for (int rrow = 0; rrow <= k; ++rrow) v[rrow] -= r * Q[i][rrow];
            }
            const double nrm = complexVectorNorm2(v);
            R[j][j] = C(nrm, 0.0);
            if (nrm < 1e-300) {
                qrOk = false;
                break;
            }
            for (int rrow = 0; rrow <= k; ++rrow) Q[j][rrow] = v[rrow] / nrm;
        }
        if (!qrOk) break;
        CVec y(k, C(0.0, 0.0));
        CVec rhs(k, C(0.0, 0.0));
        for (int j = 0; j < k; ++j) {
            // conj(Q[j])^H * beta e1 = conj(Q[j])[0] * beta
            rhs[j] = std::conj(Q[j][0]) * beta;
        }
        for (int i = k - 1; i >= 0; --i) {
            C s = rhs[i];
            for (int j = i + 1; j < k; ++j) s -= R[i][j] * y[j];
            if (std::abs(R[i][i]) < 1e-300) {
                out.breakdown = true;
                break;
            }
            y[i] = s / R[i][i];
        }
        if (out.breakdown) break;
        CVec corr(n, C(0.0, 0.0));
        for (int j = 0; j < k; ++j)
            for (int i = 0; i < n; ++i) corr[i] += V[j][i] * y[j];
        if (usePre) {
            CVec corr2(n, C(0.0, 0.0));
            if (!pre->apply(corr, corr2)) {
                out.breakdown = true;
                break;
            }
            corr = corr2;
        }
        for (int i = 0; i < n; ++i) x[i] += corr[i];
        residual = sparseResidualC(A, x, b);
    }
    out.x = x;
    out.iterations = total;
    out.residual = sparseResidualC(A, x, b);
    out.converged = out.residual <= target;
    return out;
}

CIterResult sparseRelaxationC(const CSparseMatrix& A, const CVec& b, double tol,
                              int maxIter, bool gaussSeidel) {
    using C = std::complex<double>;
    CIterResult out;
    const int n = A.n;
    double aMax = 0.0;
    for (const auto& v : A.val) aMax = std::max(aMax, std::abs(v));
    const double aRef = std::max(1e-300, aMax);
    CVec diag(n, C(0.0, 0.0));
    for (int i = 0; i < n; ++i) {
        for (int k = A.rowPtr[i]; k < A.rowPtr[i + 1]; ++k)
            if (A.col[k] == i) diag[i] = A.val[k];
        if (!std::isfinite(diag[i].real()) || !std::isfinite(diag[i].imag()) ||
            std::abs(diag[i]) < 1e-14 * aRef) {
            out.breakdown = true;
            return out;
        }
    }
    CVec x(n, C(0.0, 0.0)), old(n, C(0.0, 0.0));
    const double rawBnorm = complexVectorNorm2(b);
    if (rawBnorm == 0.0) {
        out.converged = true;
        out.x = x;
        return out;
    }
    const double target = tol * rawBnorm;
    for (int it = 1; it <= maxIter; ++it) {
        out.iterations = it;
        old = x;
        for (int i = 0; i < n; ++i) {
            C s = b[i];
            for (int k = A.rowPtr[i]; k < A.rowPtr[i + 1]; ++k) {
                const int j = A.col[k];
                if (j == i) continue;
                s -= A.val[k] * (gaussSeidel ? x[j] : old[j]);
            }
            x[i] = s / diag[i];
        }
        bool nonFinite = false;
        double change = 0.0, magnitude = 0.0;
        for (int i = 0; i < n; ++i) {
            if (!std::isfinite(x[i].real()) || !std::isfinite(x[i].imag()))
                nonFinite = true;
            else {
                magnitude = std::max(magnitude, std::abs(x[i]));
                change = std::max(change, std::abs(x[i] - old[i]));
            }
        }
        if (nonFinite || !std::isfinite(magnitude)) {
            out.breakdown = true;
            break;
        }
        if (it == maxIter || it % 16 == 0 || change <= tol * std::max(1e-300, magnitude)) {
            out.residual = sparseResidualC(A, x, b);
            if (!std::isfinite(out.residual)) {
                out.breakdown = true;
                break;
            }
            if (out.residual <= target) {
                out.converged = true;
                out.x = x;
                return out;
            }
        }
    }
    out.x = x;
    out.residual = sparseResidualC(A, x, b);
    out.converged = out.residual <= target;
    if (!std::isfinite(out.residual)) out.breakdown = true;
    return out;
}



bool parseComplexRhsLoose(const std::string& raw, CVec& v, std::string& code,
                          int maxN) {
    std::string ignored;
    if (linalg_adv::parseComplexVector(raw, v, ignored, maxN) && !v.empty())
        return true;
    v.clear();
    std::string s = trimText(raw);
    auto trimOuter = [&]() {
        if (s.size() >= 2 &&
            ((s.front() == '[' && s.back() == ']') ||
             (s.front() == '(' && s.back() == ')'))) {
            s = trimText(s.substr(1, s.size() - 2));
        }
    };
    trimOuter();
    replaceAll(s, ";", ",");
    replaceAll(s, "\n", ",");
    replaceAll(s, "\r", ",");
    std::vector<std::string> parts;
    {
        std::string cur;
        for (char c : s) {
            if (c == ',') {
                const std::string t = trimText(cur);
                if (!t.empty()) parts.push_back(t);
                cur.clear();
            } else {
                cur.push_back(c);
            }
        }
        const std::string t = trimText(cur);
        if (!t.empty()) parts.push_back(t);
    }
    if (parts.size() == 1 && parts[0].find(' ') != std::string::npos) {
        // Accept "1+i 2" style whitespace-separated vectors only when each
        // token parses on its own; expressions with spaces keep their parse.
        std::istringstream in(parts[0]);
        std::vector<std::string> ws;
        std::string tok;
        bool allSimple = true;
        while (in >> tok) {
            if (tok == "+" || tok == "-" || tok == "*" || tok == "/") {
                allSimple = false;
                break;
            }
            ws.push_back(tok);
        }
        if (allSimple && !ws.empty()) parts = ws;
    }
    for (const auto& part : parts) {
        if (part.empty()) continue;
        Ex e;
        try {
            e = parseExpr(part);
        } catch (...) {
            e = nullptr;
        }
        bool ok = false;
        std::complex<double> z(0.0, 0.0);
        if (e) {
            try {
                z = evalComplex(e, {}, &ok);
            } catch (...) {
                ok = false;
            }
        }
        if (!ok || !std::isfinite(z.real()) || !std::isfinite(z.imag())) {
            code = "linalg_numeric_required";
            v.clear();
            return false;
        }
        v.push_back(z);
        if ((int)v.size() > maxN) {
            code = "linalg_too_large";
            v.clear();
            return false;
        }
    }
    if (v.empty()) {
        code = "linalg_bad_rhs";
        return false;
    }
    code.clear();
    return true;
}

bool sparseIsHermitianC(const CSparseMatrix& A) {
    double scale = 0.0;
    for (const auto& v : A.val) scale = std::max(scale, std::abs(v));
    const double tol = 256.0 * std::numeric_limits<double>::epsilon() *
                       std::max(1e-300, scale) * std::max(1, A.n);
    for (int i = 0; i < A.n; ++i) {
        for (int k = A.rowPtr[i]; k < A.rowPtr[i + 1]; ++k) {
            const int j = A.col[k];
            const int mirror = sparseEntryIndexC(A, j, i);
            const std::complex<double> other =
                mirror >= 0 ? std::conj(A.val[mirror])
                            : std::complex<double>(0.0, 0.0);
            if (std::abs(A.val[k] - other) > tol) return false;
        }
    }
    return true;
}

std::string complexVectorText(const CVec& v, int digits = 6) {
    double scale = 0.0;
    for (const auto& z : v) scale = std::max(scale, std::abs(z));
    std::string s = "(";
    for (size_t i = 0; i < v.size(); ++i) {
        if (i) s += ", ";
        s += linalg_adv::complexNumberText(v[i], digits, scale);
    }
    s += ")";
    return s;
}

Result linalgSparseSolveComplex(const TopicRequest& req) {
    Result r;
    baseId(r, "linalg_sparse_solve", "x");
    CSparseMatrix A;
    bool hadHeader = false;
    std::string code;
    if (!parseCSparseMatrix(req.matrixText("matrix",
                                           "1 1 4+i\n1 2 1\n2 1 1\n2 2 3"),
                            A, code, hadHeader)) {
        failCode(r, code);
        return r;
    }
    CVec b;
    if (!parseComplexRhsLoose(req.text("rhs", "1+i, 2"), b, code, A.n)) {
        failCode(r, code);
        return r;
    }
    if ((int)b.size() != A.n) {
        failCode(r, "linalg_dimension_mismatch");
        return r;
    }
    const std::string method = lowerAscii(req.text("method", "bicgstab"));
    std::string solver = method;
    std::string preName = lowerAscii(req.text("preconditioner", "none"));
    if (method == "preconditioned") {
        solver = "auto";
        if (preName == "none") preName = "auto";
    } else if (method == "pcg" || method == "preconditioned_cg" ||
               method == "ic0") {
        solver = "cg";
        preName = "ic0";
    } else if (method == "preconditioned_gmres" || method == "pgmres") {
        solver = "gmres";
        preName = "ilu0";
    } else if (method == "preconditioned_bicgstab" || method == "pilu" ||
               method == "ilu0") {
        solver = "bicgstab";
        preName = "ilu0";
    }
    const bool validSolver =
        solver == "cg" || solver == "gmres" || solver == "jacobi" ||
        solver == "gauss_seidel" || solver == "gs" ||
        solver == "bicgstab" || solver == "auto";
    const bool validPre = preName == "none" || preName == "ic0" ||
                          preName == "ilu0" || preName == "auto";
    if (!validSolver || !validPre) {
        failCode(r, "linalg_bad_method");
        return r;
    }
    const double tol = std::max(1e-14, std::min(1e-2, req.number("tol", 1e-8)));
    const int maxIter = clampedInt(req.number("max_iter", 2000), 1, 100000);
    addStep(r, "step.title.write_the_matrix",
            Sym("A: " + std::to_string(A.n) + " x " + std::to_string(A.n) +
                ", nnz = " + std::to_string(A.nnz()) + ",   method = " + method));
    const bool hermitian = sparseIsHermitianC(A);
    // Conjugate gradient requires a Hermitian (indeed positive definite)
    // matrix.  For a general complex matrix the same request is routed to
    // GMRES on the same sparse storage so the numerical result is honest.
    if (solver == "cg" && !hermitian) solver = "gmres";
    if (solver == "auto") solver = hermitian ? "cg" : "gmres";
    CSparsePrecond pre;
    bool usePre = false;
    auto tryIC0 = [&]() -> bool { return buildIC0C(A, pre, code); };
    auto tryILU0 = [&]() -> bool { return buildILU0C(A, pre, code); };
    if (preName == "ic0") {
        if (!tryIC0()) { failCode(r, code); return r; }
        usePre = true;
    } else if (preName == "ilu0") {
        if (!tryILU0()) { failCode(r, code); return r; }
        usePre = true;
    } else if (preName == "auto") {
        if (solver == "cg") {
            if (tryIC0()) {
                usePre = true;
            } else {
                solver = "gmres";
                if (!tryILU0()) { failCode(r, code); return r; }
                usePre = true;
            }
        } else {
            if (!tryILU0()) { failCode(r, code); return r; }
            usePre = true;
        }
    }
    CIterResult res;
    if (solver == "cg") {
        res = sparseCgC(A, b, tol, maxIter, usePre ? &pre : nullptr);
    } else if (solver == "gmres") {
        res = sparseGmresC(A, b, tol, maxIter,
                           clampedInt(req.number("restart", 30), 2, 200),
                           usePre ? &pre : nullptr);
    } else if (solver == "jacobi") {
        res = sparseRelaxationC(A, b, tol, maxIter, false);
    } else if (solver == "gauss_seidel" || solver == "gs") {
        res = sparseRelaxationC(A, b, tol, maxIter, true);
    } else {
        res = sparseBiCGStabC(A, b, tol, maxIter, usePre ? &pre : nullptr);
    }
    if (usePre) {
        r.functions.push_back(std::string("preconditioner = ") +
                              (pre.kind == CSparsePrecond::Kind::IC0 ? "ic0"
                                                                    : "ilu0"));
    }
    const double rawBnorm = complexVectorNorm2(b);
    addStep(r, "step.title.run_the_algorithm",
            Sym("iterations = " + std::to_string(res.iterations) +
                ",   ||A x - b|| = " + numStr(res.residual, 8)),
            "step.note.iterative_methods_trade_storage_for_iterations");
    if (!res.converged || res.breakdown) {
        r.checks.clear();
        r.ok = false;
        r.verified = false;
        r.errorCode = res.breakdown ? "linalg_iterative_diverged"
                                    : "linalg_iterative_not_converged";
        r.errorDetail = "||A x - b|| = " + numStr(res.residual, 6) +
                        ", tolerance = " + numStr(tol * rawBnorm, 6);
        return r;
    }
    const double checkTol = rawBnorm == 0.0 ? 0.0 : 1e-5 * rawBnorm;
    addCheck(r, "check.iterative_residual_is_small",
             res.residual <= checkTol, "", "",
             "||A x - b|| = " + numStr(res.residual, 6));
    r.closedForm = false;
    r.hasNumeric = true;
    r.numericValue = res.residual;
    const std::string vec = complexVectorText(res.x);
    r.solution = Sym("x = " + vec + ",   ||A x - b|| = " +
                     numStr(res.residual, 6));
    r.functions.push_back("x = " + vec);
    r.functions.push_back("iterations = " + std::to_string(res.iterations));
    r.functions.push_back("residual = " + numStr(res.residual, 8));
    return r;
}

void fillApproxVector(Result& r, const std::string& name, const DVec& v) {
    r.functions.push_back(name + " = " + numericVectorText(v));
}

std::string eigenValueText(const CVec& values) {
    std::string s;
    for (size_t i = 0; i < values.size(); ++i) {
        if (i) s += ",   ";
        s += "lambda_" + std::to_string(i + 1) + " = " +
             complexText(values[i].real(), values[i].imag(), 8);
    }
    return s;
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

Result linalgNumericEigen(const TopicRequest& req) {
    Result r;
    baseId(r, "linalg_numeric_eigen", "lambda");
    DMat A;
    std::string code;
    if (!parseNumericMatrixText(req.matrixText("matrix", "2, 1; 1, 2"),
                                A, code)) {
        failCode(r, code);
        return r;
    }
    if (A.size() != A.front().size()) {
        failCode(r, "linalg_not_square");
        return r;
    }
    const int n = (int)A.size();
    const double matScale = std::max(1e-300, denseMaxAbs(A));
    addStep(r, "step.title.write_the_matrix", Sym("A = " + numericMatrixText(A)));
    struct EigenPair {
        std::complex<double> lambda;
        CVec v;
    };
    std::vector<EigenPair> pairs;
    CVec values;
    if (denseSymmetric(A)) {
        std::vector<double> vals;
        std::vector<std::vector<double>> vecs;
        if (!jacobiEigen(A, vals, vecs)) {
            failCode(r, "linalg_unavailable");
            return r;
        }
        for (int j = 0; j < n; ++j) {
            const double lambda = vals[j];
            values.push_back(std::complex<double>(lambda, 0.0));
            CVec v(n, 0.0);
            for (int i = 0; i < n; ++i)
                v[i] = std::complex<double>(vecs[i][j], 0.0);
            pairs.push_back({std::complex<double>(lambda, 0.0), std::move(v)});
        }
        addStep(r, "step.title.find_the_eigenvalues",
                Sym(eigenValueText(values)),
                "step.note.a_symmetric_matrix_has_real_eigenvalues");
    } else {
        if (!complexEigenvalues(A, values)) {
            failCode(r, "linalg_eigenvalues_unavailable");
            return r;
        }
        addStep(r, "step.title.find_the_eigenvalues",
                Sym(eigenValueText(values)),
                "step.note.eigenvalues_are_the_roots_of_the_characteristic_polynomial");
        // Group repeated eigenvalues to report the algebraic multiplicity.
        std::vector<std::complex<double>> distinct;
        std::vector<int> algebraic;
        for (const auto& z : values) {
            bool found = false;
            for (size_t k = 0; k < distinct.size(); ++k) {
                const double tol =
                    1e-6 * std::max({std::abs(z), std::abs(distinct[k]),
                                     1e-12 * matScale});
                if (std::abs(z - distinct[k]) <= tol) {
                    ++algebraic[k];
                    found = true;
                    break;
                }
            }
            if (!found) {
                distinct.push_back(z);
                algebraic.push_back(1);
            }
        }
        int geometricTotal = 0;
        for (size_t k = 0; k < distinct.size(); ++k) {
            const CVec v = complexEigenvector(A, distinct[k]);
            if (!v.empty()) {
                pairs.push_back({distinct[k], v});
                ++geometricTotal;
            }
            if (algebraic[k] > 1 && !v.empty()) {
                // Try to complete the eigenspace for a repeated eigenvalue.
                CMatD B = toComplex(A);
                for (int i = 0; i < n; ++i) B[i][i] -= distinct[k];
                const double tol = 1e-9 * matScale;
                std::vector<int> pivots;
                CMatD R;
                const int rank = complexRref(B, tol, pivots, R);
                for (int freeCol = 0; freeCol < n; ++freeCol) {
                    if (std::find(pivots.begin(), pivots.end(), freeCol) !=
                        pivots.end())
                        continue;
                    CVec w(n, 0.0);
                    w[freeCol] = 1.0;
                    for (int i = 0; i < rank; ++i)
                        w[pivots[i]] = -R[i][freeCol];
                    double nw = 0.0;
                    for (const auto& z : w) nw += std::norm(z);
                    nw = std::sqrt(nw);
                    if (nw < 1e-12) continue;
                    for (auto& z : w) z /= nw;
                    bool duplicate = false;
                    for (const auto& old : pairs)
                        if (old.v.size() == w.size()) {
                            std::complex<double> overlap = 0.0;
                            for (size_t i = 0; i < w.size(); ++i)
                                overlap += std::conj(old.v[i]) * w[i];
                            if (std::abs(overlap) > 1.0 - 1e-8) duplicate = true;
                        }
                    if (!duplicate) {
                        pairs.push_back({distinct[k], w});
                        ++geometricTotal;
                    }
                }
            }
        }
        if (geometricTotal < n) r.warnings.push_back("warning.matrix_defective");
    }
    std::string vecText;
    for (size_t k = 0; k < pairs.size(); ++k) {
        if (k) vecText += ",   ";
        vecText += "v_" + std::to_string(k + 1) + " = (";
        for (int i = 0; i < n; ++i) {
            if (i) vecText += ", ";
            vecText += complexText(pairs[k].v[i].real(), pairs[k].v[i].imag(), 6);
        }
        vecText += ")";
    }
    if (!vecText.empty()) {
        addStep(r, "step.title.find_the_eigenvectors", Sym(vecText),
                "step.note.eigenvectors_solve_a_minus_lambda_i_v_0");
    }
    bool residualsOk = !pairs.empty();
    for (const auto& pair : pairs) {
        if (!complexAvMinusLambdaVSmall(A, pair.v, pair.lambda))
            residualsOk = false;
    }
    addCheck(r, "check.eigenvectors_satisfy_av_lambda_v", residualsOk, "", "",
             "A v = lambda v");
    if (denseSymmetric(A)) {
        addCheck(r, "check.eigenvectors_are_independent",
                 (int)pairs.size() == n && residualsOk, "", "",
                 "orthonormal eigenvectors");
    }
    r.solution = Sym(eigenValueText(values));
    for (size_t i = 0; i < values.size(); ++i)
        r.functions.push_back("lambda_" + std::to_string(i + 1) + " = " +
                              complexText(values[i].real(), values[i].imag(), 8));
    for (size_t k = 0; k < pairs.size(); ++k) {
        std::string line = "v_" + std::to_string(k + 1) + " = (";
        for (int i = 0; i < n; ++i) {
            if (i) line += ", ";
            line += complexText(pairs[k].v[i].real(), pairs[k].v[i].imag(), 6);
        }
        line += ")";
        r.functions.push_back(line);
    }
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

// ================================================================ sparse topics
Result linalgSparseSolve(const TopicRequest& req) {
    Result r;
    baseId(r, "linalg_sparse_solve", "x");
    const std::string matrixRaw =
        req.matrixText("matrix", "1 1 4\n1 2 1\n2 1 1\n2 2 3");
    const std::string rhsRaw = req.text("rhs", "5, 4");
    if (looksComplexText(matrixRaw) || looksComplexText(rhsRaw))
        return linalgSparseSolveComplex(req);
    SparseMatrix A;
    bool hadHeader = false;
    std::string code;
    if (!parseSparseMatrix(matrixRaw, A, code, hadHeader)) {
        failCode(r, code);
        return r;
    }
    DVec b;
    if (!parseNumericVectorText(rhsRaw, b, code, A.n)) {
        failCode(r, code);
        return r;
    }
    if ((int)b.size() != A.n) {
        failCode(r, "linalg_dimension_mismatch");
        return r;
    }
    const std::string method = lowerAscii(req.text("method", "bicgstab"));
    std::string solver = method;
    std::string preName = lowerAscii(req.text("preconditioner", "none"));
    if (method == "preconditioned") {
        solver = "auto";
        if (preName == "none") preName = "auto";
    } else if (method == "pcg" || method == "preconditioned_cg" ||
               method == "ic0") {
        solver = "cg";
        preName = "ic0";
    } else if (method == "preconditioned_gmres") {
        solver = "gmres";
        preName = "ilu0";
    } else if (method == "preconditioned_bicgstab" || method == "pilu" ||
               method == "ilu0") {
        solver = "bicgstab";
        preName = "ilu0";
    }
    const bool validSolver =
        solver == "cg" || solver == "gmres" || solver == "jacobi" ||
        solver == "gauss_seidel" || solver == "gs" ||
        solver == "bicgstab" || solver == "auto";
    const bool validPre = preName == "none" || preName == "ic0" ||
                          preName == "ilu0" || preName == "auto";
    if (!validSolver || !validPre) {
        failCode(r, "linalg_bad_method");
        return r;
    }
    const double tol = std::max(1e-14, std::min(1e-2, req.number("tol", 1e-8)));
    const int maxIter = clampedInt(req.number("max_iter", 2000), 1, 100000);
    addStep(r, "step.title.write_the_matrix",
            Sym("A: " + std::to_string(A.n) + " x " + std::to_string(A.n) +
                ", nnz = " + std::to_string(A.nnz()) + ",   method = " + method));
    SparsePrecond pre;
    bool usePre = false;
    if (preName == "ic0") {
        if (!buildIC0(A, pre, code)) {
            failCode(r, code);
            return r;
        }
        usePre = true;
    } else if (preName == "ilu0") {
        if (!buildILU0(A, pre, code)) {
            failCode(r, code);
            return r;
        }
        usePre = true;
    } else if (preName == "auto") {
        if (solver == "auto" || solver == "cg") {
            if (buildIC0(A, pre, code)) {
                usePre = true;
                solver = "cg";
            } else if (solver == "cg") {
                if (!buildILU0(A, pre, code)) {
                    failCode(r, code);
                    return r;
                }
                usePre = true;
            } else {
                solver = "bicgstab";
                if (!buildILU0(A, pre, code)) {
                    failCode(r, code);
                    return r;
                }
                usePre = true;
            }
        } else {
            if (!buildILU0(A, pre, code)) {
                failCode(r, code);
                return r;
            }
            usePre = true;
        }
    }
    if (solver == "auto") {
        if (buildIC0(A, pre, code)) {
            usePre = true;
            solver = "cg";
        } else if (buildILU0(A, pre, code)) {
            usePre = true;
            solver = "bicgstab";
        } else {
            failCode(r, code);
            return r;
        }
    }
    IterResult res;
    if (solver == "cg") {
        res = sparseCg(A, b, tol, maxIter, usePre ? &pre : nullptr);
    } else if (solver == "gmres") {
        res = sparseGmres(A, b, tol, maxIter,
                          clampedInt(req.number("restart", 30), 2, 200),
                          usePre ? &pre : nullptr);
    } else if (solver == "jacobi") {
        res = sparseRelaxation(A, b, tol, maxIter, false);
    } else if (solver == "gauss_seidel" || solver == "gs") {
        res = sparseRelaxation(A, b, tol, maxIter, true);
    } else {
        res = sparseBiCGStab(A, b, tol, maxIter, usePre ? &pre : nullptr);
    }
    if (usePre) {
        r.functions.push_back(std::string("preconditioner = ") +
                              (pre.kind == SparsePrecond::Kind::IC0 ? "ic0"
                                                                    : "ilu0"));
    }
    const double rawBnorm = vectorNorm2(b);
    addStep(r, "step.title.run_the_algorithm",
            Sym("iterations = " + std::to_string(res.iterations) +
                ",   ||A x - b|| = " + numStr(res.residual, 8)),
            "step.note.iterative_methods_trade_storage_for_iterations");
    if (!res.converged || res.breakdown) {
        // A refused topic reports no checks (D-021); the residual lives in the
        // error detail, not in a failing certificate.
        r.checks.clear();
        r.ok = false;
        r.verified = false;
        r.errorCode = res.breakdown ? "linalg_iterative_diverged"
                                    : "linalg_iterative_not_converged";
        r.errorDetail = "||A x - b|| = " + numStr(res.residual, 6) +
                        ", tolerance = " + numStr(tol * rawBnorm, 6);
        return r;
    }
    const double checkTol = rawBnorm == 0.0 ? 0.0 : 1e-5 * rawBnorm;
    addCheck(r, "check.iterative_residual_is_small",
             res.residual <= checkTol, "", "",
             "||A x - b|| = " + numStr(res.residual, 6));
    r.hasNumeric = true;
    r.numericValue = res.residual;
    r.solution = Sym("x = " + numericVectorText(res.x) +
                     ",   ||A x - b|| = " + numStr(res.residual, 6));
    fillApproxVector(r, "x", res.x);
    r.functions.push_back("iterations = " + std::to_string(res.iterations));
    r.functions.push_back("residual = " + numStr(res.residual, 8));
    return r;
}

Result linalgSparsePower(const TopicRequest& req) {
    Result r;
    baseId(r, "linalg_sparse_power", "lambda");
    SparseMatrix A;
    bool hadHeader = false;
    std::string code;
    if (!parseSparseMatrix(req.matrixText("matrix",
                                          "1 1 2\n1 2 1\n2 1 1\n2 2 2"),
                           A, code, hadHeader)) {
        failCode(r, code);
        return r;
    }
    const std::string method = req.text("method", "power");
    const bool isInverse =
        (method == "inverse" || method == "inverse_iteration");
    if (!isInverse && method != "power" && method != "power_iteration") {
        failCode(r, "linalg_bad_method");
        return r;
    }
    const int maxIter = clampedInt(req.number("max_iter", 1000), 1, 100000);
    const double tol = std::max(1e-14, std::min(1e-3, req.number("tol", 1e-8)));
    addStep(r, "step.title.write_the_matrix",
            Sym("A: " + std::to_string(A.n) + " x " + std::to_string(A.n) +
                ", nnz = " + std::to_string(A.nnz()) +
                ",   method = " + method));
    // A non-uniform deterministic start avoids the all-ones vector being an
    // exact eigenvector of common symmetric stencils (e.g. a 1-D Laplacian),
    // which would converge to a subdominant eigenvalue.
    DVec x(A.n, 0.0);
    for (int i = 0; i < A.n; ++i) x[i] = 1.0 + 0.5 * (i + 1) / (double)A.n;
    {
        const double norm0 = vectorNorm2(x);
        for (double& v : x) v /= norm0;
    }
    double lambda = 0.0;
    bool converged = false;
    bool breakdown = false;
    int iterations = 0;
    double residual = 0.0;
    for (int it = 1; it <= maxIter; ++it) {
        iterations = it;
        DVec y;
        if (isInverse) {
            IterResult solve = sparseBiCGStab(A, x, 1e-12, 1000);
            if (!solve.converged) {
                breakdown = true;
                break;
            }
            y = solve.x;
        } else {
            y = sparseMultiply(A, x);
        }
        const double ynorm = vectorNorm2(y);
        if (!(ynorm > 1e-300)) {
            breakdown = true;
            break;
        }
        double dot = 0.0;
        for (int i = 0; i < A.n; ++i) dot += x[i] * y[i];
        if (isInverse && std::fabs(dot) <= 1e-15 * ynorm) {
            breakdown = true;
            break;
        }
        lambda = isInverse ? (1.0 / dot) : dot;
        if (!std::isfinite(lambda)) {
            breakdown = true;
            break;
        }
        const double align = dot < 0.0 ? -1.0 : 1.0;
        for (int i = 0; i < A.n; ++i) y[i] = align * y[i] / ynorm;
        double diff = 0.0;
        for (int i = 0; i < A.n; ++i) diff += (y[i] - x[i]) * (y[i] - x[i]);
        x = y;
        residual = 0.0;
        DVec ax = sparseMultiply(A, x);
        for (int i = 0; i < A.n; ++i) {
            const double d = ax[i] - lambda * x[i];
            residual += d * d;
        }
        residual = std::sqrt(residual);
        if (residual <= tol * std::max(1.0, std::fabs(lambda)) &&
            std::sqrt(diff) <= tol) {
            converged = true;
            break;
        }
    }
    addStep(r, "step.title.run_the_algorithm",
            Sym("lambda = " + numStr(lambda, 8) + ",   iterations = " +
                std::to_string(iterations) + ",   ||A v - lambda v|| = " +
                numStr(residual, 8)),
            "step.note.power_iteration_follows_the_dominant_eigenvector");
    if (!converged || breakdown) {
        r.checks.clear();
        r.ok = false;
        r.verified = false;
        r.errorCode = "linalg_power_iteration_not_converged";
        r.errorDetail = "||A v - lambda v|| = " + numStr(residual, 6);
        return r;
    }
    addCheck(r, "check.eigenvectors_satisfy_av_lambda_v",
             residual <= 1e-5 * std::max(1.0, std::fabs(lambda)), "", "",
             "||A v - lambda v|| = " + numStr(residual, 6));
    r.solution = Sym("lambda = " + numStr(lambda, 8) + ",   v = " +
                     numericVectorText(x));
    r.functions.push_back("lambda = " + numStr(lambda, 8));
    fillApproxVector(r, "v", x);
    r.functions.push_back("iterations = " + std::to_string(iterations));
    r.functions.push_back("residual = " + numStr(residual, 8));
    return r;
}

} // namespace linalg_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

namespace linalg_adv {
namespace {

SparseSolveResult runSparseSolver(const linalg_detail::SparseMatrix& A,
                                  const DVec& b,
                                  const std::string& methodArg,
                                  const std::string& preArg, double tolArg,
                                  int maxIterArg, int restartArg) {
    SparseSolveResult out;
    out.size = A.n;
    out.nnz = static_cast<int>(A.nnz());
    if (static_cast<int>(b.size()) != A.n) {
        out.code = "linalg_dimension_mismatch";
        return out;
    }
    std::string method = methodArg;
    for (char& c : method)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    std::string solver = method;
    std::string preName = preArg;
    for (char& c : preName)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (preName.empty()) preName = "auto";
    if (method == "preconditioned" || method == "preconditioned_solve") {
        solver = "auto";
        if (preName == "none") preName = "auto";
    } else if (method == "pcg" || method == "preconditioned_cg" ||
               method == "ic0") {
        solver = "cg";
        preName = "ic0";
    } else if (method == "preconditioned_gmres" || method == "pgmres") {
        solver = "gmres";
        preName = "ilu0";
    } else if (method == "preconditioned_bicgstab" || method == "pilu" ||
               method == "ilu0") {
        solver = "bicgstab";
        preName = "ilu0";
    }
    const bool validSolver =
        solver == "cg" || solver == "gmres" || solver == "jacobi" ||
        solver == "gauss_seidel" || solver == "gs" ||
        solver == "bicgstab" || solver == "auto";
    const bool validPre = preName == "none" || preName == "ic0" ||
                          preName == "ilu0" || preName == "auto";
    if (!validSolver || !validPre) {
        out.code = "linalg_bad_method";
        return out;
    }
    const double tol = std::max(1e-14, std::min(1e-2, tolArg));
    const int maxIter = std::max(1, std::min(100000, maxIterArg));
    const int restart = std::max(2, std::min(200, restartArg));
    linalg_detail::SparsePrecond pre;
    bool usePre = false;
    std::string code;
    if (preName == "ic0") {
        if (!linalg_detail::buildIC0(A, pre, code)) {
            out.code = code;
            return out;
        }
        usePre = true;
    } else if (preName == "ilu0") {
        if (!linalg_detail::buildILU0(A, pre, code)) {
            out.code = code;
            return out;
        }
        usePre = true;
    } else if (preName == "auto") {
        if (solver == "auto" || solver == "cg") {
            if (linalg_detail::buildIC0(A, pre, code)) {
                usePre = true;
                solver = "cg";
            } else if (solver == "cg") {
                if (!linalg_detail::buildILU0(A, pre, code)) {
                    out.code = code;
                    return out;
                }
                usePre = true;
            } else {
                solver = "bicgstab";
                if (!linalg_detail::buildILU0(A, pre, code)) {
                    out.code = code;
                    return out;
                }
                usePre = true;
            }
        } else {
            if (!linalg_detail::buildILU0(A, pre, code)) {
                out.code = code;
                return out;
            }
            usePre = true;
        }
    }
    if (solver == "auto") {
        if (linalg_detail::buildIC0(A, pre, code)) {
            usePre = true;
            solver = "cg";
        } else if (linalg_detail::buildILU0(A, pre, code)) {
            usePre = true;
            solver = "bicgstab";
        } else {
            out.code = code;
            return out;
        }
    }
    auto res = linalg_detail::sparseBiCGStab(A, b, tol, maxIter,
                                             usePre ? &pre : nullptr);
    if (solver == "cg")
        res = linalg_detail::sparseCg(A, b, tol, maxIter,
                                      usePre ? &pre : nullptr);
    else if (solver == "gmres")
        res = linalg_detail::sparseGmres(A, b, tol, maxIter, restart,
                                         usePre ? &pre : nullptr);
    else if (solver == "jacobi")
        res = linalg_detail::sparseRelaxation(A, b, tol, maxIter, false);
    else if (solver == "gauss_seidel" || solver == "gs")
        res = linalg_detail::sparseRelaxation(A, b, tol, maxIter, true);
    out.x = res.x;
    out.residual = res.residual;
    out.iterations = res.iterations;
    out.preconditioner = usePre
                             ? (pre.kind == linalg_detail::SparsePrecond::Kind::IC0
                                    ? "ic0"
                                    : "ilu0")
                             : "none";
    if (!res.converged || res.breakdown) {
        out.code = res.breakdown ? "linalg_iterative_diverged"
                                 : "linalg_iterative_not_converged";
        return out;
    }
    out.ok = true;
    return out;
}

} // namespace

SparseSolveResult sparsePreconditionedSolve(const DMat& A, const DVec& b,
                                            const std::string& method,
                                            const std::string& preconditioner,
                                            double tol, int maxIter,
                                            int restart) {
    SparseSolveResult out;
    if (A.empty() || A.front().empty()) {
        out.code = "linalg_bad_matrix";
        return out;
    }
    const int n = static_cast<int>(A.size());
    for (const auto& row : A)
        if (static_cast<int>(row.size()) != n) {
            out.code = "linalg_not_square";
            return out;
        }
    linalg_detail::SparseMatrix S;
    S.n = n;
    S.rowPtr.assign(n + 1, 0);
    for (int i = 0; i < n; ++i) {
        for (int j = 0; j < n; ++j) {
            if (!std::isfinite(A[i][j])) {
                out.code = "linalg_numeric_required";
                return out;
            }
            if (A[i][j] != 0.0) {
                S.col.push_back(j);
                S.val.push_back(A[i][j]);
            }
        }
        S.rowPtr[i + 1] = static_cast<int>(S.col.size());
    }
    return runSparseSolver(S, b, method, preconditioner, tol, maxIter, restart);
}

SparseSolveResult sparsePreconditionedSolveText(
    const std::string& matrix, const std::string& rhs,
    const std::string& method, const std::string& preconditioner, double tol,
    int maxIter, int restart) {
    DMat dense;
    std::string code;
    if (parseRealMatrix(matrix, dense, code) && !dense.empty() &&
        dense.size() == dense.front().size()) {
        DVec b;
        if (!parseRealVector(rhs, b, code, 400)) {
            SparseSolveResult out;
            out.code = code;
            return out;
        }
        return sparsePreconditionedSolve(dense, b, method, preconditioner, tol,
                                         maxIter, restart);
    }
    linalg_detail::SparseMatrix S;
    bool hadHeader = false;
    if (!linalg_detail::parseSparseMatrix(matrix, S, code, hadHeader)) {
        SparseSolveResult out;
        out.code = code.empty() ? "linalg_bad_matrix" : code;
        return out;
    }
    DVec b;
    if (!linalg_adv::parseRealVector(rhs, b, code, 400)) {
        SparseSolveResult out;
        out.code = code;
        return out;
    }
    return runSparseSolver(S, b, method, preconditioner, tol, maxIter, restart);
}

} // namespace linalg_adv

} // namespace ode
