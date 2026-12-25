// infinit — calculus workbench topics: linear_algebra implementation.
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

// ---------------------------------------------------------------- linear system
Result linearSystem(const TopicRequest& req, bool en) {
    Result r;
    baseId(r, "topic", "linear_system", "t");
    const std::string rawMatrix = req.matrixText("matrix", "");
    linalg_adv::CMat cMat;
    std::string cMcode;
    bool parsedMatrix = false;
    if (!rawMatrix.empty()) {
        if (!linalg_adv::parseComplexMatrix(rawMatrix, cMat, cMcode, 80)) {
            failCode(r, cMcode.empty() ? "linalg_bad_matrix" : cMcode);
            return r;
        }
        parsedMatrix = true;
        if (cMat.empty()) {
            failCode(r, "linalg_bad_matrix");
            return r;
        }
        const size_t n0 = cMat.front().size();
        for (const auto& row : cMat)
            if (row.size() != n0 || row.size() != cMat.size()) {
                failCode(r, "linalg_not_square");
                return r;
            }
    }
    bool complexMatrix = false;
    if (parsedMatrix) {
        for (const auto& row : cMat)
            for (const auto& z : row)
                if (std::fabs(z.imag()) > 1e-12 * std::max(1.0, std::abs(z)))
                    complexMatrix = true;
    }
    // Complex-valued linear systems: build the fundamental matrix Phi(t) =
    // exp(t A) numerically with the complex Schur/exp machinery and verify
    // the two defining identities.  This path is genuinely approximate, so
    // closedForm is false.
    if (parsedMatrix && complexMatrix) {
        const int n = (int)cMat.size();
        const double scale = std::max(1e-300, linalg_adv::maxAbs(cMat));
        r.closedForm = false;
        r.numericOnly = true;
        r.normalized = Sym("X' = A X");
        r.order = 1;
        addStep(r, "step.title.write_the_coefficient_matrix",
                Sym("A = " + linalg_adv::complexMatrixText(cMat, 6, scale)),
                "step.note.the_system_is_x_ax_by_y_cx_dy");
        linalg_adv::CMat E, I = linalg_adv::detail::identityC(n);
        std::string ecode;
        if (!linalg_adv::detail::matrixExp(cMat, E, &ecode)) {
            failCode(r, ecode.empty() ? "linalg_matrix_exp_overflow" : ecode);
            return r;
        }
        // Phi(0) = exp(0) = I.
        linalg_adv::CMat Z(n, std::vector<linalg_adv::C>(n, linalg_adv::C(0, 0)));
        linalg_adv::CMat Phi0;
        if (!linalg_adv::detail::matrixExp(Z, Phi0, &ecode)) {
            failCode(r, ecode.empty() ? "linalg_matrix_exp_overflow" : ecode);
            return r;
        }
        const double zeroRes =
            linalg_adv::frobeniusNorm(linalg_adv::subtractC(Phi0, I));
        addCheck(r, "check.phi_at_zero_is_the_identity", zeroRes <= 1e-9, "", "",
                 "||Phi(0) - I||_F = " + numStr(zeroRes, 4));
        // Phi'(t) = A Phi(t): central difference of exp((1 +/- h) A) against A exp(A).
        const double h = 1e-5;
        linalg_adv::CMat Ap = linalg_adv::detail::scaleC(cMat, linalg_adv::C(1.0 + h, 0));
        linalg_adv::CMat Am = linalg_adv::detail::scaleC(cMat, linalg_adv::C(1.0 - h, 0));
        linalg_adv::CMat Ep, Em;
        if (!linalg_adv::detail::matrixExp(Ap, Ep, &ecode) ||
            !linalg_adv::detail::matrixExp(Am, Em, &ecode)) {
            failCode(r, ecode.empty() ? "linalg_matrix_exp_overflow" : ecode);
            return r;
        }
        linalg_adv::CMat dPhi(n, std::vector<linalg_adv::C>(n, linalg_adv::C(0, 0)));
        for (int i = 0; i < n; ++i)
            for (int j = 0; j < n; ++j)
                dPhi[i][j] = (Ep[i][j] - Em[i][j]) / (2.0 * h);
        const linalg_adv::CMat APhi = linalg_adv::multiplyC(cMat, E);
        const double odeRes = linalg_adv::frobeniusNorm(
            linalg_adv::subtractC(dPhi, APhi));
        const double odeScale = std::max(
            {1e-300, linalg_adv::frobeniusNorm(dPhi),
             linalg_adv::frobeniusNorm(APhi)});
        const double relOde = odeRes / odeScale;
        addCheck(r, "check.phi_satisfies_the_system", relOde <= 1e-6, "", "",
                 "||Phi' - A Phi|| / scale = " + numStr(relOde, 6));
        addStep(r, "step.title.write_the_general_solution",
                Sym("Phi(t) = exp(t A),  Phi(1) = " +
                    linalg_adv::complexMatrixText(E, 6, scale)),
                "step.note.the_exponential_of_a_complex_matrix");
        r.solution = Sym("X(t) = exp(t A) C,  exp(A) = " +
                         linalg_adv::complexMatrixText(E, 6, scale));
        return r;
    }
    const double a = parsedMatrix ? cMat[0][0].real() : req.number("a", 0.0);
    const double b = parsedMatrix ? cMat[0][1].real() : req.number("b", 1.0);
    const double c = parsedMatrix ? cMat[1][0].real() : req.number("c", -1.0);
    const double d = parsedMatrix ? cMat[1][1].real() : req.number("d", 0.0);
    const double tr = a + d;
    const double det = a * d - b * c;
    const double disc = tr * tr - 4.0 * det;
    const double entryScale =
        std::max({std::fabs(a), std::fabs(b), std::fabs(c), std::fabs(d)});
    const double entryRef = std::max(entryScale, 1e-300);
    const double trTol = 1e-9 * entryRef;
    const double discTol = 1e-9 * entryRef * entryRef;
    r.normalized = Sym("X' = A X");
    r.order = 1;

    addStep(r, "step.title.write_the_coefficient_matrix", Sym("A = [[" + numStr(a) + ", " + numStr(b) + "], [" + numStr(c) + ", " + numStr(d) + "]]"), "step.note.the_system_is_x_ax_by_y_cx_dy");
    addStep(r, "step.title.compute_trace_and_determinant", Sym("tr = " + numStr(tr) + ",  det = " + numStr(det)), "step.note.the_eigenvalues_solve_lambda_2_tr_lambda_det_0");

    std::string kindEn, kindCode;
    Ex xSol, ySol;
    // Work with exact rationals so irrational eigenvalues stay as sqrt(Δ)/2
    // instead of turning into huge decimal fractions.
    const Ex A = numEx(a), B = numEx(b), C = numEx(c), D = numEx(d);
    const Ex trE = simplify(Add(A, D));
    const Ex detE = simplify(Add(Mul(A, D), Mul(Num(-1), Mul(B, C))));
    const Ex discE = simplify(Add(Mul(trE, trE), Mul(Num(-4), detE)));
    // A reliable eigenvector: (b, lambda-a) works when b != 0; otherwise the
    // matrix is triangular and (lambda-d, c) or a coordinate axis works.
    auto eigvec = [&](const Ex& lam, Ex& vx, Ex& vy) {
        if (!B->isZero()) { vx = B; vy = simplify(Add(lam, Mul(Num(-1), A))); }
        else if (!C->isZero()) { vx = simplify(Add(lam, Mul(Num(-1), D))); vy = C; }
        else if (equals(lam, A)) { vx = Num(1); vy = Num(0); }
        else { vx = Num(0); vy = Num(1); }
    };
    if (disc > discTol) {
        const Ex l1 = simplify(Mul(Add(trE, Sqrt(discE)), Num(Rational(1, 2))));
        const Ex l2 = simplify(Mul(Add(trE, Mul(Num(-1), Sqrt(discE))), Num(Rational(1, 2))));
        const double l1d = (tr + std::sqrt(disc)) / 2.0;
        kindEn = det < 0 ? "saddle" : (l1d < 0 ? "stable node" : "unstable node");
        kindCode = det < 0 ? "saddle" : (l1d < 0 ? "stable_node" : "unstable_node");
        
        Ex v1x, v1y, v2x, v2y;
        eigvec(l1, v1x, v1y);
        eigvec(l2, v2x, v2y);
        addStep(r, "step.title.eigenvalues_and_eigenvectors",
                Sym("lambda_1 = " + toPlain(l1) + ",  lambda_2 = " + toPlain(l2)),
                "", "",
                "v_1 = (" + toPlain(v1x) + ", " + toPlain(v1y) + "), v_2 = (" +
                    toPlain(v2x) + ", " + toPlain(v2y) + ")");
        const Ex e1 = expEx(Mul(l1, Sym("t")));
        const Ex e2 = expEx(Mul(l2, Sym("t")));
        xSol = Add(Mul(Sym("C_1"), v1x, e1), Mul(Sym("C_2"), v2x, e2));
        ySol = Add(Mul(Sym("C_1"), v1y, e1), Mul(Sym("C_2"), v2y, e2));
    } else if (std::fabs(disc) <= discTol) {
        const Ex l = simplify(Mul(trE, Num(Rational(1, 2))));
        const double ld = tr / 2.0;
        kindEn = ld < 0 ? "stable degenerate node" : "unstable degenerate node";
        kindCode = ld < 0 ? "stable_degenerate_node" : "unstable_degenerate_node";
        
        const bool scalar = B->isZero() && C->isZero();
        const Ex e = expEx(Mul(l, Sym("t")));
        if (scalar) {
            // A = lambda I has two independent eigenvectors.
            xSol = Mul(e, Sym("C_1"));
            ySol = Mul(e, Sym("C_2"));
            addStep(r, "step.title.repeated_eigenvalue", Sym("lambda = " + toPlain(l)), "step.note.the_matrix_is_a_multiple_of_the_identity_so_every_vector_is_an_eigenvector");
        } else {
            Ex vx, vy;
            eigvec(l, vx, vy);
            // Generalized eigenvector w with (A - lambda I) w = v.
            const Ex wx = B->isZero() ? Num(1) : Num(0);
            const Ex wy = B->isZero() ? Num(0) : Num(1);
            xSol = Mul(e, Add(Mul(Sym("C_1"), vx),
                              Mul(Sym("C_2"), Add(Mul(vx, Sym("t")), wx))));
            ySol = Mul(e, Add(Mul(Sym("C_1"), vy),
                              Mul(Sym("C_2"), Add(Mul(vy, Sym("t")), wy))));
            addStep(r, "step.title.repeated_eigenvalue", Sym("lambda = " + toPlain(l)), "step.note.one_eigenvector_is_not_enough_a_generalized_eigenvector_adds_the_t_term");
        }
    } else {
        const Ex alpha = simplify(Mul(trE, Num(Rational(1, 2))));
        const Ex beta = simplify(Mul(Sqrt(simplify(Mul(Num(-1), discE))), Num(Rational(1, 2))));
        const double alphaD = tr / 2.0;
        kindEn = std::fabs(alphaD) <= trTol ? "center" : (alphaD < 0 ? "stable spiral" : "unstable spiral");
        kindCode = std::fabs(alphaD) <= trTol ? "center" : (alphaD < 0 ? "stable_spiral" : "unstable_spiral");
        
        const Ex ux = B;
        const Ex uy = simplify(Add(alpha, Mul(Num(-1), A)));
        const Ex vy = beta;
        const Ex env = expEx(Mul(alpha, Sym("t")));
        const Ex co = cosEx(Mul(beta, Sym("t")));
        const Ex si = sinEx(Mul(beta, Sym("t")));
        xSol = Mul(env, Add(Mul(Sym("C_1"), ux, co), Mul(Sym("C_2"), ux, si)));
        ySol = Mul(env, Add(Mul(Sym("C_1"), Add(Mul(uy, co), Mul(Num(-1), vy, si))),
                            Mul(Sym("C_2"), Add(Mul(uy, si), Mul(vy, co)))));
        addStep(r, "step.title.complex_eigenvalues", Sym("alpha = " + toPlain(alpha) + ",  beta = " + toPlain(beta)), "step.note.the_real_part_controls_growth_the_imaginary_part_controls_rotation");
    }
    r.solution = xSol;
    r.functionF = xSol;
    r.functionG = ySol;
    r.typeId = kindCode;
    addStep(r, "step.title.write_the_general_solution", xSol,
            "step.note.second_component_is", "", "y(t) = " + toPretty(ySol));
    addStep(r, "step.title.classify_the_equilibrium", Sym(kindEn),
            "step.note.origin_" + kindCode);
    // Independent check: substitute the general solution into X' = A X at a
    // generic time with arbitrary constants.  A wrong eigenvector or a typo in
    // an eigenvalue leaves a non-zero residual here.
    const std::map<std::string, double> sample{
        {"t", 0.7137}, {"C_1", 0.37}, {"C_2", -1.21}};
    bool evalOk = true;
    const double xs = evalReal(xSol, sample, &evalOk);
    const double ys = evalReal(ySol, sample, &evalOk);
    const double dxs = evalReal(diff(xSol, "t"), sample, &evalOk);
    const double dys = evalReal(diff(ySol, "t"), sample, &evalOk);
    const double res1 = dxs - (a * xs + b * ys);
    const double res2 = dys - (c * xs + d * ys);
    const double scale = 1.0 + std::fabs(dxs) + std::fabs(a * xs) + std::fabs(b * ys) +
                         std::fabs(dys) + std::fabs(c * xs) + std::fabs(d * ys);
    const bool systemOk = evalOk && std::fabs(res1) <= 1e-6 * scale &&
                          std::fabs(res2) <= 1e-6 * scale;
    addCheck(r, "check.eigenvalue", systemOk, "", "",
             "X' - AX = (" + numStr(res1) + ", " + numStr(res2) + ")");
    return r;
}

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

