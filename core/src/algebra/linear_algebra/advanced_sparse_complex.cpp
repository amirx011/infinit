// infinit — advanced linear algebra: complex sparse matrix routines.
// SPDX-License-Identifier: Apache-2.0

#include "algebra/linear_algebra/internal.hpp"
#include "algebra/linear_algebra/advanced_linear.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <complex>
#include <limits>
#include <string>
#include <utility>
#include <vector>

namespace ode {
namespace linalg_detail {

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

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

namespace {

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

} // namespace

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

} // namespace linalg_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
