// infinit — linear systems of ODEs.
//
// The scope is deliberately exact: rational matrices with rational (or
// quadratic-surd) eigenvalues get a closed-form fundamental matrix, and
// anything else fails with a stable code instead of returning a guess.
// Numerical methods (80) are clearly labelled as such.
// SPDX-License-Identifier: Apache-2.0
#include "differential_equations/ode/linear_systems.hpp"

#include "foundation/expression/expr.hpp"
#include "foundation/numeric/numeric.hpp"
#include "foundation/expression/poly.hpp"
#include "foundation/presentation/topic_common.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <limits>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace ode {
namespace {


using QMat = std::vector<std::vector<Rational>>;


// Zero-snapping threshold for this workbench; the formatter itself lives in
// topic_common.hpp so the rule is stated once.
std::string numStr(double v, int digits = 8) {
    return formatNumber(v, digits, 1e-13);
}

std::string rat(Rational q) { return rationalToString(q); }

// ---------------------------------------------------------------- parsing
bool parseRationalText(const std::string& raw, Rational& out) {
    std::string s = raw;
    while (!s.empty() && std::isspace((unsigned char)s.front())) s.erase(s.begin());
    while (!s.empty() && std::isspace((unsigned char)s.back())) s.pop_back();
    if (s.empty()) return false;
    // The whole cell must be consumed: std::stod("0 1") returns 0 and stops
    // at the space, which would silently read a two-entry row as one entry.
    auto wholeDouble = [](const std::string& text, double& value) {
        size_t used = 0;
        try {
            value = std::stod(text, &used);
        } catch (...) {
            return false;
        }
        return used == text.size() && std::isfinite(value);
    };
    try {
        const size_t slash = s.find('/');
        double a = 0, b = 0;
        if (slash != std::string::npos) {
            if (!wholeDouble(s.substr(0, slash), a) ||
                !wholeDouble(s.substr(slash + 1), b))
                return false;
            if (b == 0.0) return false;
            out = Rational::fromDouble(a, 1000000) /
                  Rational::fromDouble(b, 1000000);
            return true;
        }
        if (!wholeDouble(s, a)) return false;
        out = Rational::fromDouble(a, 1000000);
        return true;
    } catch (const std::exception&) {
        // Non-finite values and doubles outside the exact Rational range are
        // rejected instead of becoming a silent zero or wrapping an int64.
        return false;
    }
}

bool parseMatrixText(const std::string& text, QMat& A) {
    std::string norm = text;
    // The linalg workbenches accept "[[1,2],[3,4]]"; the system workbenches
    // must read the same text, so turn the row separator into ';' before the
    // brackets disappear.
    for (char& c : norm) {
        if (c == '\n' || c == '\r') c = ';';
    }
    // "],[", "], [", "];[" and "]; [" all separate rows.
    for (size_t i = 0; i + 1 < norm.size();) {
        if (norm[i] == ']') {
            size_t j = i + 1;
            while (j < norm.size() && (norm[j] == ' ' || norm[j] == '\t')) ++j;
            if (j < norm.size() && (norm[j] == ',' || norm[j] == ';')) {
                ++j;
                while (j < norm.size() && (norm[j] == ' ' || norm[j] == '\t')) ++j;
                if (j < norm.size() && norm[j] == '[') {
                    norm.replace(i, j - i + 1, ";");
                    continue;
                }
            }
        }
        ++i;
    }
    for (char& c : norm) {
        if (c == '[' || c == ']') c = ' ';
    }
    const int kMaxDimension = 8;
    std::vector<std::vector<Rational>> rows;
    std::stringstream rowStream(norm);
    std::string row;
    while (std::getline(rowStream, row, ';')) {
        std::vector<std::string> cells;
        std::stringstream cellStream(row);
        std::string cell;
        while (std::getline(cellStream, cell, ',')) cells.push_back(cell);
        // A row typed without commas ("0 1") is two entries, not one; but
        // "1 - 2" is a single expression, so split on whitespace only when the
        // whole row does not parse as one value.
        if (cells.size() == 1) {
            Rational whole;
            if (!parseRationalText(cells[0], whole)) {
                cells.clear();
                std::stringstream wordStream(row);
                std::string word;
                while (wordStream >> word) cells.push_back(word);
            }
        }
        std::vector<Rational> values;
        for (const auto& text : cells) {
            if ((int)values.size() >= kMaxDimension) return false;
            Rational q;
            if (!parseRationalText(text, q)) return false;
            values.push_back(q);
        }
        if (!values.empty()) {
            if ((int)rows.size() >= kMaxDimension) return false;
            rows.push_back(values);
        }
    }
    if (rows.empty()) return false;
    const size_t n = rows.size();
    for (const auto& values : rows) {
        if (values.size() != n) return false;
    }
    A = rows;
    return true;
}

std::string matrixText(const QMat& A) {
    std::string s = "[";
    for (size_t i = 0; i < A.size(); ++i) {
        if (i) s += "; ";
        s += "[";
        for (size_t j = 0; j < A[i].size(); ++j) {
            if (j) s += ", ";
            s += rat(A[i][j]);
        }
        s += "]";
    }
    return s + "]";
}

// ---------------------------------------------------------------- matrices
QMat identityMatrix(int n) {
    QMat I(n, std::vector<Rational>(n, Rational(0)));
    for (int i = 0; i < n; ++i) I[i][i] = Rational(1);
    return I;
}

QMat multiplyMatrices(const QMat& A, const QMat& B) {
    const int n = (int)A.size();
    QMat C(n, std::vector<Rational>(n, Rational(0)));
    for (int i = 0; i < n; ++i)
        for (int k = 0; k < n; ++k)
            if (!A[i][k].isZero())
                for (int j = 0; j < n; ++j)
                    C[i][j] = C[i][j] + A[i][k] * B[k][j];
    return C;
}

QMat addMatrices(const QMat& A, const QMat& B) {
    const int n = (int)A.size();
    QMat C(n, std::vector<Rational>(n, Rational(0)));
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j) C[i][j] = A[i][j] + B[i][j];
    return C;
}

QMat scaleMatrix(const QMat& A, Rational s) {
    const int n = (int)A.size();
    QMat C(n, std::vector<Rational>(n, Rational(0)));
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j) C[i][j] = A[i][j] * s;
    return C;
}

QMat matrixPower(const QMat& A, int k) {
    QMat R = identityMatrix((int)A.size());
    for (int i = 0; i < k; ++i) R = multiplyMatrices(R, A);
    return R;
}

std::vector<Rational> matVec(const QMat& A, const std::vector<Rational>& v) {
    std::vector<Rational> out(A.size(), Rational(0));
    for (size_t i = 0; i < A.size(); ++i)
        for (size_t j = 0; j < v.size(); ++j) out[i] = out[i] + A[i][j] * v[j];
    return out;
}

bool isZeroVec(const std::vector<Rational>& v) {
    for (const auto& q : v) if (!q.isZero()) return false;
    return true;
}

Rational matrixTrace(const QMat& A) {
    Rational t = 0;
    for (size_t i = 0; i < A.size(); ++i) t = t + A[i][i];
    return t;
}

Rational matrixDeterminant(QMat M) {
    const int n = (int)M.size();
    Rational det = 1;
    for (int col = 0; col < n; ++col) {
        int pivot = col;
        while (pivot < n && M[pivot][col].isZero()) ++pivot;
        if (pivot == n) return Rational(0);
        if (pivot != col) {
            std::swap(M[pivot], M[col]);
            det = Rational(-det.n, det.d);
        }
        det = det * M[col][col];
        const Rational p = M[col][col];
        for (int row = col + 1; row < n; ++row) {
            if (M[row][col].isZero()) continue;
            const Rational factor = M[row][col] / p;
            for (int j = col; j < n; ++j)
                M[row][j] = M[row][j] - factor * M[col][j];
        }
    }
    return det;
}

bool inverseMatrix(const QMat& A, QMat& inv) {
    const int n = (int)A.size();
    if (n == 0) return false;
    QMat M(n, std::vector<Rational>(2 * n, Rational(0)));
    for (int i = 0; i < n; ++i) {
        for (int j = 0; j < n; ++j) M[i][j] = A[i][j];
        M[i][n + i] = Rational(1);
    }
    for (int col = 0; col < n; ++col) {
        int pivot = col;
        while (pivot < n && M[pivot][col].isZero()) ++pivot;
        if (pivot == n) return false;
        std::swap(M[pivot], M[col]);
        const Rational p = M[col][col];
        for (int j = 0; j < 2 * n; ++j) M[col][j] = M[col][j] / p;
        for (int row = 0; row < n; ++row) {
            if (row == col || M[row][col].isZero()) continue;
            const Rational f = M[row][col];
            for (int j = 0; j < 2 * n; ++j)
                M[row][j] = M[row][j] - f * M[col][j];
        }
    }
    inv.assign(n, std::vector<Rational>(n, Rational(0)));
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j) inv[i][j] = M[i][n + j];
    return true;
}

// Faddeev–LeVerrier: p(r) = r^n + c[1] r^{n-1} + ... + c[n].
Poly characteristicPolynomial(const QMat& A) {
    const int n = (int)A.size();
    Poly p;
    p.c.assign(n + 1, Rational(0));
    p.c[n] = Rational(1);
    QMat M = identityMatrix(n);
    for (int k = 1; k <= n; ++k) {
        const QMat AM = multiplyMatrices(A, M);
        const Rational c = Rational(-matrixTrace(AM).n, matrixTrace(AM).d) / Rational(k);
        p.c[n - k] = c;
        M = addMatrices(AM, scaleMatrix(identityMatrix(n), c));
    }
    p.trim();
    return p;
}

// ---------------------------------------------------------------- nullspace
// Reduced row echelon form over Q; returns the pivot columns.
int rowReduce(QMat& M, std::vector<int>& pivots) {
    const int rows = (int)M.size();
    const int cols = rows ? (int)M[0].size() : 0;
    int rank = 0;
    pivots.clear();
    for (int col = 0; col < cols && rank < rows; ++col) {
        int pivot = rank;
        while (pivot < rows && M[pivot][col].isZero()) ++pivot;
        if (pivot == rows) continue;
        std::swap(M[pivot], M[rank]);
        const Rational p = M[rank][col];
        for (int j = col; j < cols; ++j) M[rank][j] = M[rank][j] / p;
        for (int row = 0; row < rows; ++row) {
            if (row == rank || M[row][col].isZero()) continue;
            const Rational f = M[row][col];
            for (int j = col; j < cols; ++j)
                M[row][j] = M[row][j] - f * M[rank][j];
        }
        pivots.push_back(col);
        ++rank;
    }
    return rank;
}

