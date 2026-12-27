// infinit — workbench bridge: advanced linear algebra action bridge.
// SPDX-License-Identifier: Apache-2.0

#include "workbenches/internal.hpp"

#include "kernel/internal.hpp"
#include "kernel/plugin_util.hpp"

#include "algebra/linear_algebra/advanced_linear.hpp"
#include "foundation/numeric/numeric.hpp"
#include "workbenches/topics.hpp"

#include <algorithm>
#include <cmath>
#include <complex>
#include <string>
#include <utility>
#include <vector>

namespace calc_kernel {
namespace workbench_detail {

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace {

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
                           const std::string& title, const std::string& rule,
                           bool is_numeric_only = true) {
    (void)req;
    SolveOutcome out;
    out.handled = true;
    out.closed_form = !is_numeric_only;
    out.numeric_only = is_numeric_only;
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
                           const std::string& title, const std::string& rule,
                           bool is_numeric_only = true) {
    (void)req;
    SolveOutcome out;
    out.handled = true;
    out.closed_form = !is_numeric_only;
    out.numeric_only = is_numeric_only;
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
} // namespace

SolveOutcome runAdvancedAction(const SolveRequest& req, const std::string& call,
                               const std::vector<std::string>& callArgs) {
    std::string code;

    if (call == "hermitian_transpose" || call == "conj_transpose") {
        ComplexMatrix A;
        if (!parseUnaryComplexMatrix(callArgs, A, code))
            return failureOutcome(req, code);
        return matrixOutcome(req, adv::adjoint(A), "Hermitian transpose",
                             "matrix.hermitian_transpose",
                             /*is_numeric_only=*/false);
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
        out.closed_form = false;
        out.numeric_only = true;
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

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace workbench_detail
} // namespace calc_kernel
