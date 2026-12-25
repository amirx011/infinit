// infinit — advanced linear algebra: parsing, formatting and dense helpers.
// SPDX-License-Identifier: Apache-2.0

#include "algebra/linear_algebra/advanced_linear.hpp"
#include "algebra/linear_algebra/advanced_linear_detail.hpp"
#include "algebra/linear_algebra/internal.hpp"

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdio>
#include <limits>
#include <string>
#include <utility>
#include <vector>

namespace ode {
namespace linalg_adv {

namespace {

bool evalComplexEx(const Ex& e, C& out) {
    if (!e) return false;
    switch (e->kind) {
        case Kind::Num:
            out = C(e->num.toDouble(), 0.0);
            return std::isfinite(out.real());
        case Kind::Sym:
            if (e->name == "i" || e->name == "j")
                out = C(0.0, 1.0);
            else if (e->name == "pi")
                out = C(kPi, 0.0);
            else if (e->name == "e")
                out = C(std::exp(1.0), 0.0);
            else
                return false;
            return true;
        case Kind::Add: {
            C sum(0.0, 0.0);
            for (const Ex& a : e->args) {
                C term;
                if (!evalComplexEx(a, term)) return false;
                sum += term;
            }
            out = sum;
            return true;
        }
        case Kind::Mul: {
            C prod(1.0, 0.0);
            for (const Ex& a : e->args) {
                C term;
                if (!evalComplexEx(a, term)) return false;
                prod *= term;
            }
            out = prod;
            return true;
        }
        case Kind::Pow: {
            if (e->args.size() != 2) return false;
            C base, expo;
            if (!evalComplexEx(e->args[0], base) ||
                !evalComplexEx(e->args[1], expo))
                return false;
            if (base == C(0.0, 0.0)) {
                if (expo == C(0.0, 0.0)) {
                    out = C(1.0, 0.0);
                    return true;
                }
                if (expo.imag() == 0.0 && expo.real() > 0.0) {
                    out = C(0.0, 0.0);
                    return true;
                }
                return false;
            }
            out = std::pow(base, expo);
            return detail::finiteC(out);
        }
        case Kind::Func: {
            C arg;
            if (e->args.size() == 1 && evalComplexEx(e->args[0], arg)) {
                if (e->name == "sqrt") {
                    out = std::sqrt(arg);
                    return detail::finiteC(out);
                }
                if (e->name == "exp") {
                    out = std::exp(arg);
                    return detail::finiteC(out);
                }
                if (e->name == "ln" || e->name == "log") {
                    out = std::log(arg);
                    return detail::finiteC(out);
                }
                if (e->name == "abs") {
                    out = C(std::abs(arg), 0.0);
                    return true;
                }
                if (e->name == "arg" || e->name == "angle") {
                    out = C(std::arg(arg), 0.0);
                    return true;
                }
                if (e->name == "conj") {
                    out = std::conj(arg);
                    return true;
                }
                if (e->name == "re" || e->name == "real") {
                    out = C(arg.real(), 0.0);
                    return true;
                }
                if (e->name == "im" || e->name == "imag") {
                    out = C(arg.imag(), 0.0);
                    return true;
                }
                if (e->name == "sin") {
                    out = std::sin(arg);
                    return detail::finiteC(out);
                }
                if (e->name == "cos") {
                    out = std::cos(arg);
                    return detail::finiteC(out);
                }
            }
            if (e->args.size() == 2 && e->name == "pow") {
                C a, b;
                if (!evalComplexEx(e->args[0], a) ||
                    !evalComplexEx(e->args[1], b))
                    return false;
                out = std::pow(a, b);
                return detail::finiteC(out);
            }
            return false;
        }
    }
    return false;
}

bool convertMatrix(const std::string& raw, std::vector<std::vector<Ex>>& M,
                   std::string& code, int maxN) {
    if (raw.size() > 2000000) {
        code = "linalg_too_large";
        return false;
    }
    if (!linalg_detail::parseMatrixText(raw, M, code, maxN)) return false;
    if (M.empty() || M.front().empty()) {
        code = "linalg_bad_matrix";
        return false;
    }
    if ((int)M.size() > maxN || (int)M.front().size() > maxN) {
        code = "linalg_too_large";
        return false;
    }
    code.clear();
    return true;
}

} // namespace

bool parseComplexMatrix(const std::string& raw, CMat& A, std::string& code,
                        int maxN) {
    std::vector<std::vector<Ex>> M;
    if (!convertMatrix(raw, M, code, maxN)) return false;
    A.assign(M.size(), std::vector<C>(M.front().size(), C(0.0, 0.0)));
    for (size_t i = 0; i < M.size(); ++i) {
        for (size_t j = 0; j < M[i].size(); ++j) {
            C z;
            if (!evalComplexEx(M[i][j], z) || !detail::finiteC(z)) {
                code = "linalg_numeric_required";
                A.clear();
                return false;
            }
            A[i][j] = z;
        }
    }
    code.clear();
    return true;
}

bool parseComplexVector(const std::string& raw, CVec& v, std::string& code,
                        int maxN) {
    CMat M;
    if (!parseComplexMatrix(raw, M, code, maxN)) return false;
    v.clear();
    if (M.size() == 1) {
        v = M.front();
    } else if (M.front().size() == 1) {
        v.reserve(M.size());
        for (const auto& row : M) v.push_back(row.front());
    } else {
        code = "linalg_bad_rhs";
        return false;
    }
    if (v.empty() || (int)v.size() > maxN) {
        code = v.empty() ? "linalg_bad_rhs" : "linalg_too_large";
        return false;
    }
    code.clear();
    return true;
}

bool parseRealMatrix(const std::string& raw, DMat& A, std::string& code,
                     int maxN) {
    std::vector<std::vector<Ex>> M;
    if (!convertMatrix(raw, M, code, maxN)) return false;
    A.assign(M.size(), DVec(M.front().size(), 0.0));
    for (size_t i = 0; i < M.size(); ++i) {
        for (size_t j = 0; j < M[i].size(); ++j) {
            C z;
            if (!evalComplexEx(M[i][j], z) || !detail::finiteC(z) ||
                std::fabs(z.imag()) >
                    1e-12 * std::max(detail::kTiny, std::abs(z))) {
                code = "linalg_numeric_required";
                A.clear();
                return false;
            }
            A[i][j] = z.real();
        }
    }
    code.clear();
    return true;
}

bool parseRealVector(const std::string& raw, DVec& v, std::string& code,
                     int maxN) {
    DMat M;
    if (!parseRealMatrix(raw, M, code, maxN)) return false;
    v.clear();
    if (M.size() == 1) {
        v = M.front();
    } else if (M.front().size() == 1) {
        v.reserve(M.size());
        for (const auto& row : M) v.push_back(row.front());
    } else {
        code = "linalg_bad_rhs";
        return false;
    }
    if (v.empty() || (int)v.size() > maxN) {
        code = v.empty() ? "linalg_bad_rhs" : "linalg_too_large";
        return false;
    }
    code.clear();
    return true;
}

std::string complexNumberText(const C& z, int digits, double scale) {
    if (!detail::finiteC(z)) return std::isnan(z.real()) || std::isnan(z.imag())
                                       ? "nan"
                                       : "infinity";
    const double ref = std::max({1e-13, scale, std::fabs(z.real()),
                                 std::fabs(z.imag())});
    if (std::fabs(z.imag()) <= 1e-12 * ref)
        return linalg_detail::numStr(z.real(), digits, scale);
    if (std::fabs(z.real()) <= 1e-12 * ref) {
        const double im = z.imag();
        if (std::fabs(im - 1.0) <= 1e-12 * ref) return "i";
        if (std::fabs(im + 1.0) <= 1e-12 * ref) return "-i";
        return linalg_detail::numStr(im, digits, scale) + "*i";
    }
    const std::string sign = z.imag() >= 0.0 ? " + " : " - ";
    return linalg_detail::numStr(z.real(), digits, scale) + sign +
           linalg_detail::numStr(std::fabs(z.imag()), digits, scale) + "*i";
}

Ex complexEx(const C& z, double scale) {
    if (!detail::finiteC(z)) {
        if (!std::isfinite(z.real()) || !std::isfinite(z.imag()))
            return Sym("nan");
    }
    // Emit a plain expression that the app's LaTeX printer understands.
    const double ref = std::max({1e-300, scale, std::fabs(z.real()),
                                 std::fabs(z.imag())});
    if (std::fabs(z.imag()) <= 1e-12 * ref) {
        if (z.real() == 0.0) return Num(0);
        return linalg_detail::approxEx(z.real());
    }
    if (std::fabs(z.real()) <= 1e-12 * ref) {
        if (std::fabs(z.imag() - 1.0) <= 1e-12 * ref) return Sym("i");
        if (std::fabs(z.imag() + 1.0) <= 1e-12 * ref) return Mul(Num(-1), Sym("i"));
        if (z.imag() < 0.0)
            return Mul(Num(-1),
                       Mul(linalg_detail::approxEx(-z.imag()), Sym("i")));
        Ex im = linalg_detail::approxEx(z.imag());
        return Mul(im, Sym("i"));
    }
    Ex re = linalg_detail::approxEx(z.real());
    Ex im = linalg_detail::approxEx(std::fabs(z.imag()));
    Ex term = Mul(im, Sym("i"));
    return z.imag() >= 0.0 ? Add(re, term) : Add(re, Mul(Num(-1), term));
}

std::vector<std::vector<Ex>> complexMatrixEx(const CMat& A, double scale) {
    std::vector<std::vector<Ex>> out(A.size());
    for (size_t i = 0; i < A.size(); ++i) {
        out[i].reserve(A[i].size());
        for (size_t j = 0; j < A[i].size(); ++j)
            out[i].push_back(complexEx(A[i][j], scale));
    }
    return out;
}

std::vector<Ex> complexVectorEx(const CVec& v, double scale) {
    std::vector<Ex> out;
    out.reserve(v.size());
    for (const C& z : v) out.push_back(complexEx(z, scale));
    return out;
}

std::string complexMatrixText(const CMat& A, int digits, double scale) {
    std::string s = "[";
    for (size_t i = 0; i < A.size(); ++i) {
        if (i) s += "; ";
        s += "[";
        for (size_t j = 0; j < A[i].size(); ++j) {
            if (j) s += ", ";
            s += complexNumberText(A[i][j], digits, scale);
        }
        s += "]";
    }
    return s + "]";
}

std::string realMatrixText(const DMat& A, int digits, double scale) {
    std::string s = "[";
    for (size_t i = 0; i < A.size(); ++i) {
        if (i) s += "; ";
        s += "[";
        for (size_t j = 0; j < A[i].size(); ++j) {
            if (j) s += ", ";
            s += linalg_detail::numStr(A[i][j], digits, scale);
        }
        s += "]";
    }
    return s + "]";
}

std::string realVectorText(const DVec& v, int digits, double scale) {
    std::string s = "[";
    for (size_t i = 0; i < v.size(); ++i) {
        if (i) s += ", ";
        s += linalg_detail::numStr(v[i], digits, scale);
    }
    return s + "]";
}

CMat transposeC(const CMat& A) {
    if (A.empty()) return {};
    const int m = (int)A.size(), n = (int)A.front().size();
    CMat T(n, std::vector<C>(m, C(0.0, 0.0)));
    for (int i = 0; i < m; ++i)
        for (int j = 0; j < n; ++j) T[j][i] = A[i][j];
    return T;
}

CMat adjoint(const CMat& A) {
    CMat H = transposeC(A);
    for (auto& row : H)
        for (C& z : row) z = std::conj(z);
    return H;
}

CMat multiplyC(const CMat& A, const CMat& B) {
    if (A.empty() || B.empty() || A.front().size() != B.size()) return {};
    const int m = (int)A.size(), n = (int)B.front().size(), k = (int)B.size();
    CMat out(m, std::vector<C>(n, C(0.0, 0.0)));
    for (int i = 0; i < m; ++i)
        for (int t = 0; t < k; ++t) {
            const C a = A[i][t];
            if (a == C(0.0, 0.0)) continue;
            for (int j = 0; j < n; ++j) out[i][j] += a * B[t][j];
        }
    return out;
}

CVec multiplyC(const CMat& A, const CVec& x) {
    CVec y(A.size(), C(0.0, 0.0));
    for (size_t i = 0; i < A.size(); ++i) {
        C s(0.0, 0.0);
        for (size_t j = 0; j < A[i].size() && j < x.size(); ++j)
            s += A[i][j] * x[j];
        y[i] = s;
    }
    return y;
}

CMat subtractC(const CMat& A, const CMat& B) {
    if (A.size() != B.size()) return {};
    CMat C = A;
    for (size_t i = 0; i < A.size(); ++i) {
        if (A[i].size() != B[i].size()) return {};
        for (size_t j = 0; j < A[i].size(); ++j) C[i][j] -= B[i][j];
    }
    return C;
}

double frobeniusNorm(const CMat& A) {
    double s = 0.0;
    for (const auto& row : A)
        for (const C& z : row) s += std::norm(z);
    return std::sqrt(s);
}

double maxAbs(const CMat& A) {
    double s = 0.0;
    for (const auto& row : A)
        for (const C& z : row) s = std::max(s, std::abs(z));
    return s;
}

bool allFinite(const CMat& A) {
    for (const auto& row : A)
        for (const C& z : row)
            if (!detail::finiteC(z)) return false;
    return true;
}

C innerProduct(const CVec& u, const CVec& v) {
    C s(0.0, 0.0);
    const size_t n = std::min(u.size(), v.size());
    for (size_t i = 0; i < n; ++i) s += std::conj(u[i]) * v[i];
    return s;
}

bool isHermitian(const CMat& A, double* residual) {
    const int n = (int)A.size();
    if (n == 0 || (int)A.front().size() != n) {
        if (residual) *residual = std::numeric_limits<double>::infinity();
        return false;
    }
    for (const auto& row : A) {
        if ((int)row.size() != n || !allFinite(A)) {
            if (residual) *residual = std::numeric_limits<double>::infinity();
            return false;
        }
    }
    double diff = 0.0;
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j)
            diff += std::norm(A[i][j] - std::conj(A[j][i]));
    diff = std::sqrt(diff);
    const double normA = frobeniusNorm(A);
    const double res = normA > 0.0 ? diff / normA : (diff == 0.0 ? 0.0 : 1.0);
    if (residual) *residual = res;
    return diff <= detail::scaledTol(std::max(detail::kTiny, normA), n, 64.0);
}

bool isUnitary(const CMat& A, double* residual) {
    const int n = (int)A.size();
    if (n == 0 || (int)A.front().size() != n) {
        if (residual) *residual = std::numeric_limits<double>::infinity();
        return false;
    }
    for (const auto& row : A) {
        if ((int)row.size() != n || !allFinite(A)) {
            if (residual) *residual = std::numeric_limits<double>::infinity();
            return false;
        }
    }
    const CMat G = multiplyC(adjoint(A), A);
    double diff = 0.0;
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j)
            diff += std::norm(G[i][j] - (i == j ? C(1.0, 0.0) : C(0.0, 0.0)));
    diff = std::sqrt(diff);
    const double normA = frobeniusNorm(A);
    const double ref = std::max(1.0, normA * normA);
    const double res = diff / ref;
    if (residual) *residual = res;
    return diff <= detail::scaledTol(ref, n, 128.0);
}