std::vector<std::vector<Rational>> nullspace(const QMat& A) {
    QMat M = A;
    std::vector<int> pivots;
    const int rank = rowReduce(M, pivots);
    const int n = A.empty() ? 0 : (int)A[0].size();
    std::vector<bool> isPivot(n, false);
    for (int c : pivots) isPivot[c] = true;
    std::vector<std::vector<Rational>> basis;
    for (int freeCol = 0; freeCol < n; ++freeCol) {
        if (isPivot[freeCol]) continue;
        std::vector<Rational> v(n, Rational(0));
        v[freeCol] = Rational(1);
        for (int r = 0; r < rank; ++r)
            v[pivots[r]] = Rational(-M[r][freeCol].n, M[r][freeCol].d);
        basis.push_back(v);
    }
    return basis;
}

int matrixRank(QMat M) {
    std::vector<int> pivots;
    return rowReduce(M, pivots);
}

bool inSpan(const QMat& rows, const std::vector<Rational>& v) {
    const int before = matrixRank(rows);
    QMat extended = rows;
    extended.push_back(v);
    return matrixRank(extended) == before;
}

// ---------------------------------------------------------------- complex rationals for repeated complex eigenvalues
struct CQ {
    Rational re = 0;
    Rational im = 0;
};

CQ cq(Rational r, Rational i = Rational(0)) { return CQ{r, i}; }
bool isCZero(const CQ& z) { return z.re.isZero() && z.im.isZero(); }
CQ cAdd(const CQ& a, const CQ& b) { return CQ{a.re + b.re, a.im + b.im}; }
CQ cSub(const CQ& a, const CQ& b) { return CQ{a.re - b.re, a.im - b.im}; }
CQ cNeg(const CQ& a) { return CQ{Rational(-a.re.n, a.re.d), Rational(-a.im.n, a.im.d)}; }
CQ cMul(const CQ& a, const CQ& b) {
    return CQ{a.re * b.re - a.im * b.im, a.re * b.im + a.im * b.re};
}
CQ cDiv(const CQ& a, const CQ& b) {
    const Rational den = b.re * b.re + b.im * b.im;
    return CQ{(a.re * b.re + a.im * b.im) / den,
              (a.im * b.re - a.re * b.im) / den};
}

using CQMat = std::vector<std::vector<CQ>>;

CQMat addCMatrices(const CQMat& A, const CQMat& B) {
    const int n = (int)A.size();
    CQMat C = A;
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j) C[i][j] = cAdd(A[i][j], B[i][j]);
    return C;
}

CQMat scaleCMatrix(const CQMat& A, const CQ& s) {
    CQMat C = A;
    for (auto& row : C)
        for (auto& v : row) v = cMul(v, s);
    return C;
}

CQMat multiplyCMatrices(const CQMat& A, const CQMat& B) {
    const int n = (int)A.size();
    CQMat C(n, std::vector<CQ>(n, CQ{}));
    for (int i = 0; i < n; ++i)
        for (int k = 0; k < n; ++k)
            if (!isCZero(A[i][k]))
                for (int j = 0; j < n; ++j)
                    C[i][j] = cAdd(C[i][j], cMul(A[i][k], B[k][j]));
    return C;
}

CQMat cIdentity(int n) {
    CQMat I(n, std::vector<CQ>(n, CQ{}));
    for (int i = 0; i < n; ++i) I[i][i] = cq(Rational(1));
    return I;
}

CQMat cMatrixPower(const CQMat& A, int k) {
    CQMat R = cIdentity((int)A.size());
    for (int i = 0; i < k; ++i) R = multiplyCMatrices(R, A);
    return R;
}

std::vector<CQ> cMatVec(const CQMat& A, const std::vector<CQ>& v) {
    std::vector<CQ> out(A.size(), CQ{});
    for (size_t i = 0; i < A.size(); ++i)
        for (size_t j = 0; j < v.size(); ++j)
            out[i] = cAdd(out[i], cMul(A[i][j], v[j]));
    return out;
}

bool isZeroCVec(const std::vector<CQ>& v) {
    for (const auto& z : v)
        if (!isCZero(z)) return false;
    return true;
}

int rowReduceC(CQMat& M, std::vector<int>& pivots) {
    const int rows = (int)M.size();
    const int cols = rows ? (int)M[0].size() : 0;
    int rank = 0;
    pivots.clear();
    for (int col = 0; col < cols && rank < rows; ++col) {
        int pivot = rank;
        while (pivot < rows && isCZero(M[pivot][col])) ++pivot;
        if (pivot == rows) continue;
        std::swap(M[pivot], M[rank]);
        const CQ p = M[rank][col];
        for (int j = col; j < cols; ++j) M[rank][j] = cDiv(M[rank][j], p);
        for (int row = 0; row < rows; ++row) {
            if (row == rank || isCZero(M[row][col])) continue;
            const CQ f = M[row][col];
            for (int j = col; j < cols; ++j)
                M[row][j] = cSub(M[row][j], cMul(f, M[rank][j]));
        }
        pivots.push_back(col);
        ++rank;
    }
    return rank;
}

std::vector<std::vector<CQ>> nullspaceC(const CQMat& A) {
    CQMat M = A;
    std::vector<int> pivots;
    const int rank = rowReduceC(M, pivots);
    const int n = A.empty() ? 0 : (int)A[0].size();
    std::vector<bool> isPivot(n, false);
    for (int c : pivots) isPivot[c] = true;
    std::vector<std::vector<CQ>> basis;
    for (int freeCol = 0; freeCol < n; ++freeCol) {
        if (isPivot[freeCol]) continue;
        std::vector<CQ> v(n, CQ{});
        v[freeCol] = cq(Rational(1));
        for (int r = 0; r < rank; ++r)
            v[pivots[r]] = cNeg(M[r][freeCol]);
        basis.push_back(v);
    }
    return basis;
}

int matrixRankC(CQMat M) {
    std::vector<int> pivots;
    return rowReduceC(M, pivots);
}

bool inSpanC(const CQMat& rows, const std::vector<CQ>& v) {
    const int before = matrixRankC(rows);
    CQMat extended = rows;
    extended.push_back(v);
    return matrixRankC(extended) == before;
}

// General real chain decomposition for a real eigenvalue lambda.
bool realChains(const QMat& A, Rational lambda, int alg,
                std::vector<std::vector<std::vector<Rational>>>& chains) {
    const int n = (int)A.size();
    const QMat N = addMatrices(A, scaleMatrix(identityMatrix(n),
                                              Rational(-lambda.n, lambda.d)));
    QMat used;
    int remaining = alg;
    for (int level = alg; level >= 1 && remaining > 0; --level) {
        const QMat Nl = matrixPower(N, level);
        const QMat Nprev = level > 1 ? matrixPower(N, level - 1) : QMat{};
        const auto candidates = nullspace(Nl);
        for (const auto& w : candidates) {
            if (remaining <= 0) break;
            if (inSpan(used, w)) continue;
            if (level > 1 && isZeroVec(matVec(Nprev, w))) continue;
            std::vector<std::vector<Rational>> chain{w};
            std::vector<Rational> cur = w;
            while (true) {
                const std::vector<Rational> next = matVec(N, cur);
                if (isZeroVec(next)) break;
                chain.push_back(next);
                cur = next;
                if ((int)chain.size() > n) break;
            }
            if ((int)chain.size() > remaining) continue;
            QMat checkUsed = used;
            bool independent = true;
            for (const auto& v : chain) {
                if (inSpan(checkUsed, v)) { independent = false; break; }
                checkUsed.push_back(v);
            }
            if (!independent) continue;
            for (const auto& v : chain) used.push_back(v);
            remaining -= (int)chain.size();
            chains.push_back(std::vector<std::vector<Rational>>(chain.rbegin(), chain.rend()));
        }
    }
    return remaining == 0;
}

// General complex chain decomposition for lambda = alpha + i beta.
bool complexChains(const QMat& A, Rational alpha, Rational beta, int alg,
                   std::vector<std::vector<std::vector<CQ>>>& chains) {
    const int n = (int)A.size();
    CQMat N(n, std::vector<CQ>(n, CQ{}));
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j)
            N[i][j] = cq(A[i][j] - (i == j ? alpha : Rational(0)),
                         i == j ? -beta : Rational(0));
    CQMat used;
    int remaining = alg;
    for (int level = alg; level >= 1 && remaining > 0; --level) {
        const CQMat Nl = cMatrixPower(N, level);
        const CQMat Nprev = level > 1 ? cMatrixPower(N, level - 1) : CQMat{};
        const auto candidates = nullspaceC(Nl);
        for (const auto& w : candidates) {
            if (remaining <= 0) break;
            if (inSpanC(used, w)) continue;
            if (level > 1 && isZeroCVec(cMatVec(Nprev, w))) continue;
            std::vector<std::vector<CQ>> chain{w};
            std::vector<CQ> cur = w;
            while (true) {
                const std::vector<CQ> next = cMatVec(N, cur);
                if (isZeroCVec(next)) break;
                chain.push_back(next);
                cur = next;
                if ((int)chain.size() > n) break;
            }
            if ((int)chain.size() > remaining) continue;
            CQMat checkUsed = used;
            bool independent = true;
            for (const auto& v : chain) {
                if (inSpanC(checkUsed, v)) { independent = false; break; }
                checkUsed.push_back(v);
            }
            if (!independent) continue;
            for (const auto& v : chain) used.push_back(v);
            remaining -= (int)chain.size();
            chains.push_back(std::vector<std::vector<CQ>>(chain.rbegin(), chain.rend()));
        }
    }
    return remaining == 0;
}

