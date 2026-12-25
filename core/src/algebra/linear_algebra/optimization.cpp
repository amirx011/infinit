// infinit — classical inequalities and constrained optimization workbenches.
//
// Four topics live here: the Rayleigh quotient over the spectrum of a
// Hermitian matrix, the KKT saddle-point system for a strictly convex
// equality-constrained quadratic program, two-dimensional convex minimization
// from a quadratic form or a symbolic objective, and symbolic/numeric
// verification of classical inequalities (AM-GM, Cauchy-Schwarz, the triangle
// inequality and sum-of-squares certificates).
// SPDX-License-Identifier: Apache-2.0

#include "algebra/linear_algebra/linalg.hpp"
#include "algebra/linear_algebra/advanced_linear.hpp"
#include "algebra/linear_algebra/internal.hpp"

#include "foundation/expression/expr.hpp"
#include "foundation/numeric/numeric.hpp"
#include "foundation/presentation/topic_common.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <complex>
#include <limits>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace ode {

using namespace linalg_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace {

using linalg_adv::C;
using linalg_adv::CMat;
using linalg_adv::CVec;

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

bool squareC(const CMat& A) {
    if (A.empty()) return false;
    for (const auto& row : A)
        if (row.size() != A.size()) return false;
    return true;
}

double frobC(const CMat& A) { return linalg_adv::frobeniusNorm(A); }

CMat identityC(int n) {
    CMat I(n, std::vector<C>(n, C(0.0, 0.0)));
    for (int i = 0; i < n; ++i) I[i][i] = C(1.0, 0.0);
    return I;
}

bool exactNumericMatrix(const SMat& M, CMat& out) {
    out.assign(M.size(), std::vector<C>(M.front().size(), C(0.0, 0.0)));
    for (size_t i = 0; i < M.size(); ++i) {
        if (M[i].size() != M.front().size()) return false;
        for (size_t j = 0; j < M[i].size(); ++j) {
            bool ok = false;
            const double x = evalReal(M[i][j], {}, &ok);
            if (!ok || !std::isfinite(x)) return false;
            out[i][j] = C(x, 0.0);
        }
    }
    return true;
}

// Solve a linear system over exact expressions.  Free coordinates are set to
// zero; an inconsistent system reports linalg_singular_matrix.
bool solveLinearAny(const SMat& A, const std::vector<Ex>& b,
                    std::vector<Ex>& sol, std::string& code) {
    if (A.empty() || A.front().empty() || A.size() != b.size()) {
        code = "linalg_bad_matrix";
        return false;
    }
    const int rows = (int)A.size();
    const int cols = (int)A.front().size();
    SMat aug(rows, std::vector<Ex>(cols + 1, Num(0)));
    for (int i = 0; i < rows; ++i) {
        if ((int)A[i].size() != cols) {
            code = "linalg_bad_matrix";
            return false;
        }
        for (int j = 0; j < cols; ++j) aug[i][j] = A[i][j];
        aug[i][cols] = b[i];
    }
    const Rref g = rowReduce(aug, false);
    for (int r = 0; r < rows; ++r) {
        bool allZero = true;
        for (int j = 0; j < cols; ++j)
            if (!zeroEx(g.m[r][j])) {
                allZero = false;
                break;
            }
        if (allZero && !zeroEx(g.m[r][cols])) {
            code = "linalg_singular_matrix";
            return false;
        }
    }
    sol.assign(cols, Num(0));
    for (size_t r = 0; r < g.pivots.size(); ++r) {
        const int col = g.pivots[r];
        if (col >= cols || (int)r >= rows) continue;
        const Ex pivot = simp(g.m[r][col]);
        const Ex rhs = simp(g.m[r][cols]);
        sol[col] = simp(pivot->isOne() ? rhs : Mul(rhs, Pow(pivot, Num(-1))));
    }
    code.clear();
    return true;
}

bool evalRealVector(const std::vector<Ex>& v, std::vector<double>& out) {
    out.clear();
    for (const auto& e : v) {
        bool ok = false;
        const double x = evalReal(e, {}, &ok);
        if (!ok || !std::isfinite(x)) return false;
        out.push_back(x);
    }
    return true;
}

double normVec(const std::vector<double>& v) {
    double s = 0.0;
    for (double x : v) s += x * x;
    return std::sqrt(s);
}

bool parseDoubleList(const std::string& raw, std::vector<double>& out) {
    out.clear();
    std::string s = raw;
    for (char& c : s) {
        if (c == ',' || c == ';' || c == '\n' || c == '\r' || c == '\t')
            c = ' ';
    }
    std::vector<std::string> tokens;
    std::string cur;
    for (char c : s) {
        if (std::isspace(static_cast<unsigned char>(c))) {
            if (!cur.empty()) {
                tokens.push_back(cur);
                cur.clear();
            }
        } else {
            cur.push_back(c);
        }
    }
    if (!cur.empty()) tokens.push_back(cur);
    if (tokens.empty()) return false;
    for (const auto& t : tokens) {
        try {
            const Ex e = parseExpr(t);
            bool ok = false;
            const double v = evalReal(e, {}, &ok);
            if (!ok || !std::isfinite(v)) return false;
            out.push_back(v);
        } catch (...) {
            return false;
        }
    }
    return true;
}

// ---------------------------------------------------------------- inequalities
Ex exFromRational(const Rational& r) { return Num(r); }

bool rationalFromEx(const Ex& e, Rational& out) {
    if (!e) return false;
    if (e->isNum()) {
        out = e->num;
        return true;
    }
    Ex s = simplify(e);
    if (s && s->isNum()) {
        out = s->num;
        return true;
    }
    bool ok = false;
    const double v = evalReal(e, {}, &ok);
    if (!ok || !std::isfinite(v)) return false;
    out = Rational::fromDouble(v, 1000000);
    return std::fabs(out.toDouble() - v) < 1e-12 * (1.0 + std::fabs(v));
}

// Extract q(x) = x^T P x + lin^T x + c from an expanded expression.
bool extractQuadraticForm(const Ex& raw, std::vector<std::string>& vars,
                          std::vector<std::vector<Rational>>& P,
                          std::vector<Rational>& lin, Rational& c,
                          Ex& expanded, std::string& error) {
    expanded = expand(raw);
    collectSymbols(expanded, vars);
    std::sort(vars.begin(), vars.end());
    if (vars.size() > 6) {
        error = "too many symbols for a quadratic certificate";
        return false;
    }
    const int n = (int)vars.size();
    std::map<std::string, int> index;
    for (int i = 0; i < n; ++i) index[vars[i]] = i;
    P.assign(n, std::vector<Rational>(n, Rational(0)));
    lin.assign(n, Rational(0));
    c = Rational(0);

    std::vector<Ex> terms;
    if (expanded && expanded->isAdd())
        terms = expanded->args;
    else
        terms.push_back(expanded);

    auto addMonomial = [&](const Ex& term) -> bool {
        Rational coeff(1);
        std::vector<int> exps(n, 0);
        std::vector<const Ex*> stack;
        stack.push_back(&term);
        while (!stack.empty()) {
            const Ex* ep = stack.back();
            stack.pop_back();
            const Ex& e = *ep;
            if (!e) return false;
            if (e->isNum()) {
                coeff = coeff * e->num;
                continue;
            }
            if (e->isSym()) {
                auto it = index.find(e->name);
                if (it == index.end()) return false;
                exps[it->second] += 1;
                continue;
            }
            if (e->isMul()) {
                for (const auto& a : e->args) stack.push_back(&a);
                continue;
            }
            if (e->isPow() && e->args.size() == 2 && e->args[0]->isSym() &&
                e->args[1]->isNum() && e->args[1]->num.isInt() &&
                e->args[1]->num.n >= 0 && e->args[1]->num.n <= 2) {
                auto it = index.find(e->args[0]->name);
                if (it == index.end()) return false;
                exps[it->second] += (int)e->args[1]->num.n;
                continue;
            }
            return false;
        }
        int deg = 0;
        for (int x : exps) deg += x;
        if (deg == 0) {
            c = c + coeff;
            return true;
        }
        if (deg == 1) {
            for (int i = 0; i < n; ++i)
                if (exps[i] == 1) {
                    lin[i] = lin[i] + coeff;
                    return true;
                }
            return false;
        }
        if (deg != 2) return false;
        for (int i = 0; i < n; ++i) {
            if (exps[i] == 2) {
                P[i][i] = P[i][i] + coeff;
                return true;
            }
        }
        for (int i = 0; i < n; ++i)
            for (int j = i + 1; j < n; ++j)
                if (exps[i] == 1 && exps[j] == 1) {
                    const Rational half = coeff * Rational(1, 2);
                    P[i][j] = P[i][j] + half;
                    P[j][i] = P[j][i] + half;
                    return true;
                }
        return false;
    };

    for (const auto& t : terms)
        if (!addMonomial(t)) {
            error = "not a quadratic polynomial";
            return false;
        }
    return true;
}

// Produce an exact sum-of-squares certificate q(x) = sum d_k (linear_k)^2 + r
// with every d_k > 0 and r >= 0.  Returns false when the form is not provably
// nonnegative.
bool sosCertificate(const std::vector<std::string>& vars,
                    const std::vector<std::vector<Rational>>& P,
                    const std::vector<Rational>& lin, const Rational& c,
                    Ex& cert, std::string& detail) {
    const int n = (int)vars.size();
    if (n == 0) {
        if (c.n < 0) return false;
        cert = exFromRational(c);
        detail = "constant value";
        return true;
    }
    bool hasLin = false;
    for (const auto& v : lin)
        if (v.n != 0) hasLin = true;

    std::vector<Ex> xs(n, Num(0));
    Ex rem = exFromRational(c);
    if (hasLin) {
        SMat K(n, std::vector<Ex>(n, Num(0)));
        std::vector<Ex> rhs(n, Num(0));
        for (int i = 0; i < n; ++i) {
            for (int j = 0; j < n; ++j) K[i][j] = exFromRational(P[i][j]);
            rhs[i] = exFromRational(lin[i] * Rational(-1, 2));
        }
        std::string code;
        if (!solveLinearAny(K, rhs, xs, code)) return false;
        rem = exFromRational(c);
        for (int i = 0; i < n; ++i)
            rem = Add(rem, Mul(Num(Rational(1, 2)),
                               Mul(exFromRational(lin[i]), xs[i])));
        rem = tidy(rem);
        Rational remRat;
        if (!rationalFromEx(rem, remRat) || remRat.n < 0) return false;
        rem = exFromRational(remRat);
    }

    std::vector<std::vector<Rational>> A = P;
    Ex total = rem;
    for (int k = 0; k < n; ++k) {
        const Rational d = A[k][k];
        if (d.n < 0) return false;
        if (d.n == 0) {
            for (int i = k + 1; i < n; ++i)
                if (A[i][k].n != 0) return false;
            continue;
        }
        std::vector<Rational> L(n, Rational(0));
        L[k] = Rational(1);
        for (int i = k + 1; i < n; ++i)
            L[i] = A[i][k] / d;
        Ex form = Add(Sym(vars[k]), Mul(Num(-1), xs[k]));
        for (int i = k + 1; i < n; ++i) {
            if (L[i].n == 0) continue;
            form = Add(form, Mul(exFromRational(L[i]),
                                 Add(Sym(vars[i]), Mul(Num(-1), xs[i]))));
        }
        total = Add(total, Mul(exFromRational(d), Pow(form, Num(2))));
        for (int i = k + 1; i < n; ++i)
            for (int j = k + 1; j < n; ++j)
                A[i][j] = A[i][j] - L[i] * d * L[j];
    }
    cert = tidy(expand(total));
    detail = hasLin ? "completed the square around the stationary point"
                    : "symmetric LDL^T decomposition gives a sum of squares";
    return true;
}

} // namespace