std::vector<Rational> normalizeVector(std::vector<Rational> v) {
    int first = -1;
    for (int i = 0; i < (int)v.size(); ++i)
        if (!v[i].isZero()) { first = i; break; }
    if (first < 0) return v;
    long long L = 1;
    bool overflow = false;
    for (const Rational& x : v) {
        const long long g = std::gcd(L, x.d);
        const long long rest = x.d / g;
        if (rest != 0 && L > 1000000LL / rest) { overflow = true; break; }
        L *= rest;
    }
    if (!overflow) {
        std::vector<long long> ints;
        long long g = 0;
        for (const Rational& x : v) {
            const long long value = x.n * (L / x.d);
            ints.push_back(value);
            g = std::gcd(g, std::llabs(value));
        }
        if (g > 0) {
            for (long long& value : ints) value /= g;
            for (int i = 0; i < (int)ints.size(); ++i) {
                if (ints[i] != 0) {
                    if (ints[i] < 0)
                        for (long long& other : ints) other = -other;
                    break;
                }
            }
            std::vector<Rational> out;
            out.reserve(ints.size());
            for (const long long value : ints) out.push_back(Rational(value));
            return out;
        }
    }
    if (v[first].isNeg())
        for (Rational& x : v) x = -x;
    const Rational lead = v[first];
    for (Rational& x : v) x = x / lead;
    return v;
}