// ---------------------------------------------------------------- eigenvalues
struct RootInfo {
    bool complex = false;
    Rational real = 0;      // real part for a complex pair, the root otherwise
    Rational imag = 0;      // positive imaginary part when complex
    bool imagSqrt = false;  // beta is sqrt(-disc)/(2a), not rational
    Ex betaEx;              // symbolic beta when imagSqrt
    int mult = 1;
};

bool exactSquareRootPart(long long value, long long& out) {
    if (value < 0) return false;
    const unsigned long long v = static_cast<unsigned long long>(value);
    unsigned long long r =
        static_cast<unsigned long long>(std::sqrt(static_cast<double>(v)));
    while (r > 0 && r > v / r) --r;
    while ((r + 1) <= v / (r + 1)) ++r;
    if (r > static_cast<unsigned long long>(std::numeric_limits<long long>::max()))
        return false;
    if (r * r != v) return false;
    out = static_cast<long long>(r);
    return true;
}

// Factor the characteristic polynomial into rational linear factors and
// irreducible quadratics.  Irrational roots are reported, never guessed.
bool eigenvalueData(const Poly& ch, std::vector<RootInfo>& roots, std::string& code) {
    roots.clear();
    try {
        std::vector<Factor> factors;
        if (!factorPolynomial(ch, factors) || factors.empty()) {
            code = "unsupported_characteristic_polynomial";
            return false;
        }
        Poly product;
        product.c = {Rational(1)};
        for (const Factor& f : factors)
            product = polyMul(product, polyPow(f.p, f.mult));
        if (product.deg() != ch.deg()) {
            code = "unsupported_characteristic_polynomial";
            return false;
        }
        for (const Factor& f : factors) {
            if (f.p.deg() == 1) {
                RootInfo root;
                root.real = (-f.p.c[0]) / f.p.c[1];
                root.mult = f.mult;
                roots.push_back(root);
            } else if (f.p.deg() == 2) {
                const Rational a = f.p.c[2], b = f.p.c[1], c = f.p.c[0];
                const Rational disc = b * b - Rational(4) * a * c;
                if (disc.isNeg()) {
                    RootInfo pair;
                    pair.complex = true;
                    pair.real = (-b) / (Rational(2) * a);
                    const Rational beta2 = (-disc) / (Rational(4) * a * a);
                    long long bn = 0, bd = 0;
                    if (exactSquareRootPart(beta2.n, bn) &&
                        exactSquareRootPart(beta2.d, bd) && bd > 0) {
                        pair.imag = Rational(bn, bd);
                    } else {
                        pair.imagSqrt = true;
                        pair.betaEx = Sqrt(Num(beta2));
                    }
                    pair.mult = f.mult;
                    roots.push_back(pair);
                } else if (disc.isZero()) {
                    RootInfo root;
                    root.real = (-b) / (Rational(2) * a);
                    root.mult = 2 * f.mult;
                    roots.push_back(root);
                } else {
                    long long sn = 0, sd = 0;
                    if (!exactSquareRootPart(disc.n, sn) ||
                        !exactSquareRootPart(disc.d, sd) || sd <= 0) {
                        code = "irrational_eigenvalues";
                        return false;
                    }
                    const Rational sq(sn, sd);
                    for (int sign = 1; sign >= -1; sign -= 2) {
                        RootInfo root;
                        root.real = ((-b) + Rational(sign) * sq) /
                                    (Rational(2) * a);
                        root.mult = f.mult;
                        roots.push_back(root);
                    }
                }
            } else {
                code = "unsupported_characteristic_polynomial";
                return false;
            }
        }
        return true;
    } catch (const std::exception&) {
        roots.clear();
        code = "unsupported_characteristic_polynomial";
        return false;
    }
}

// ---------------------------------------------------------------- e^{At}
// Each entry of the fundamental matrix is a sum of terms
//   coeff * t^power * exp(alpha t) * [cos|sin](beta t).
struct Term {
    Ex coeff;
    Ex alpha;   // exponent rate
    Ex beta;    // trigonometric frequency
    int power = 0;
    int trig = 0; // 0 none, 1 cos, 2 sin
};

using EntryTerms = std::vector<Term>;
using ExMatrix = std::vector<std::vector<EntryTerms>>;

Ex makeTerm(const Term& term) {
    Ex e = term.coeff;
    if (!e) return nullptr;
    if (term.power > 0) e = Mul(e, Pow(Sym("t"), Num(term.power)));
    if (term.alpha && !term.alpha->isZero())
        e = Mul(e, Fn("exp", {Mul(term.alpha, Sym("t"))}));
    if (term.trig == 1) e = Mul(e, Fn("cos", {Mul(term.beta, Sym("t"))}));
    if (term.trig == 2) e = Mul(e, Fn("sin", {Mul(term.beta, Sym("t"))}));
    return simplify(e);
}

Ex entryEx(const EntryTerms& terms) {
    if (terms.empty()) return Num(0);
    std::vector<Ex> parts;
    parts.reserve(terms.size());
    for (const Term& term : terms) parts.push_back(makeTerm(term));
    return simplify(Add(parts));
}

std::string exEntryText(const EntryTerms& terms) { return toPlain(entryEx(terms)); }

std::string exMatrixText(const ExMatrix& M) {
    std::string s = "[";
    for (size_t i = 0; i < M.size(); ++i) {
        if (i) s += "; ";
        s += "[";
        for (size_t j = 0; j < M[i].size(); ++j) {
            if (j) s += ", ";
            s += exEntryText(M[i][j]);
        }
        s += "]";
    }
    return s + "]";
}

// Spectral projector onto the generalized eigenspace of lambda.
//
// The Lagrange product prod_{j != i} ((A - mu_j I)/(lambda - mu_j))^{m_j}
// only projects when every eigenvalue acts as a scalar, which fails on a
// defective Jordan block.  Use Bezout instead: with
//   q_i(t) = prod_{j != i} (t + lambda - mu_j)^{m_j}
// and p_i(t) = q_i(t)^{-1} mod t^{m_i}, the polynomial
//   E_i = p_i(A - lambda I) q_i(A)
// is the projector.  On the lambda block p_i(N)q_i(N) = I + O(N^{m_i}) = I,
// and on every other generalized eigenspace q_i(A) is already zero.
QMat spectralProjector(const QMat& A, const std::vector<RootInfo>& roots, int index) {
    const int n = (int)A.size();
    const Rational lambda = roots[index].real;
    const int mi = roots[index].mult;

    QMat Qmat = identityMatrix(n);
    std::vector<Rational> qPoly(mi, Rational(0));
    qPoly[0] = Rational(1);

    for (int j = 0; j < (int)roots.size(); ++j) {
        if (j == index) continue;
        const Rational mu = roots[j].real;
        const Rational diff = lambda - mu;
        const QMat shifted =
            addMatrices(A, scaleMatrix(identityMatrix(n), -mu));
        for (int k = 0; k < roots[j].mult; ++k) {
            Qmat = multiplyMatrices(Qmat, shifted);
            // q_i(t) *= (diff + t), truncated at t^{m_i}.
            std::vector<Rational> next(mi, Rational(0));
            for (int p = 0; p < mi; ++p) {
                next[p] = next[p] + qPoly[p] * diff;
                if (p + 1 < mi) next[p + 1] = next[p + 1] + qPoly[p];
            }
            qPoly.swap(next);
        }
    }

    // p_i(t) = 1 / q_i(t) mod t^{m_i}, one coefficient at a time.
    std::vector<Rational> pPoly(mi, Rational(0));
    pPoly[0] = Rational(1) / qPoly[0];
    for (int k = 1; k < mi; ++k) {
        Rational sum(0);
        for (int l = 1; l <= k; ++l) sum = sum + qPoly[l] * pPoly[k - l];
        pPoly[k] = -sum / qPoly[0];
    }

    // E_i = (sum_k p_k (A - lambda I)^k) q_i(A).
    const QMat N = addMatrices(A, scaleMatrix(identityMatrix(n), -lambda));
    QMat Pmat(n, std::vector<Rational>(n, Rational(0)));
    QMat Npow = identityMatrix(n);
    for (int k = 0; k < mi; ++k) {
        Pmat = addMatrices(Pmat, scaleMatrix(Npow, pPoly[k]));
        if (k + 1 < mi) Npow = multiplyMatrices(Npow, N);
    }
    return multiplyMatrices(Pmat, Qmat);
}

// e^{At} for a real spectrum (rational eigenvalues, any multiplicity).
ExMatrix realFundamental(const QMat& A, const std::vector<RootInfo>& roots) {
    const int n = (int)A.size();
    ExMatrix phi(n, std::vector<EntryTerms>(n));
    for (int i = 0; i < (int)roots.size(); ++i) {
        const Rational lambda = roots[i].real;
        const QMat E = spectralProjector(A, roots, i);
        const QMat N = addMatrices(A, scaleMatrix(identityMatrix(n), Rational(-lambda.n, lambda.d)));
        for (int k = 0; k < roots[i].mult; ++k) {
            const QMat Nk = matrixPower(N, k);
            const QMat basis = multiplyMatrices(Nk, E);
            Rational fact = 1;
            for (int f = 2; f <= k; ++f) fact = fact * Rational(f);
            const Rational scale = Rational(1) / fact;
            for (int r = 0; r < n; ++r) {
                for (int c = 0; c < n; ++c) {
                    if (basis[r][c].isZero()) continue;
                    Term term;
                    term.coeff = Num(basis[r][c] * scale);
                    term.alpha = Num(lambda);
                    term.power = k;
                    phi[r][c].push_back(term);
                }
            }
        }
    }
    return phi;
}