// ================================================================ Rayleigh quotient
Result optRayleigh(const TopicRequest& req) {
    Result r;
    baseId(r, "opt_rayleigh", "v");
    CMat A;
    std::string code;
    if (!parseComplexField(req, "matrix", "2, 1; 1, 2", A, code)) {
        failCode(r, code.empty() ? "linalg_bad_matrix" : code);
        return r;
    }
    if (!squareC(A)) {
        failCode(r, "linalg_not_square");
        return r;
    }
    const int n = (int)A.size();
    const double scale = std::max(1e-300, linalg_adv::maxAbs(A));
    addStep(r, "step.title.write_the_matrix",
            Sym("A = " + linalg_adv::complexMatrixText(A, 6, scale)));

    CVec values;
    CMat vectors;
    if (!linalg_adv::hermitianEigen(A, values, vectors, &code)) {
        failCode(r, code.empty() ? "linalg_eigenvalues_unavailable" : code);
        return r;
    }
    const double tol = 1e-8 * std::max(1.0, scale);
    bool ordered = true;
    for (int i = 1; i < n; ++i)
        if (values[i].real() < values[i - 1].real() - tol) ordered = false;
    addCheck(r, "check.the_eigenvalues_are_ordered", ordered, "", "",
             "lambda_1 <= ... <= lambda_n");
    CMat D(n, std::vector<C>(n, C(0.0, 0.0)));
    for (int i = 0; i < n; ++i) D[i][i] = values[i];
    const CMat residual =
        linalg_adv::subtractC(linalg_adv::multiplyC(A, vectors),
                              linalg_adv::multiplyC(vectors, D));
    const double factorResidual =
        frobC(residual) / std::max({1e-300, frobC(A), frobC(vectors)});
    addCheck(r, "check.hermitian_factorization_holds",
             std::isfinite(factorResidual) && factorResidual <= 1e-7, "", "",
             "||A V - V Lambda||_F = " + numStr(frobC(residual), 6));
    const CMat orth =
        linalg_adv::subtractC(
            linalg_adv::multiplyC(linalg_adv::adjoint(vectors), vectors),
            identityC(n));
    addCheck(r, "check.unitary_factor_is_unitary", frobC(orth) <= 1e-7, "", "",
             "||V^H V - I||_F = " + numStr(frobC(orth), 6));

    const std::string rawV = req.matrixText("v", req.matrixText("vector", ""));
    CVec v;
    if (!rawV.empty()) {
        if (!linalg_adv::parseComplexVector(rawV, v, code, 400)) {
            failCode(r, code.empty() ? "linalg_bad_rhs" : code);
            return r;
        }
        if ((int)v.size() != n) {
            failCode(r, "linalg_dimension_mismatch");
            return r;
        }
    } else {
        v.assign(n, C(1.0, 0.0));
    }
    C den(0.0, 0.0), num(0.0, 0.0);
    for (int i = 0; i < n; ++i) den += std::conj(v[i]) * v[i];
    if (std::abs(den) <= 1e-300) {
        failCode(r, "linalg_numeric_required");
        return r;
    }
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j)
            num += std::conj(v[i]) * A[i][j] * v[j];
    const C quotient = num / den;
    const double lmin = values.front().real();
    const double lmax = values.back().real();
    const double qscale = std::max({1.0, std::fabs(lmin), std::fabs(lmax),
                                    std::abs(quotient)});
    const double boundTol = 1e-8 * qscale;
    const bool inside = std::fabs(quotient.imag()) <= boundTol &&
                        quotient.real() >= lmin - boundTol &&
                        quotient.real() <= lmax + boundTol;
    addCheck(r, "check.opt_rayleigh_bounds", inside, "", "",
             "lambda_min <= R(A,v) <= lambda_max");
    addStep(r, "step.title.check_the_rayleigh_quotient",
            Sym("R(A, v) = " +
                linalg_adv::complexNumberText(quotient, 8, qscale) +
                ",   lambda_min = " + numStr(lmin, 8, scale) +
                ",   lambda_max = " + numStr(lmax, 8, scale)));

    auto rayleighOfCol = [&](int col) {
        C d(0.0, 0.0), nv(0.0, 0.0);
        for (int i = 0; i < n; ++i)
            nv += std::conj(vectors[i][col]) * vectors[i][col];
        for (int i = 0; i < n; ++i)
            for (int j = 0; j < n; ++j)
                d += std::conj(vectors[i][col]) * A[i][j] * vectors[j][col];
        return d / nv;
    };
    const double rmin = rayleighOfCol(0).real();
    const double rmax = rayleighOfCol(n - 1).real();
    const bool extremal =
        std::fabs(rmin - lmin) <= 1e-7 * (1.0 + std::fabs(lmin)) &&
        std::fabs(rmax - lmax) <= 1e-7 * (1.0 + std::fabs(lmax));
    addCheck(r, "check.opt_rayleigh_extremal_eigenvectors", extremal, "", "",
             "eigenvector Rayleigh values match the spectrum endpoints");

    r.functions.push_back("lambda_min = " + numStr(lmin, 8, scale));
    r.functions.push_back("lambda_max = " + numStr(lmax, 8, scale));
    r.functions.push_back("R(A, v) = " +
                          linalg_adv::complexNumberText(quotient, 8, qscale));
    r.solution = Sym("lambda_min <= R(A, v) <= lambda_max:  " +
                     numStr(lmin, 8, scale) + " <= " +
                     linalg_adv::complexNumberText(quotient, 8, qscale) +
                     " <= " + numStr(lmax, 8, scale));
    r.closedForm = false;
    r.numericOnly = true;
    return r;
}

