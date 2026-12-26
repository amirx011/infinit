// infinit — calculus workbench topics: matrix dynamics algebra helpers implementation.
// SPDX-License-Identifier: Apache-2.0

#include "workbenches/internal.hpp"
#include "algebra/linear_algebra/advanced_linear.hpp"
#include "algebra/linear_algebra/advanced_linear_detail.hpp"
#include "foundation/numeric/numeric.hpp"

#include <complex>

namespace ode {

using namespace topics_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace topics_detail {

std::string replaceAllText(std::string s, const std::string& from, const std::string& to) {
    size_t at = 0;
    while ((at = s.find(from, at)) != std::string::npos) {
        s.replace(at, from.size(), to);
        at += to.size();
    }
    return s;
}

bool parseRationalEntry(const std::string& raw, Rational& out) {
    std::string s = trim(raw);
    s = replaceAllText(s, "\xE2\x88\x92", "-"); // U+2212 minus
    s = replaceAllText(s, "\xE2\x80\x93", "-"); // U+2013 en dash
    if (s.empty()) return false;
    if (s.find('/') != std::string::npos) {
        const size_t slash = s.find('/');
        if (s.find('/', slash + 1) != std::string::npos) return false;
        const std::string a = trim(s.substr(0, slash));
        const std::string b = trim(s.substr(slash + 1));
        if (a.empty() || b.empty() || a.find('.') != std::string::npos ||
            b.find('.') != std::string::npos)
            return false;
        char* endA = nullptr;
        char* endB = nullptr;
        errno = 0;
        const long long na = std::strtoll(a.c_str(), &endA, 10);
        const long long nb = std::strtoll(b.c_str(), &endB, 10);
        if (errno || endA == a.c_str() || *endA != '\0' || endB == b.c_str() ||
            *endB != '\0' || nb == 0 || std::llabs(na) > 1000000LL ||
            std::llabs(nb) > 1000000LL)
            return false;
        out = Rational(na, nb);
        return true;
    }
    const bool decimal = s.find('.') != std::string::npos || s.find('e') != std::string::npos ||
                         s.find('E') != std::string::npos;
    if (decimal) {
        // Parse a decimal (including scientific notation) exactly instead of
        // rounding through a fixed denominator: 1e-8 would otherwise collapse
        // to 0 in Rational::fromDouble(v, 1000000).
        size_t pos = 0;
        bool neg = false;
        if (pos < s.size() && (s[pos] == '+' || s[pos] == '-')) {
            neg = s[pos] == '-';
            ++pos;
        }
        std::string digits;
        int fracDigits = 0;
        bool sawDigit = false;
        bool sawDot = false;
        while (pos < s.size()) {
            const char ch = s[pos];
            if (ch >= '0' && ch <= '9') {
                digits.push_back(ch);
                sawDigit = true;
                if (sawDot) ++fracDigits;
                ++pos;
            } else if (ch == '.' && !sawDot) {
                sawDot = true;
                ++pos;
            } else {
                break;
            }
        }
        if (!sawDigit) return false;
        int exp10 = 0;
        if (pos < s.size() && (s[pos] == 'e' || s[pos] == 'E')) {
            ++pos;
            bool expNeg = false;
            if (pos < s.size() && (s[pos] == '+' || s[pos] == '-')) {
                expNeg = s[pos] == '-';
                ++pos;
            }
            if (pos >= s.size()) return false;
            int expVal = 0;
            while (pos < s.size()) {
                const char ch = s[pos];
                if (ch < '0' || ch > '9') return false;
                if (expVal > 100000) return false;
                expVal = expVal * 10 + (ch - '0');
                ++pos;
            }
            exp10 = expNeg ? -expVal : expVal;
        }
        if (pos != s.size()) return false;
        size_t first = 0;
        while (first < digits.size() && digits[first] == '0') ++first;
        if (first == digits.size()) {
            out = Rational(0);
            return true;
        }
        digits.erase(0, first);
        int exponent = exp10 - fracDigits;
        while (!digits.empty() && digits.back() == '0') {
            digits.pop_back();
            ++exponent;
        }
        if (digits.empty()) {
            out = Rational(0);
            return true;
        }
        if (digits.size() > 18) return false;
        unsigned long long magnitude = 0;
        for (const char ch : digits)
            magnitude = magnitude * 10ULL + static_cast<unsigned long long>(ch - '0');
        if (exponent >= 0) {
            for (int i = 0; i < exponent; ++i) {
                if (magnitude > static_cast<unsigned long long>(INT64_MAX) / 10ULL)
                    return false;
                magnitude *= 10ULL;
            }
            if (magnitude > 1000000000ULL) return false;
            const long long value = static_cast<long long>(magnitude);
            out = Rational(neg ? -value : value);
        } else {
            const int denExp = -exponent;
            if (denExp > 18) return false;
            unsigned long long denominator = 1ULL;
            for (int i = 0; i < denExp; ++i) denominator *= 10ULL;
            if (magnitude > static_cast<unsigned long long>(INT64_MAX)) return false;
            const long long value = static_cast<long long>(magnitude);
            out = Rational(neg ? -value : value,
                           static_cast<long long>(denominator));
        }
        return true;
    }
    char* end = nullptr;
    errno = 0;
    const long long v = std::strtoll(s.c_str(), &end, 10);
    if (errno || end == s.c_str() || *end != '\0' || std::llabs(v) > 1000000LL) return false;
    out = Rational(v);
    return true;
}

bool parseMatrixText(const std::string& text, QMat& A, std::string& code) {
    std::vector<std::string> rows;
    std::string current;
    for (const char ch : text) {
        if (ch == ';' || ch == '\n' || ch == '\r') {
            if (!trim(current).empty()) rows.push_back(current);
            current.clear();
        } else {
            current.push_back(ch);
        }
    }
    if (!trim(current).empty()) rows.push_back(current);
    if (rows.empty()) {
        code = "bad_matrix";
        return false;
    }
    A.clear();
    const int n = (int)rows.size();
    if (n > 3) {
        code = "matrix_too_large";
        return false;
    }
    for (const std::string& row : rows) {
        std::vector<Rational> entries;
        std::string cell;
        for (size_t i = 0; i <= row.size(); ++i) {
            if (i == row.size() || row[i] == ',') {
                Rational value;
                if (!parseRationalEntry(cell, value)) {
                    code = "matrix_entry_invalid";
                    return false;
                }
                entries.push_back(value);
                cell.clear();
            } else {
                cell.push_back(row[i]);
            }
        }
        if ((int)entries.size() != n) {
            code = "bad_matrix";
            return false;
        }
        A.push_back(std::move(entries));
    }
    code.clear();
    return true;
}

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
                for (int j = 0; j < n; ++j) C[i][j] = C[i][j] + A[i][k] * B[k][j];
    return C;
}

Rational matrixTrace(const QMat& A) {
    Rational t(0);
    for (int i = 0; i < (int)A.size(); ++i) t = t + A[i][i];
    return t;
}

Rational matrixDeterminant(QMat M) {
    const int n = (int)M.size();
    Rational det(1);
    for (int col = 0; col < n; ++col) {
        int pivot = -1;
        for (int row = col; row < n; ++row)
            if (!M[row][col].isZero()) { pivot = row; break; }
        if (pivot < 0) return Rational(0);
        if (pivot != col) {
            std::swap(M[pivot], M[col]);
            det = -det;
        }
        const Rational pv = M[col][col];
        det = det * pv;
        for (int row = col + 1; row < n; ++row) {
            if (M[row][col].isZero()) continue;
            const Rational f = M[row][col] / pv;
            for (int j = col; j < n; ++j) M[row][j] = M[row][j] - f * M[col][j];
        }
    }
    return det;
}

bool invertMatrix(const QMat& A, QMat& inverse) {
    const int n = (int)A.size();
    QMat B = A;
    inverse = identityMatrix(n);
    for (int col = 0; col < n; ++col) {
        int pivot = -1;
        for (int row = col; row < n; ++row)
            if (!B[row][col].isZero()) { pivot = row; break; }
        if (pivot < 0) return false;
        if (pivot != col) {
            std::swap(B[pivot], B[col]);
            std::swap(inverse[pivot], inverse[col]);
        }
        const Rational pv = B[col][col];
        for (int j = 0; j < n; ++j) {
            B[col][j] = B[col][j] / pv;
            inverse[col][j] = inverse[col][j] / pv;
        }
        for (int row = 0; row < n; ++row) {
            if (row == col || B[row][col].isZero()) continue;
            const Rational f = B[row][col];
            for (int j = 0; j < n; ++j) {
                B[row][j] = B[row][j] - f * B[col][j];
                inverse[row][j] = inverse[row][j] - f * inverse[col][j];
            }
        }
    }
    return true;
}

Poly characteristicPolynomial(const QMat& A) {
    const int n = (int)A.size();
    Poly p;
    p.c.assign(n + 1, Rational(0));
    p.c[n] = Rational(1);
    QMat M = identityMatrix(n);
    for (int k = 1; k <= n; ++k) {
        QMat AM = multiplyMatrices(A, M);
        Rational t(0);
        for (int i = 0; i < n; ++i) t = t + AM[i][i];
        const Rational c = t * Rational(-1, k);
        p.c[n - k] = c;
        for (int i = 0; i < n; ++i) AM[i][i] = AM[i][i] + c;
        M = std::move(AM);
    }
    p.trim();
    return p;
}

std::string rationalText(const Rational& q) { return toPretty(Num(q)); }

std::string polynomialText(const Poly& p, const std::string& variable) {
    std::string out;
    for (int i = p.deg(); i >= 0; --i) {
        if (p.c[i].isZero()) continue;
        const bool negative = p.c[i].isNeg();
        const Rational coefficient = p.c[i].abs();
        if (out.empty()) {
            if (negative) out += "−";
        } else {
            out += negative ? " − " : " + ";
        }
        const bool unit = coefficient == Rational(1);
        if (!unit || i == 0) out += rationalText(coefficient);
        if (i > 0) {
            if (!unit || i == 0) out += "·";
            out += variable;
            if (i > 1) out += "^" + std::to_string(i);
        }
    }
    return out.empty() ? "0" : out;
}

std::string matrixText(const QMat& A) {
    std::string s = "[";
    for (int i = 0; i < (int)A.size(); ++i) {
        if (i) s += ", ";
        s += "[";
        for (int j = 0; j < (int)A[i].size(); ++j) {
            if (j) s += ", ";
            s += rationalText(A[i][j]);
        }
        s += "]";
    }
    return s + "]";
}

Ex numericComplexEx(double re, double im) {
    Ex realPart = smartNum(re);
    Ex imagPart = smartNum(std::fabs(im));
    if (!realPart) realPart = Num(0);
    if (!imagPart) imagPart = Num(0);
    if (imagPart->isZero()) return realPart;
    Ex term = Mul(Num(im < 0 ? -1 : 1), imagPart, Sym("i"));
    if (realPart->isZero()) return term;
    return Add(realPart, term);
}

std::vector<std::complex<double>> durandKernerRoots(const Poly& p) {
    const int n = p.deg();
    std::vector<std::complex<double>> z;
    if (n <= 0) return z;
    const double lead = p.c[n].toDouble();
    if (!std::isfinite(lead) || lead == 0.0) return {};
    double maxRoot = 0.0;
    for (int i = 0; i < n; ++i) {
        const double ratio = std::fabs(p.c[i].toDouble() / lead);
        if (!std::isfinite(ratio)) return {};
        // Fujiwara bound: |root| <= 2 max_i |c_i / c_n|^(1/(n-i)).
        maxRoot = std::max(maxRoot, std::pow(ratio, 1.0 / (n - i)));
    }
    const double radius = std::max(1.0, 2.0 * maxRoot);
    if (!std::isfinite(radius)) return {};
    z.resize(n);
    for (int i = 0; i < n; ++i) {
        const double angle = 2.0 * kPi * i / n + 0.4;
        z[i] = std::polar(radius, angle);
    }
    const double tol = 1e-12 * std::max(1.0, radius);
    bool converged = false;
    for (int iter = 0; iter < 5000; ++iter) {
        double moved = 0.0;
        for (int i = 0; i < n; ++i) {
            std::complex<double> numerator(0.0, 0.0);
            for (int j = n; j >= 0; --j)
                numerator = numerator * z[i] + p.c[j].toDouble();
            std::complex<double> denominator(1.0, 0.0);
            for (int j = 0; j < n; ++j) {
                if (j == i) continue;
                denominator *= z[i] - z[j];
            }
            if (std::abs(denominator) < 1e-300) continue;
            const std::complex<double> delta = numerator / denominator;
            if (!std::isfinite(delta.real()) || !std::isfinite(delta.imag()))
                return {};
            z[i] -= delta;
            moved = std::max(moved, std::abs(delta));
        }
        if (!std::isfinite(moved)) return {};
        if (moved < tol) {
            converged = true;
            break;
        }
    }
    if (!converged) return {};
    for (const auto& root : z)
        if (!std::isfinite(root.real()) || !std::isfinite(root.imag())) return {};
    return z;
}

std::vector<EigenRoot> numericEigenRoots(const Poly& p) {
    const std::vector<std::complex<double>> z = durandKernerRoots(p);
    std::vector<bool> used(z.size(), false);
    std::vector<EigenRoot> roots;
    for (int i = 0; i < (int)z.size(); ++i) {
        if (used[i]) continue;
        std::complex<double> sum(0.0, 0.0);
        int count = 0;
        for (int j = i; j < (int)z.size(); ++j) {
            if (used[j]) continue;
            if (std::abs(z[j] - z[i]) <= 1e-6 * (1.0 + std::abs(z[i]))) {
                used[j] = true;
                sum += z[j];
                ++count;
            }
        }
        const std::complex<double> avg = sum / (double)std::max(count, 1);
        EigenRoot root;
        root.mult = count;
        root.exact = false;
        root.re = avg.real();
        if (std::fabs(avg.imag()) <= 1e-7 * (1.0 + std::fabs(avg.real()))) {
            root.im = 0.0;
            root.cplx = false;
            root.value = smartNum(root.re);
        } else {
            root.im = avg.imag();
            root.cplx = true;
            root.value = numericComplexEx(root.re, root.im);
        }
        roots.push_back(root);
    }
    return roots;
}

bool exactEigenRoots(const Poly& ch, std::vector<EigenRoot>& roots) {
    std::vector<Factor> factors;
    if (!factorPolynomial(ch, factors) || factors.empty()) return false;
    Poly product;
    product.c = {Rational(1)};
    int degree = 0;
    for (const Factor& f : factors) {
        product = polyMul(product, polyPow(f.p, f.mult));
        degree += f.p.deg() * f.mult;
    }
    if (degree != ch.deg() || product.deg() != ch.deg()) return false;
    for (const Factor& f : factors) {
        if (f.p.deg() == 1) {
            EigenRoot root;
            root.q = -f.p.c[0] / f.p.c[1];
            root.value = Num(root.q);
            root.re = root.q.toDouble();
            root.mult = f.mult;
            root.rational = true;
            roots.push_back(root);
        } else if (f.p.deg() == 2) {
            const Rational a = f.p.c[2], b = f.p.c[1], c = f.p.c[0];
            const Rational disc = b * b - a * c * Rational(4);
            const double den = 2.0 * a.toDouble();
            if (disc.isNeg()) {
                const Rational alpha = -b / (a * Rational(2));
                const double beta = std::sqrt(-disc.toDouble()) / den;
                EigenRoot plus;
                plus.value = Add(Num(alpha), Mul(Sqrt(Num(-disc)), Pow(Num(a * Rational(2)), Num(-1)), Sym("i")));
                plus.re = alpha.toDouble();
                plus.im = beta;
                plus.mult = f.mult;
                plus.cplx = true;
                plus.exact = true;
                EigenRoot minus = plus;
                minus.value = Add(Num(alpha), Mul(Num(-1), Sqrt(Num(-disc)),
                                                 Pow(Num(a * Rational(2)), Num(-1)), Sym("i")));
                minus.im = -beta;
                roots.push_back(plus);
                roots.push_back(minus);
            } else if (disc.isZero()) {
                EigenRoot root;
                root.q = -b / (a * Rational(2));
                root.value = Num(root.q);
                root.re = root.q.toDouble();
                root.mult = f.mult;
                root.rational = true;
                roots.push_back(root);
            } else {
                const double sq = std::sqrt(disc.toDouble());
                for (int sign = 1; sign >= -1; sign -= 2) {
                    EigenRoot root;
                    root.value = simplify(Mul(Add(Num(-b), Mul(Num(sign), Sqrt(Num(disc)))),
                                              Pow(Num(a * Rational(2)), Num(-1))));
                    root.re = (-b.toDouble() + sign * sq) / den;
                    root.mult = f.mult;
                    root.exact = true;
                    roots.push_back(root);
                }
            }
        } else {
            return false;
        }
    }
    return !roots.empty();
}

std::vector<EigenRoot> eigenvalueRoots(const Poly& ch) {
    std::vector<EigenRoot> roots;
    if (exactEigenRoots(ch, roots)) {
        return roots;
    }
    return numericEigenRoots(ch);
}

void sortEigenRoots(std::vector<EigenRoot>& roots) {
    std::stable_sort(roots.begin(), roots.end(), [](const EigenRoot& a, const EigenRoot& b) {
        if (a.cplx != b.cplx) return !a.cplx;
        if (!a.cplx) return a.re < b.re;
        if (std::fabs(a.re - b.re) > 1e-9) return a.re < b.re;
        return a.im > b.im;
    });
}

} // namespace topics_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