// e^{At} for a real 2x2 matrix whose eigenvalues are irrational reals.  The
// Cayley-Hamilton form
//   e^{At} = e^{tau t/2} [ cosh(t sqrt(D)/2) I + (2/sqrt(D)) sinh(...) B ],
//   B = A - (tau/2) I,  D = tau^2 - 4 det,
// is split into two exponentials with the exact roots (tau +- sqrt(D))/2, so
// no irrational number has to be approximated.
ExMatrix irrational2x2Fundamental(const QMat& A, const Rational& disc) {
    const int n = 2;
    ExMatrix phi(n, std::vector<EntryTerms>(n));
    const Rational tau = A[0][0] + A[1][1];
    const Rational halfTau = tau * Rational(1, 2);
    QMat B = addMatrices(A, scaleMatrix(identityMatrix(n),
                                        Rational(-halfTau.n, halfTau.d)));
    const Ex root = Sqrt(Num(disc));
    const Ex invRoot = Pow(root, Num(-1));
    for (int sign = 1; sign >= -1; sign -= 2) {
        Term base;
        base.alpha = Add(Num(halfTau), Mul(Num(Rational(sign, 2)), root));
        for (int r = 0; r < n; ++r) {
            for (int c = 0; c < n; ++c) {
                // e^{At} = (e^{l1 t}(A - l2 I) - e^{l2 t}(A - l1 I)) / (l1 - l2)
                // gives coeff = 1/2 delta_rc + sign * B_rc / sqrt(D).
                Ex coeff = r == c ? Num(Rational(1, 2)) : Num(0);
                if (!B[r][c].isZero()) {
                    coeff = Add(coeff, Mul(Num(Rational(sign)),
                                           Mul(invRoot, Num(B[r][c]))));
                }
                if (coeff->isZero()) continue;
                Term term = base;
                term.coeff = simplify(coeff);
                phi[r][c].push_back(term);
            }
        }
    }
    return phi;
}

// e^{At} for a real 2x2 matrix with a complex pair alpha +- i beta:
//   e^{alpha t} [ cos(beta t) I + sin(beta t) (A - alpha I)/beta ].
ExMatrix complex2x2Fundamental(const QMat& A, const RootInfo& pair) {
    const int n = 2;
    ExMatrix phi(n, std::vector<EntryTerms>(n));
    const Rational alpha = pair.real;
    const Ex beta = pair.imagSqrt ? pair.betaEx : Num(pair.imag);
    const QMat B = addMatrices(A, scaleMatrix(identityMatrix(n),
                                              Rational(-alpha.n, alpha.d)));

    for (int i = 0; i < n; ++i) {
        Term cosTerm;
        cosTerm.coeff = Num(1);
        cosTerm.alpha = Num(alpha);
        cosTerm.beta = beta;
        cosTerm.trig = 1;
        phi[i][i].push_back(cosTerm);
    }
    for (int r = 0; r < n; ++r) {
        for (int c = 0; c < n; ++c) {
            if (B[r][c].isZero()) continue;
            Term sinTerm;
            sinTerm.coeff = Mul(Num(B[r][c]), Pow(beta, Num(-1)));
            sinTerm.alpha = Num(alpha);
            sinTerm.beta = beta;
            sinTerm.trig = 2;
            phi[r][c].push_back(sinTerm);
        }
    }
    return phi;
}

// e^{At} for 3x3 with one real root and one complex pair (each simple).
// The projector onto the real eigenspace is Q(A)/Q(lambda) with
// Q(r) = r^2 - 2 alpha r + alpha^2 + beta^2; the pair gets I - E_real.
ExMatrix mixedFundamental(const QMat& A, const std::vector<RootInfo>& roots,
                          int realIndex, int pairIndex, bool& ok) {
    ok = false;
    const int n = (int)A.size();
    const RootInfo& pair = roots[pairIndex];
    if (pair.imagSqrt) return {};
    const Rational alpha = pair.real;
    const Rational beta = pair.imag;
    const Rational lambda = roots[realIndex].real;
    const Rational qLambda = (lambda - alpha) * (lambda - alpha) + beta * beta;
    if (qLambda.isZero()) return {};
    const QMat A2 = multiplyMatrices(A, A);
    QMat Q = addMatrices(A2, scaleMatrix(A, Rational(-2) * alpha));
    Q = addMatrices(Q, scaleMatrix(identityMatrix(n), alpha * alpha + beta * beta));
    const QMat Ereal = scaleMatrix(Q, Rational(qLambda.d, qLambda.n));
    const QMat Epair = addMatrices(identityMatrix(n), scaleMatrix(Ereal, Rational(-1)));
    const QMat B = multiplyMatrices(
        addMatrices(A, scaleMatrix(identityMatrix(n), Rational(-alpha.n, alpha.d))),
        Epair);

    ExMatrix phi(n, std::vector<EntryTerms>(n));
    for (int r = 0; r < n; ++r)
        for (int c = 0; c < n; ++c) {
            if (!Ereal[r][c].isZero()) {
                Term term;
                term.coeff = Num(Ereal[r][c]);
                term.alpha = Num(lambda);
                phi[r][c].push_back(term);
            }
            if (!Epair[r][c].isZero()) {
                Term term;
                term.coeff = Num(Epair[r][c]);
                term.alpha = Num(alpha);
                term.beta = Num(beta);
                term.trig = 1;
                phi[r][c].push_back(term);
            }
            if (!B[r][c].isZero()) {
                Term term;
                term.coeff = Mul(Num(B[r][c]), Num(Rational(beta.d, beta.n)));
                term.alpha = Num(alpha);
                term.beta = Num(beta);
                term.trig = 2;
                phi[r][c].push_back(term);
            }
        }
    ok = true;
    return phi;
}

struct BasisSolution {
    std::vector<Ex> coords;
    std::string text;
    std::vector<Rational> init;  // real initial vector at t = 0
};

std::string vectorBasisText(const std::vector<Ex>& coords) {
    std::string s = "[";
    for (size_t i = 0; i < coords.size(); ++i) {
        if (i) s += ", ";
        s += toPlain(coords[i]);
    }
    return s + "]";
}

// Real exponential-polynomial basis for one real root; chains are stored from
// the eigenvector to the top of the chain.
bool realRootSolutions(const QMat& A, const RootInfo& root,
                       std::vector<BasisSolution>& out) {
    const int n = (int)A.size();
    std::vector<std::vector<std::vector<Rational>>> chains;
    if (!realChains(A, root.real, root.mult, chains)) return false;
    const Ex t = Sym("t");
    for (const auto& rev : chains) {
        const int m = (int)rev.size();
        for (int k = 1; k <= m; ++k) {
            std::vector<Ex> coords(n, Num(0));
            for (int j = 1; j <= k; ++j) {
                Rational fact = 1;
                for (int f = 2; f <= k - j; ++f) fact = fact * Rational(f);
                Ex factor = Mul(Num(Rational(1) / fact), Pow(t, Num(k - j)));
                for (int c = 0; c < n; ++c) {
                    if (rev[j - 1][c].isZero()) continue;
                    coords[c] = Add(coords[c], Mul(factor, Num(rev[j - 1][c])));
                }
            }
            const Ex expPart = Fn("exp", {Mul(Num(root.real), t)});
            for (int c = 0; c < n; ++c)
                coords[c] = simplify(Mul(expPart, coords[c]));
            out.push_back({coords, vectorBasisText(coords), rev[k - 1]});
        }
    }
    return true;
}

// Real and imaginary parts of the complex exponential-polynomial basis for a
// repeated complex pair alpha +- i beta.  Each complex chain solution produces
// two real vector solutions.
bool complexRootSolutions(const QMat& A, const RootInfo& root,
                          std::vector<BasisSolution>& out) {
    if (root.imagSqrt) return false;
    const int n = (int)A.size();
    std::vector<std::vector<std::vector<CQ>>> chains;
    if (!complexChains(A, root.real, root.imag, root.mult, chains)) return false;
    const Ex t = Sym("t");
    const Ex expPart = Fn("exp", {Mul(Num(root.real), t)});
    const Ex cosT = Fn("cos", {Mul(Num(root.imag), t)});
    const Ex sinT = Fn("sin", {Mul(Num(root.imag), t)});
    for (const auto& rev : chains) {
        const int m = (int)rev.size();
        for (int k = 1; k <= m; ++k) {
            std::vector<Ex> re(n, Num(0)), im(n, Num(0));
            for (int j = 1; j <= k; ++j) {
                Rational fact = 1;
                for (int f = 2; f <= k - j; ++f) fact = fact * Rational(f);
                const Rational scale = Rational(1) / fact;
                const Ex power = Pow(t, Num(k - j));
                for (int c = 0; c < n; ++c) {
                    const CQ v = rev[j - 1][c];
                    if (isCZero(v)) continue;
                    const Ex ur = Mul(Num(v.re * scale), power);
                    const Ex vi = Mul(Num(v.im * scale), power);
                    re[c] = Add(re[c], Add(Mul(ur, cosT),
                                            Mul(Num(-1), vi, sinT)));
                    im[c] = Add(im[c], Add(Mul(ur, sinT), Mul(vi, cosT)));
                }
            }
            std::vector<Ex> reOut(n), imOut(n);
            for (int c = 0; c < n; ++c) {
                reOut[c] = simplify(Mul(expPart, re[c]));
                imOut[c] = simplify(Mul(expPart, im[c]));
            }
            std::vector<Rational> initRe(n, Rational(0)), initIm(n, Rational(0));
            for (int c = 0; c < n; ++c) {
                initRe[c] = rev[k - 1][c].re;
                initIm[c] = rev[k - 1][c].im;
            }
            out.push_back({reOut, vectorBasisText(reOut), initRe});
            out.push_back({imOut, vectorBasisText(imOut), initIm});
        }
    }
    return true;
}

bool buildSolutionBasis(const QMat& A, const std::vector<RootInfo>& roots,
                        std::vector<BasisSolution>& basis, std::string& code) {
    basis.clear();
    for (const RootInfo& root : roots) {
        std::vector<BasisSolution> part;
        bool ok = false;
        if (root.complex) {
            if (root.imagSqrt) {
                code = "irrational_complex_eigenvalues_not_supported";
                return false;
            }
            ok = complexRootSolutions(A, root, part);
        } else {
            ok = realRootSolutions(A, root, part);
        }
        if (!ok) {
            code = "unsupported_eigenvalue_pattern";
            return false;
        }
        basis.insert(basis.end(), part.begin(), part.end());
    }
    const int n = (int)A.size();
    if ((int)basis.size() != n) return false;
    QMat B0(n, std::vector<Rational>(n, Rational(0)));
    for (int col = 0; col < n; ++col)
        for (int row = 0; row < n; ++row) B0[row][col] = basis[col].init[row];
    QMat invB0;
    if (!inverseMatrix(B0, invB0)) return false;
    // Phi(t) = B(t) B(0)^{-1} so that Phi(0) is exactly the identity.
    std::vector<BasisSolution> normalized;
    normalized.reserve(n);
    for (int col = 0; col < n; ++col) {
        BasisSolution ns;
        ns.coords.assign(n, Num(0));
        for (int comp = 0; comp < n; ++comp) {
            for (int k = 0; k < n; ++k) {
                const Rational coeff = invB0[k][col];
                if (coeff.isZero() || !basis[k].coords[comp]) continue;
                ns.coords[comp] = Add(ns.coords[comp],
                                      Mul(Num(coeff), basis[k].coords[comp]));
            }
        }
        for (int row = 0; row < n; ++row)
            ns.coords[row] = simplify(ns.coords[row]);
        ns.init.assign(n, Rational(0));
        ns.init[col] = Rational(1);
        ns.text = vectorBasisText(ns.coords);
        normalized.push_back(std::move(ns));
    }
    basis = std::move(normalized);
    return true;
}