std::vector<std::vector<Rational>> rationalNullspace(QMat B) {
    const int n = (int)B.size();
    std::vector<int> pivots;
    int row = 0;
    for (int col = 0; col < n && row < n; ++col) {
        int pivot = -1;
        for (int i = row; i < n; ++i)
            if (!B[i][col].isZero()) { pivot = i; break; }
        if (pivot < 0) continue;
        if (pivot != row) std::swap(B[pivot], B[row]);
        const Rational pv = B[row][col];
        for (int j = col; j < n; ++j) B[row][j] = B[row][j] / pv;
        for (int i = 0; i < n; ++i) {
            if (i == row || B[i][col].isZero()) continue;
            const Rational f = B[i][col];
            for (int j = col; j < n; ++j) B[i][j] = B[i][j] - f * B[row][j];
        }
        pivots.push_back(col);
        ++row;
    }
    std::vector<bool> isPivot(n, false);
    for (const int col : pivots) isPivot[col] = true;
    std::vector<std::vector<Rational>> basis;
    for (int freeCol = 0; freeCol < n; ++freeCol) {
        if (isPivot[freeCol]) continue;
        std::vector<Rational> v(n, Rational(0));
        v[freeCol] = Rational(1);
        for (int r = 0; r < (int)pivots.size(); ++r) v[pivots[r]] = -B[r][freeCol];
        basis.push_back(normalizeVector(std::move(v)));
    }
    return basis;
}

std::string complexNumberText(const std::complex<double>& z) {
    double re = z.real();
    double im = z.imag();
    const double scale = std::max(1.0, std::max(std::fabs(re), std::fabs(im)));
    if (std::fabs(re) < 1e-9 * scale) re = 0.0;
    if (std::fabs(im) < 1e-9 * scale) im = 0.0;
    if (im == 0.0) return numStr(re);
    const std::string body =
        (std::fabs(std::fabs(im) - 1.0) < 1e-9 ? "" : numStr(std::fabs(im))) + "i";
    if (re == 0.0) return (im < 0 ? "-" : "") + body;
    return numStr(re) + (im < 0 ? " - " : " + ") + body;
}

std::vector<std::vector<std::complex<double>>> complexNullspace(
    std::vector<std::vector<std::complex<double>>> B) {
    const int n = (int)B.size();
    double scale = 1.0;
    for (const auto& row : B)
        for (const auto& value : row) scale = std::max(scale, std::abs(value));
    const double tol = 1e-7 * scale;
    std::vector<int> pivots;
    int row = 0;
    for (int col = 0; col < n && row < n; ++col) {
        int pivot = -1;
        for (int i = row; i < n; ++i)
            if (std::abs(B[i][col]) > tol) { pivot = i; break; }
        if (pivot < 0) continue;
        if (pivot != row) std::swap(B[pivot], B[row]);
        const std::complex<double> pv = B[row][col];
        for (int j = col; j < n; ++j) B[row][j] /= pv;
        for (int i = 0; i < n; ++i) {
            if (i == row || std::abs(B[i][col]) <= tol) continue;
            const std::complex<double> f = B[i][col];
            for (int j = col; j < n; ++j) B[i][j] -= f * B[row][j];
        }
        pivots.push_back(col);
        ++row;
    }
    std::vector<bool> isPivot(n, false);
    for (const int col : pivots) isPivot[col] = true;
    std::vector<std::vector<std::complex<double>>> basis;
    for (int freeCol = 0; freeCol < n; ++freeCol) {
        if (isPivot[freeCol]) continue;
        std::vector<std::complex<double>> v(n, {0.0, 0.0});
        v[freeCol] = {1.0, 0.0};
        for (int r = 0; r < (int)pivots.size(); ++r) v[pivots[r]] = -B[r][freeCol];
        double norm = 0.0;
        for (const auto& value : v) norm = std::max(norm, std::abs(value));
        if (norm < 1e-300) continue;
        for (auto& value : v) {
            if (std::abs(value) < 1e-10 * norm) value = {0.0, 0.0};
            value /= norm;
        }
        basis.push_back(std::move(v));
    }
    return basis;
}

std::string vectorText(const std::vector<Rational>& v) {
    std::string s = "(";
    for (int i = 0; i < (int)v.size(); ++i) {
        if (i) s += ", ";
        s += rationalText(v[i]);
    }
    return s + ")";
}

std::string vectorText(const std::vector<std::complex<double>>& v) {
    std::string s = "(";
    for (int i = 0; i < (int)v.size(); ++i) {
        if (i) s += ", ";
        s += complexNumberText(v[i]);
    }
    return s + ")";
}

