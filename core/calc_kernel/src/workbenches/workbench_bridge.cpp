// Infinit Lab — bridge to the existing exact workbenches (matrices, ODE).
// SPDX-License-Identifier: Apache-2.0
#include "kernel/plugins.hpp"

#include "kernel/internal.hpp"
#include "kernel/matrix_parser.hpp"
#include "kernel/plugin_util.hpp"

#include "calc_kernel/core/plugin.hpp"
#include "foundation/model/solver.hpp"
#include "workbenches/topics.hpp"

#include <algorithm>
#include <cstdint>
#include <limits>
#include <stdexcept>

namespace calc_kernel {
namespace {

using detail::Ex;

using Matrix = std::vector<std::vector<Ex>>;

bool parseMatrix(const std::string& text, Matrix* out) {
    ParsedMatrix parsed = parseUnifiedMatrix(text);
    if (!parsed.ok) return false;
    out->clear();
    for (const auto& rowText : parsed.rows) {
        std::vector<Ex> row;
        row.reserve(rowText.size());
        for (const auto& cell : rowText) {
            detail::ParsedInput p = detail::parseInput(cell, "x");
            if (!p.ok) return false;
            row.push_back(p.expr);
        }
        out->push_back(std::move(row));
    }
    if (out->empty()) return false;
    const size_t cols = out->front().size();
    for (const auto& r : *out)
        if (r.size() != cols) return false;
    return true;
}

// A single matrix may arrive split by the call parser when the user writes
// det(1,2;3,4): every top-level comma became a separate argument.  Joining
// them back with commas restores the intended text.
bool parseSingleMatrix(const std::vector<std::string>& args, Matrix* out) {
    std::string joined;
    for (size_t i = 0; i < args.size(); ++i) {
        if (i) joined += ",";
        joined += detail::trim(args[i]);
    }
    return parseMatrix(joined, out);
}

Ex exactQuotient(const Ex& numerator, const Ex& denominator) {
    Ex value = ode::Mul(numerator, ode::Pow(denominator, ode::Num(-1)));
    return detail::simplifyExact(ode::cancelCommon(ode::together(value)));
}

#if defined(__SIZEOF_INT128__)
using Wide = __int128;

// A rational matrix is scaled row by row to an integer matrix before Bareiss.
// The bare expression tree is exact but a Rational coefficient is an int64
// pair, and the intermediate products of a 5x5 with three-digit entries can
// exceed that range even though the determinant itself fits.  A 128-bit
// fraction-free pass keeps the whole computation exact without giving up on
// the matrix.
bool allNumeric(const Matrix& A, std::vector<std::vector<ode::Rational>>* out) {
    out->assign(A.size(), {});
    for (size_t i = 0; i < A.size(); ++i) {
        out->at(i).reserve(A[i].size());
        for (const Ex& entry : A[i]) {
            if (!entry || !entry->isNum()) return false;
            out->at(i).push_back(entry->num);
        }
    }
    return true;
}

bool wideMul(Wide a, Wide b, Wide* out) {
    return !__builtin_mul_overflow(a, b, out);
}

bool wideSub(Wide a, Wide b, Wide* out) {
    return !__builtin_sub_overflow(a, b, out);
}

bool wideAdd(Wide a, Wide b, Wide* out) {
    return !__builtin_add_overflow(a, b, out);
}

Wide gcdWide(Wide a, Wide b) {
    if (a < 0) a = -a;
    if (b < 0) b = -b;
    while (b != 0) {
        const Wide t = a % b;
        a = b;
        b = t;
    }
    return a;
}

bool rationalDet(const Matrix& A, Ex* out) {
    const size_t n = A.size();
    if (n == 0 || A[0].size() != n) return false;
    std::vector<std::vector<ode::Rational>> R;
    if (!allNumeric(A, &R)) return false;

    std::vector<Wide> scale(n, 1);
    for (size_t i = 0; i < n; ++i) {
        for (const auto& r : R[i]) {
            const Wide d = r.d;
            const Wide factor = scale[i] / gcdWide(scale[i], d);
            if (!wideMul(factor, d, &scale[i])) return false;
        }
    }
    std::vector<std::vector<Wide>> M(n, std::vector<Wide>(n));
    for (size_t i = 0; i < n; ++i) {
        for (size_t j = 0; j < n; ++j) {
            const Wide factor = scale[i] / R[i][j].d;
            if (!wideMul(R[i][j].n, factor, &M[i][j])) return false;
        }
    }

    int sign = 1;
    Wide previous = 1;
    for (size_t k = 0; k + 1 < n; ++k) {
        size_t pivot = n;
        for (size_t r = k; r < n; ++r) {
            if (M[r][k] != 0) {
                pivot = r;
                break;
            }
        }
        if (pivot == n) {
            *out = ode::Num(0);
            return true;
        }
        if (pivot != k) {
            std::swap(M[pivot], M[k]);
            sign = -sign;
        }
        const Wide pivotValue = M[k][k];
        for (size_t i = k + 1; i < n; ++i) {
            for (size_t j = k + 1; j < n; ++j) {
                Wide left = 0;
                Wide right = 0;
                if (!wideMul(M[i][j], pivotValue, &left) ||
                    !wideMul(M[i][k], M[k][j], &right) ||
                    !wideSub(left, right, &left)) {
                    return false;
                }
                if (previous == 0 || left % previous != 0) return false;
                M[i][j] = left / previous;
            }
            M[i][k] = 0;
        }
        previous = pivotValue;
    }

    Wide determinant = M[n - 1][n - 1];
    if (sign < 0) determinant = -determinant;
    Wide denominator = 1;
    for (Wide s : scale) {
        if (!wideMul(denominator, s, &denominator)) return false;
    }
    const Wide g = gcdWide(determinant, denominator);
    if (g > 1) {
        determinant /= g;
        denominator /= g;
    }
    if (determinant <= (Wide)INT64_MIN || determinant > (Wide)INT64_MAX ||
        denominator <= 0 || denominator > (Wide)INT64_MAX) {
        return false;
    }
    *out = ode::Num(ode::Rational(static_cast<long long>(determinant),
                                  static_cast<long long>(denominator)));
    return true;
}

bool rationalRank(const Matrix& A, long long* out) {
    if (A.empty()) {
        *out = 0;
        return true;
    }
    std::vector<std::vector<ode::Rational>> R;
    if (!allNumeric(A, &R)) return false;
    const size_t rows = R.size();
    const size_t cols = R[0].size();
    std::vector<std::vector<Wide>> M(rows, std::vector<Wide>(cols, 0));
    for (size_t i = 0; i < rows; ++i) {
        if (R[i].size() != cols) return false;
        Wide scale = 1;
        for (const auto& r : R[i]) {
            const Wide factor = scale / gcdWide(scale, r.d);
            if (!wideMul(factor, r.d, &scale)) return false;
        }
        for (size_t j = 0; j < cols; ++j) {
            const Wide factor = scale / R[i][j].d;
            if (!wideMul(R[i][j].n, factor, &M[i][j])) return false;
        }
    }

    size_t rank = 0;
    for (size_t col = 0; col < cols && rank < rows; ++col) {
        size_t pivot = rows;
        for (size_t r = rank; r < rows; ++r) {
            if (M[r][col] != 0) {
                pivot = r;
                break;
            }
        }
        if (pivot == rows) continue;
        if (pivot != rank) std::swap(M[pivot], M[rank]);
        const Wide p = M[rank][col];
        for (size_t i = rank + 1; i < rows; ++i) {
            const Wide q = M[i][col];
            if (q == 0) continue;
            Wide divisor = 0;
            for (size_t j = col; j < cols; ++j) {
                Wide left = 0;
                Wide right = 0;
                if (!wideMul(M[i][j], p, &left) ||
                    !wideMul(M[rank][j], q, &right) ||
                    !wideSub(left, right, &M[i][j])) {
                    return false;
                }
                divisor = gcdWide(divisor, M[i][j]);
            }
            if (divisor > 1) {
                for (size_t j = col; j < cols; ++j) M[i][j] /= divisor;
            }
        }
        ++rank;
    }
    *out = static_cast<long long>(rank);
    return true;
}
#endif

// Bareiss fraction-free elimination.  The old cofactor expansion was O(n!);
// this is O(n^3) and stays exact.
Ex determinant(const Matrix& A) {
    const size_t n = A.size();
    if (n == 0 || A[0].size() != n) return nullptr;
#if defined(__SIZEOF_INT128__)
    Ex numeric;
    if (rationalDet(A, &numeric)) return numeric;
#endif
    Matrix M = A;
    int sign = 1;
    Ex previous = ode::Num(1);
    for (size_t k = 0; k + 1 < n; ++k) {
        if (detail::simplifyExact(M[k][k])->isZero()) {
            size_t pivot = n;
            for (size_t r = k + 1; r < n; ++r) {
                if (!detail::simplifyExact(M[r][k])->isZero()) {
                    pivot = r;
                    break;
                }
            }
            if (pivot == n) return ode::Num(0);
            std::swap(M[pivot], M[k]);
            sign = -sign;
        }
        const Ex pivotValue = M[k][k];
        for (size_t i = k + 1; i < n; ++i) {
            for (size_t j = k + 1; j < n; ++j) {
                Ex numerator = ode::Add(
                    ode::Mul(M[i][j], pivotValue),
                    ode::Mul(ode::Num(-1), ode::Mul(M[i][k], M[k][j])));
                M[i][j] = exactQuotient(numerator, previous);
            }
            M[i][k] = ode::Num(0);
        }
        previous = pivotValue;
    }
    Ex value = detail::simplifyExact(M[n - 1][n - 1]);
    if (sign < 0)
        return detail::simplifyExact(ode::Mul(ode::Num(-1), value));
    return value;
}

// Gauss-Jordan elimination over the same exact field: O(n^3) instead of
// calling the determinant n^2 times for the adjugate.
bool invert(const Matrix& A, Matrix* out) {
    const size_t n = A.size();
    if (n == 0 || A[0].size() != n) return false;
    std::vector<std::vector<Ex>> M(n, std::vector<Ex>(2 * n));
    for (size_t i = 0; i < n; ++i) {
        for (size_t j = 0; j < n; ++j) M[i][j] = A[i][j];
        for (size_t j = 0; j < n; ++j)
            M[i][n + j] = (i == j) ? ode::Num(1) : ode::Num(0);
    }
    for (size_t col = 0; col < n; ++col) {
        size_t pivot = n;
        for (size_t r = col; r < n; ++r) {
            if (!detail::simplifyExact(M[r][col])->isZero()) {
                pivot = r;
                break;
            }
        }
        if (pivot == n) return false;
        std::swap(M[pivot], M[col]);
        const Ex pivotValue = M[col][col];
        for (size_t j = 0; j < 2 * n; ++j)
            M[col][j] = exactQuotient(M[col][j], pivotValue);
        for (size_t r = 0; r < n; ++r) {
            if (r == col) continue;
            const Ex factor = detail::simplifyExact(M[r][col]);
            if (factor->isZero()) continue;
            for (size_t j = 0; j < 2 * n; ++j)
                M[r][j] = detail::simplifyExact(ode::Add(
                    M[r][j], ode::Mul(ode::Num(-1), ode::Mul(factor, M[col][j]))));
        }
    }
    out->assign(n, std::vector<Ex>(n));
    for (size_t i = 0; i < n; ++i)
        for (size_t j = 0; j < n; ++j) (*out)[i][j] = M[i][n + j];
    return true;
}

Ex rankOf(Matrix A) {
    const size_t rows = A.size();
    if (rows == 0) return ode::Num(0);
    const size_t cols = A[0].size();
#if defined(__SIZEOF_INT128__)
    long long numericRank = 0;
    if (rationalRank(A, &numericRank)) {
        return ode::Num(numericRank);
    }
#endif
    size_t rank = 0;
    for (size_t col = 0; col < cols && rank < rows; ++col) {
        size_t pivot = rows;
        for (size_t r = rank; r < rows; ++r) {
            if (!detail::simplifyExact(A[r][col])->isZero()) { pivot = r; break; }
        }
        if (pivot == rows) continue;
        std::swap(A[pivot], A[rank]);
        const Ex pv = A[rank][col];
        for (size_t r = 0; r < rows; ++r) {
            if (r == rank) continue;
            const Ex factor = exactQuotient(A[r][col], pv);
            for (size_t c = col; c < cols; ++c)
                A[r][c] = detail::simplifyExact(ode::Add(
                    A[r][c],
                    ode::Mul(ode::Num(-1), ode::Mul(factor, A[rank][c]))));
        }
        ++rank;
    }
    return ode::Num(static_cast<long long>(rank));
}

Matrix transpose(const Matrix& A) {
    if (A.empty()) return {};
    Matrix T(A[0].size(), std::vector<Ex>(A.size()));
    for (size_t i = 0; i < A.size(); ++i)
        for (size_t j = 0; j < A[i].size(); ++j) T[j][i] = A[i][j];
    return T;
}

Matrix multiply(const Matrix& A, const Matrix& B) {
    if (A.empty() || B.empty() || A[0].size() != B.size()) return {};
    Matrix C(A.size(), std::vector<Ex>(B[0].size()));
    for (size_t i = 0; i < A.size(); ++i) {
        for (size_t j = 0; j < B[0].size(); ++j) {
            std::vector<Ex> terms;
            for (size_t k = 0; k < B.size(); ++k) terms.push_back(ode::Mul(A[i][k], B[k][j]));
            C[i][j] = detail::simplifyExact(ode::Add(terms));
        }
    }
    return C;
}

Matrix addMatrices(const Matrix& A, const Matrix& B, bool subtract) {
    if (A.empty() || B.empty() || A.size() != B.size() ||
        A[0].size() != B[0].size()) {
        return {};
    }
    Matrix C(A.size(), std::vector<Ex>(A[0].size()));
    for (size_t i = 0; i < A.size(); ++i) {
        for (size_t j = 0; j < A[i].size(); ++j) {
            const Ex rhs = subtract ? ode::Mul(ode::Num(-1), B[i][j]) : B[i][j];
            C[i][j] = detail::simplifyExact(ode::Add(A[i][j], rhs));
        }
    }
    return C;
}

Matrix scaleMatrix(const Matrix& A, const Ex& scalar) {
    Matrix C(A.size(), std::vector<Ex>(A[0].size()));
    for (size_t i = 0; i < A.size(); ++i)
        for (size_t j = 0; j < A[i].size(); ++j)
            C[i][j] = detail::simplifyExact(ode::Mul(scalar, A[i][j]));
    return C;
}

IRPtr matrixIR(const Matrix& A) {
    std::vector<IRPtr> rows;
    for (const auto& row : A) {
        std::vector<IRPtr> cells;
        for (const auto& c : row) cells.push_back(detail::irFromExpr(c));
        rows.push_back(irList(std::move(cells)));
    }
    return irList(std::move(rows));
}

void assignResultIR(SolveOutcome& out, const IRPtr& ir,
                    const MathIRNode& fallback) {
    out.result_ir = ir ? *ir : fallback;
}

// Gauss-Jordan elimination to reduced row echelon form over exact expressions.
Matrix reduceRows(Matrix A) {
    if (A.empty()) return A;
    const size_t rows = A.size();
    const size_t cols = A[0].size();
    size_t lead = 0;
    for (size_t col = 0; col < cols && lead < rows; ++col) {
        size_t pivot = rows;
        for (size_t r = lead; r < rows; ++r) {
            if (!detail::simplifyExact(A[r][col])->isZero()) {
                pivot = r;
                break;
            }
        }
        if (pivot == rows) continue;
        std::swap(A[lead], A[pivot]);
        const Ex pivotValue = A[lead][col];
        for (size_t c = col; c < cols; ++c)
            A[lead][c] = exactQuotient(A[lead][c], pivotValue);
        for (size_t r = 0; r < rows; ++r) {
            if (r == lead) continue;
            const Ex factor = detail::simplifyExact(A[r][col]);
            if (factor->isZero()) continue;
            for (size_t c = col; c < cols; ++c) {
                A[r][c] = detail::simplifyExact(ode::Add(
                    A[r][c], ode::Mul(ode::Num(-1), ode::Mul(factor, A[lead][c]))));
            }
        }
        ++lead;
    }
    return A;
}

Ex traceOf(const Matrix& A) {
    if (A.empty() || A[0].size() != A.size()) return nullptr;
    Ex total = ode::Num(0);
    for (size_t i = 0; i < A.size(); ++i) total = ode::Add(total, A[i][i]);
    return detail::simplifyExact(total);
}

// Characteristic polynomial det(A - lambda I), then its exact real roots.
bool eigenValues(const Matrix& A, std::vector<Ex>* roots) {
    const size_t n = A.size();
    if (n == 0 || A[0].size() != n) return false;
    Matrix shifted = A;
    for (size_t i = 0; i < n; ++i)
        shifted[i][i] = ode::Add(shifted[i][i],
                                 ode::Mul(ode::Num(-1), ode::Sym("lambda")));
    Ex characteristic = determinant(shifted);
    if (!characteristic) return false;
    ode::Poly poly;
    if (!ode::toPoly(ode::expand(characteristic), "lambda", poly) || poly.deg() < 1)
        return false;
    *roots = ode::solvePoly(ode::expand(characteristic), "lambda", poly.deg());
    if (roots->empty() && poly.deg() == 2) {
        *roots = ode::solveQuadraticExact(poly.c[2], poly.c[1], poly.c[0]);
    }
    if (roots->empty()) return false;
    // A deterministic order keeps the printed set stable across requests.
    auto numericKey = [](const Ex& e) {
        const Ex s = detail::simplifyExact(e);
        if (s && s->isNum()) return double(s->num.n) / double(s->num.d);
        return 0.0;
    };
    std::stable_sort(roots->begin(), roots->end(),
                     [&](const Ex& a, const Ex& b) {
                         return numericKey(a) < numericKey(b);
                     });
    return true;
}

// Splits "[a, b, c]" or "a,b,c" into trimmed elements.
std::vector<std::string> listElements(const std::string& text) {
    std::string t = detail::trim(text);
    if (t.size() >= 2 && t.front() == '[' && t.back() == ']')
        t = detail::trim(t.substr(1, t.size() - 2));
    std::vector<std::string> out;
    std::string cur;
    int paren = 0, bracket = 0;
    for (char c : t) {
        if (c == '(') ++paren;
        else if (c == ')') --paren;
        else if (c == '[') ++bracket;
        else if (c == ']') --bracket;
        if (c == ',' && paren == 0 && bracket == 0) {
            out.push_back(detail::trim(cur));
            cur.clear();
            continue;
        }
        cur.push_back(c);
    }
    if (!detail::trim(cur).empty()) out.push_back(detail::trim(cur));
    return out;
}

// A linear system A x = b from equations, solved exactly when it is uniquely
// determined.  Returns false for a non-linear or inconsistent system.
bool solveLinearSystem(const std::vector<std::string>& equations,
                       const std::vector<std::string>& vars,
                       std::vector<Ex>* solution) {
    if (equations.empty() || vars.empty()) return false;
    Matrix augmented;
    augmented.reserve(equations.size());
    for (const auto& text : equations) {
        detail::ParsedInput p = detail::parseInput(text, vars.front());
        if (!p.ok) return false;
        Ex expr = p.expr;
        std::vector<Ex> row;
        row.reserve(vars.size() + 1);
        for (const auto& v : vars) {
            Ex coefficient = detail::simplifyExact(ode::diff(expr, v));
            // A coefficient that still depends on a variable is not linear.
            for (const auto& other : vars)
                if (ode::dependsOn(coefficient, other)) return false;
            row.push_back(coefficient);
        }
        for (const auto& v : vars)
            expr = ode::substitute(expr, v, ode::Num(0));
        row.push_back(detail::simplifyExact(ode::Mul(ode::Num(-1), expr)));
        augmented.push_back(std::move(row));
    }
    Matrix rref = reduceRows(augmented);
    solution->assign(vars.size(), ode::Num(0));
    std::vector<bool> solved(vars.size(), false);
    for (const auto& row : rref) {
        size_t pivot = vars.size();
        for (size_t c = 0; c < vars.size(); ++c) {
            if (!detail::simplifyExact(row[c])->isZero()) {
                pivot = c;
                break;
            }
        }
        if (pivot == vars.size()) {
            // 0 = nonzero is inconsistent; 0 = 0 is a redundant row.
            if (!detail::simplifyExact(row.back())->isZero()) return false;
            continue;
        }
        if (solved[pivot]) return false;
        solved[pivot] = true;
        (*solution)[pivot] = detail::simplifyExact(row.back());
    }
    for (bool done : solved)
        if (!done) return false;
    return true;
}

std::string matrixText(const Matrix& A) {
    std::string out = "[";
    for (size_t i = 0; i < A.size(); ++i) {
        if (i) out += ",";
        out += "[";
        for (size_t j = 0; j < A[i].size(); ++j) {
            if (j) out += ",";
            out += detail::plain(A[i][j]);
        }
        out += "]";
    }
    out += "]";
    return out;
}

class WorkbenchBridgePlugin final : public ISolverPlugin {
public:
    std::string name() const override { return "WorkbenchBridgePlugin"; }
    int priority() const override { return 20; }