ExMatrix basisToFundamental(const QMat& A, const std::vector<BasisSolution>& basis) {
    const int n = (int)A.size();
    ExMatrix phi(n, std::vector<EntryTerms>(n));
    for (int col = 0; col < (int)basis.size() && col < n; ++col) {
        for (int row = 0; row < n; ++row) {
            if (!basis[col].coords[row]) continue;
            Term term;
            term.coeff = basis[col].coords[row];
            phi[row][col].push_back(term);
        }
    }
    return phi;
}

bool buildFundamental(const QMat& A, ExMatrix& phi, std::string& code) {
    const int n = (int)A.size();
    const Poly ch = characteristicPolynomial(A);
    std::vector<RootInfo> roots;
    if (!eigenvalueData(ch, roots, code)) {
        // A 2x2 with irrational real eigenvalues still has a closed-form
        // exponential; only larger matrices are refused.
        if (n == 2 && code == "irrational_eigenvalues") {
            const Rational tau = A[0][0] + A[1][1];
            const Rational det = A[0][0] * A[1][1] - A[0][1] * A[1][0];
            const Rational disc = tau * tau - Rational(4) * det;
            if (!disc.isNeg() && !disc.isZero()) {
                phi = irrational2x2Fundamental(A, disc);
                code.clear();
                return true;
            }
        }
        return false;
    }
    int complexCount = 0, realCount = 0;
    for (const RootInfo& root : roots) {
        if (root.complex) ++complexCount;
        else realCount += root.mult;
    }
    if (complexCount == 0) {
        phi = realFundamental(A, roots);
        return true;
    }
    if (n == 2 && roots.size() == 1 && roots[0].complex) {
        phi = complex2x2Fundamental(A, roots[0]);
        return true;
    }
    if (n == 3 && roots.size() == 2) {
        const bool realSimple = !roots[0].complex ? roots[0].mult == 1 : roots[1].mult == 1;
        (void)realSimple;
        const int realIndex = roots[0].complex ? 1 : 0;
        const int pairIndex = roots[0].complex ? 0 : 1;
        if (roots[realIndex].mult == 1 && roots[pairIndex].mult == 1) {
            bool mixedOk = false;
            phi = mixedFundamental(A, roots, realIndex, pairIndex, mixedOk);
            if (mixedOk) return true;
        }
    }
    // Generic real basis construction for repeated complex eigenvalues (and
    // any rational-beta complex configuration the specialized paths do not
    // handle).  It uses the real Jordan chains of each eigenvalue directly.
    bool rationalComplex = true;
    for (const RootInfo& root : roots)
        if (root.complex && root.imagSqrt) rationalComplex = false;
    if (rationalComplex) {
        std::vector<BasisSolution> basis;
        std::string basisCode;
        if (buildSolutionBasis(A, roots, basis, basisCode) &&
            (int)basis.size() == n) {
            phi = basisToFundamental(A, basis);
            code.clear();
            return true;
        }
    }
    code = "unsupported_eigenvalue_pattern";
    return false;
}

// Numeric evaluation of an ExMatrix entry at t.
double evalEntry(const EntryTerms& terms, double t) {
    std::map<std::string, double> vars{{"t", t}};
    bool ok = false;
    const double v = evalReal(entryEx(terms), vars, &ok);
    return ok && std::isfinite(v) ? v : std::numeric_limits<double>::quiet_NaN();
}

std::vector<std::vector<double>> evalMatrix(const ExMatrix& M, double t) {
    const int n = (int)M.size();
    std::vector<std::vector<double>> out(n, std::vector<double>(n, 0.0));
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j) out[i][j] = evalEntry(M[i][j], t);
    return out;
}

bool matrixNear(const std::vector<std::vector<double>>& M, double t, double tol) {
    for (size_t i = 0; i < M.size(); ++i)
        for (size_t j = 0; j < M[i].size(); ++j) {
            const double target = i == j ? 1.0 : 0.0;
            if (!std::isfinite(M[i][j]) || std::fabs(M[i][j] - target) > tol) return false;
        }
    return true;
}

// Central-difference check of Phi' = A Phi, scaled by the magnitudes of A and
// Phi so a large matrix does not fail merely because the absolute residual is
// proportional to ||A|| ||Phi||.
double fundamentalResidual(const QMat& A, const ExMatrix& phi, double t0,
                           double& scale) {
    const int n = (int)A.size();
    const double h = 1e-6;
    const auto atT = evalMatrix(phi, t0);
    const auto atPlus = evalMatrix(phi, t0 + h);
    const auto atMinus = evalMatrix(phi, t0 - h);
    double maxResidual = 0.0;
    double normA = 0.0, normPhi = 0.0;
    for (int i = 0; i < n; ++i) {
        for (int j = 0; j < n; ++j) {
            normA = std::max(normA, std::fabs(A[i][j].toDouble()));
            normPhi = std::max(normPhi, std::fabs(atT[i][j]));
            if (!std::isfinite(atT[i][j]) || !std::isfinite(atPlus[i][j]) ||
                !std::isfinite(atMinus[i][j])) {
                scale = std::numeric_limits<double>::infinity();
                return std::numeric_limits<double>::infinity();
            }
            const double deriv = (atPlus[i][j] - atMinus[i][j]) / (2.0 * h);
            double ax = 0.0;
            for (int k = 0; k < n; ++k) ax += A[i][k].toDouble() * atT[k][j];
            maxResidual = std::max(maxResidual, std::fabs(deriv - ax));
        }
    }
    scale = 1.0 + normA * std::max(1.0, normPhi);
    return maxResidual;
}

double detNumeric(const std::vector<std::vector<double>>& M) {
    const int n = (int)M.size();
    std::vector<std::vector<double>> a = M;
    double det = 1.0;
    for (int col = 0; col < n; ++col) {
        int pivot = col;
        for (int r = col; r < n; ++r)
            if (std::fabs(a[r][col]) > std::fabs(a[pivot][col])) pivot = r;
        if (std::fabs(a[pivot][col]) < 1e-14) return 0.0;
        if (pivot != col) { std::swap(a[pivot], a[col]); det = -det; }
        det *= a[col][col];
        for (int r = col + 1; r < n; ++r) {
            const double f = a[r][col] / a[col][col];
            for (int j = col; j < n; ++j) a[r][j] -= f * a[col][j];
        }
    }
    return det;
}

std::string eigenLines(const std::vector<RootInfo>& roots) {
    std::string lines;
    for (const RootInfo& root : roots) {
        if (!lines.empty()) lines += "\n";
        if (root.complex) {
            lines += "lambda = " + rat(root.real) + " +/- " +
                     (root.imagSqrt ? toPlain(root.betaEx) : rat(root.imag)) + " i";
        } else {
            lines += "lambda = " + rat(root.real);
        }
        if (root.mult > 1) lines += "  (algebraic multiplicity " +
                                    std::to_string(root.mult) + ")";
    }
    return lines;
}

// ---------------------------------------------------------------- 75
Result systemTheory(const TopicRequest& req) {
    Result r;
    baseId(r, "system_theory", "t");
    QMat A;
    if (!parseMatrixText(req.matrixText("matrix", "1, 1; 4, 1"), A)) {
        failCode(r, "bad_matrix");
        return r;
    }
    const int n = (int)A.size();
    r.dimension = n;
    r.normalized = Sym("A = " + matrixText(A));

    ExMatrix phi;
    std::string code;
    if (!buildFundamental(A, phi, code)) {
        failCode(r, code);
        return r;
    }
    std::vector<RootInfo> roots;
    const Poly ch = characteristicPolynomial(A);
    eigenvalueData(ch, roots, code);

    r.functions.push_back("characteristic: " + toPlain(polyToExpr(ch, "r")));
    r.functions.push_back("eigenvalues:\n" + eigenLines(roots));
    r.functions.push_back("Phi(t) = " + exMatrixText(phi));
    r.wronskian = Fn("exp", {Mul(Num(matrixTrace(A)), Sym("t"))});
    r.independent = true;
    r.solution = Sym("x(t) = Phi(t) c");

    addStep(r, "step.title.write_the_system", Sym("x' = A x,  A = " + matrixText(A)));
    addStepRaw(r, "step.title.find_the_eigenvalues", nullptr,
               toPlain(polyToExpr(ch, "r")) + "\n" + eigenLines(roots));
    addStepRaw(r, "step.title.build_the_fundamental_matrix", nullptr,
               "Phi(t) = " + exMatrixText(phi));
    const Ex wronskian =
        Fn("exp", {Mul(Num(matrixTrace(A)), Sym("t"))});
    addStep(r, "step.title.wronskian",
            Sym("W(t) = det Phi(t) = e^(tr(A) t) = " + toPlain(wronskian)));
    addStep(r, "step.title.write_the_general_solution", Sym("x(t) = Phi(t) c"));

    const auto at0 = evalMatrix(phi, 0.0);
    addCheck(r, "check.phi_at_zero_is_the_identity", matrixNear(at0, 0.0, 1e-9));
    const double t0 = 0.37;
    double residualScale = 0.0;
    const double maxResidual = fundamentalResidual(A, phi, t0, residualScale);
    addCheck(r, "check.phi_satisfies_the_system",
             std::isfinite(maxResidual) &&
                 maxResidual <= 1e-4 * residualScale,
             "", "", "max |Phi' - A Phi| = " + numStr(maxResidual, 3));
    const auto atT = evalMatrix(phi, t0);
    const double detPhi = detNumeric(atT);
    const double abel = std::exp(matrixTrace(A).toDouble() * t0);
    addCheck(r, "check.abel_identity",
             std::fabs(detPhi - abel) <= 1e-6 * (1.0 + std::fabs(detPhi) +
                                                 std::fabs(abel)),
             "", "", "det Phi(t) = " + numStr(detPhi) + ", e^(tr A t) = " +
                          numStr(abel));
    return r;
}