namespace detail {

CMat conjugateTranspose(const CMat& A) { return adjoint(A); }

CMat scaleC(const CMat& A, C c) {
    CMat out = A;
    for (auto& row : out)
        for (C& z : row) z *= c;
    return out;
}

bool complexInverseGj(const CMat& A, CMat& inv, double* residual) {
    const int n = (int)A.size();
    if (n == 0 || (int)A.front().size() != n) return false;
    CMat aug(n, std::vector<C>(2 * n, C(0.0, 0.0)));
    const double scale = std::max(kTiny, maxAbs(A));
    const double tol = scaledTol(scale, n, 128.0);
    for (int i = 0; i < n; ++i) {
        for (int j = 0; j < n; ++j) aug[i][j] = A[i][j];
        aug[i][n + i] = C(1.0, 0.0);
    }
    for (int col = 0; col < n; ++col) {
        int pivot = -1;
        double best = tol;
        for (int r = col; r < n; ++r) {
            const double a = std::abs(aug[r][col]);
            if (a > best) {
                best = a;
                pivot = r;
            }
        }
        if (pivot < 0 || !std::isfinite(best)) return false;
        if (pivot != col) std::swap(aug[pivot], aug[col]);
        const C lead = aug[col][col];
        if (!finiteC(lead) || std::abs(lead) <= tol) return false;
        for (int j = 0; j < 2 * n; ++j) aug[col][j] /= lead;
        for (int r = 0; r < n; ++r) {
            if (r == col) continue;
            const C f = aug[r][col];
            if (std::abs(f) <= tol * 0.01) continue;
            for (int j = 0; j < 2 * n; ++j) aug[r][j] -= f * aug[col][j];
        }
    }
    inv.assign(n, std::vector<C>(n, C(0.0, 0.0)));
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j) {
            inv[i][j] = aug[i][n + j];
            if (!finiteC(inv[i][j])) return false;
        }
    if (residual) {
        const CMat I = identityC(n);
        const CMat R = multiplyC(A, inv);
        const double denom = std::max(
            kTiny, frobeniusNorm(A) * frobeniusNorm(inv));
        *residual = std::max(frobeniusNorm(subtractC(R, I)) / denom, 0.0);
    }
    return true;
}