// ================================================================ KKT quadratic program
Result optKktQp(const TopicRequest& req) {
    Result r;
    baseId(r, "opt_kkt_qp", "x");
    SMat Q;
    std::string code;
    if (!parseMatrixText(req.matrixText("matrix_q",
                                        req.matrixText("matrix", "2, 0; 0, 2")),
                         Q, code, 8)) {
        failCode(r, code.empty() ? "linalg_bad_matrix" : code);
        return r;
    }
    const int n = (int)Q.size();
    if (n == 0 || (int)Q.front().size() != n) {
        failCode(r, "linalg_not_square");
        return r;
    }
    std::vector<Ex> c, b;
    if (!parseVectorText(req.matrixText("c", "-2, -4"), c, code, 8)) {
        failCode(r, code.empty() ? "linalg_bad_rhs" : code);
        return r;
    }
    if ((int)c.size() != n) {
        failCode(r, "linalg_dimension_mismatch");
        return r;
    }
    SMat A;
    if (!parseMatrixText(req.matrixText("matrix_a", "1, 1"), A, code, 8)) {
        failCode(r, code.empty() ? "linalg_bad_matrix" : code);
        return r;
    }
    if (A.empty() || (int)A.front().size() != n) {
        failCode(r, "linalg_dimension_mismatch");
        return r;
    }
    const int m = (int)A.size();
    if (!parseVectorText(req.matrixText("rhs", "1"), b, code, 8) ||
        (int)b.size() != m) {
        failCode(r, code.empty() ? "linalg_bad_rhs" : code);
        return r;
    }
    if (!symmetricMatrix(Q)) {
        failCode(r, "linalg_not_symmetric");
        return r;
    }
    CMat Qc;
    if (!exactNumericMatrix(Q, Qc)) {
        failCode(r, "linalg_numeric_required");
        return r;
    }
    CMat L;
    std::string cholCode;
    if (!linalg_adv::complexCholesky(Qc, L, &cholCode)) {
        failCode(r, cholCode.empty() ? "linalg_not_positive_definite" : cholCode);
        return r;
    }
    addStep(r, "step.title.write_the_matrix",
            Sym("Q = " + matText(Q) + ",   A = " + matText(A) +
                ",   c = " + vectorText(c) + ",   b = " + vectorText(b)));
    const CMat rec = linalg_adv::multiplyC(L, linalg_adv::adjoint(L));
    addCheck(r, "check.cholesky_reconstructs_the_matrix",
             frobC(linalg_adv::subtractC(rec, Qc)) <=
                 1e-8 * std::max(1.0, frobC(Qc)),
             "", "", "L L^T = Q");

    const int N = n + m;
    SMat K(N, std::vector<Ex>(N, Num(0)));
    std::vector<Ex> rhs(N, Num(0));
    for (int i = 0; i < n; ++i) {
        for (int j = 0; j < n; ++j) K[i][j] = Q[i][j];
        for (int j = 0; j < m; ++j) K[i][n + j] = A[j][i];
        rhs[i] = Mul(Num(-1), c[i]);
    }
    for (int i = 0; i < m; ++i) {
        for (int j = 0; j < n; ++j) K[n + i][j] = A[i][j];
        rhs[n + i] = b[i];
    }
    std::vector<Ex> sol;
    if (!solveLinearAny(K, rhs, sol, code)) {
        failCode(r, code.empty() ? "linalg_singular_matrix" : code);
        return r;
    }
    std::vector<Ex> x(sol.begin(), sol.begin() + n);
    std::vector<Ex> lambda(sol.begin() + n, sol.end());

    std::vector<Ex> station(n, Num(0));
    for (int i = 0; i < n; ++i) {
        Ex term = c[i];
        for (int j = 0; j < n; ++j) term = Add(term, Mul(Q[i][j], x[j]));
        for (int j = 0; j < m; ++j)
            term = Add(term, Mul(A[j][i], lambda[j]));
        station[i] = simp(term);
    }
    bool stationExact = true;
    for (const auto& e : station)
        if (!zeroEx(e)) stationExact = false;
    std::vector<double> stationNum;
    const bool stationNumericOk = evalRealVector(station, stationNum);
    const double stationNorm = stationNumericOk ? normVec(stationNum) : 0.0;
    const bool stationOk = stationExact || (stationNumericOk && stationNorm <= 1e-8);
    addCheck(r, "check.opt_kkt_stationarity", stationOk, "", "",
             "||Q x* + c + A^T lambda*|| = " + numStr(stationNorm, 6));

    std::vector<Ex> primal(m, Num(0));
    for (int i = 0; i < m; ++i) {
        Ex term = Num(0);
        for (int j = 0; j < n; ++j) term = Add(term, Mul(A[i][j], x[j]));
        primal[i] = simp(Add(term, Mul(Num(-1), b[i])));
    }
    bool primalExact = true;
    for (const auto& e : primal)
        if (!zeroEx(e)) primalExact = false;
    std::vector<double> primalNum;
    const bool primalNumericOk = evalRealVector(primal, primalNum);
    const double primalNorm = primalNumericOk ? normVec(primalNum) : 0.0;
    const bool primalOk = primalExact || (primalNumericOk && primalNorm <= 1e-8);
    addCheck(r, "check.opt_kkt_primal_feasibility", primalOk, "", "",
             "||A x* - b|| = " + numStr(primalNorm, 6));

    Ex objective = Num(0);
    for (int i = 0; i < n; ++i) {
        for (int j = 0; j < n; ++j)
            objective = Add(objective,
                            Mul(Num(Rational(1, 2)),
                                Mul(x[i], Mul(Q[i][j], x[j]))));
        objective = Add(objective, Mul(c[i], x[i]));
    }
    objective = tidy(objective);
    addStep(r, "step.title.find_the_saddle_point",
            Sym("x* = " + vectorText(x) + ",   lambda* = " +
                vectorText(lambda)));
    r.functions.push_back("x* = " + vectorText(x));
    r.functions.push_back("lambda* = " + vectorText(lambda));
    r.functions.push_back("f* = " + plain(objective));
    r.functions.push_back("stationarity residual = " + numStr(stationNorm, 6));
    r.functions.push_back("primal feasibility residual = " +
                          numStr(primalNorm, 6));
    r.solution = Sym("x* = " + vectorText(x) + ",   lambda* = " +
                     vectorText(lambda) + ",   f* = " + plain(objective));
    r.closedForm = true;
    r.numericOnly = false;
    r.method = "KKT saddle-point linear system with Cholesky certificate";
    return r;
}