// ---------------------------------------------------------------- 76
Result systemComplexEigen(const TopicRequest& req) {
    Result r;
    baseId(r, "system_complex_eigen", "t");
    QMat A;
    if (!parseMatrixText(req.matrixText("matrix", "1, -1; 1, 1"), A)) {
        failCode(r, "bad_matrix");
        return r;
    }
    const int n = (int)A.size();
    r.dimension = n;
    r.normalized = Sym("A = " + matrixText(A));
    const Poly ch = characteristicPolynomial(A);
    std::vector<RootInfo> roots;
    std::string code;
    if (!eigenvalueData(ch, roots, code)) {
        failCode(r, code);
        return r;
    }
    bool hasComplex = false;
    for (const RootInfo& root : roots) hasComplex = hasComplex || root.complex;
    if (!hasComplex) {
        failCode(r, "no_complex_eigenvalues");
        return r;
    }

    r.functions.push_back("characteristic: " + toPlain(polyToExpr(ch, "r")));
    r.functions.push_back("eigenvalues:\n" + eigenLines(roots));

    ExMatrix phi;
    if (!buildFundamental(A, phi, code)) {
        failCode(r, code);
        return r;
    }
    r.functions.push_back("Phi(t) = " + exMatrixText(phi));

    // For 2x2 present the explicit real eigenvector pair.
    if (n == 2 && roots.size() == 1 && roots[0].complex) {
        const RootInfo& pair = roots[0];
        const Rational a = A[0][0], b = A[0][1], c = A[1][0], d = A[1][1];
        const Rational alpha = pair.real;
        const Ex beta = pair.imagSqrt ? pair.betaEx : Num(pair.imag);
        std::vector<Ex> vr(2), vi(2);
        if (!b.isZero()) {
            vr[0] = Num(b);
            vr[1] = Num(alpha - a);
            vi[0] = Num(0);
            vi[1] = beta;
        } else if (!c.isZero()) {
            vr[0] = Num(alpha - d);
            vr[1] = Num(c);
            vi[0] = beta;
            vi[1] = Num(0);
        } else {
            vr[0] = Num(1);
            vr[1] = Num(0);
            vi[0] = Num(0);
            vi[1] = Num(1);
        }
        const Ex t = Sym("t");
        const Ex expPart = Fn("exp", {Mul(Num(alpha), t)});
        const Ex cosT = Fn("cos", {Mul(beta, t)});
        const Ex sinT = Fn("sin", {Mul(beta, t)});
        auto component = [&](int k, bool sineFirst) {
            const Ex realCos = Mul(vr[k], cosT);
            const Ex imagSin = Mul(vi[k], sinT);
            const Ex realSin = Mul(vr[k], sinT);
            const Ex imagCos = Mul(vi[k], cosT);
            const Ex inner = sineFirst ? Add(realSin, imagCos)
                                       : Add(realCos, Mul(Num(-1), imagSin));
            return simplify(Mul(expPart, inner));
        };
        r.functions.push_back("x1(t) = [ " + toPlain(component(0, false)) + ", " +
                              toPlain(component(1, false)) + " ]");
        r.functions.push_back("x2(t) = [ " + toPlain(component(0, true)) + ", " +
                              toPlain(component(1, true)) + " ]");
    }

    r.solution = Sym("x(t) = Phi(t) c");
    addStep(r, "step.title.find_the_characteristic_polynomial",
            Sym(toPlain(polyToExpr(ch, "r"))));
    addStepRaw(r, "step.title.find_the_complex_eigenvalue", nullptr,
               eigenLines(roots));
    addStep(r, "step.title.split_into_real_and_imaginary_parts",
            Sym("e^{(alpha + i beta)t}(a + i b) = e^{alpha t}[(a cos beta t - b sin beta t) + i(a sin beta t + b cos beta t)]"));
    addStep(r, "step.title.write_the_real_general_solution", r.solution);

    const auto at0 = evalMatrix(phi, 0.0);
    addCheck(r, "check.phi_at_zero_is_the_identity", matrixNear(at0, 0.0, 1e-9));
    bool eigenvaluesOk = true;
    const Rational traceA = matrixTrace(A);
    for (const RootInfo& root : roots) {
        if (!root.complex) {
            eigenvaluesOk = false;
            continue;
        }
        if (traceA.isZero() && !root.real.isZero()) eigenvaluesOk = false;
        if (n == 2 && root.real * Rational(2) != traceA) eigenvaluesOk = false;
    }
    addCheck(r, "check.eigenvalues_have_zero_real_part_when_expected", eigenvaluesOk,
             "", "", eigenLines(roots));
    double residualScale = 0.0;
    const double maxResidual = fundamentalResidual(A, phi, 0.31, residualScale);
    addCheck(r, "check.phi_satisfies_the_system",
             std::isfinite(maxResidual) &&
                 maxResidual <= 1e-4 * residualScale,
             "", "", "max |Phi' - A Phi| = " + numStr(maxResidual, 3));
    return r;
}

// ---------------------------------------------------------------- 77
Result systemFundamental(const TopicRequest& req) {
    Result r;
    baseId(r, "system_fundamental", "t");
    QMat A;
    if (!parseMatrixText(req.matrixText("matrix", "0, 1; -2, -3"), A)) {
        failCode(r, "bad_matrix");
        return r;
    }
    const int n = (int)A.size();
    r.dimension = n;
    r.normalized = Sym("A = " + matrixText(A));
    ExMatrix phi;
    std::string code;
    if (!buildFundamental(A, phi, code)) {
        failCode(r, code);
        return r;
    }
    r.functions.push_back("Phi(t) = " + exMatrixText(phi));
    r.solution = Sym("Phi(t) = " + exMatrixText(phi));
    r.wronskian = Fn("exp", {Mul(Num(matrixTrace(A)), Sym("t"))});

    addStep(r, "step.title.write_the_matrix", Sym("A = " + matrixText(A)));
    addStep(r, "step.title.diagonalize_or_use_the_spectral_projectors",
            Sym("Phi(t) = e^(A t)"));
    addStep(r, "step.title.build_the_fundamental_matrix", r.solution);

    const auto at0 = evalMatrix(phi, 0.0);
    addCheck(r, "check.phi_at_zero_is_the_identity", matrixNear(at0, 0.0, 1e-9));
    const double t0 = 0.41;
    double residualScale = 0.0;
    const double maxResidual = fundamentalResidual(A, phi, t0, residualScale);
    addCheck(r, "check.phi_satisfies_the_system",
             std::isfinite(maxResidual) &&
                 maxResidual <= 1e-4 * residualScale,
             "", "", "max |Phi' - A Phi| = " + numStr(maxResidual, 3));
    const auto atT = evalMatrix(phi, t0);
    const double detPhi = detNumeric(atT);
    const double abel = std::exp(matrixTrace(A).toDouble() * t0);
    addCheck(r, "check.abel_identity",
             std::fabs(detPhi - abel) <= 1e-6 * (1.0 + std::fabs(detPhi) +
                                                 std::fabs(abel)),
             "", "", "det Phi(t) = " + numStr(detPhi) + ", e^(tr A t) = " +
                          numStr(abel));
    return r;
}

std::string vectorText(const std::vector<Rational>& v) {
    std::string s = "[";
    for (size_t i = 0; i < v.size(); ++i) {
        if (i) s += ", ";
        s += rat(v[i]);
    }
    return s + "]";
}

