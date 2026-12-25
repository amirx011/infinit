// infinit — bridge to the existing exact workbenches (matrices, ODE).
// SPDX-License-Identifier: Apache-2.0
#include "kernel/plugins.hpp"

#include "kernel/action_registry.hpp"
#include "kernel/geometry_actions.hpp"
#include "kernel/internal.hpp"
#include "kernel/matrix_parser.hpp"
#include "kernel/plugin_util.hpp"
#include "kernel/wide_math.hpp"

#include "calc_kernel/core/plugin.hpp"
#include "foundation/model/solver.hpp"
#include "foundation/numeric/numeric.hpp"
#include "workbenches/topics.hpp"
#include "algebra/linear_algebra/advanced_linear.hpp"

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cmath>
#include <complex>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <map>
#include <set>
#include <stdexcept>
#include <utility>

namespace calc_kernel {
namespace {

using detail::Ex;

using Matrix = std::vector<std::vector<Ex>>;

bool parseMatrix(const std::string& text, Matrix* out,
                 const std::string& variable = "x") {
    ParsedMatrix parsed = parseUnifiedMatrix(text);
    if (!parsed.ok) return false;
    out->clear();
    for (const auto& rowText : parsed.rows) {
        std::vector<Ex> row;
        row.reserve(rowText.size());
        for (const auto& cell : rowText) {
            detail::ParsedInput p = detail::parseInput(cell, variable);
            if (!p.ok || !p.expr || p.is_relation || p.is_call) return false;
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
bool parseSingleMatrix(const std::vector<std::string>& args, Matrix* out,
                       const std::string& variable = "x") {
    std::string joined;
    for (size_t i = 0; i < args.size(); ++i) {
        if (i) joined += ",";
        joined += detail::trim(args[i]);
    }
    return parseMatrix(joined, out, variable);
}

Ex exactQuotient(const Ex& numerator, const Ex& denominator) {
    Ex value = ode::Mul(numerator, ode::Pow(denominator, ode::Num(-1)));
    return detail::simplifyExact(ode::cancelCommon(ode::together(value)));
}

#if defined(__SIZEOF_INT128__)
using detail::absWide;
using detail::gcdWide;
using detail::Wide;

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

constexpr unsigned __int128 kMaxWide =
    static_cast<unsigned __int128>(std::numeric_limits<Wide>::max());

bool rationalDet(const Matrix& A, Ex* out) {
    const size_t n = A.size();
    if (n == 0 || A[0].size() != n) return false;
    std::vector<std::vector<ode::Rational>> R;
    if (!allNumeric(A, &R)) return false;

    std::vector<Wide> scale(n, 1);
    for (size_t i = 0; i < n; ++i) {
        for (const auto& r : R[i]) {
            const Wide d = r.d;
            const unsigned __int128 g = gcdWide(scale[i], d);
            if (g > kMaxWide) return false;
            const Wide factor = scale[i] / static_cast<Wide>(g);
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
    if (sign < 0) {
        if (determinant == std::numeric_limits<Wide>::min()) return false;
        determinant = -determinant;
    }
    Wide denominator = 1;
    for (Wide s : scale) {
        if (!wideMul(denominator, s, &denominator)) return false;
    }
    const unsigned __int128 g = gcdWide(determinant, denominator);
    if (g > 1) {
        if (g > kMaxWide) return false;
        const Wide divisor = static_cast<Wide>(g);
        determinant /= divisor;
        denominator /= divisor;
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
            const unsigned __int128 g = gcdWide(scale, r.d);
            if (g > kMaxWide) return false;
            const Wide factor = scale / static_cast<Wide>(g);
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
            unsigned __int128 divisor = 0;
            for (size_t j = col; j < cols; ++j) {
                Wide left = 0;
                Wide right = 0;
                if (!wideMul(M[i][j], p, &left) ||
                    !wideMul(M[rank][j], q, &right) ||
                    !wideSub(left, right, &M[i][j])) {
                    return false;
                }
                divisor = gcdWide(static_cast<Wide>(divisor), M[i][j]);
            }
            if (divisor > 1 && divisor <= kMaxWide) {
                const Wide divisorSigned = static_cast<Wide>(divisor);
                for (size_t j = col; j < cols; ++j)
                    M[i][j] /= divisorSigned;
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

// --------------------------------------------------- advanced linear algebra
namespace adv = ode::linalg_adv;

using ComplexMatrix = adv::CMat;
using ComplexVector = adv::CVec;
using RealMatrix = adv::DMat;
using RealVector = adv::DVec;

double matrixScale(const ComplexMatrix& A) {
    return std::max(1e-300, adv::maxAbs(A));
}

double matrixScale(const RealMatrix& A) {
    double scale = 0.0;
    for (const auto& row : A)
        for (double v : row) scale = std::max(scale, std::fabs(v));
    return std::max(1e-300, scale);
}

ComplexMatrix toComplex(const RealMatrix& A) {
    ComplexMatrix out(A.size());
    for (size_t i = 0; i < A.size(); ++i) {
        out[i].reserve(A[i].size());
        for (double v : A[i]) out[i].push_back(std::complex<double>(v, 0.0));
    }
    return out;
}

ComplexMatrix columnMatrix(const ComplexVector& v) {
    ComplexMatrix out;
    out.reserve(v.size());
    for (const auto& z : v) out.push_back({z});
    return out;
}

ComplexMatrix columnMatrix(const RealVector& v) {
    ComplexMatrix out;
    out.reserve(v.size());
    for (double d : v) out.push_back({std::complex<double>(d, 0.0)});
    return out;
}

IRPtr complexMatrixIR(const ComplexMatrix& A) {
    const auto M = adv::complexMatrixEx(A, matrixScale(A));
    std::vector<IRPtr> rows;
    rows.reserve(M.size());
    for (const auto& row : M) {
        std::vector<IRPtr> cells;
        cells.reserve(row.size());
        for (const auto& e : row) cells.push_back(detail::irFromExpr(e));
        rows.push_back(irList(std::move(cells)));
    }
    return irList(std::move(rows));
}

std::string complexMatrixPlain(const ComplexMatrix& A) {
    return adv::complexMatrixText(A, 8, matrixScale(A));
}

SolveOutcome failureOutcome(const SolveRequest& req,
                            const std::string& code) {
    SolveOutcome out;
    out.handled = true;
    out.closed_form = false;
    out.numeric_only = false;
    out.diagnostic_code = code.empty() ? "linalg_unavailable" : code;
    out.result_ir = req.input_ir;
    return out;
}

SolveOutcome boolOutcome(const SolveRequest& req, bool value,
                         const std::string& title, const std::string& note,
                         const std::string& rule) {
    SolveOutcome out;
    out.handled = true;
    out.closed_form = true;
    out.numeric_only = false;
    out.result_expr = value ? "true" : "false";
    out.result_latex = value ? "\\text{true}" : "\\text{false}";
    out.result_ir = *irSymbol(value ? "true" : "false");
    detail::addStep(out, title, note, rule);
    return out;
}

SolveOutcome matrixOutcome(const SolveRequest& req, const ComplexMatrix& A,
                           const std::string& title, const std::string& rule) {
    SolveOutcome out;
    out.handled = true;
    out.closed_form = true;
    out.numeric_only = false;
    const IRPtr ir = complexMatrixIR(A);
    out.result_expr = complexMatrixPlain(A);
    out.result_latex = irToLatex(ir);
    out.result_ir = *ir;
    detail::addStep(out, title, out.result_latex, rule);
    return out;
}

struct NamedFactor {
    std::string name;
    std::string latexName;
    ComplexMatrix matrix;
};

SolveOutcome factorOutcome(const SolveRequest& req,
                           std::vector<NamedFactor> factors,
                           const std::string& title, const std::string& rule) {
    SolveOutcome out;
    out.handled = true;
    out.closed_form = true;
    out.numeric_only = false;
    std::vector<IRPtr> list;
    std::string plainText;
    std::string tex;
    for (size_t i = 0; i < factors.size(); ++i) {
        const IRPtr ir = complexMatrixIR(factors[i].matrix);
        list.push_back(ir);
        if (i) {
            plainText += ", ";
            tex += ",\\; ";
        }
        plainText += factors[i].name + " = " +
                     complexMatrixPlain(factors[i].matrix);
        tex += factors[i].latexName + " = " + irToLatex(ir);
    }
    out.result_expr = plainText;
    out.result_latex = tex;
    out.result_ir = *irList(std::move(list));
    detail::addStep(out, title, tex, rule);
    return out;
}

std::string cleanToken(const std::string& raw) {
    std::string t = detail::trim(raw);
    if (t.size() >= 2 &&
        ((t.front() == '"' && t.back() == '"') ||
         (t.front() == '\'' && t.back() == '\'')))
        t = detail::trim(t.substr(1, t.size() - 2));
    return t;
}

bool parseDoubleText(const std::string& raw, double& out) {
    const std::string t = cleanToken(raw);
    if (t.empty()) return false;
    char* end = nullptr;
    errno = 0;
    const double literal = std::strtod(t.c_str(), &end);
    if (end && end != t.c_str() && *end == '\0' && std::isfinite(literal)) {
        out = literal;
        return true;
    }
    const detail::ParsedInput p = detail::parseInput(t, "x");
    if (!p.ok || !p.expr || p.is_relation || p.is_call) return false;
    try {
        bool ok = false;
        const double value = ode::evalReal(p.expr, {}, &ok);
        if (!ok || !std::isfinite(value)) return false;
        out = value;
        return true;
    } catch (...) {
        return false;
    }
}

bool parseIntText(const std::string& raw, int& out) {
    double v = 0.0;
    if (!parseDoubleText(raw, v)) return false;
    if (v < -1e9 || v > 1e9) return false;
    const double rounded = std::round(v);
    if (std::fabs(v - rounded) > 1e-9) return false;
    out = static_cast<int>(rounded);
    return true;
}

std::string joinMatrixArgs(const std::vector<std::string>& args) {
    std::string joined;
    for (size_t i = 0; i < args.size(); ++i) {
        if (i) joined += ",";
        joined += detail::trim(args[i]);
    }
    return joined;
}

bool parseGeometryArguments(const std::vector<std::string>& args,
                            ode::TopicRequest* out) {
    for (const std::string& raw : args) {
        const std::string arg = detail::trim(raw);
        if (arg.empty()) return false;
        const size_t equals = arg.find('=');
        if (equals == std::string::npos) return false;
        const std::string key = cleanToken(arg.substr(0, equals));
        const std::string value = cleanToken(arg.substr(equals + 1));
        if (key.empty() ||
            !(std::isalpha(static_cast<unsigned char>(key[0])) || key[0] == '_'))
            return false;
        for (char c : key) {
            if (!(std::isalnum(static_cast<unsigned char>(c)) || c == '_'))
                return false;
        }
        // Keep the original text even when it also parses as a number: exact
        // inputs such as "pi/3" or "sqrt(2)" must reach the workbench intact.
        out->strs[key] = value;
        double number = 0.0;
        if (parseDoubleText(value, number)) out->nums[key] = number;
    }
    return true;
}

SolveOutcome geometryOutcome(const ode::Result& r, const SolveRequest& req) {
    SolveOutcome out;
    out.handled = true;
    out.numeric_only = r.numericOnly;
    out.closed_form = r.ok && r.closedForm && !r.numericOnly;
    if (r.solution) {
        out.result_expr = detail::plain(r.solution);
        out.result_latex = detail::latex(r.solution);
        assignResultIR(out, detail::irFromExpr(r.solution), req.input_ir);
    } else if (!r.functions.empty()) {
        std::string joined;
        for (size_t i = 0; i < r.functions.size(); ++i) {
            if (i) joined += ", ";
            joined += r.functions[i];
        }
        out.result_expr = joined;
        out.result_latex = joined;
        out.result_ir = req.input_ir;
    } else {
        out.result_ir = req.input_ir;
    }
    for (const auto& s : r.steps) {
        out.proof.steps.push_back({
            s.title.empty() ? s.titleKey : s.title,
            s.math ? detail::latex(s.math) : s.noteMath,
            s.note.empty() ? s.noteKey : s.note,
            s.titleKey
        });
    }
    if (!r.ok)
        out.diagnostic_code =
            r.errorCode.empty() ? "ode.unsupported" : r.errorCode;
    return out;
}

bool parseUnaryComplexMatrix(const std::vector<std::string>& args,
                             ComplexMatrix& A, std::string& code) {
    if (args.empty()) {
        code = "linalg_bad_matrix";
        return false;
    }
    return adv::parseComplexMatrix(joinMatrixArgs(args), A, code);
}

bool parseComplexMatrixArg(const std::vector<std::string>& args, size_t index,
                           ComplexMatrix& A, std::string& code) {
    if (index >= args.size()) {
        code = "linalg_bad_matrix";
        return false;
    }
    return adv::parseComplexMatrix(args[index], A, code);
}

bool parseComplexVectorArg(const std::vector<std::string>& args, size_t index,
                           ComplexVector& v, std::string& code) {
    if (index >= args.size()) {
        code = "linalg_bad_rhs";
        return false;
    }
    return adv::parseComplexVector(args[index], v, code);
}

SolveOutcome runAdvancedAction(const SolveRequest& req, const std::string& call,
                               const std::vector<std::string>& callArgs) {
    std::string code;

    if (call == "hermitian_transpose" || call == "conj_transpose") {
        ComplexMatrix A;
        if (!parseUnaryComplexMatrix(callArgs, A, code))
            return failureOutcome(req, code);
        return matrixOutcome(req, adv::adjoint(A), "Hermitian transpose",
                             "matrix.hermitian_transpose");
    }

    if (call == "is_hermitian" || call == "is_unitary") {
        ComplexMatrix A;
        if (!parseUnaryComplexMatrix(callArgs, A, code))
            return failureOutcome(req, code);
        double residual = 0.0;
        const bool result = call == "is_hermitian"
                                ? adv::isHermitian(A, &residual)
                                : adv::isUnitary(A, &residual);
        std::string note = call == "is_hermitian"
                               ? "||A - A^H|| / ||A|| = "
                               : "||A^H A - I|| = ";
        note += std::isfinite(residual) ? adv::complexNumberText(
                                              std::complex<double>(residual, 0.0),
                                              8, matrixScale(A))
                                        : "infinity";
        return boolOutcome(req, result,
                           call == "is_hermitian" ? "Hermitian test"
                                                  : "Unitary test",
                           note, call == "is_hermitian" ? "matrix.is_hermitian"
                                                        : "matrix.is_unitary");
    }

    if (call == "complex_qr") {
        ComplexMatrix A, Q, R;
        if (!parseUnaryComplexMatrix(callArgs, A, code))
            return failureOutcome(req, code);
        if (!adv::complexQr(A, Q, R, &code))
            return failureOutcome(req, code);
        return factorOutcome(req,
                             {{"Q", "Q", Q}, {"R", "R", R}},
                             "Complex QR decomposition",
                             "matrix.complex_qr");
    }

    if (call == "complex_cholesky") {
        ComplexMatrix A, L;
        if (!parseUnaryComplexMatrix(callArgs, A, code))
            return failureOutcome(req, code);
        if (!adv::complexCholesky(A, L, &code))
            return failureOutcome(req, code);
        return matrixOutcome(req, L, "Complex Cholesky factor",
                             "matrix.complex_cholesky");
    }

    if (call == "hermitian_eigen") {
        ComplexMatrix A, V;
        ComplexVector values;
        if (!parseUnaryComplexMatrix(callArgs, A, code))
            return failureOutcome(req, code);
        if (!adv::hermitianEigen(A, values, V, &code))
            return failureOutcome(req, code);
        return factorOutcome(
            req,
            {{"lambda", "\\lambda", columnMatrix(values)}, {"V", "V", V}},
            "Hermitian eigendecomposition", "matrix.hermitian_eigen");
    }

    if (call == "schur") {
        ComplexMatrix A, Q, T;
        if (!parseUnaryComplexMatrix(callArgs, A, code))
            return failureOutcome(req, code);
        if (!adv::complexSchur(A, Q, T, &code))
            return failureOutcome(req, code);
        return factorOutcome(req, {{"Q", "Q", Q}, {"T", "T", T}},
                             "Complex Schur decomposition", "matrix.schur");
    }

    if (call == "polar") {
        ComplexMatrix A, U, P;
        if (!parseUnaryComplexMatrix(callArgs, A, code))
            return failureOutcome(req, code);
        if (!adv::polarDecomposition(A, U, P, &code))
            return failureOutcome(req, code);
        return factorOutcome(req, {{"U", "U", U}, {"P", "P", P}},
                             "Polar decomposition", "matrix.polar");
    }

    if (call == "jordan") {
        ComplexMatrix A, P, J;
        if (!parseUnaryComplexMatrix(callArgs, A, code))
            return failureOutcome(req, code);
        if (!adv::jordanDecomposition(A, P, J, &code))
            return failureOutcome(req, code);
        return factorOutcome(req, {{"P", "P", P}, {"J", "J", J}},
                             "Jordan decomposition", "matrix.jordan");
    }

    if (call == "qz" || call == "generalized_eigen") {
        if (callArgs.size() < 2) return {};
        ComplexMatrix A, B, Q, Z, S, T;
        if (!parseComplexMatrixArg(callArgs, 0, A, code))
            return failureOutcome(req, code);
        if (!parseComplexMatrixArg(callArgs, 1, B, code))
            return failureOutcome(req, code);
        if (!adv::qzDecomposition(A, B, Q, Z, S, T, &code))
            return failureOutcome(req, code);
        if (call == "qz") {
            return factorOutcome(
                req, {{"Q", "Q", Q}, {"Z", "Z", Z}, {"S", "S", S},
                      {"T", "T", T}},
                "QZ decomposition", "matrix.qz");
        }
        const int n = static_cast<int>(S.size());
        const double scale = std::max({1e-300, adv::frobeniusNorm(S),
                                       adv::frobeniusNorm(T)});
        const double tol = 1e-12 * scale;
        std::vector<IRPtr> valueRows;
        std::string valuePlain = "[";
        std::string valueLatex = "\\begin{pmatrix}";
        for (int i = 0; i < n; ++i) {
            const std::complex<double> s = S[i][i];
            const std::complex<double> t = T[i][i];
            const double absT = std::abs(t);
            const double absS = std::abs(s);
            const bool inf = absT <= tol && absS > tol;
            if (absT <= tol && absS <= tol)
                return failureOutcome(req, "linalg_eigenvalues_unavailable");
            IRPtr entry;
            std::string plainEntry;
            std::string texEntry;
            if (inf) {
                entry = irSymbol("inf");
                plainEntry = "inf";
                texEntry = "\\infty";
            } else {
                const std::complex<double> lambda = s / t;
                if (!std::isfinite(lambda.real()) ||
                    !std::isfinite(lambda.imag()))
                    return failureOutcome(req, "linalg_eigenvalues_unavailable");
                const detail::Ex e = adv::complexEx(lambda, scale);
                entry = detail::irFromExpr(e);
                plainEntry = adv::complexNumberText(lambda, 8, scale);
                texEntry = detail::latex(e);
            }
            if (i) {
                valuePlain += "; ";
                valueLatex += " \\\\ ";
            }
            valuePlain += "[" + plainEntry + "]";
            valueLatex += texEntry;
            valueRows.push_back(irList({entry}));
        }
        valuePlain += "]";
        valueLatex += "\\end{pmatrix}";

        const IRPtr valuesIr = irList(std::move(valueRows));
        const IRPtr qIr = complexMatrixIR(Q);
        const IRPtr zIr = complexMatrixIR(Z);
        const IRPtr sIr = complexMatrixIR(S);
        const IRPtr tIr = complexMatrixIR(T);
        SolveOutcome out;
        out.handled = true;
        out.closed_form = true;
        out.numeric_only = false;
        out.result_expr = "lambda = " + valuePlain + ", Q = " +
                          complexMatrixPlain(Q) + ", Z = " +
                          complexMatrixPlain(Z) + ", S = " +
                          complexMatrixPlain(S) + ", T = " +
                          complexMatrixPlain(T);
        out.result_latex = "\\lambda = " + valueLatex + ",\\; Q = " +
                           irToLatex(qIr) + ",\\; Z = " + irToLatex(zIr) +
                           ",\\; S = " + irToLatex(sIr) + ",\\; T = " +
                           irToLatex(tIr);
        out.result_ir =
            *irList({valuesIr, qIr, zIr, sIr, tIr});
        detail::addStep(out, "Generalized eigenvalues", out.result_latex,
                        "matrix.generalized_eigen");
        return out;
    }

    if (call == "ldlt") {
        if (callArgs.empty()) return {};
        RealMatrix A, L, D, P;
        if (!adv::parseRealMatrix(joinMatrixArgs(callArgs), A, code))
            return failureOutcome(req, code);
        if (!adv::ldltBunchKaufman(A, L, D, P, &code))
            return failureOutcome(req, code);
        return factorOutcome(req,
                             {{"L", "L", toComplex(L)},
                              {"D", "D", toComplex(D)},
                              {"P", "P", toComplex(P)}},
                             "Bunch-Kaufman LDL^T factorization",
                             "matrix.ldlt");
    }

    if (call == "sparse_preconditioned_solve") {
        if (callArgs.size() < 2) return {};
        RealVector b;
        if (!adv::parseRealVector(callArgs[1], b, code))
            return failureOutcome(req, code);
        const std::string method =
            callArgs.size() > 2 ? cleanToken(callArgs[2]) : "preconditioned";
        const std::string pre =
            callArgs.size() > 3 ? cleanToken(callArgs[3]) : "auto";
        double tol = 1e-8;
        if (callArgs.size() > 4 && !parseDoubleText(callArgs[4], tol))
            return failureOutcome(req, "linalg_entry_invalid");
        int maxIter = 2000;
        if (callArgs.size() > 5 && !parseIntText(callArgs[5], maxIter))
            return failureOutcome(req, "linalg_entry_invalid");
        int restart = 30;
        if (callArgs.size() > 6 && !parseIntText(callArgs[6], restart))
            return failureOutcome(req, "linalg_entry_invalid");
        const adv::SparseSolveResult solved = adv::sparsePreconditionedSolveText(
            detail::trim(callArgs[0]), detail::trim(callArgs[1]), method, pre,
            tol, maxIter, restart);
        if (!solved.ok)
            return failureOutcome(req,
                                  solved.code.empty() ? "linalg_unavailable"
                                                      : solved.code);
        SolveOutcome out = matrixOutcome(req, columnMatrix(solved.x),
                                         "Preconditioned solve",
                                         "matrix.sparse_preconditioned_solve");
        detail::addStep(out, "Sparse iteration",
                        "preconditioner = " + solved.preconditioner +
                            ", iterations = " +
                            std::to_string(solved.iterations) +
                            ", relative residual = " +
                            adv::complexNumberText(
                                std::complex<double>(solved.residual, 0.0), 8,
                                1.0),
                        "matrix.sparse_preconditioned_solve");
        return out;
    }

    if (call == "lanczos" || call == "arnoldi") {
        if (callArgs.empty()) return {};
        ComplexMatrix A;
        if (!adv::parseComplexMatrix(callArgs[0], A, code)) {
            if (!parseUnaryComplexMatrix(callArgs, A, code))
                return failureOutcome(req, code);
        }
        int maxSteps = 0;
        if (callArgs.size() > 1 && !parseIntText(callArgs[1], maxSteps))
            return failureOutcome(req, "linalg_entry_invalid");
        double tol = 1e-10;
        if (callArgs.size() > 2 && !parseDoubleText(callArgs[2], tol))
            return failureOutcome(req, "linalg_entry_invalid");
        const adv::KrylovResult kr =
            call == "lanczos" ? adv::lanczosEigen(A, maxSteps, tol)
                              : adv::arnoldiEigen(A, maxSteps, tol);
        if (!kr.ok)
            return failureOutcome(
                req, kr.code.empty() ? "linalg_krylov_not_converged" : kr.code);
        SolveOutcome out = factorOutcome(
            req,
            {{"lambda", "\\lambda", columnMatrix(kr.values)},
             {"V", "V", kr.vectors}},
            call == "lanczos" ? "Lanczos eigenpairs" : "Arnoldi eigenpairs",
            call == "lanczos" ? "matrix.lanczos" : "matrix.arnoldi");
        detail::addStep(out, "Krylov residual",
                        "iterations = " + std::to_string(kr.iterations) +
                            ", residual = " +
                            adv::complexNumberText(
                                std::complex<double>(kr.residual, 0.0), 8,
                                matrixScale(A)),
                        call == "lanczos" ? "matrix.lanczos" : "matrix.arnoldi");
        return out;
    }

    if (call == "randomized_svd") {
        if (callArgs.empty()) return {};
        ComplexMatrix A;
        if (!adv::parseComplexMatrix(callArgs[0], A, code)) {
            if (!parseUnaryComplexMatrix(callArgs, A, code))
                return failureOutcome(req, code);
        }
        const int m = static_cast<int>(A.size());
        const int n = A.empty() ? 0 : static_cast<int>(A.front().size());
        int rank = std::min(2, std::min(m, n));
        if (callArgs.size() > 1 && !parseIntText(callArgs[1], rank))
            return failureOutcome(req, "linalg_entry_invalid");
        int oversample = 2;
        if (callArgs.size() > 2 && !parseIntText(callArgs[2], oversample))
            return failureOutcome(req, "linalg_entry_invalid");
        int power = 1;
        if (callArgs.size() > 3 && !parseIntText(callArgs[3], power))
            return failureOutcome(req, "linalg_entry_invalid");
        const adv::RandomizedSvd rs =
            adv::randomizedSvd(A, rank, oversample, power, 2024u);
        if (!rs.ok)
            return failureOutcome(
                req, rs.code.empty() ? "linalg_svd_unavailable" : rs.code);
        SolveOutcome out = factorOutcome(
            req, {{"U", "U", rs.U}, {"S", "S", rs.S}, {"V", "V", rs.V}},
            "Randomized SVD", "matrix.randomized_svd");
        detail::addStep(out, "Low-rank approximation",
                        "rank = " + std::to_string(rs.rank) +
                            ", relative error = " +
                            adv::complexNumberText(
                                std::complex<double>(rs.error, 0.0), 8, 1.0),
                        "matrix.randomized_svd");
        return out;
    }

    if (call == "tikhonov" || call == "tsvd") {
        if (callArgs.size() < 2) return {};
        ComplexMatrix A;
        ComplexVector b, x;
        if (!parseComplexMatrixArg(callArgs, 0, A, code))
            return failureOutcome(req, code);
        if (!parseComplexVectorArg(callArgs, 1, b, code))
            return failureOutcome(req, code);
        int rank = 0;
        double value = call == "tikhonov" ? 1.0 : 0.0;
        if (callArgs.size() > 2 && !parseDoubleText(callArgs[2], value))
            return failureOutcome(req, "linalg_entry_invalid");
        if (call == "tikhonov") {
            if (!adv::tikhonovSolve(A, b, value, x, &code))
                return failureOutcome(req, code);
        } else {
            if (!adv::tsvdSolve(A, b, value, x, rank, &code))
                return failureOutcome(req, code);
        }
        SolveOutcome out = matrixOutcome(
            req, columnMatrix(x),
            call == "tikhonov" ? "Tikhonov solution" : "TSVD solution",
            call == "tikhonov" ? "matrix.tikhonov" : "matrix.tsvd");
        if (call == "tsvd")
            detail::addStep(out, "Truncated rank",
                            "rank = " + std::to_string(rank), "matrix.tsvd");
        return out;
    }

    if (call == "sylvester") {
        if (callArgs.size() < 3) return {};
        ComplexMatrix A, B, Rhs, X;
        if (!parseComplexMatrixArg(callArgs, 0, A, code))
            return failureOutcome(req, code);
        if (!parseComplexMatrixArg(callArgs, 1, B, code))
            return failureOutcome(req, code);
        if (!parseComplexMatrixArg(callArgs, 2, Rhs, code))
            return failureOutcome(req, code);
        if (!adv::solveSylvester(A, B, Rhs, X, &code))
            return failureOutcome(req, code);
        return matrixOutcome(req, X, "Sylvester solution",
                             "matrix.sylvester");
    }

    if (call == "riccati") {
        if (callArgs.size() < 4) return {};
        ComplexMatrix A, B, Q, R, X;
        if (!parseComplexMatrixArg(callArgs, 0, A, code))
            return failureOutcome(req, code);
        if (!parseComplexMatrixArg(callArgs, 1, B, code))
            return failureOutcome(req, code);
        if (!parseComplexMatrixArg(callArgs, 2, Q, code))
            return failureOutcome(req, code);
        if (!parseComplexMatrixArg(callArgs, 3, R, code))
            return failureOutcome(req, code);
        if (!adv::solveRiccatiCare(A, B, Q, R, X, &code))
            return failureOutcome(req, code);
        return matrixOutcome(req, X, "Riccati solution", "matrix.riccati");
    }

    if (call == "matrix_sqrt" || call == "matrix_log") {
        ComplexMatrix A, result;
        if (!parseUnaryComplexMatrix(callArgs, A, code))
            return failureOutcome(req, code);
        const bool ok = call == "matrix_sqrt"
                            ? adv::matrixSqrt(A, result, &code)
                            : adv::matrixLog(A, result, &code);
        if (!ok) return failureOutcome(req, code);
        return matrixOutcome(req, result,
                             call == "matrix_sqrt" ? "Principal square root"
                                                   : "Principal logarithm",
                             call == "matrix_sqrt" ? "matrix.matrix_sqrt"
                                                   : "matrix.matrix_log");
    }

    const std::string topic = call;
    if (topic == "linalg_tensor_ops" || topic == "linalg_matrix_calculus" ||
        topic == "linalg_gershgorin" || topic == "linalg_eigen_transforms" ||
        topic == "linalg_perturbation" || topic == "linalg_structured" ||
        topic == "linalg_markov" || topic == "linalg_orthogonal" ||
        topic == "opt_rayleigh" || topic == "opt_kkt_qp" ||
        topic == "opt_convex_2d" || topic == "calc_inequality_verify" ||
        topic == "complex_analysis") {
        static const std::vector<std::string> kTensorKeys = {
            "operation", "matrix_a", "matrix_b", "matrix_c"};
        static const std::vector<std::string> kCalculusKeys = {
            "operation", "matrix_a", "matrix_b", "x0"};
        static const std::vector<std::string> kGershgorinKeys = {"matrix"};
        static const std::vector<std::string> kTransformsKeys = {"matrix", "c"};
        static const std::vector<std::string> kPerturbationKeys = {
            "matrix", "rhs", "delta_b"};
        static const std::vector<std::string> kStructuredKeys = {"kind",
                                                                 "nodes"};
        static const std::vector<std::string> kMatrixOnlyKeys = {"matrix"};
        static const std::vector<std::string> kRayleighKeys = {"matrix", "v"};
        static const std::vector<std::string> kKktKeys = {"matrix_q", "c",
                                                          "matrix_a", "rhs"};
        static const std::vector<std::string> kConvexKeys = {"matrix_q", "c"};
        static const std::vector<std::string> kInequalityKeys = {
            "kind", "expr", "values", "u", "v"};
        static const std::vector<std::string> kComplexAnalysisKeys = {
            "case", "f", "u", "v", "z0", "order"};
        const std::vector<std::string>* keys = &kMatrixOnlyKeys;
        if (topic == "linalg_tensor_ops") keys = &kTensorKeys;
        else if (topic == "linalg_matrix_calculus") keys = &kCalculusKeys;
        else if (topic == "linalg_gershgorin") keys = &kGershgorinKeys;
        else if (topic == "linalg_eigen_transforms") keys = &kTransformsKeys;
        else if (topic == "linalg_perturbation") keys = &kPerturbationKeys;
        else if (topic == "linalg_structured") keys = &kStructuredKeys;
        else if (topic == "opt_rayleigh") keys = &kRayleighKeys;
        else if (topic == "opt_kkt_qp") keys = &kKktKeys;
        else if (topic == "opt_convex_2d") keys = &kConvexKeys;
        else if (topic == "calc_inequality_verify") keys = &kInequalityKeys;
        else if (topic == "complex_analysis") keys = &kComplexAnalysisKeys;
        ode::TopicRequest treq;
        treq.topic = topic;
        treq.lang = "en";
        for (size_t i = 0; i < callArgs.size(); ++i) {
            const std::string raw = cleanToken(callArgs[i]);
            const size_t eq = raw.find('=');
            std::string key, value;
            if (eq != std::string::npos) {
                key = cleanToken(raw.substr(0, eq));
                value = cleanToken(raw.substr(eq + 1));
            } else if (i < keys->size()) {
                key = (*keys)[i];
                value = raw;
            }
            if (key.empty()) continue;
            treq.strs[key] = value;
            double number = 0.0;
            const bool numericKey =
                key == "x0" || key == "y0" || key == "c" || key == "radius" ||
                key == "r" || key == "R" || key == "order";
            if (numericKey && parseDoubleText(value, number))
                treq.nums[key] = number;
        }
        return geometryOutcome(ode::solveTopic(treq), req);
    }

    return {};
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
    if (roots->size() != static_cast<size_t>(poly.deg())) {
        roots->clear();
        return false;
    }
    if (roots->empty()) return false;
    // A deterministic order keeps the printed set stable across requests.
    auto numericKey = [](const Ex& e) {
        bool ok = false;
        const double v = ode::evalReal(e, {}, &ok);
        return (ok && std::isfinite(v))
                   ? v
                   : std::numeric_limits<double>::infinity();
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
        if (!p.ok || !p.expr || p.is_call) return false;
        if (p.is_relation && p.relation != "=") return false;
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


// ------------------------------------------------------- nonlinear systems
bool systemValueIsZero(const Ex& value) {
    if (!value) return false;
    Ex s = detail::simplifyExact(ode::expand(value));
    if (s && s->isZero()) return true;
    bool ok = false;
    try {
        const double v = ode::evalReal(s ? s : value, {}, &ok);
        if (ok && std::isfinite(v) && std::fabs(v) < 1e-9) return true;
    } catch (...) {}
    return false;
}

bool systemSatisfies(const std::vector<Ex>& equations,
                     const std::vector<std::string>& vars,
                     const std::vector<Ex>& values) {
    for (const Ex& eq : equations) {
        Ex e = eq;
        for (size_t i = 0; i < vars.size() && i < values.size(); ++i)
            e = ode::substitute(e, vars[i], values[i]);
        if (!systemValueIsZero(e)) return false;
    }
    return true;
}

bool systemHasUnknown(const Ex& e, const std::vector<std::string>& vars) {
    for (const auto& v : vars)
        if (ode::dependsOn(e, v)) return true;
    return false;
}

Ex detSmall(const std::vector<std::vector<Ex>>& m) {
    const size_t n = m.size();
    if (n == 0) return ode::Num(1);
    if (n == 1) return m[0][0];
    if (n == 2)
        return detail::simplifyExact(ode::Add({
            ode::Mul(m[0][0], m[1][1]),
            ode::Mul(ode::Num(-1), ode::Mul(m[0][1], m[1][0]))}));
    Ex total = ode::Num(0);
    for (size_t col = 0; col < n; ++col) {
        if (!m[0][col] || detail::simplifyExact(m[0][col])->isZero()) continue;
        std::vector<std::vector<Ex>> sub(n - 1,
                                          std::vector<Ex>(n - 1, ode::Num(0)));
        for (size_t i = 1; i < n; ++i) {
            size_t c2 = 0;
            for (size_t j = 0; j < n; ++j) {
                if (j == col) continue;
                sub[i - 1][c2++] = m[i][j];
            }
        }
        Ex term = ode::Mul(m[0][col], detSmall(sub));
        if (col % 2) term = ode::Mul(ode::Num(-1), term);
        total = ode::Add({total, term});
    }
    return detail::simplifyExact(ode::expand(total));
}

std::vector<std::vector<Ex>> sylvesterSmall(const std::vector<Ex>& p,
                                            const std::vector<Ex>& q) {
    const size_t m = p.size() - 1;
    const size_t n = q.size() - 1;
    std::vector<std::vector<Ex>> s(m + n, std::vector<Ex>(m + n, ode::Num(0)));
    for (size_t row = 0; row < n; ++row)
        for (size_t i = 0; i <= m; ++i)
            s[row][row + i] = p[m - i];
    for (size_t row = 0; row < m; ++row)
        for (size_t i = 0; i <= n; ++i)
            s[n + row][row + i] = q[n - i];
    return s;
}

bool trimExprPoly(std::vector<Ex>* p) {
    while (!p->empty() && systemValueIsZero(p->back())) p->pop_back();
    return !p->empty();
}

bool solveSystemRec(const std::vector<Ex>& equations,
                    const std::vector<std::string>& remVars,
                    const std::vector<std::string>& allVars,
                    std::map<std::string, Ex>& assigned,
                    std::vector<std::vector<Ex>>& solutions,
                    int depth) {
    if (depth > 12) return false;
    // Validate equations that no longer mention a remaining variable.
    std::vector<Ex> active;
    std::vector<bool> varUsed(remVars.size(), false);
    for (const Ex& eq : equations) {
        Ex e = detail::simplifyExact(ode::expand(eq));
        if (!e) e = eq;
        bool uses = false;
        for (size_t i = 0; i < remVars.size(); ++i)
            if (ode::dependsOn(e, remVars[i])) {
                uses = true;
                varUsed[i] = true;
            }
        if (!uses) {
            if (!systemValueIsZero(e)) return false;
            continue;
        }
        active.push_back(e);
    }
    if (active.empty()) {
        if (!remVars.empty()) return false; // underdetermined or unassigned
        std::vector<Ex> vals;
        vals.reserve(allVars.size());
        for (const auto& v : allVars) {
            auto it = assigned.find(v);
            if (it == assigned.end()) return false;
            vals.push_back(it->second);
        }
        if (systemSatisfies(equations, allVars, vals)) {
            solutions.push_back(vals);
            return true;
        }
        return false;
    }

    // 1. Linear in one variable: solve it and substitute.
    for (const Ex& eq : active) {
        for (size_t vi = 0; vi < remVars.size(); ++vi) {
            const std::string& v = remVars[vi];
            if (!ode::dependsOn(eq, v)) continue;
            std::vector<Ex> coeffs;
            if (!ode::polyCoeffs(ode::expand(eq), v, coeffs)) continue;
            if (coeffs.size() != 2) continue;
            if (systemValueIsZero(coeffs[1])) continue;
            Ex root = exactQuotient(ode::Mul(ode::Num(-1), coeffs[0]),
                                    coeffs[1]);
            root = detail::simplifyExact(root);
            if (!root || ode::dependsOn(root, v)) continue;
            std::map<std::string, Ex> next = assigned;
            for (auto& kv : next)
                kv.second = detail::simplifyExact(ode::substitute(kv.second, v, root));
            next[v] = root;
            std::vector<std::string> nextVars;
            for (const auto& rv : remVars)
                if (rv != v) nextVars.push_back(rv);
            std::vector<Ex> nextEqs;
            nextEqs.reserve(active.size());
            for (const Ex& e : active)
                nextEqs.push_back(detail::simplifyExact(
                    ode::together(ode::expand(ode::substitute(e, v, root)))));
            if (solveSystemRec(nextEqs, nextVars, allVars, next, solutions,
                               depth + 1))
                return true;
        }
    }

    // 2. Univariate equation (possibly polynomial): solve all roots.
    for (const Ex& eq : active) {
        std::string onlyVar;
        int count = 0;
        for (const auto& v : remVars)
            if (ode::dependsOn(eq, v)) {
                onlyVar = v;
                ++count;
            }
        if (count != 1) continue;
        std::vector<Ex> coeffs;
        if (!ode::polyCoeffs(ode::expand(eq), onlyVar, coeffs)) continue;
        int deg = static_cast<int>(coeffs.size()) - 1;
        if (deg < 1 || deg > 8) continue;
        std::vector<Ex> roots;
        try {
            roots = ode::solvePoly(ode::expand(eq), onlyVar, deg);
        } catch (...) { roots.clear(); }
        if (roots.empty()) continue;
        std::vector<std::string> nextVars;
        for (const auto& v : remVars)
            if (v != onlyVar) nextVars.push_back(v);
        for (const Ex& root : roots) {
            std::map<std::string, Ex> next = assigned;
            const Ex simplified = detail::simplifyExact(root);
            for (auto& kv : next)
                kv.second = detail::simplifyExact(
                    ode::substitute(kv.second, onlyVar, simplified));
            next[onlyVar] = simplified;
            std::vector<Ex> nextEqs;
            for (const Ex& e : active)
                nextEqs.push_back(detail::simplifyExact(ode::together(
                    ode::expand(ode::substitute(e, onlyVar, root)))));
            solveSystemRec(nextEqs, nextVars, allVars, next, solutions,
                           depth + 1);
        }
        if (!solutions.empty()) return true;
    }

    // 3. Two-variable elimination by the Sylvester resultant in the second
    // variable, then back-substitution and filtering.
    if (remVars.size() == 2 && active.size() >= 2) {
        const std::string xv = remVars[0], yv = remVars[1];
        for (size_t i = 0; i < active.size(); ++i) {
            for (size_t j = i + 1; j < active.size(); ++j) {
                std::vector<Ex> p, q;
                if (!ode::polyCoeffs(ode::expand(active[i]), yv, p)) continue;
                if (!ode::polyCoeffs(ode::expand(active[j]), yv, q)) continue;
                trimExprPoly(&p);
                trimExprPoly(&q);
                if (p.size() < 2 || q.size() < 2) continue;
                if (p.size() + q.size() > 10) continue;
                Ex resultant = detSmall(sylvesterSmall(p, q));
                std::vector<Ex> yCoeffs;
                if (!ode::polyCoeffs(ode::expand(resultant), yv, yCoeffs))
                    continue;
                if (yCoeffs.size() > 1) {
                    // The resultant still depends on y; try the other order.
                    std::swap(p, q);
                }
                Ex rx = resultant;
                std::vector<Ex> rootsX;
                try {
                    rootsX = ode::solvePoly(ode::expand(rx), xv, 8);
                } catch (...) { rootsX.clear(); }
                for (const Ex& rxRoot : rootsX) {
                    std::vector<Ex> fy, gy;
                    Ex fi = detail::simplifyExact(
                        ode::expand(ode::substitute(active[i], xv, rxRoot)));
                    Ex gi = detail::simplifyExact(
                        ode::expand(ode::substitute(active[j], xv, rxRoot)));
                    if (!ode::polyCoeffs(fi, yv, fy) || fy.size() < 2)
                        continue;
                    std::vector<Ex> rootsY;
                    try {
                        rootsY = ode::solvePoly(fi, yv,
                                                static_cast<int>(fy.size()) - 1);
                    } catch (...) { rootsY.clear(); }
                    for (const Ex& ry : rootsY) {
                        Ex chk = ode::substitute(gi, yv, ry);
                        if (!systemValueIsZero(chk)) continue;
                        std::vector<Ex> vals{detail::simplifyExact(rxRoot),
                                             detail::simplifyExact(ry)};
                        if (systemSatisfies(equations, allVars, vals))
                            solutions.push_back(vals);
                    }
                }
                if (!solutions.empty()) return true;
            }
        }
    }
    return false;
}

// Symmetric three-variable system e1 = c1, e2 = c2, e3 = c3: the variables
// are the roots of t^3 - c1 t^2 + c2 t - c3, and every distinct ordering is a
// solution branch.
bool solveSymmetricVieta(const std::vector<Ex>& equations,
                         const std::vector<std::string>& vars,
                         std::vector<std::vector<Ex>>& solutions) {
    if (vars.size() != 3 || equations.size() != 3) return false;
    const Ex v0 = ode::Sym(vars[0]), v1 = ode::Sym(vars[1]),
             v2 = ode::Sym(vars[2]);
    const Ex e1 = ode::Add({v0, v1, v2});
    const Ex e2 = ode::Add({ode::Mul(v0, v1), ode::Mul(v1, v2),
                            ode::Mul(v2, v0)});
    const Ex e3 = ode::Mul({v0, v1, v2});
    Ex constants[4];
    bool used[4] = {false, false, false, false};
    for (const Ex& raw : equations) {
        Ex f = detail::simplifyExact(ode::expand(raw));
        int matched = 0;
        Ex value;
        for (int k = 1; k <= 3; ++k) {
            const Ex& ek = k == 1 ? e1 : (k == 2 ? e2 : e3);
            Ex diff = detail::simplifyExact(
                ode::expand(ode::Add({f, ode::Mul(ode::Num(-1), ek)})));
            if (!systemHasUnknown(diff, vars)) {
                matched = k;
                value = detail::simplifyExact(ode::Mul(ode::Num(-1), diff));
                break;
            }
        }
        if (!matched || used[matched]) return false;
        used[matched] = true;
        constants[matched] = value;
    }
    if (!used[1] || !used[2] || !used[3]) return false;
    const Ex t = ode::Sym("t");
    Ex poly = ode::Add({
        ode::Pow(t, ode::Num(3)),
        ode::Mul(ode::Num(-1), ode::Mul(constants[1], ode::Pow(t, ode::Num(2)))),
        ode::Mul(constants[2], t),
        ode::Mul(ode::Num(-1), constants[3])});
    std::vector<Ex> roots;
    try {
        roots = ode::solvePoly(ode::expand(poly), "t", 3);
    } catch (...) { roots.clear(); }
    if (roots.size() != 3) return false;
    std::vector<int> perm{0, 1, 2};
    std::set<std::string> seen;
    do {
        std::vector<Ex> vals{detail::simplifyExact(roots[perm[0]]),
                             detail::simplifyExact(roots[perm[1]]),
                             detail::simplifyExact(roots[perm[2]])};
        std::string key;
        for (const auto& v : vals) key += detail::plain(v) + "|";
        if (seen.insert(key).second && systemSatisfies(equations, vars, vals))
            solutions.push_back(vals);
    } while (std::next_permutation(perm.begin(), perm.end()));
    return !solutions.empty();
}

bool solveNonlinearSystem(const std::vector<std::string>& equations,
                          const std::vector<std::string>& vars,
                          std::vector<std::vector<Ex>>* solutions) {
    if (equations.empty() || vars.empty()) return false;
    std::vector<Ex> exprs;
    exprs.reserve(equations.size());
    for (const auto& text : equations) {
        detail::ParsedInput p = detail::parseInput(text, vars.front());
        if (!p.ok || !p.expr || p.is_call) return false;
        if (p.is_relation && p.relation != "=") return false;
        exprs.push_back(p.expr);
    }
    solutions->clear();
    if (solveSymmetricVieta(exprs, vars, *solutions)) return true;
    std::map<std::string, Ex> assigned;
    std::vector<std::vector<Ex>> found;
    solveSystemRec(exprs, vars, vars, assigned, found, 0);
    if (found.empty()) return false;
    // Deterministic order and de-duplication.
    std::set<std::string> seen;
    for (const auto& vals : found) {
        std::string key;
        for (const auto& v : vals) key += detail::plain(v) + "|";
        if (seen.insert(key).second) solutions->push_back(vals);
    }
    return !solutions->empty();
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
        const std::string action =
            ActionRegistry::toLower(req.requested_action);
        return action == "matrix" || action == "ode" || action == "dsolve" ||
               action == "ode_system" || action == "ode_complex" ||
               action == "pde" ||
               action == "rref" || action == "trace" ||
               action == "eigenvalues" || action == "det" ||
               action == "inverse" || action == "rank" ||
               action == "transpose" || action == "multiply" ||
               action == "product_matrix" || action == "matrix_add" ||
               action == "matrix_subtract" || action == "matrix_scale" ||
               action == "solve_system" || action == "hermitian_transpose" ||
               action == "is_hermitian" || action == "is_unitary" ||
               action == "complex_qr" || action == "complex_cholesky" ||
               action == "hermitian_eigen" || action == "schur" ||
               action == "polar" || action == "qz" ||
               action == "generalized_eigen" || action == "jordan" ||
               action == "ldlt" || action == "sparse_preconditioned_solve" ||
               action == "lanczos" || action == "arnoldi" ||
               action == "randomized_svd" || action == "tikhonov" ||
               action == "tsvd" || action == "sylvester" ||
               action == "riccati" || action == "matrix_sqrt" ||
               action == "matrix_log" || action == "linalg_tensor_ops" ||
               action == "linalg_matrix_calculus" ||
               action == "linalg_gershgorin" ||
               action == "linalg_eigen_transforms" ||
               action == "linalg_perturbation" ||
               action == "linalg_structured" || action == "linalg_markov" ||
               action == "linalg_orthogonal" || action == "opt_rayleigh" ||
               action == "opt_kkt_qp" || action == "opt_convex_2d" ||
               action == "calc_inequality_verify" ||
               action == "complex_analysis" ||
               detail::isGeometryAction(action);
    }

    SolveOutcome execute(const SolveRequest& req) const override {
        detail::ParsedInput p = detail::parseInput(req.expression, req.variable);
        const std::string requested =
            ActionRegistry::toLower(req.requested_action);
        const bool isRawDeAction = requested == "ode" || requested == "dsolve" ||
                                   requested == "ode_system" ||
                                   requested == "ode_complex" ||
                                   requested == "pde";
        const auto isRawMatrixAction = [](const std::string& a) {
            if (a == "matrix" || a == "det" || a == "inverse" ||
                a == "rank" || a == "transpose" || a == "multiply" ||
                a == "product_matrix" || a == "rref" || a == "trace" ||
                a == "eigenvalues")
                return true;
            return a == "hermitian_transpose" || a == "is_hermitian" ||
                   a == "is_unitary" || a == "complex_qr" ||
                   a == "complex_cholesky" || a == "hermitian_eigen" ||
                   a == "schur" || a == "polar" || a == "jordan" ||
                   a == "ldlt" || a == "lanczos" || a == "arnoldi" ||
                   a == "randomized_svd" || a == "matrix_sqrt" ||
                   a == "matrix_log" || a == "linalg_tensor_ops" ||
                   a == "linalg_matrix_calculus" ||
                   a == "linalg_gershgorin" ||
                   a == "linalg_eigen_transforms" ||
                   a == "linalg_perturbation" ||
                   a == "linalg_structured" ||
                   a == "linalg_markov" || a == "linalg_orthogonal" ||
                   a == "opt_rayleigh" || a == "opt_kkt_qp" ||
                   a == "opt_convex_2d" || a == "calc_inequality_verify" ||
                   a == "complex_analysis";
        };
        if (!p.ok) {
            // A raw ODE/PDE equation or initial/boundary clauses are not a
            // single general expression; the explicit action passes them to
            // solveODE/solvePDE unmodified.
            if (!isRawMatrixAction(requested) && !isRawDeAction) return {};
            if (!isRawDeAction) {
                // A raw matrix ("[[1,2],[3,4]]" or "1,2;3,4") is not a general
                // expression; an explicit matrix action accepts it as the argument.
                const ParsedMatrix raw = parseUnifiedMatrix(req.expression);
                if (!raw.ok) return {};
                for (const auto& row : raw.rows)
                    for (const auto& cell : row) {
                        const detail::ParsedInput cp =
                            detail::parseInput(cell, req.variable);
                        if (!cp.ok || !cp.expr || cp.is_call || cp.is_relation)
                            return {};
                    }
            }
        }

        const std::string call =
            p.ok && p.is_call ? ActionRegistry::toLower(p.call) : requested;
        const std::vector<std::string> callArgs =
            (p.ok && p.is_call) ? p.call_args
                                : std::vector<std::string>{req.expression};

        if (p.ok && p.is_call && requested != "matrix" && requested != "auto") {
            const auto callSpec = ActionRegistry::instance().lookup(p.call);
            if (callSpec && callSpec->canonical != requested) {
                SolveOutcome out;
                out.handled = true;
                out.closed_form = false;
                out.numeric_only = false;
                out.diagnostic_code = "matrix.action_mismatch";
                out.result_ir = req.input_ir;
                return out;
            }
        }
        if (p.ok && !p.is_call && (call == "matrix" || call == "auto")) return {};

        if (detail::isGeometryAction(call)) {
            if (!p.ok) return {};
            ode::TopicRequest treq;
            treq.topic = call;
            treq.lang = "en";
            if (!parseGeometryArguments(callArgs, &treq)) {
                SolveOutcome rejected;
                rejected.handled = true;
                rejected.closed_form = false;
                rejected.numeric_only = false;
                rejected.diagnostic_code = "geom_bad_data";
                rejected.result_ir = req.input_ir;
                return rejected;
            }
            return geometryOutcome(ode::solveTopic(treq), req);
        }

        const bool advancedAction =
            call == "hermitian_transpose" || call == "conj_transpose" ||
            call == "is_hermitian" ||
            call == "is_unitary" || call == "complex_qr" ||
            call == "complex_cholesky" || call == "hermitian_eigen" ||
            call == "schur" || call == "polar" || call == "qz" ||
            call == "generalized_eigen" || call == "jordan" ||
            call == "ldlt" || call == "sparse_preconditioned_solve" ||
            call == "lanczos" || call == "arnoldi" ||
            call == "randomized_svd" || call == "tikhonov" ||
            call == "tsvd" || call == "sylvester" || call == "riccati" ||
            call == "matrix_sqrt" || call == "matrix_log" ||
            call == "linalg_tensor_ops" || call == "linalg_matrix_calculus" ||
            call == "linalg_gershgorin" ||
            call == "linalg_eigen_transforms" ||
            call == "linalg_perturbation" || call == "linalg_structured" ||
            call == "linalg_markov" || call == "linalg_orthogonal" ||
            call == "opt_rayleigh" || call == "opt_kkt_qp" ||
            call == "opt_convex_2d" || call == "calc_inequality_verify" ||
            call == "complex_analysis";
        if (advancedAction) {
            SolveOutcome advanced =
                runAdvancedAction(req, call, callArgs);
            if (advanced.handled) return advanced;
            return {};
        }

        if (call == "matrix") {
            if (callArgs.empty()) return {};
            Matrix A;
            if (!parseSingleMatrix(callArgs, &A, req.variable)) return {};
            SolveOutcome out;
            out.handled = true;
            out.numeric_only = false;
            out.closed_form = true;
            out.result_expr = matrixText(A);
            out.result_latex = irToLatex(matrixIR(A));
            assignResultIR(out, matrixIR(A), req.input_ir);
            detail::addStep(out, "Matrix", out.result_latex, "matrix.result");
            return out;
        }

        if (call == "rref" || call == "trace" || call == "eigenvalues") {
            if (callArgs.empty()) return {};
            Matrix A;
            if (!parseSingleMatrix(callArgs, &A, req.variable)) return {};
            SolveOutcome out;
            out.handled = true;
            out.numeric_only = false;
            if (call == "trace") {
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
            if (call == "rref") {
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
            std::vector<IRPtr> rootIr;
            rootIr.reserve(roots.size());
            for (const auto& root : roots)
                rootIr.push_back(detail::irFromExpr(root));
            assignResultIR(out, irList(std::move(rootIr)), req.input_ir);
            detail::addStep(out, "Characteristic polynomial", text,
                            "matrix.eigenvalues");
            return out;
        }

        if (call == "solve_system") {
            if (callArgs.size() < 2) return {};
            const std::vector<std::string> equations = listElements(callArgs[0]);
            std::vector<std::string> vars = listElements(callArgs[1]);
            std::vector<Ex> solution;
            SolveOutcome out;
            out.handled = true;
            out.numeric_only = false;
            if (!solveLinearSystem(equations, vars, &solution)) {
                std::vector<std::vector<Ex>> branches;
                if (!solveNonlinearSystem(equations, vars, &branches)) {
                    out.closed_form = false;
                    out.diagnostic_code = "matrix.nonlinear_or_inconsistent_system";
                    out.result_ir = req.input_ir;
                    return out;
                }
                std::string plainText, tex;
                std::vector<IRPtr> branchIr;
                for (size_t b = 0; b < branches.size(); ++b) {
                    if (b) {
                        plainText += "; ";
                        tex += " \\quad\\text{or}\\quad ";
                    }
                    for (size_t i = 0; i < vars.size() && i < branches[b].size(); ++i) {
                        if (i) { plainText += ", "; tex += ",\\quad "; }
                        plainText += vars[i] + "=" + detail::plain(branches[b][i]);
                        tex += vars[i] + "=" + detail::latex(branches[b][i]);
                        branchIr.push_back(detail::irFromExpr(branches[b][i]));
                    }
                }
                out.closed_form = true;
                out.result_expr = plainText;
                out.result_latex = tex;
                assignResultIR(out, irList(std::move(branchIr)), req.input_ir);
                detail::addStep(out, "Nonlinear elimination", tex,
                                "matrix.solve_system");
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
            std::vector<IRPtr> solIr;
            solIr.reserve(solution.size());
            for (const auto& entry : solution)
                solIr.push_back(detail::irFromExpr(entry));
            assignResultIR(out, irList(std::move(solIr)), req.input_ir);
            detail::addStep(out, "Gaussian elimination", tex,
                            "matrix.solve_system");
            return out;
        }

        const bool scaleCall = call == "matrix_scale" ||
                               call == "scale_matrix" ||
                               call == "matrix_scalar";
        const bool subtractCall = call == "matrix_subtract" ||
                                  call == "subtract_matrices";
        if (call == "matrix_add" || call == "add_matrices" ||
            call == "matrix_subtract" || call == "subtract_matrices" ||
            scaleCall) {
            if (callArgs.empty()) return {};
            SolveOutcome out;
            out.handled = true;
            out.numeric_only = false;
            Matrix C;
            std::string stepRule;
            if (scaleCall) {
                if (callArgs.size() < 2) return {};
                std::string matrixTextInput;
                for (size_t i = 0; i + 1 < callArgs.size(); ++i) {
                    if (i) matrixTextInput += ",";
                    matrixTextInput += detail::trim(callArgs[i]);
                }
                Matrix A;
                if (!parseMatrix(matrixTextInput, &A, req.variable)) return {};
                detail::ParsedInput scalar =
                    detail::parseInput(detail::trim(callArgs.back()), req.variable);
                if (!scalar.ok || !scalar.expr || scalar.is_relation ||
                    scalar.is_call)
                    return {};
                C = scaleMatrix(A, scalar.expr);
                stepRule = "matrix.scale";
            } else {
                if (callArgs.size() < 2) return {};
                Matrix A, B;
                if (!parseMatrix(callArgs[0], &A, req.variable)) return {};
                if (!parseMatrix(callArgs[1], &B, req.variable)) return {};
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

        if (call == "det" || call == "inverse" || call == "rank" ||
            call == "transpose" || call == "multiply" ||
            call == "product_matrix") {
            if (callArgs.empty()) return {};
            Matrix A;
            if (call == "multiply" || call == "product_matrix") {
                if (!parseMatrix(callArgs[0], &A, req.variable)) return {};
            } else {
                if (!parseSingleMatrix(callArgs, &A, req.variable)) return {};
            }
            SolveOutcome out;
            out.handled = true;
            out.numeric_only = false;
            if (call == "multiply" || call == "product_matrix") {
                if (callArgs.size() < 2) return {};
                Matrix B;
                if (!parseMatrix(callArgs[1], &B, req.variable)) return {};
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
                detail::addStep(out, "Matrix product", out.result_latex,
                                "matrix.multiply");
                return out;
            }
            if (call == "transpose") {
                Matrix T = transpose(A);
                out.closed_form = true;
                out.result_expr = matrixText(T);
                out.result_latex = irToLatex(matrixIR(T));
                assignResultIR(out, matrixIR(T), req.input_ir);
                detail::addStep(out, "Transpose", out.result_latex,
                                "matrix.transpose");
                return out;
            }
            if (call == "rank") {
                Ex r = rankOf(A);
                SolveOutcome done = detail::outcomeFor(req, r);
                detail::addStep(done, "Rank", done.result_latex, "matrix.rank");
                return done;
            }
            if (call == "det") {
                Ex d = determinant(A);
                if (!d) {
                    out.closed_form = false;
                    out.diagnostic_code = "matrix.not_square";
                    return out;
                }
                SolveOutcome done = detail::outcomeFor(req, d);
                detail::addStep(done, "Determinant", done.result_latex,
                                "matrix.det");
                return done;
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
            detail::addStep(out, "Matrix inverse", out.result_latex,
                            "matrix.inverse");
            return out;
        }

        if (call == "ode_complex") {
            if (callArgs.empty()) return {};
            ode::TopicRequest treq;
            treq.topic = "ode_complex";
            treq.lang = "en";
            treq.strs["f"] = cleanToken(callArgs[0]);
            if (callArgs.size() > 1) treq.strs["z0"] = cleanToken(callArgs[1]);
            double x0 = 0.0, xend = 1.0;
            if (callArgs.size() > 2 && parseDoubleText(callArgs[2], x0))
                treq.nums["x0"] = x0;
            if (callArgs.size() > 3 && parseDoubleText(callArgs[3], xend))
                treq.nums["xend"] = xend;
            if (callArgs.size() > 4) treq.strs["method"] = cleanToken(callArgs[4]);
            ode::Result r = ode::solveTopic(treq);
            SolveOutcome out;
            out.handled = true;
            out.numeric_only = r.numericOnly;
            out.closed_form = r.ok && r.closedForm && !r.numericOnly;
            if (r.solution) {
                out.result_expr = detail::plain(r.solution);
                out.result_latex = detail::latex(r.solution);
                assignResultIR(out, detail::irFromExpr(r.solution), req.input_ir);
            } else {
                out.result_ir = req.input_ir;
            }
            for (const auto& s : r.steps) {
                out.proof.steps.push_back({
                    s.title.empty() ? s.titleKey : s.title,
                    s.math ? detail::latex(s.math) : s.noteMath,
                    s.note.empty() ? s.noteKey : s.note,
                    s.titleKey
                });
            }
            return out;
        }

        if (call == "ode_system") {
            if (!p.ok || callArgs.size() < 4) return {};
            ode::TopicRequest treq;
            treq.topic = "numeric_ode_system";
            treq.lang = "en";
            treq.strs["f"] = cleanToken(callArgs[0]);
            treq.strs["y0"] = cleanToken(callArgs[1]);
            double x0 = 0.0, xend = 1.0;
            if (!parseDoubleText(callArgs[2], x0) ||
                !parseDoubleText(callArgs[3], xend))
                return {};
            treq.nums["x0"] = x0;
            treq.nums["xend"] = xend;
            if (callArgs.size() > 4)
                treq.strs["method"] = cleanToken(callArgs[4]);
            if (callArgs.size() > 5) {
                double rtol = 0.0;
                if (parseDoubleText(callArgs[5], rtol)) treq.nums["rtol"] = rtol;
            }
            if (callArgs.size() > 6) {
                double atol = 0.0;
                if (parseDoubleText(callArgs[6], atol)) treq.nums["atol"] = atol;
            }
            ode::Result r = ode::solveTopic(treq);
            SolveOutcome out;
            out.handled = true;
            out.numeric_only = r.numericOnly;
            out.closed_form = r.ok && r.closedForm && !r.numericOnly;
            if (r.solution) {
                out.result_expr = detail::plain(r.solution);
                out.result_latex = detail::latex(r.solution);
                assignResultIR(out, detail::irFromExpr(r.solution), req.input_ir);
            } else {
                out.result_ir = req.input_ir;
            }
            for (const auto& s : r.steps) {
                out.proof.steps.push_back({
                    s.title.empty() ? s.titleKey : s.title,
                    s.math ? detail::latex(s.math) : s.noteMath,
                    s.note.empty() ? s.noteKey : s.note,
                    s.titleKey
                });
            }
            if (!r.ok)
                out.diagnostic_code =
                    r.errorCode.empty() ? "ode.unsupported" : r.errorCode;
            return out;
        }

        if (call == "ode" || call == "dsolve" || call == "pde" || isRawDeAction) {
            std::string callText;
            if (p.ok && p.is_call && !callArgs.empty()) {
                for (size_t i = 0; i < callArgs.size(); ++i) {
                    if (i) callText += ", ";
                    callText += detail::trim(callArgs[i]);
                }
            } else if (isRawDeAction) {
                callText = detail::trim(req.expression);
            } else if (!callArgs.empty()) {
                for (size_t i = 0; i < callArgs.size(); ++i) {
                    if (i) callText += ", ";
                    callText += detail::trim(callArgs[i]);
                }
            } else {
                return {};
            }
            const bool isPde = call == "pde" || requested == "pde";
            ode::Result r;
            if (isPde) {
                r = ode::solvePDE(callText, "en");
            } else {
                ode::OdeOptions options;
                options.x = req.variable;
                options.lang = "en";
                r = ode::solveODE(callText, options);
            }
            SolveOutcome out;
            out.handled = true;
            out.numeric_only = r.numericOnly;
            out.closed_form = r.ok && r.closedForm && !r.numericOnly;
            ode::Ex displayEx =
                (r.isExplicit && r.explicitY) ? r.explicitY : r.solution;
            if (displayEx) {
                out.result_expr = detail::plain(displayEx);
                out.result_latex = detail::latex(displayEx);
                if (!r.isExplicit && !isPde && r.mode == "ode") {
                    out.result_expr += " = C";
                    out.result_latex += " = C";
                }
                assignResultIR(out, detail::irFromExpr(displayEx), req.input_ir);
            } else if (r.paramX && r.paramY) {
                out.result_expr = "x(" + r.paramName + ") = " +
                                  detail::plain(r.paramX) + ", y(" +
                                  r.paramName + ") = " + detail::plain(r.paramY);
                out.result_latex = "x(" + r.paramName + ") = " +
                                   detail::latex(r.paramX) + ",\\; y(" +
                                   r.paramName + ") = " +
                                   detail::latex(r.paramY);
                out.result_ir = req.input_ir;
            } else if (r.numericOnly && !r.numericRhs.empty()) {
                out.result_expr = r.numericRhs;
                out.result_latex = r.numericRhs;
                out.result_ir = req.input_ir;
            } else {
                out.result_ir = req.input_ir;
            }
            for (const auto& s : r.steps) {
                out.proof.steps.push_back({
                    s.title.empty() ? s.titleKey : s.title,
                    s.math ? detail::latex(s.math) : s.noteMath,
                    s.note.empty() ? s.noteKey : s.note,
                    s.titleKey
                });
            }
            if (!r.ok)
                out.diagnostic_code =
                    r.errorCode.empty() ? "ode.unsupported" : r.errorCode;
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