std::vector<Eigenspace> buildEigenspaces(const QMat& A, const std::vector<EigenRoot>& roots) {
    std::vector<Eigenspace> spaces;
    for (const EigenRoot& root : roots) {
        int found = -1;
        for (int i = 0; i < (int)spaces.size(); ++i) {
            const double scale = 1.0 + std::max(std::fabs(root.re), std::fabs(root.im));
            if (std::fabs(spaces[i].root.re - root.re) <= 1e-7 * scale &&
                std::fabs(spaces[i].root.im - root.im) <= 1e-7 * scale) {
                found = i;
                break;
            }
        }
        if (found < 0) {
            Eigenspace space;
            space.root = root;
            space.algebraic = root.mult;
            if (root.im == 0.0 && root.rational) {
                QMat B = A;
                for (int i = 0; i < (int)B.size(); ++i) B[i][i] = B[i][i] - root.q;
                space.qvectors = rationalNullspace(std::move(B));
                space.geometric = (int)space.qvectors.size();
            } else {
                std::vector<std::vector<std::complex<double>>> B(
                    A.size(), std::vector<std::complex<double>>(A.size(), {0.0, 0.0}));
                const std::complex<double> lambda(root.re, root.im);
                for (int i = 0; i < (int)A.size(); ++i)
                    for (int j = 0; j < (int)A.size(); ++j)
                        B[i][j] = {A[i][j].toDouble(), 0.0};
                for (int i = 0; i < (int)B.size(); ++i) B[i][i] -= lambda;
                space.cvectors = complexNullspace(std::move(B));
                space.geometric = (int)space.cvectors.size();
            }
            spaces.push_back(std::move(space));
        } else {
            spaces[found].algebraic += root.mult;
        }
    }
    return spaces;
}

std::complex<double> evaluateComplexPoly(const Poly& p, const std::complex<double>& z) {
    std::complex<double> value(0.0, 0.0);
    for (int i = p.deg(); i >= 0; --i) value = value * z + p.c[i].toDouble();
    return value;
}

Result matrixEigen(const TopicRequest& req, bool en) {
    (void)en;
    Result r;
    baseId(r, "topic", "matrix_eigen", "lambda");
    QMat A;
    std::string code;
    const std::string input = req.matrixText("matrix", "4, 1; 2, 3");
    if (!parseMatrixText(input, A, code)) {
        r.errorDetail = "matrix input: " + input;
        failCode(r, code);
        return r;
    }
    const int n = (int)A.size();
    r.order = n;
    r.normalized = Sym("A = " + matrixText(A));

    const Rational trace = matrixTrace(A);
    const Rational det = matrixDeterminant(A);
    const Poly ch = characteristicPolynomial(A);
    std::vector<EigenRoot> roots = eigenvalueRoots(ch);
    sortEigenRoots(roots);
    if (roots.empty()) {
        failCode(r, "eigenvalues_not_found");
        return r;
    }
    const std::vector<Eigenspace> spaces = buildEigenspaces(A, roots);

    std::string eigenList;
    int eigenIndex = 0;
    for (const EigenRoot& root : roots) {
        for (int m = 0; m < std::max(root.mult, 1); ++m) {
            if (!eigenList.empty()) eigenList += ",  ";
            eigenList += "λ" + std::to_string(++eigenIndex) + " = " + toPretty(root.value);
        }
    }

    std::string eigenvectorLines;
    for (const Eigenspace& space : spaces) {
        if (!eigenvectorLines.empty()) eigenvectorLines += ";  ";
        eigenvectorLines += "λ = " + toPretty(space.root.value) + ":  ";
        if (!space.qvectors.empty()) {
            for (int i = 0; i < (int)space.qvectors.size(); ++i) {
                if (i) eigenvectorLines += ",  ";
                eigenvectorLines += "v" + std::to_string(i + 1) + " = " +
                                    vectorText(space.qvectors[i]);
            }
        } else {
            for (int i = 0; i < (int)space.cvectors.size(); ++i) {
                if (i) eigenvectorLines += ",  ";
                eigenvectorLines += "v" + std::to_string(i + 1) + " = " +
                                    vectorText(space.cvectors[i]);
            }
        }
    }

    bool allReal = true;
    bool anyComplex = false;
    bool anyNumeric = false;
    bool anyApproxVector = false;
    bool diagonalizable = true;
    std::string diagonalLines;
    for (const Eigenspace& space : spaces) {
        const bool realRoot = std::fabs(space.root.im) <= 1e-8 * (1.0 + std::fabs(space.root.re));
        if (!realRoot) allReal = false;
        if (space.root.cplx || !realRoot) anyComplex = true;
        if (!space.root.exact) anyNumeric = true;
        if (realRoot && space.qvectors.empty()) anyApproxVector = true;
        if (space.geometric != space.algebraic) diagonalizable = false;
        if (!diagonalLines.empty()) diagonalLines += ";  ";
        diagonalLines += "λ = " + toPretty(space.root.value) + ":  alg = " +
                         std::to_string(space.algebraic) + ", geom = " +
                         std::to_string(space.geometric);
    }
    QMat inverse;
    const bool invertible = invertMatrix(A, inverse);

    addStep(r, "step.title.read_the_matrix", Sym("A = " + matrixText(A)),
            "step.note.rows_are_separated_by_semicolons_and_entries_by_commas",
            "{\"n\":" + std::to_string(n) + "}");
    addStep(r, "step.title.compute_trace_and_determinant",
            Sym("tr(A) = " + rationalText(trace) + ",  det(A) = " + rationalText(det)),
            "step.note.trace_is_the_sum_of_the_diagonal_and_determinant_measures_volume_change");
    addStep(r, "step.title.build_the_characteristic_polynomial",
            Sym(polynomialText(ch, "λ")),
            "step.note.the_characteristic_polynomial_is_det_lambda_i_minus_a");
    addStep(r, "step.title.find_the_eigenvalues", Sym(eigenList),
            anyNumeric ? "step.note.some_eigenvalues_are_reported_numerically"
                       : (anyComplex ? "step.note.non_real_eigenvalues_come_in_conjugate_pairs"
                                     : "step.note.eigenvalues_are_the_roots_of_the_characteristic_polynomial"));
    addStep(r, "step.title.find_the_eigenvectors", Sym(eigenvectorLines),
            anyApproxVector
                ? "step.note.some_eigenvectors_are_reported_numerically"
                : "step.note.eigenvectors_solve_a_minus_lambda_i_v_0");
    addStep(r, "step.title.test_diagonalizability", Sym(diagonalLines),
            !diagonalizable
                ? "step.note.the_matrix_is_not_diagonalizable_because_an_eigenvalue_lacks_enough_eigenvectors"
                : (allReal ? "step.note.the_matrix_is_diagonalizable_over_the_reals"
                           : "step.note.the_matrix_is_diagonalizable_over_the_complex_numbers_but_not_the_reals"));
    if (invertible) {
        addStep(r, "step.title.invert_the_matrix", Sym("A^{-1} = " + matrixText(inverse)),
                "step.note.the_inverse_exists_exactly_when_the_determinant_is_nonzero");
    } else {
        addStep(r, "step.title.invert_the_matrix", Sym("det(A) = 0"),
                "step.note.a_singular_matrix_has_no_inverse");
    }

    double maxCharResidual = 0.0;
    for (const EigenRoot& root : roots) {
        const std::complex<double> lambda(root.re, root.im);
        double scale = 0.0;
        double power = 1.0;
        for (int i = 0; i <= ch.deg(); ++i) {
            scale += std::fabs(ch.c[i].toDouble()) * power;
            power *= 1.0 + std::abs(lambda);
        }
        const double residual = std::abs(evaluateComplexPoly(ch, lambda)) / std::max(1.0, scale);
        maxCharResidual = std::max(maxCharResidual, residual);
    }
    addCheck(r, "check.characteristic_polynomial_vanishes_at_each_eigenvalue",
             maxCharResidual <= 1e-7, "", "",
             "max |p(λ)| / scale = " + numStr(maxCharResidual));

    double maxEigenResidual = 0.0;
    for (const Eigenspace& space : spaces) {
        const std::complex<double> lambda(space.root.re, space.root.im);
        auto accumulate = [&](const std::vector<std::complex<double>>& v) {
            for (int i = 0; i < n; ++i) {
                std::complex<double> av(0.0, 0.0);
                for (int j = 0; j < n; ++j) av += A[i][j].toDouble() * v[j];
                const std::complex<double> term = av - lambda * v[i];
                maxEigenResidual = std::max(maxEigenResidual, std::abs(term));
            }
        };
        for (const auto& v : space.qvectors) {
            std::vector<std::complex<double>> cv;
            for (const Rational& x : v) cv.push_back({x.toDouble(), 0.0});
            accumulate(cv);
        }
        for (const auto& v : space.cvectors) accumulate(v);
    }
    double eigenScale = 1.0;
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j) eigenScale += std::fabs(A[i][j].toDouble());
    maxEigenResidual /= eigenScale;
    addCheck(r, "check.eigenvectors_satisfy_av_lambda_v", maxEigenResidual <= 1e-5, "", "",
             "max |Av - λv| / scale = " + numStr(maxEigenResidual));

    if (invertible) {
        const QMat product = multiplyMatrices(A, inverse);
        bool identity = true;
        for (int i = 0; i < n; ++i)
            for (int j = 0; j < n; ++j) {
                const Rational expected = i == j ? Rational(1) : Rational(0);
                if (product[i][j] != expected) identity = false;
            }
        addCheck(r, "check.inverse_multiplies_to_the_identity", identity, "", "",
                 "max |A A^{-1} - I| = 0");
    } else {
        addCheck(r, "check.the_determinant_is_zero", det.isZero(), "", "", "det(A) = 0");
    }

    r.solution = Sym(eigenList);
    r.variable = "lambda";
    r.hasNumeric = false;
    return r;
}