bool complexDet(const CMat& A, C& det, std::string* code) {
    const int n = (int)A.size();
    if (n == 0 || (int)A.front().size() != n) {
        if (code) *code = "linalg_not_square";
        return false;
    }
    for (const auto& row : A) {
        if ((int)row.size() != n) {
            if (code) *code = "linalg_ragged_matrix";
            return false;
        }
    }
    if (!allFinite(A)) {
        if (code) *code = "linalg_numeric_required";
        return false;
    }
    CMat M = A;
    const double scale = std::max(kTiny, maxAbs(A));
    const double tol = scaledTol(scale, n, 128.0);
    C result(1.0, 0.0);
    for (int k = 0; k < n; ++k) {
        int pivot = -1;
        double best = tol;
        for (int r = k; r < n; ++r) {
            const double a = std::abs(M[r][k]);
            if (a > best) {
                best = a;
                pivot = r;
            }
        }
        if (pivot < 0) {
            det = C(0.0, 0.0);
            if (code) code->clear();
            return true;
        }
        if (pivot != k) {
            std::swap(M[pivot], M[k]);
            result = -result;
        }
        const C lead = M[k][k];
        result *= lead;
        for (int r = k + 1; r < n; ++r) {
            const C factor = M[r][k] / lead;
            if (factor == C(0.0, 0.0)) continue;
            for (int j = k + 1; j < n; ++j) M[r][j] -= factor * M[k][j];
        }
    }
    if (!finiteC(result)) {
        if (code) *code = "linalg_unavailable";
        return false;
    }
    det = result;
    if (code) code->clear();
    return true;
}