// ================================================================ convex 2D
Result optConvex2d(const TopicRequest& req) {
    Result r;
    baseId(r, "opt_convex_2d", "x");
    const std::string fText = req.text("f", "");
    if (!fText.empty()) {
        const std::string xv = req.text("var", "x");
        const std::string yv = req.text("var2", "y");
        Ex f;
        try {
            f = parseExpr(fText);
        } catch (const std::exception& e) {
            r.errorDetail = e.what();
            failCode(r, "bad_expression");
            return r;
        }
        Ex fx = simplify(diff(f, xv));
        Ex fy = simplify(diff(f, yv));
        Ex fxx = simplify(diff(fx, xv));
        Ex fxy = simplify(diff(fx, yv));
        Ex fyy = simplify(diff(fy, yv));
        double x = req.number("x0", 0.5);
        double y = req.number("y0", -0.5);
        bool converged = false;
        for (int iter = 0; iter < 60; ++iter) {
            bool ok1 = false, ok2 = false;
            const double gx = evalReal(fx, {{xv, x}, {yv, y}}, &ok1);
            const double gy = evalReal(fy, {{xv, x}, {yv, y}}, &ok2);
            if (!ok1 || !ok2 || !std::isfinite(gx) || !std::isfinite(gy)) break;
            if (std::hypot(gx, gy) <= 1e-11) {
                converged = true;
                break;
            }
            bool h0 = false, h1 = false, h2 = false;
            const double hxx = evalReal(fxx, {{xv, x}, {yv, y}}, &h0);
            const double hxy = evalReal(fxy, {{xv, x}, {yv, y}}, &h1);
            const double hyy = evalReal(fyy, {{xv, x}, {yv, y}}, &h2);
            if (!h0 || !h1 || !h2 || !std::isfinite(hxx) ||
                !std::isfinite(hxy) || !std::isfinite(hyy))
                break;
            const double det = hxx * hyy - hxy * hxy;
            if (std::fabs(det) <= 1e-14 * (1.0 + std::fabs(hxx * hyy))) break;
            const double dx = -(hyy * gx - hxy * gy) / det;
            const double dy = -(-hxy * gx + hxx * gy) / det;
            x += dx;
            y += dy;
            if (std::hypot(dx, dy) <= 1e-13 * (1.0 + std::hypot(x, y)))
                converged = true;
        }
        addStep(r, "step.title.write_the_matrix",
                Sym("f(" + xv + ", " + yv + ") = " + fText));
        bool gxOk = false, gyOk = false;
        const double gx = evalReal(fx, {{xv, x}, {yv, y}}, &gxOk);
        const double gy = evalReal(fy, {{xv, x}, {yv, y}}, &gyOk);
        addStep(r, "step.title.gradient_at_point",
                Sym("nabla f(" + numStr(x, 8) + ", " + numStr(y, 8) +
                    ") = (" + numStr(gxOk ? gx : NAN, 8) + ", " +
                    numStr(gyOk ? gy : NAN, 8) + ")"));
        addCheck(r, "check.opt_convex_stationary_gradient", converged, "", "",
                 "||nabla f(x*)|| <= 1e-8");

        auto hessianAt = [&](double xx, double yy, CMat& H) {
            bool a = false, b = false, c2 = false;
            const double axx = evalReal(fxx, {{xv, xx}, {yv, yy}}, &a);
            const double axy = evalReal(fxy, {{xv, xx}, {yv, yy}}, &b);
            const double ayy = evalReal(fyy, {{xv, xx}, {yv, yy}}, &c2);
            if (!a || !b || !c2 || !std::isfinite(axx) ||
                !std::isfinite(axy) || !std::isfinite(ayy))
                return false;
            H = {{C(axx, 0.0), C(axy, 0.0)}, {C(axy, 0.0), C(ayy, 0.0)}};
            return true;
        };
        CMat H, L;
        std::string cholCode;
        const bool gotH = hessianAt(x, y, H);
        const bool spd = gotH && linalg_adv::complexCholesky(H, L, &cholCode);
        addCheck(r, "check.opt_convex_hessian_positive_definite",
                 spd && converged, "", "",
                 spd ? "H is positive definite at x*"
                     : "H is not positive definite");
        if (!spd || !converged) {
            if (!converged)
                failCode(r, "linalg_numeric_required");
            else if (cholCode == "linalg_not_positive_definite")
                failCode(r, "linalg_not_positive_definite");
            else
                failCode(r, cholCode.empty() ? "linalg_numeric_required"
                                             : cholCode);
            return r;
        }
        bool ok0 = false;
        const double f0 = evalReal(f, {{xv, x}, {yv, y}}, &ok0);
        bool localMin = ok0 && std::isfinite(f0);
        const double h = 0.15;
        const double pert[8][2] = {{h, 0.0},     {0.0, h},     {-h, 0.0},
                                   {0.0, -h},    {h / 2, h / 2},
                                   {-h / 2, h / 2}, {h / 2, -h / 2},
                                   {-h / 2, -h / 2}};
        for (const auto& p : pert) {
            bool okp = false;
            const double f1 =
                evalReal(f, {{xv, x + p[0]}, {yv, y + p[1]}}, &okp);
            if (!okp || !std::isfinite(f1) ||
                f1 < f0 - 1e-9 * (1.0 + std::fabs(f0))) {
                localMin = false;
                break;
            }
        }
        addCheck(r, "check.opt_convex_neighborhood_minimum", localMin, "", "",
                 "f(x* + delta) >= f(x*) on a neighbourhood sample");
        r.functions.push_back("x* = (" + numStr(x, 8) + ", " +
                              numStr(y, 8) + ")");
        r.functions.push_back("f(x*) = " + numStr(f0, 8));
        r.solution = Sym("x* = (" + numStr(x, 8) + ", " + numStr(y, 8) +
                         "),   f* = " + numStr(f0, 8));
        r.closedForm = false;
        r.numericOnly = true;
        r.method = "Newton iteration on the gradient with Cholesky Hessian check";
        return r;
    }

    SMat Q;
    std::string code;
    if (!parseMatrixText(req.matrixText("matrix_q",
                                        req.matrixText("matrix", "4, 1; 1, 3")),
                         Q, code, 4)) {
        failCode(r, code.empty() ? "linalg_bad_matrix" : code);
        return r;
    }
    if (Q.size() != 2 || (int)Q.front().size() != 2) {
        failCode(r, "linalg_dimension_mismatch");
        return r;
    }
    if (!symmetricMatrix(Q)) {
        failCode(r, "linalg_not_symmetric");
        return r;
    }
    std::vector<Ex> c;
    if (!parseVectorText(req.matrixText("c", "0, 0"), c, code, 4) ||
        c.size() != 2) {
        failCode(r, code.empty() ? "linalg_bad_rhs" : code);
        return r;
    }
    CMat Qc;
    if (!exactNumericMatrix(Q, Qc)) {
        failCode(r, "linalg_numeric_required");
        return r;
    }
    CMat L;
    std::string cholCode;
    if (!linalg_adv::complexCholesky(Qc, L, &cholCode)) {
        failCode(r, cholCode.empty() ? "linalg_not_positive_definite" : cholCode);
        return r;
    }
    CVec values;
    CMat vectors;
    if (!linalg_adv::hermitianEigen(Qc, values, vectors, &code)) {
        failCode(r, code.empty() ? "linalg_eigenvalues_unavailable" : code);
        return r;
    }
    addStep(r, "step.title.write_the_matrix",
            Sym("Q = " + matText(Q) + ",   c = " + vectorText(c) +
                ",   f(x) = 1/2 x^T Q x + c^T x"));
    const CMat rec = linalg_adv::multiplyC(L, linalg_adv::adjoint(L));
    addCheck(r, "check.cholesky_reconstructs_the_matrix",
             frobC(linalg_adv::subtractC(rec, Qc)) <=
                 1e-8 * std::max(1.0, frobC(Qc)),
             "", "", "L L^T = Q");
    bool eigPositive = true;
    for (const C& z : values)
        if (z.real() <= 0.0) eigPositive = false;
    addCheck(r, "check.opt_convex_hessian_positive_definite", eigPositive, "",
             "",
             "lambda_min(Q) = " +
                 numStr(values.empty() ? 0.0 : values.front().real(), 6));

    std::vector<Ex> rhs = {Mul(Num(-1), c[0]), Mul(Num(-1), c[1])};
    std::vector<Ex> xs;
    if (!solveLinearAny(Q, rhs, xs, code)) {
        failCode(r, code.empty() ? "linalg_singular_matrix" : code);
        return r;
    }
    std::vector<Ex> grad(2, Num(0));
    for (int i = 0; i < 2; ++i) {
        Ex term = c[i];
        for (int j = 0; j < 2; ++j) term = Add(term, Mul(Q[i][j], xs[j]));
        grad[i] = simplify(term);
    }
    bool gradExact = zeroEx(grad[0]) && zeroEx(grad[1]);
    std::vector<double> gradNum;
    const bool gradNumOk = evalRealVector(grad, gradNum);
    const double gradNorm = gradNumOk ? normVec(gradNum) : 0.0;
    const bool gradOk = gradExact || (gradNumOk && gradNorm <= 1e-8);
    addCheck(r, "check.opt_convex_stationary_gradient", gradOk, "", "",
             "||Q x* + c|| = " + numStr(gradNorm, 6));

    Ex objective = Num(0);
    for (int i = 0; i < 2; ++i) {
        for (int j = 0; j < 2; ++j)
            objective = Add(objective,
                            Mul(Num(Rational(1, 2)),
                                Mul(xs[i], Mul(Q[i][j], xs[j]))));
        objective = Add(objective, Mul(c[i], xs[i]));
    }
    objective = tidy(objective);
    std::vector<double> xsNum;
    bool xsOk = evalRealVector(xs, xsNum);
    bool localMin = xsOk;
    double f0 = 0.0;
    if (xsOk) {
        auto evalObj = [&](double x0, double x1, bool& ok) {
            bool o = true;
            const double q00 = evalReal(Q[0][0], {}, &o);
            const double q01 = evalReal(Q[0][1], {}, &o);
            const double q11 = evalReal(Q[1][1], {}, &o);
            const double c0 = evalReal(c[0], {}, &o);
            const double c1 = evalReal(c[1], {}, &o);
            const double v = 0.5 * (q00 * x0 * x0 + 2.0 * q01 * x0 * x1 +
                                    q11 * x1 * x1) +
                             c0 * x0 + c1 * x1;
            ok = o && std::isfinite(v);
            return v;
        };
        bool o0 = false;
        f0 = evalObj(xsNum[0], xsNum[1], o0);
        localMin = o0;
        const double step = 0.2;
        const double pert[8][2] = {{step, 0.0},     {0.0, step},
                                   {-step, 0.0},    {0.0, -step},
                                   {step / 2, step / 2},
                                   {-step / 2, step / 2},
                                   {step / 2, -step / 2},
                                   {-step / 2, -step / 2}};
        for (const auto& p : pert) {
            bool op = false;
            const double f1 =
                evalObj(xsNum[0] + p[0], xsNum[1] + p[1], op);
            if (!op || f1 < f0 - 1e-10 * (1.0 + std::fabs(f0))) {
                localMin = false;
                break;
            }
        }
    }
    addCheck(r, "check.opt_convex_neighborhood_minimum", localMin, "", "",
             "f(x* + delta) >= f(x*) for a sampled neighbourhood");

    addStep(r, "step.title.find_the_saddle_point",
            Sym("x* = " + vectorText(xs) + ",   f* = " + plain(objective)));
    r.functions.push_back("x* = " + vectorText(xs));
    r.functions.push_back("f* = " + plain(objective));
    r.functions.push_back("lambda_min(Q) = " +
                          numStr(values.empty() ? 0.0 : values.front().real(),
                                 6));
    r.solution = Sym("x* = " + vectorText(xs) + ",   f* = " +
                     plain(objective));
    r.closedForm = true;
    r.numericOnly = false;
    r.method = "Cholesky positive-definiteness certificate and exact stationarity";
    return r;
}