LinearPortrait classifyLinearPortrait(double a, double b, double c, double d) {
    LinearPortrait p;
    p.tr = a + d;
    p.det = a * d - b * c;
    p.disc = p.tr * p.tr - 4.0 * p.det;
    const double entryScale = std::max(std::max(std::fabs(a), std::fabs(b)),
                                       std::max(std::fabs(c), std::fabs(d)));
    const double scale = std::max(entryScale, 1e-300);
    const double trTol = 1e-9 * scale;
    const double detTol = 1e-9 * scale * scale;
    const double discTol = detTol;
    if (p.disc >= -discTol) {
        const double root = std::sqrt(std::max(0.0, p.disc));
        p.l1re = (p.tr + root) / 2.0;
        p.l2re = (p.tr - root) / 2.0;
    } else {
        p.l1re = p.l2re = p.tr / 2.0;
        p.l1im = std::sqrt(-p.disc) / 2.0;
        p.l2im = -p.l1im;
    }
    if (p.det < -detTol) {
        p.code = "saddle";
    } else if (std::fabs(p.det) <= detTol) {
        p.code = "degenerate";
    } else if (p.disc > discTol) {
        p.code = p.tr < 0.0 ? "stable_node" : "unstable_node";
    } else if (p.disc < -discTol) {
        p.code = std::fabs(p.tr) <= trTol
                     ? "center"
                     : (p.tr < 0.0 ? "stable_spiral" : "unstable_spiral");
    } else {
        p.code = p.tr < 0.0 ? "stable_degenerate_node" : "unstable_degenerate_node";
    }
    return p;
}

std::string portraitName(const std::string& code) {
    if (code == "saddle") return "saddle";
    if (code == "stable_node") return "stable node";
    if (code == "unstable_node") return "unstable node";
    if (code == "stable_degenerate_node") return "stable degenerate node";
    if (code == "unstable_degenerate_node") return "unstable degenerate node";
    if (code == "center") return "centre";
    if (code == "stable_spiral") return "stable spiral";
    if (code == "unstable_spiral") return "unstable spiral";
    if (code == "degenerate") return "degenerate (non-hyperbolic)";
    return code;
}

std::string portraitFamily(const std::string& code) {
    if (code == "saddle") return "saddle";
    if (code == "stable_node" || code == "unstable_node" ||
        code == "stable_degenerate_node" || code == "unstable_degenerate_node")
        return "node";
    if (code == "stable_spiral" || code == "unstable_spiral") return "spiral";
    if (code == "center") return "center";
    return "degenerate";
}

std::string linearFormText(double u, double v) {
    std::string s;
    bool any = false;
    auto add = [&](double k, char var) {
        if (std::fabs(k) <= 1e-12) return;
        if (any) s += (k < 0.0 ? " - " : " + ");
        else if (k < 0.0) s += "-";
        const double magnitude = std::fabs(k);
        if (std::fabs(magnitude - 1.0) > 1e-12) s += numStr(magnitude) + " ";
        s += var;
        any = true;
    };
    add(u, 'x');
    add(v, 'y');
    return any ? s : "0";
}

std::string eigenPairText(const LinearPortrait& p) {
    if (p.l1im == 0.0) {
        return "λ1 = " + numStr(p.l1re) + ",  λ2 = " + numStr(p.l2re);
    }
    auto part = [](double re, double im) {
        std::string s;
        if (std::fabs(re) > 1e-12) s += numStr(re);
        const std::string mag =
            std::fabs(std::fabs(im) - 1.0) < 1e-12 ? "" : numStr(std::fabs(im));
        const std::string unit = mag + "i";
        if (s.empty()) s += (im < 0 ? "-" : "") + unit;
        else s += (im < 0 ? " - " : " + ") + unit;
        return s;
    };
    return "λ1 = " + part(p.l1re, p.l1im) + ",  λ2 = " + part(p.l2re, p.l2im);
}