// ---------------------------------------------------------------- 78
Result systemRepeated(const TopicRequest& req) {
    Result r;
    baseId(r, "system_repeated", "t");
    QMat A;
    if (!parseMatrixText(req.matrixText("matrix", "3, 1; 0, 3"), A)) {
        failCode(r, "bad_matrix");
        return r;
    }
    const int n = (int)A.size();
    r.dimension = n;
    r.normalized = Sym("A = " + matrixText(A));
    const Poly ch = characteristicPolynomial(A);
    std::vector<RootInfo> roots;
    std::string code;
    if (!eigenvalueData(ch, roots, code)) {
        failCode(r, code);
        return r;
    }
    bool repeated = false;
    for (const RootInfo& root : roots) repeated = repeated || root.mult > 1;
    if (!repeated) {
        failCode(r, "no_repeated_eigenvalue");
        return r;
    }

    r.functions.push_back("characteristic: " + toPlain(polyToExpr(ch, "r")));
    r.functions.push_back("eigenvalues:\n" + eigenLines(roots));
    addStep(r, "step.title.find_the_characteristic_polynomial",
            Sym(toPlain(polyToExpr(ch, "r"))));
    addStepRaw(r, "step.title.find_the_eigenvalues", nullptr, eigenLines(roots));

    bool defective = false;
    std::string basisText;
    std::vector<std::string> solutions;
    std::vector<std::vector<Ex>> solutionCoords;
    for (const RootInfo& root : roots) {
        if (root.complex) {
            if (root.imagSqrt) {
                failCode(r, "complex_repeated_eigenvalue_not_supported");
                return r;
            }
            std::vector<BasisSolution> part;
            if (!complexRootSolutions(A, root, part) || part.empty()) {
                failCode(r, "complex_repeated_eigenvalue_not_supported");
                return r;
            }
            basisText += "lambda = " + rat(root.real) + " +/- " +
                         rat(root.imag) + " i: algebraic " +
                         std::to_string(root.mult) + ", geometric " +
                         std::to_string(nullspaceC([&]() {
                             const int n = (int)A.size();
                             CQMat N(n, std::vector<CQ>(n, CQ{}));
                             for (int i = 0; i < n; ++i)
                                 for (int j = 0; j < n; ++j)
                                     N[i][j] = cq(A[i][j] - (i == j ? root.real : Rational(0)),
                                                  i == j ? -root.imag : Rational(0));
                             return N;
                         }()).size()) + " (real pair)\n";
            if ((int)part.size() < 2 * root.mult) defective = true;
            for (const auto& s : part) {
                solutions.push_back(s.text);
                solutionCoords.push_back(s.coords);
            }
            continue;
        }
        const Rational lambda = root.real;
        const QMat N = addMatrices(A, scaleMatrix(identityMatrix(n),
                                                  Rational(-lambda.n, lambda.d)));
        const auto kernel = nullspace(N);
        const int geom = (int)kernel.size();
        const int alg = root.mult;
        basisText += "lambda = " + rat(lambda) + ": algebraic " + std::to_string(alg) +
                     ", geometric " + std::to_string(geom) + "\n";
        if (geom < alg) defective = true;
        if (geom == alg) {
            for (const auto& v : kernel) {
                const Ex expPart = Fn("exp", {Mul(Num(lambda), Sym("t"))});
                solutions.push_back(vectorText(v) + "*" + toPlain(expPart));
                std::vector<Ex> coords;
                coords.reserve(v.size());
                for (const Rational& x : v)
                    coords.push_back(simplify(Mul(expPart, Num(x))));
                solutionCoords.push_back(std::move(coords));
            }
        } else {
            // Chain decomposition of the generalized eigenspace.  Start at
            // the highest level L and only accept vectors that are not in
            // ker(N^{L-1}); that guarantees a chain of full length L.  A new
            // chain must intersect span(used) trivially: accepting a chain
            // whose tail is already present produced a duplicate solution.
            QMat used;
            int remaining = alg;
            for (int level = alg; level >= 1 && remaining > 0; --level) {
                const QMat Nl = matrixPower(N, level);
                const QMat Nprev = level > 1 ? matrixPower(N, level - 1) : QMat{};
                const auto candidates = nullspace(Nl);
                for (const auto& w : candidates) {
                    if (remaining <= 0) break;
                    if (inSpan(used, w)) continue;
                    if (level > 1 && isZeroVec(matVec(Nprev, w))) continue;
                    std::vector<std::vector<Rational>> chain{w};
                    std::vector<Rational> cur = w;
                    while (true) {
                        const std::vector<Rational> next = matVec(N, cur);
                        if (isZeroVec(next)) break;
                        chain.push_back(next);
                        cur = next;
                        if ((int)chain.size() > n) break;
                    }
                    if ((int)chain.size() > remaining) continue;
                    QMat checkUsed = used;
                    bool independent = true;
                    for (const auto& v : chain) {
                        if (inSpan(checkUsed, v)) {
                            independent = false;
                            break;
                        }
                        checkUsed.push_back(v);
                    }
                    if (!independent) continue;
                    for (const auto& v : chain) used.push_back(v);
                    remaining -= (int)chain.size();
                    std::vector<std::vector<Rational>> rev(chain.rbegin(), chain.rend());
                    const int m = (int)rev.size();
                    const Ex expPart = Fn("exp", {Mul(Num(lambda), Sym("t"))});
                    for (int k = 1; k <= m; ++k) {
                        Ex inner = Num(0);
                        std::vector<Ex> coords(n, Num(0));
                        for (int j = 1; j <= k; ++j) {
                            Rational fact = 1;
                            for (int f = 2; f <= k - j; ++f) fact = fact * Rational(f);
                            inner = Add(inner, Mul(Num(Rational(1) / fact),
                                                   Pow(Sym("t"), Num(k - j)),
                                                   Sym(vectorText(rev[j - 1]))));
                            for (int c = 0; c < n; ++c) {
                                const Rational coeff = rev[j - 1][c] / Rational(fact);
                                coords[c] = Add(coords[c], Mul(Num(coeff),
                                                               Pow(Sym("t"), Num(k - j))));
                            }
                        }
                        solutions.push_back(toPlain(simplify(Mul(expPart, inner))));
                        for (Ex& c : coords) c = simplify(Mul(expPart, c));
                        solutionCoords.push_back(std::move(coords));
                    }
                }
            }
        }
    }

    std::string solText;
    for (size_t i = 0; i < solutions.size(); ++i) {
        if (i) solText += "\n";
        solText += "x" + std::to_string(i + 1) + "(t) = " + solutions[i];
    }
    r.functions.push_back(basisText);
    r.functions.push_back(solText);
    r.solution = Sym(solText);

    addStepRaw(r, "step.title.compare_the_multiplicities", nullptr, basisText);
    addStepRaw(r, "step.title.build_the_jordan_chain", nullptr, solText);
    // The basis vectors are already printed above, so name them instead of
    // leaving a placeholder sum.
    std::string general = "x(t) = ";
    for (size_t i = 0; i < solutions.size(); ++i) {
        if (i) general += " + ";
        general += "c_" + std::to_string(i + 1) + "*x" +
                   std::to_string(i + 1) + "(t)";
    }
    if (solutions.empty()) general = "x(t) = Phi(t) c";
    addStep(r, "step.title.write_the_general_solution", Sym(general));

    // Verify each basis solution by differentiating it and evaluating
    // x'(t) - A x(t) at a sample point.
    bool solutionsSatisfySystem = (int)solutionCoords.size() == n;
    if (solutionsSatisfySystem) {
        const double t0 = 0.41;
        for (const auto& coords : solutionCoords) {
            if ((int)coords.size() != n) {
                solutionsSatisfySystem = false;
                break;
            }
            std::vector<double> x(n, 0.0);
            for (int i = 0; i < n; ++i) {
                bool ok = false;
                const double v = evalReal(coords[i], {{"t", t0}}, &ok);
                if (!ok || !std::isfinite(v)) {
                    solutionsSatisfySystem = false;
                    break;
                }
                x[i] = v;
            }
            if (!solutionsSatisfySystem) break;
            for (int i = 0; i < n; ++i) {
                bool ok = false;
                const Ex deriv = simplify(diff(coords[i], "t"));
                const double dx = evalReal(deriv, {{"t", t0}}, &ok);
                double ax = 0.0;
                for (int j = 0; j < n; ++j) ax += A[i][j].toDouble() * x[j];
                if (!ok || !std::isfinite(dx) || !std::isfinite(ax) ||
                    std::fabs(dx - ax) > 1e-6 * (1.0 + std::fabs(dx) + std::fabs(ax))) {
                    solutionsSatisfySystem = false;
                    break;
                }
            }
            if (!solutionsSatisfySystem) break;
        }
    }
    addCheck(r, "check.every_solution_satisfies_the_system",
             solutionsSatisfySystem,
             defective ? "step.note.a_defective_matrix_needs_generalized_eigenvectors"
                       : "step.note.the_matrix_is_diagonalizable");
    addCheck(r, "check.number_of_solutions_equals_the_dimension",
             (int)solutions.size() == n, "", "",
             std::to_string(solutions.size()) + " of " + std::to_string(n));

    ExMatrix phi;
    if (buildFundamental(A, phi, code)) {
        r.functions.push_back("Phi(t) = " + exMatrixText(phi));
    }
    return r;
}

