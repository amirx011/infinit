// infinit — bridge to the existing exact workbenches (matrices, ODE).
// SPDX-License-Identifier: Apache-2.0

#include "kernel/plugins.hpp"

#include "kernel/action_registry.hpp"
#include "kernel/geometry_actions.hpp"
#include "kernel/internal.hpp"
#include "kernel/matrix_parser.hpp"
#include "kernel/plugin_util.hpp"

#include "workbenches/internal.hpp"

#include "calc_kernel/core/plugin.hpp"
#include "foundation/model/solver.hpp"
#include "foundation/numeric/numeric.hpp"
#include "workbenches/topics.hpp"

#include <cctype>
#include <cerrno>
#include <cmath>
#include <cstdlib>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace calc_kernel {

using namespace workbench_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace workbench_detail {

void assignResultIR(SolveOutcome& out, const IRPtr& ir,
                    const MathIRNode& fallback) {
    out.result_ir = ir ? *ir : fallback;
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

} // namespace workbench_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

namespace {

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