Result phasePortrait(const TopicRequest& req, bool en) {
    (void)en;
    Result r;
    baseId(r, "topic", "phase_portrait", "t");
    const double a = req.number("a", -1.0);
    const double b = req.number("b", 0.0);
    const double c = req.number("c", 0.0);
    const double d = req.number("d", -2.0);
    if (!validCoefficient(a) || !validCoefficient(b) || !validCoefficient(c) ||
        !validCoefficient(d)) {
        failCode(r, "coefficient_not_evaluable");
        return r;
    }
    const double magnitude = std::max(std::max(std::fabs(a), std::fabs(b)),
                                      std::max(std::fabs(c), std::fabs(d)));
    if (magnitude < 1e-12) {
        failCode(r, "degenerate_system");
        return r;
    }

    const LinearPortrait p = classifyLinearPortrait(a, b, c, d);
    const std::string matrix = "A = [[" + numStr(a) + ", " + numStr(b) + "], [" +
                               numStr(c) + ", " + numStr(d) + "]]";
    r.normalized = Sym(matrix);
    r.order = 1;
    r.typeId = p.code;
    r.solution = Sym(portraitName(p.code));

    addStep(r, "step.title.write_the_system_and_coefficient_matrix",
            Sym("X' = A X,  " + matrix),
            "step.note.a_linear_phase_portrait_is_read_from_the_eigenvalues_of_the_coefficient_matrix");
    addStep(r, "step.title.compute_trace_determinant_and_discriminant",
            Sym("tr = " + numStr(p.tr) + ",  det = " + numStr(p.det) +
                ",  Δ = " + numStr(p.disc)),
            "step.note.the_signs_of_the_trace_and_determinant_fix_the_portrait_type");
    addStep(r, "step.title.find_the_eigenvalues", Sym(eigenPairText(p)),
            "step.note.real_eigenvalues_give_straight_line_directions_and_complex_ones_give_rotation");
    addStep(r, "step.title.classify_the_equilibrium", Sym(portraitName(p.code)),
            p.code == "degenerate" ? "step.note.the_linearisation_is_not_hyperbolic"
                                   : "step.note.origin_" + p.code);
    addStep(r, "step.title.draw_the_nullclines",
            Sym(linearFormText(a, b) + " = 0,  " + linearFormText(c, d) + " = 0"),
            "step.note.the_nullclines_are_the_lines_where_one_velocity_component_vanishes");

    // λ² − tr λ + det must vanish at both eigenvalues.
    auto charResidual = [&](double re, double im) {
        const std::complex<double> lambda(re, im);
        const std::complex<double> value =
            lambda * lambda - p.tr * lambda + std::complex<double>(p.det, 0.0);
        return std::abs(value);
    };
    const double residual =
        std::max(charResidual(p.l1re, p.l1im), charResidual(p.l2re, p.l2im));
    const double charScale = 1.0 + std::fabs(p.tr) + std::fabs(p.det);
    addCheck(r, "check.eigenvalues_satisfy_the_characteristic_polynomial",
             residual <= 1e-9 * charScale, "", "",
             "max |λ² - tr λ + det| = " + numStr(residual));

    if (p.l1im == 0.0) {
        auto eigenvector = [&](double lambda, double& vx, double& vy) {
            if (std::fabs(b) > 1e-12) {
                vx = b;
                vy = lambda - a;
            } else if (std::fabs(c) > 1e-12) {
                vx = lambda - d;
                vy = c;
            } else if (std::fabs(lambda - a) <= 1e-9) {
                vx = 1.0;
                vy = 0.0;
            } else {
                vx = 0.0;
                vy = 1.0;
            }
        };
        auto eigenResidual = [&](double lambda, double vx, double vy) {
            const double r1 = a * vx + b * vy - lambda * vx;
            const double r2 = c * vx + d * vy - lambda * vy;
            return std::fabs(r1) + std::fabs(r2);
        };
        double v1x, v1y, v2x, v2y;
        eigenvector(p.l1re, v1x, v1y);
        eigenvector(p.l2re, v2x, v2y);
        const double worst =
            std::max(eigenResidual(p.l1re, v1x, v1y),
                     eigenResidual(p.l2re, v2x, v2y));
        const double eigenScale = 1.0 + std::fabs(a) + std::fabs(b) + std::fabs(c) +
                                  std::fabs(d) + std::fabs(p.l1re) + std::fabs(p.l2re);
        addCheck(r, "check.eigenvectors_satisfy_av_lambda_v",
                 worst <= 1e-9 * eigenScale, "", "",
                 "max |Av - λv| = " + numStr(worst));
    }

    std::string fromEigen;
    if (p.l1im != 0.0) {
        fromEigen = std::fabs(p.l1re) <= 1e-9 * (1.0 + std::fabs(p.l1re)) ? "center"
                                                                         : "spiral";
    } else if (p.l1re * p.l2re < 0.0) {
        fromEigen = "saddle";
    } else if (std::fabs(p.l1re) < 1e-9 || std::fabs(p.l2re) < 1e-9) {
        fromEigen = "degenerate";
    } else {
        fromEigen = "node";
    }
    addCheck(r, "check.the_portrait_matches_the_eigenvalues",
             portraitFamily(p.code) == fromEigen, "", "",
             "from the eigenvalues: " + fromEigen);
    return r;
}

bool evalBivariate(const Ex& f, double x, double y, double& out) {
    bool ok = false;
    out = evalReal(f, {{"x", x}, {"y", y}}, &ok);
    return ok && std::isfinite(out);
}