// ================================================================ inequalities
Result calcInequalityVerify(const TopicRequest& req) {
    Result r;
    baseId(r, "calc_inequality_verify", "expr");
    const std::string rawKind = lowerText(req.text("kind", "auto"));
    std::string kind = rawKind;
    if (kind == "amgm" || kind == "am-gm") kind = "am_gm";
    if (kind == "cauchy_schwarz" || kind == "cs") kind = "cauchy";
    const std::string exprIn = req.text("expr", req.text("form", ""));
    const std::string uRaw = req.text("u", "");
    const std::string vRaw = req.text("v", "");
    const std::string valuesRaw = req.text("values", "");
    if (kind == "auto") {
        if (!exprIn.empty() || !req.text("lhs", "").empty())
            kind = "sos";
        else if (!uRaw.empty() || !vRaw.empty())
            kind = "cauchy";
        else if (!valuesRaw.empty())
            kind = "am_gm";
        else
            kind = "sos";
    }

    if (kind == "sos" || kind == "symbolic" || kind == "quadratic") {
        std::string exprText = exprIn;
        bool flipped = false;
        if (exprText.empty()) {
            const std::string lhs = req.text("lhs", "a^2+b^2-2*a*b");
            const std::string rhs = req.text("rhs", "0");
            exprText = "(" + lhs + ")-(" + rhs + ")";
            const std::string rel = req.text("relation", ">=");
            if (rel == "<=" || rel == "<") flipped = true;
        } else {
            auto cut = [&](const std::string& op, bool flip) {
                const size_t p = exprText.find(op);
                if (p == std::string::npos) return false;
                const std::string lhs = exprText.substr(0, p);
                const std::string rhs = exprText.substr(p + op.size());
                exprText = "(" + lhs + ")-(" + rhs + ")";
                flipped = flip;
                return true;
            };
            if (exprText.find(">=") != std::string::npos) cut(">=", false);
            else if (exprText.find("<=") != std::string::npos) cut("<=", true);
            else if (exprText.find(">") != std::string::npos) cut(">", false);
            else if (exprText.find("<") != std::string::npos) cut("<", true);
            else if (exprText.find("=") != std::string::npos) cut("=", false);
        }
        Ex raw;
        try {
            raw = parseExpr(exprText);
        } catch (const std::exception& e) {
            r.errorDetail = e.what();
            failCode(r, "bad_expression");
            return r;
        }
        if (flipped) raw = Mul(Num(-1), raw);
        addStep(r, "step.title.write_the_matrix",
                Sym("need to prove:  " + exprText + " >= 0"));
        std::vector<std::string> vars;
        std::vector<std::vector<Rational>> P;
        std::vector<Rational> lin;
        Rational c;
        Ex expanded;
        std::string why;
        if (!extractQuadraticForm(raw, vars, P, lin, c, expanded, why)) {
            std::vector<std::string> syms;
            collectSymbols(raw, syms);
            if (syms.empty()) {
                bool ok = false;
                const double v = evalReal(raw, {}, &ok);
                const bool nonneg = ok && v >= -1e-10;
                addCheck(r, "check.ineq_symbolic_sos", nonneg, "", "",
                         "constant expression evaluates to " + numStr(v, 8));
                r.solution = Sym(nonneg ? "verified numerical inequality"
                                        : "inequality does not hold");
                return r;
            }
            r.errorDetail = why;
            failCode(r, "unsupported_form");
            return r;
        }
        Ex cert;
        std::string method;
        const bool okCert = sosCertificate(vars, P, lin, c, cert, method);
        bool rewritten = false;
        if (okCert && cert) {
            Ex diffEx =
                simplify(expand(Add(expand(cert), Mul(Num(-1), expanded))));
            rewritten = zeroEx(diffEx);
        }
        addCheck(r, "check.ineq_symbolic_sos", okCert && rewritten, "", "",
                 okCert ? (method + ":  " + plain(cert))
                        : "no nonnegative sum-of-squares certificate found");
        addStep(r, "step.title.check_by_substitution",
                Sym(okCert && cert ? (exprText + " = " + plain(cert))
                                   : exprText));
        r.functions.push_back("q = " + plain(expanded));
        if (okCert && cert)
            r.functions.push_back("SOS certificate: " + plain(cert));
        r.solution =
            Sym(okCert && cert ? ("proved:  " + exprText + " = " + plain(cert))
                               : (okCert ? "proved nonnegative" : "not proved"));
        return r;
    }

    if (kind == "am_gm" || kind == "amgm") {
        std::vector<double> vals;
        std::string raw = valuesRaw;
        if (raw.empty()) {
            raw = req.matrixText("x", "");
            if (!raw.empty()) {
                const double y =
                    req.number("y", std::numeric_limits<double>::quiet_NaN());
                const double z =
                    req.number("z", std::numeric_limits<double>::quiet_NaN());
                if (!std::isnan(y)) raw += "," + numStr(y, 15);
                if (!std::isnan(z)) raw += "," + numStr(z, 15);
            }
        }
        if (!parseDoubleList(raw, vals) || vals.size() < 2) {
            failCode(r, "bad_expression");
            return r;
        }
        bool positive = true;
        long double sum = 0.0L, prod = 1.0L;
        for (double v : vals) {
            if (!(v > 0.0)) positive = false;
            sum += v;
            prod *= (long double)v;
        }
        const long double n = (long double)vals.size();
        const long double am = sum / n;
        const long double gm = std::pow(prod, 1.0L / n);
        const long double tol = 1e-12L * (1.0L + std::fabsl(am));
        const bool ok = positive && am + tol >= gm;
        addStep(r, "step.title.write_the_matrix", Sym("values = " + raw));
        addCheck(r, "check.ineq_numeric_am_gm", ok, "", "",
                 "AM = " + numStr((double)am, 10) + ", GM = " +
                     numStr((double)gm, 10));
        r.functions.push_back("AM = " + numStr((double)am, 10));
        r.functions.push_back("GM = " + numStr((double)gm, 10));
        r.solution = Sym("AM >= GM holds with gap " +
                         numStr((double)(am - gm), 10));
        return r;
    }

    if (kind == "cauchy" || kind == "triangle") {
        std::vector<double> u, v;
        const std::string ur =
            uRaw.empty() ? req.matrixText("x", "1, 2, 3") : uRaw;
        const std::string vr =
            vRaw.empty() ? req.matrixText("y", "3, 2, 1") : vRaw;
        if (!parseDoubleList(ur, u) || !parseDoubleList(vr, v) ||
            u.size() != v.size()) {
            failCode(r, "linalg_dimension_mismatch");
            return r;
        }
        double dot = 0.0, nu = 0.0, nv = 0.0;
        for (size_t i = 0; i < u.size(); ++i) {
            dot += u[i] * v[i];
            nu += u[i] * u[i];
            nv += v[i] * v[i];
        }
        nu = std::sqrt(nu);
        nv = std::sqrt(nv);
        addStep(r, "step.title.write_the_matrix",
                Sym("u = " + ur + ",   v = " + vr));
        if (kind == "cauchy") {
            const bool ok =
                std::fabs(dot) <= nu * nv + 1e-10 * (1.0 + nu * nv);
            addCheck(r, "check.ineq_numeric_cauchy_schwarz", ok, "", "",
                     "|u.v| = " + numStr(std::fabs(dot), 10) +
                         ", ||u|| ||v|| = " + numStr(nu * nv, 10));
            r.functions.push_back("u.v = " + numStr(dot, 10));
            r.functions.push_back("||u|| ||v|| = " + numStr(nu * nv, 10));
            r.solution = Sym("|u.v| <= ||u|| ||v||");
        } else {
            double nsum = 0.0;
            for (size_t i = 0; i < u.size(); ++i) {
                const double d = u[i] + v[i];
                nsum += d * d;
            }
            nsum = std::sqrt(nsum);
            const bool ok = nsum <= nu + nv + 1e-10 * (1.0 + nu + nv);
            addCheck(r, "check.ineq_numeric_triangle", ok, "", "",
                     "||u+v|| = " + numStr(nsum, 10) +
                         ", ||u||+||v|| = " + numStr(nu + nv, 10));
            r.functions.push_back("||u+v|| = " + numStr(nsum, 10));
            r.functions.push_back("||u|| + ||v|| = " + numStr(nu + nv, 10));
            r.solution = Sym("||u+v|| <= ||u|| + ||v||");
        }
        return r;
    }

    failCode(r, "bad_argument");
    return r;
}

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