    bool can_handle(const SolveRequest& req) const override {
        return req.requested_action == "matrix" || req.requested_action == "ode" ||
               req.requested_action == "pde" || req.requested_action == "rref" ||
               req.requested_action == "trace" ||
               req.requested_action == "eigenvalues" ||
               req.requested_action == "matrix_add" ||
               req.requested_action == "matrix_subtract" ||
               req.requested_action == "matrix_scale" ||
               req.requested_action == "solve_system";
    }

    SolveOutcome execute(const SolveRequest& req) const override {
        detail::ParsedInput p = detail::parseInput(req.expression, req.variable);
        if (!p.ok) return {};

        if (p.is_call && (p.call == "rref" || p.call == "trace" ||
                          p.call == "eigenvalues")) {
            if (p.call_args.empty()) return {};
            Matrix A;
            if (!parseSingleMatrix(p.call_args, &A)) return {};
            SolveOutcome out;
            out.handled = true;
            out.numeric_only = false;
            if (p.call == "trace") {
                Ex value = traceOf(A);
                if (!value) {
                    out.closed_form = false;
                    out.diagnostic_code = "matrix.not_square";
                    return out;
                }
                auto done = detail::outcomeFor(req, value);
                detail::addStep(done, "Trace", detail::latex(value), "matrix.trace");
                return done;
            }
            if (p.call == "rref") {
                Matrix R = reduceRows(A);
                out.closed_form = true;
                out.result_expr = matrixText(R);
                out.result_latex = irToLatex(matrixIR(R));
                assignResultIR(out, matrixIR(R), req.input_ir);
                detail::addStep(out, "Reduced row echelon form", out.result_latex,
                                "matrix.rref");
                return out;
            }
            std::vector<Ex> roots;
            if (!eigenValues(A, &roots)) {
                out.closed_form = false;
                out.diagnostic_code = "matrix.eigenvalues_unavailable";
                out.result_ir = req.input_ir;
                return out;
            }
            std::string text = "\\{";
            std::string plainText = "{";
            for (size_t i = 0; i < roots.size(); ++i) {
                if (i) { text += ",\\ "; plainText += ","; }
                text += detail::latex(roots[i]);
                plainText += detail::plain(roots[i]);
            }
            text += "\\}";
            plainText += "}";
            out.closed_form = true;
            out.result_expr = plainText;
            out.result_latex = text;
            if (roots.empty()) {
                out.result_ir = req.input_ir;
            } else {
                assignResultIR(out, detail::irFromExpr(roots.front()),
                               req.input_ir);
            }
            detail::addStep(out, "Characteristic polynomial", text,
                            "matrix.eigenvalues");
            return out;
        }

        if (p.is_call && p.call == "solve_system") {
            if (p.call_args.size() < 2) return {};
            const std::vector<std::string> equations = listElements(p.call_args[0]);
            std::vector<std::string> vars = listElements(p.call_args[1]);
            std::vector<Ex> solution;
            SolveOutcome out;
            out.handled = true;
            out.numeric_only = false;
            if (!solveLinearSystem(equations, vars, &solution)) {
                out.closed_form = false;
                out.diagnostic_code = "matrix.nonlinear_or_inconsistent_system";
                out.result_ir = req.input_ir;
                return out;
            }
            std::string plainText, tex;
            for (size_t i = 0; i < vars.size(); ++i) {
                if (i) { plainText += ", "; tex += ",\\quad "; }
                plainText += vars[i] + "=" + detail::plain(solution[i]);
                tex += vars[i] + "=" + detail::latex(solution[i]);
            }
            out.closed_form = true;
            out.result_expr = plainText;
            out.result_latex = tex;
            if (solution.empty()) {
                out.result_ir = req.input_ir;
            } else {
                assignResultIR(out, detail::irFromExpr(solution.front()),
                               req.input_ir);
            }
            detail::addStep(out, "Gaussian elimination", tex,
                            "matrix.solve_system");
            return out;
        }

        if (!p.is_call) return {};

        const bool scaleCall = p.call == "matrix_scale" ||
                               p.call == "scale_matrix" ||
                               p.call == "matrix_scalar";
        const bool subtractCall = p.call == "matrix_subtract" ||
                                  p.call == "subtract_matrices";
        if (p.call == "matrix_add" || p.call == "add_matrices" ||
            p.call == "matrix_subtract" || p.call == "subtract_matrices" ||
            scaleCall) {
            if (p.call_args.empty()) return {};
            Matrix A;
            if (!parseMatrix(p.call_args[0], &A)) return {};
            SolveOutcome out;
            out.handled = true;
            out.numeric_only = false;
            Matrix C;
            std::string stepRule;
            if (scaleCall) {
                if (p.call_args.size() < 2) return {};
                detail::ParsedInput scalar =
                    detail::parseInput(detail::trim(p.call_args[1]), "x");
                if (!scalar.ok) return {};
                C = scaleMatrix(A, scalar.expr);
                stepRule = "matrix.scale";
            } else {
                if (p.call_args.size() < 2) return {};
                Matrix B;
                if (!parseMatrix(p.call_args[1], &B)) return {};
                C = addMatrices(A, B, subtractCall);
                stepRule = "matrix.add";
            }
            if (C.empty()) {
                out.closed_form = false;
                out.diagnostic_code = "matrix.dimension_mismatch";
                return out;
            }
            out.closed_form = true;
            out.result_expr = matrixText(C);
            out.result_latex = irToLatex(matrixIR(C));
            assignResultIR(out, matrixIR(C), req.input_ir);
            detail::addStep(out, "Matrix result", out.result_latex, stepRule);
            return out;
        }

        if (p.call == "det" || p.call == "inverse" || p.call == "rank" ||
            p.call == "transpose" || p.call == "multiply" ||
            p.call == "product_matrix") {
            if (p.call_args.empty()) return {};
            Matrix A;
            if (p.call == "multiply" || p.call == "product_matrix") {
                if (!parseMatrix(p.call_args[0], &A)) return {};
            } else {
                if (!parseSingleMatrix(p.call_args, &A)) return {};
            }
            SolveOutcome out;
            out.handled = true;
            out.numeric_only = false;
            if (p.call == "multiply" || p.call == "product_matrix") {
                if (p.call_args.size() < 2) return {};
                Matrix B;
                if (!parseMatrix(p.call_args[1], &B)) return {};
                Matrix C = multiply(A, B);
                if (C.empty()) {
                    out.closed_form = false;
                    out.diagnostic_code = "matrix.dimension_mismatch";
                    return out;
                }
                out.closed_form = true;
                out.result_expr = matrixText(C);
                out.result_latex = irToLatex(matrixIR(C));
                assignResultIR(out, matrixIR(C), req.input_ir);
                return out;
            }
            if (p.call == "transpose") {
                Matrix T = transpose(A);
                out.closed_form = true;
                out.result_expr = matrixText(T);
                out.result_latex = irToLatex(matrixIR(T));
                assignResultIR(out, matrixIR(T), req.input_ir);
                return out;
            }
            if (p.call == "rank") {
                Ex r = rankOf(A);
                return detail::outcomeFor(req, r);
            }
            if (p.call == "det") {
                Ex d = determinant(A);
                if (!d) {
                    out.closed_form = false;
                    out.diagnostic_code = "matrix.not_square";
                    return out;
                }
                return detail::outcomeFor(req, d);
            }
            Matrix inv;
            if (!invert(A, &inv)) {
                out.closed_form = false;
                out.diagnostic_code =
                    (A.empty() || A[0].size() != A.size()) ? "matrix.not_square"
                                                           : "matrix.singular";
                return out;
            }
            out.closed_form = true;
            out.result_expr = matrixText(inv);
            out.result_latex = irToLatex(matrixIR(inv));
            assignResultIR(out, matrixIR(inv), req.input_ir);
            return out;
        }

        if (p.call == "ode" || p.call == "dsolve" || p.call == "pde") {
            if (p.call_args.empty()) return {};
            std::string callText;
            for (size_t i = 0; i < p.call_args.size(); ++i) {
                if (i) callText += ", ";
                callText += detail::trim(p.call_args[i]);
            }
            ode::Result r;
            if (p.call == "pde") {
                r = ode::solvePDE(callText, "en");
            } else {
                ode::OdeOptions options;
                options.x = req.variable;
                options.lang = "en";
                r = ode::solveODE(callText, options);
            }
            SolveOutcome out;
            out.handled = true;
            out.numeric_only = false;
            out.closed_form = r.ok && r.closedForm;
            out.result_expr = r.solution ? detail::plain(r.solution) : "";
            out.result_latex = r.solution ? detail::latex(r.solution) : "";
            if (r.solution) {
                assignResultIR(out, detail::irFromExpr(r.solution),
                               req.input_ir);
            } else {
                out.result_ir = req.input_ir;
            }
            if (!r.ok) out.diagnostic_code = r.errorCode.empty() ? "ode.unsupported" : r.errorCode;
            return out;
        }
        return {};
    }
};

} // namespace

std::unique_ptr<ISolverPlugin> makeWorkbenchBridgePlugin() {
    return std::make_unique<WorkbenchBridgePlugin>();
}

} // namespace calc_kernel