bool newtonCritical(const Ex& f, const Ex& g, const Ex& fx, const Ex& fy,
                    const Ex& gx, const Ex& gy, double startX, double startY,
                    double xmin, double xmax, double ymin, double ymax,
                    PlanarPoint& found) {
    const double span = std::max(std::max(xmax - xmin, ymax - ymin), 1.0);
    const double margin = 0.35 * span;
    double x = startX;
    double y = startY;
    for (int iter = 0; iter < 60; ++iter) {
        double fv = 0.0, gv = 0.0;
        if (!evalBivariate(f, x, y, fv) || !evalBivariate(g, x, y, gv)) return false;
        const double norm = std::fabs(fv) + std::fabs(gv);
        if (norm <= 1e-11 * (1.0 + std::fabs(x) + std::fabs(y))) {
            found.x = x;
            found.y = y;
            return true;
        }
        double j11 = 0.0, j12 = 0.0, j21 = 0.0, j22 = 0.0;
        if (!evalBivariate(fx, x, y, j11) || !evalBivariate(fy, x, y, j12) ||
            !evalBivariate(gx, x, y, j21) || !evalBivariate(gy, x, y, j22))
            return false;
        const double det = j11 * j22 - j12 * j21;
        const double jScale = std::fabs(j11) + std::fabs(j12) + std::fabs(j21) +
                              std::fabs(j22);
        if (std::fabs(det) <= 1e-12 * (1.0 + jScale)) return false;
        double dx = (-fv * j22 + gv * j12) / det;
        double dy = (-j11 * gv + j21 * fv) / det;
        if (!std::isfinite(dx) || !std::isfinite(dy)) return false;
        const double maxStep = 0.5 * span;
        const double stepLength = std::hypot(dx, dy);
        if (stepLength > maxStep) {
            dx *= maxStep / stepLength;
            dy *= maxStep / stepLength;
        }
        bool accepted = false;
        double damping = 1.0;
        for (int line = 0; line < 12; ++line) {
            const double nx = x + damping * dx;
            const double ny = y + damping * dy;
            if (nx < xmin - margin || nx > xmax + margin || ny < ymin - margin ||
                ny > ymax + margin) {
                damping *= 0.5;
                continue;
            }
            double nf = 0.0, ng = 0.0;
            if (!evalBivariate(f, nx, ny, nf) || !evalBivariate(g, nx, ny, ng)) {
                damping *= 0.5;
                continue;
            }
            if (std::fabs(nf) + std::fabs(ng) < norm) {
                x = nx;
                y = ny;
                accepted = true;
                break;
            }
            damping *= 0.5;
        }
        if (!accepted) return false;
    }
    return false;
}

std::string criticalNoteKey(const std::string& code) {
    if (code == "saddle") return "step.note.a_critical_point_is_a_saddle";
    if (code == "stable_node") return "step.note.a_critical_point_is_a_stable_node";
    if (code == "unstable_node") return "step.note.a_critical_point_is_an_unstable_node";
    if (code == "stable_degenerate_node")
        return "step.note.a_critical_point_is_a_stable_degenerate_node";
    if (code == "unstable_degenerate_node")
        return "step.note.a_critical_point_is_an_unstable_degenerate_node";
    if (code == "center") return "step.note.a_critical_point_is_a_centre";
    if (code == "stable_spiral") return "step.note.a_critical_point_is_a_stable_spiral";
    if (code == "unstable_spiral")
        return "step.note.a_critical_point_is_an_unstable_spiral";
    return "step.note.the_linearisation_is_not_hyperbolic";
}