// ---------------------------------------------------------------- 79
Result systemNonhomogeneous(const TopicRequest& req) {
    Result r;
    baseId(r, "system_nonhomogeneous", "t");
    QMat A;
    if (!parseMatrixText(req.matrixText("matrix", "1, 0; 0, 2"), A)) {
        failCode(r, "bad_matrix");
        return r;
    }
    const int n = (int)A.size();
    r.dimension = n;
    r.normalized = Sym("A = " + matrixText(A));

    std::vector<Ex> f(n);
    {
        std::string raw = req.text("f", "1, 0");
        auto trimLocal = [](std::string t) {
            while (!t.empty() && std::isspace((unsigned char)t.front()))
                t.erase(t.begin());
            while (!t.empty() && std::isspace((unsigned char)t.back()))
                t.pop_back();
            return t;
        };
        raw = trimLocal(raw);
        // Strip one enclosing vector bracket so both "1, 0" and "[1, 0]" are
        // split into components.  Split only top-level commas so nested calls
        // such as sin(t, 1) stay intact.
        if (raw.size() >= 2 && raw.front() == '[' && raw.back() == ']')
            raw = trimLocal(raw.substr(1, raw.size() - 2));
        std::vector<std::string> pieces;
        std::string cur;
        int paren = 0, bracket = 0, brace = 0;
        for (char ch : raw) {
            if (ch == '(') ++paren;
            else if (ch == ')' && paren > 0) --paren;
            else if (ch == '[') ++bracket;
            else if (ch == ']' && bracket > 0) --bracket;
            else if (ch == '{') ++brace;
            else if (ch == '}' && brace > 0) --brace;
            if (ch == ',' && paren == 0 && bracket == 0 && brace == 0) {
                pieces.push_back(trimLocal(cur));
                cur.clear();
            } else {
                cur.push_back(ch);
            }
        }
        pieces.push_back(trimLocal(cur));
        int i = 0;
        for (const std::string& piece : pieces) {
            if (i >= n) break;
            try {
                f[i] = parseExpr(piece);
            } catch (const std::exception& e) {
                r.errorDetail = std::string("forcing: ") + e.what();
                failCode(r, "bad_expression");
                return r;
            }
            ++i;
        }
        while (i < n) { f[i] = Num(0); ++i; }
    }

    ExMatrix phi;
    std::string code;
    if (!buildFundamental(A, phi, code)) {
        failCode(r, code);
        return r;
    }

    // Phi(t)^{-1} = Phi(-s), and f is evaluated at s.  Integrate the
    // resulting expression in s, substitute s -> t, then multiply by Phi(t).
    ExMatrix phiNeg = phi;
    for (auto& row : phiNeg)
        for (auto& entry : row) {
            EntryTerms shifted;
            for (const Term& term : entry) {
                Term copy;
                copy.coeff = substitute(makeTerm(term), "t", Mul(Num(-1), Sym("s")));
                shifted.push_back(copy);
            }
            entry = shifted;
        }
    std::vector<Ex> fAtS(n);
    for (int j = 0; j < n; ++j) fAtS[j] = substitute(f[j], "t", Sym("s"));

    std::vector<Ex> g(n, Num(0));   // g_i = integral of (Phi(-s) f(s))_i
    bool closed = true;
    std::string integralNote;
    for (int i = 0; i < n; ++i) {
        Ex sum = Num(0);
        for (int j = 0; j < n; ++j) {
            Ex integrand = simplify(Mul(entryEx(phiNeg[i][j]), fAtS[j]));
            Ex antiderivative;
            bool pieceClosed = true;
            try {
                antiderivative = integrate(integrand, "s", &pieceClosed);
            } catch (...) {
                antiderivative = nullptr;
                pieceClosed = false;
            }
            if (!antiderivative || !pieceClosed || hasUnevaluatedIntegral(antiderivative)) {
                closed = false;
                integralNote += toPlain(integrand) + "; ";
                antiderivative = Fn("Integral", {integrand, Sym("s")});
            }
            sum = Add(sum, antiderivative);
        }
        g[i] = substitute(sum, "s", Sym("t"));
    }

    std::vector<Ex> particular(n, Num(0));
    for (int i = 0; i < n; ++i) {
        Ex value = Num(0);
        for (int j = 0; j < n; ++j) value = Add(value, Mul(entryEx(phi[i][j]), g[j]));
        particular[i] = simplify(value);
    }

    // Substitute s -> t in the integral terms: Phi(t) multiplies the integral.
    std::string particularText;
    for (int i = 0; i < n; ++i) {
        if (i) particularText += "\n";
        particularText += "x_p" + std::to_string(i + 1) + "(t) = " +
                          toPlain(particular[i]);
    }

    std::string homogeneous;
    for (int i = 0; i < n; ++i) {
        if (i) homogeneous += ", ";
        homogeneous += "c" + std::to_string(i + 1);
    }
    r.functions.push_back("Phi(t) = " + exMatrixText(phi));
    r.functions.push_back(particularText);
    r.solution = Sym("x(t) = Phi(t) c + x_p(t)");
    r.closedForm = closed;
    if (!closed) {
        r.numericNote =
            "The particular solution keeps an unevaluated integral; no closed "
            "form was produced for: " + integralNote;
    }

    addStep(r, "step.title.build_the_fundamental_matrix",
            Sym("Phi(t) = " + exMatrixText(phi)));
    addStep(r, "step.title.variation_of_parameters",
            Sym("x_p(t) = Phi(t) * integral(Phi(s)^{-1} f(s) ds)"));
    addStepRaw(r, "step.title.write_the_particular_solution", nullptr, particularText);
    addStep(r, "step.title.write_the_general_solution", r.solution);

    addCheck(r, "check.phi_at_zero_is_the_identity",
             matrixNear(evalMatrix(phi, 0.0), 0.0, 1e-9));
    addCheck(r, "check.the_particular_solution_is_reported", !particularText.empty());
    if (closed) {
        // Residual x_p' - A x_p - f at t = 0.4.
        const double t0 = 0.4;
        double worst = 0.0;
        bool finiteResidual = true;
        for (int i = 0; i < n; ++i) {
            auto at = [&](const Ex& e, double t) {
                std::map<std::string, double> vv{{"t", t}};
                bool good = false;
                const double v = evalReal(e, vv, &good);
                return good && std::isfinite(v)
                           ? v
                           : std::numeric_limits<double>::quiet_NaN();
            };
            const double xp = at(particular[i], t0);
            const double xpNext = at(particular[i], t0 + 1e-6);
            double ax = 0.0;
            for (int j = 0; j < n; ++j)
                ax += A[i][j].toDouble() * at(particular[j], t0);
            const double fv = at(f[i], t0);
            if (!std::isfinite(xp) || !std::isfinite(xpNext) ||
                !std::isfinite(ax) || !std::isfinite(fv)) {
                finiteResidual = false;
                break;
            }
            const double xd = (xpNext - xp) / 1e-6;
            if (!std::isfinite(xd)) {
                finiteResidual = false;
                break;
            }
            worst = std::max(worst, std::fabs(xd - ax - fv));
        }
        addCheck(r, "check.the_particular_solution_satisfies_the_system",
                 finiteResidual && worst < 1e-3, "", "",
                 finiteResidual ? "max residual = " + numStr(worst, 3)
                                : "non-finite residual");
    }
    return r;
}

// ---------------------------------------------------------------- 80
Result systemRk4(const TopicRequest& req) {
    Result r;
    baseId(r, "system_rk4", "t");
    Ex f, g;
    try {
        f = parseExpr(req.text("f", "x - 0.5*x*y"));
        g = parseExpr(req.text("g", "-y + 0.1*x*y"));
    } catch (const std::exception& e) {
        r.errorDetail = std::string("system: ") + e.what();
        failCode(r, "bad_expression");
        return r;
    }
    const double t0 = req.number("t0", 0.0);
    const double T = req.number("T", 5.0);
    double h = req.number("h", 0.05);
    const double x0 = req.number("x0", 2.0);
    const double y0 = req.number("y0", 1.0);
    const std::string method = req.text("method", "rk4");
    if (!std::isfinite(t0) || !std::isfinite(T) || !std::isfinite(h) ||
        !std::isfinite(x0) || !std::isfinite(y0) || T <= t0 || h <= 0 ||
        (T - t0) / h > 20000) {
        failCode(r, "bad_arguments");
        return r;
    }
    const int steps = std::max(1, clampedInt((T - t0) / h, 1, 20000));
    h = (T - t0) / steps;

    // Compile once: RK4 evaluates both fields four times per step, twice (h
    // and h/2).
    PreparedReal fr(f), gr(g);
    auto rhs = [&](double t, double x, double y, double& fx, double& fy) {
        fr.set("t", t); fr.set("x", x); fr.set("y", y);
        gr.set("t", t); gr.set("x", x); gr.set("y", y);
        bool okf = false, okg = false;
        fx = fr.eval(&okf);
        fy = gr.eval(&okg);
        return okf && okg;
    };

    auto run = [&](double step, int count, std::vector<double>* xs,
                   std::vector<double>* ys) {
        double t = t0, x = x0, y = y0;
        if (xs) { xs->clear(); ys->clear(); xs->push_back(x); ys->push_back(y); }
        for (int i = 0; i < count; ++i) {
            double k1x, k1y, k2x, k2y, k3x, k3y, k4x, k4y;
            if (!rhs(t, x, y, k1x, k1y)) return false;
            if (method == "euler") {
                x += step * k1x;
                y += step * k1y;
            } else if (method == "heun") {
                double p2x, p2y;
                if (!rhs(t + step, x + step * k1x, y + step * k1y, p2x, p2y)) return false;
                x += step * 0.5 * (k1x + p2x);
                y += step * 0.5 * (k1y + p2y);
            } else {
                if (!rhs(t + step / 2, x + step / 2 * k1x, y + step / 2 * k1y,
                         k2x, k2y)) return false;
                if (!rhs(t + step / 2, x + step / 2 * k2x, y + step / 2 * k2y,
                         k3x, k3y)) return false;
                if (!rhs(t + step, x + step * k3x, y + step * k3y, k4x, k4y)) return false;
                x += step / 6 * (k1x + 2 * k2x + 2 * k3x + k4x);
                y += step / 6 * (k1y + 2 * k2y + 2 * k3y + k4y);
            }
            t += step;
            if (xs) { xs->push_back(x); ys->push_back(y); }
        }
        return true;
    };

    std::vector<double> xs, ys;
    if (!run(h, steps, &xs, &ys)) {
        failCode(r, "evaluation_failed");
        return r;
    }
    std::vector<double> xh, yh;
    if (!run(h / 2, 2 * steps, &xh, &yh)) {
        failCode(r, "evaluation_failed");
        return r;
    }
    const double xf = xs.back(), yf = ys.back();
    const double xf2 = xh.back(), yf2 = yh.back();
    const double err = std::hypot(xf - xf2, yf - yf2);
    double scale = std::hypot(xf2, yf2);
    if (scale < 1.0) scale = 1.0;

    std::ostringstream table;
    table << "i\tt\tx\ty\n";
    table << "0\t" << numStr(t0) << "\t" << numStr(x0) << "\t" << numStr(y0) << "\n";
    const int stride = std::max(1, (int)(xs.size() / 25));
    for (size_t i = 1; i < xs.size(); ++i) {
        if ((int)i % stride != 0 && i + 1 != xs.size()) continue;
        table << i << "\t" << numStr(t0 + (double)i * h) << "\t"
              << numStr(xs[i]) << "\t" << numStr(ys[i]) << "\n";
    }

    r.value = numEx(xf);
    r.solution = Sym("x(" + numStr(T) + ") = " + numStr(xf) + ",  y(" + numStr(T) +
                     ") = " + numStr(yf));
    r.closedForm = false;
    r.numericOnly = true;
    r.numericNote = "Numerical integration; the step-halving difference is an "
                    "error estimate, not a bound.";
    r.method = method;

    addStep(r, "step.title.write_the_system",
            Sym("x' = " + toPlain(f) + ",  y' = " + toPlain(g)));
    addStepRaw(r, "step.title.step_through_the_interval", nullptr, table.str());
    addStep(r, "step.title.estimate_the_error",
            Sym("|(x_h, y_h) - (x_{h/2}, y_{h/2})| = " + numStr(err)));

    addCheck(r, "check.the_step_halving_error_is_small", err <= 1e-1 * scale, "", "",
             "difference = " + numStr(err, 3));
    addCheck(r, "check.the_final_state_is_finite",
             std::isfinite(xf) && std::isfinite(yf), "", "",
             "(" + numStr(xf) + ", " + numStr(yf) + ")");
    return r;
}

} // namespace

Result systemTheoryTopic(const TopicRequest& req) { return systemTheory(req); }
Result systemComplexEigenTopic(const TopicRequest& req) {
    return systemComplexEigen(req);
}
Result systemFundamentalTopic(const TopicRequest& req) {
    return systemFundamental(req);
}
Result systemRepeatedTopic(const TopicRequest& req) { return systemRepeated(req); }
Result systemNonhomogeneousTopic(const TopicRequest& req) {
    return systemNonhomogeneous(req);
}
Result systemRk4Topic(const TopicRequest& req) { return systemRk4(req); }

} // namespace ode