bool gaussJordanSolve(const CMat& A, const CMat& B, CMat& X,
                      double* residual) {
    const int m = (int)A.size();
    const int n = (int)A.front().size();
    if (m != n || (int)B.size() != n) return false;
    const int rhs = (int)B.front().size();
    CMat aug(n, std::vector<C>(n + rhs, C(0.0, 0.0)));
    for (int i = 0; i < n; ++i) {
        for (int j = 0; j < n; ++j) aug[i][j] = A[i][j];
        for (int j = 0; j < rhs; ++j) aug[i][n + j] = B[i][j];
    }
    const double scale = std::max(kTiny, maxAbs(A));
    const double tol = scaledTol(scale, n, 128.0);
    for (int col = 0; col < n; ++col) {
        int pivot = -1;
        double best = tol;
        for (int r = col; r < n; ++r) {
            const double a = std::abs(aug[r][col]);
            if (a > best) {
                best = a;
                pivot = r;
            }
        }
        if (pivot < 0) return false;
        if (pivot != col) std::swap(aug[pivot], aug[col]);
        const C lead = aug[col][col];
        for (int j = col; j < n + rhs; ++j) aug[col][j] /= lead;
        for (int r = 0; r < n; ++r) {
            if (r == col) continue;
            const C f = aug[r][col];
            if (f == C(0.0, 0.0)) continue;
            for (int j = col; j < n + rhs; ++j) aug[r][j] -= f * aug[col][j];
        }
    }
    X.assign(n, std::vector<C>(rhs, C(0.0, 0.0)));
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < rhs; ++j) {
            X[i][j] = aug[i][n + j];
            if (!finiteC(X[i][j])) return false;
        }
    if (residual) {
        const CMat R = subtractC(multiplyC(A, X), B);
        *residual = frobeniusNorm(R) / std::max(kTiny, frobeniusNorm(B));
    }
    return true;
}

void sortEigenpairs(CVec& values, CMat& vectors, bool descending) {
    const int n = (int)values.size();
    for (int i = 0; i < n; ++i) {
        int best = i;
        for (int j = i + 1; j < n; ++j) {
            const double a = values[j].real(), b = values[best].real();
            const bool better = descending ? (a > b) : (a < b);
            if (better ||
                (a == b && std::fabs(values[j].imag()) <
                               std::fabs(values[best].imag())))
                best = j;
        }
        if (best != i) {
            std::swap(values[i], values[best]);
            for (auto& row : vectors) std::swap(row[i], row[best]);
        }
    }
}

} // namespace detail
} // namespace linalg_adv
} // namespace ode