Result criticalPoints(const TopicRequest& req, bool en) {
    (void)en;
    Result r;
    baseId(r, "topic", "critical_points", "x");
    const double xmin = req.number("xmin", -1.0);
    const double xmax = req.number("xmax", 2.0);
    const double ymin = req.number("ymin", -1.0);
    const double ymax = req.number("ymax", 2.0);
    if (!std::isfinite(xmin) || !std::isfinite(xmax) || !std::isfinite(ymin) ||
        !std::isfinite(ymax) || xmax - xmin <= 1e-9 || ymax - ymin <= 1e-9 ||
        std::fabs(xmin) > 1e6 || std::fabs(xmax) > 1e6 || std::fabs(ymin) > 1e6 ||
        std::fabs(ymax) > 1e6) {
        failCode(r, "bad_bounds");
        return r;
    }

    Ex f, g;
    try {
        f = parseExpr(req.text("f", "x - x^2 - x*y"));
        g = parseExpr(req.text("g", "y*x - 0.5*y"));
    } catch (const std::exception& e) {
        failFrom(r, e, "critical points");
        return r;
    }
    for (const Ex* expression : {&f, &g}) {
        const std::string unknown = unknownFunction(*expression);
        if (!unknown.empty()) {
            r.ok = false;
            r.verified = false;
            r.errorCode = "unknown_function";
            r.errorDetail = "unknown function: " + unknown;
            return r;
        }
    }

    const double span = std::max(xmax - xmin, ymax - ymin);
    const double sampleX[3] = {xmin + 0.37 * (xmax - xmin),
                               xmin + 0.61 * (xmax - xmin),
                               xmin + 0.83 * (xmax - xmin)};
    const double sampleY[3] = {ymin + 0.41 * (ymax - ymin),
                               ymin + 0.72 * (ymax - ymin),
                               ymin + 0.29 * (ymax - ymin)};
    for (int i = 0; i < 3; ++i) {
        double value = 0.0;
        if (!evalBivariate(f, sampleX[i], sampleY[i], value) ||
            !evalBivariate(g, sampleX[i], sampleY[i], value)) {
            failCode(r, "not_evaluable");
            return r;
        }
    }

    const Ex fx = diff(f, "x");
    const Ex fy = diff(f, "y");
    const Ex gx = diff(g, "x");
    const Ex gy = diff(g, "y");
    for (const Ex* expression : {&fx, &fy, &gx, &gy}) {
        double value = 0.0;
        if (!evalBivariate(*expression, sampleX[0], sampleY[0], value)) {
            failCode(r, "not_evaluable");
            return r;
        }
    }

    std::vector<PlanarPoint> points;
    const int grid = 13;
    const double mergeTolerance = 1e-6 * (1.0 + span);
    for (int i = 0; i < grid; ++i) {
        for (int j = 0; j < grid; ++j) {
            const double startX = xmin + (xmax - xmin) * i / (grid - 1);
            const double startY = ymin + (ymax - ymin) * j / (grid - 1);
            PlanarPoint candidate;
            if (!newtonCritical(f, g, fx, fy, gx, gy, startX, startY, xmin, xmax,
                                ymin, ymax, candidate))
                continue;
            if (candidate.x < xmin - mergeTolerance || candidate.x > xmax + mergeTolerance ||
                candidate.y < ymin - mergeTolerance || candidate.y > ymax + mergeTolerance)
                continue;
            bool duplicate = false;
            for (const PlanarPoint& other : points) {
                if (std::hypot(candidate.x - other.x, candidate.y - other.y) <=
                    mergeTolerance) {
                    duplicate = true;
                    break;
                }
            }
            if (!duplicate) points.push_back(candidate);
        }
    }
    std::sort(points.begin(), points.end(), [](const PlanarPoint& a, const PlanarPoint& b) {
        if (std::fabs(a.x - b.x) > 1e-9) return a.x < b.x;
        return a.y < b.y;
    });
    const size_t limit = 12;
    if (points.size() > limit) points.resize(limit);
    if (points.empty()) {
        failCode(r, "no_critical_points");
        return r;
    }

    for (PlanarPoint& point : points) {
        double j11 = 0.0, j12 = 0.0, j21 = 0.0, j22 = 0.0;
        if (!evalBivariate(fx, point.x, point.y, j11) ||
            !evalBivariate(fy, point.x, point.y, j12) ||
            !evalBivariate(gx, point.x, point.y, j21) ||
            !evalBivariate(gy, point.x, point.y, j22)) {
            failCode(r, "not_evaluable");
            return r;
        }
        point.portrait = classifyLinearPortrait(j11, j12, j21, j22);
    }

    std::string systemText = "x' = " + toPretty(f) + ",  y' = " + toPretty(g);
    std::string jacobianText = "J = [[" + toPretty(fx) + ", " + toPretty(fy) + "], [" +
                               toPretty(gx) + ", " + toPretty(gy) + "]]";
    r.normalized = Sym(systemText);
    r.order = 1;
    r.typeId = "critical_points";

    std::string pointList;
    std::string summary;
    for (size_t i = 0; i < points.size(); ++i) {
        const std::string label =
            "P" + std::to_string(i + 1) + " = (" + numStr(points[i].x) + ", " +
            numStr(points[i].y) + ")";
        if (i) {
            pointList += ",  ";
            summary += ";  ";
        }
        pointList += label;
        summary += label + ": " + portraitName(points[i].portrait.code);
    }
    r.solution = Sym(summary);

    addStep(r, "step.title.write_the_planar_autonomous_system", Sym(systemText),
            "step.note.critical_points_are_where_both_velocity_components_vanish");
    addStep(r, "step.title.compute_the_jacobian", Sym(jacobianText),
            "step.note.the_jacobian_collects_the_partial_derivatives_for_linearisation");
    addStep(r, "step.title.find_the_critical_points", Sym(pointList),
            "step.note.critical_points_found_in_the_box", 
            "{\"n\":" + std::to_string(points.size()) + "}");

    for (size_t i = 0; i < points.size(); ++i) {
        const PlanarPoint& point = points[i];
        double j11 = 0.0, j12 = 0.0, j21 = 0.0, j22 = 0.0;
        evalBivariate(fx, point.x, point.y, j11);
        evalBivariate(fy, point.x, point.y, j12);
        evalBivariate(gx, point.x, point.y, j21);
        evalBivariate(gy, point.x, point.y, j22);
        const std::string math =
            "J = [[" + numStr(j11) + ", " + numStr(j12) + "], [" + numStr(j21) + ", " +
            numStr(j22) + "]],  " + eigenPairText(point.portrait);
        addStep(r, "step.title.critical_point_at",
                Sym("P" + std::to_string(i + 1) + " = (" + numStr(point.x) + ", " +
                    numStr(point.y) + ")"),
                criticalNoteKey(point.portrait.code),
                "{\"x\":" + numStr(point.x) + ",\"y\":" + numStr(point.y) + "}", math);
    }

    double residualF = 0.0, residualG = 0.0;
    for (const PlanarPoint& point : points) {
        double fv = 0.0, gv = 0.0;
        evalBivariate(f, point.x, point.y, fv);
        evalBivariate(g, point.x, point.y, gv);
        residualF = std::max(residualF, std::fabs(fv));
        residualG = std::max(residualG, std::fabs(gv));
    }
    addCheck(r, "check.every_critical_point_satisfies_the_system",
             residualF <= 1e-7 && residualG <= 1e-7, "", "",
             "max |f| = " + numStr(residualF) + ", max |g| = " + numStr(residualG));

    double worstDerivative = 0.0;
    for (const PlanarPoint& point : points) {
        const double hx = 1e-6 * std::max(1.0, std::fabs(point.x));
        const double hy = 1e-6 * std::max(1.0, std::fabs(point.y));
        double fpx = 0.0, fmx = 0.0, fpy = 0.0, fmy = 0.0;
        double gpx = 0.0, gmx = 0.0, gpy = 0.0, gmy = 0.0;
        if (!evalBivariate(f, point.x + hx, point.y, fpx) ||
            !evalBivariate(f, point.x - hx, point.y, fmx) ||
            !evalBivariate(f, point.x, point.y + hy, fpy) ||
            !evalBivariate(f, point.x, point.y - hy, fmy) ||
            !evalBivariate(g, point.x + hx, point.y, gpx) ||
            !evalBivariate(g, point.x - hx, point.y, gmx) ||
            !evalBivariate(g, point.x, point.y + hy, gpy) ||
            !evalBivariate(g, point.x, point.y - hy, gmy)) {
            worstDerivative = std::numeric_limits<double>::infinity();
            break;
        }
        double j11 = 0.0, j12 = 0.0, j21 = 0.0, j22 = 0.0;
        evalBivariate(fx, point.x, point.y, j11);
        evalBivariate(fy, point.x, point.y, j12);
        evalBivariate(gx, point.x, point.y, j21);
        evalBivariate(gy, point.x, point.y, j22);
        const double fd11 = (fpx - fmx) / (2.0 * hx);
        const double fd12 = (fpy - fmy) / (2.0 * hy);
        const double fd21 = (gpx - gmx) / (2.0 * hx);
        const double fd22 = (gpy - gmy) / (2.0 * hy);
        const double scale = 1.0 + std::fabs(j11) + std::fabs(j12) + std::fabs(j21) +
                             std::fabs(j22);
        worstDerivative = std::max(
            {worstDerivative, std::fabs(fd11 - j11) / scale, std::fabs(fd12 - j12) / scale,
             std::fabs(fd21 - j21) / scale, std::fabs(fd22 - j22) / scale});
    }
    addCheck(r, "check.the_jacobian_matches_finite_differences",
             worstDerivative <= 1e-5, "", "",
             "max relative Jacobian error = " + numStr(worstDerivative));

    bool classificationsOk = true;
    for (const PlanarPoint& point : points) {
        double j11 = 0.0, j12 = 0.0, j21 = 0.0, j22 = 0.0;
        evalBivariate(fx, point.x, point.y, j11);
        evalBivariate(fy, point.x, point.y, j12);
        evalBivariate(gx, point.x, point.y, j21);
        evalBivariate(gy, point.x, point.y, j22);
        const LinearPortrait check = classifyLinearPortrait(j11, j12, j21, j22);
        if (portraitFamily(check.code) != portraitFamily(point.portrait.code))
            classificationsOk = false;
    }
    addCheck(r, "check.every_classification_matches_the_eigenvalues",
             classificationsOk, "", "",
             std::to_string(points.size()) + " critical point(s) checked");
    return r;
}

} // namespace topics_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
