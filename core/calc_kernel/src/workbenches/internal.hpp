// infinit — workbench bridge: declarations shared inside the workbenches domain.
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include "kernel/internal.hpp"

#include "calc_kernel/core/plugin.hpp"
#include "foundation/model/solver.hpp"

#include <string>
#include <vector>

namespace calc_kernel {

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace workbench_detail {

using detail::Ex;

using Matrix = std::vector<std::vector<Ex>>;

bool parseMatrix(const std::string& text, Matrix* out,
                 const std::string& variable = "x");

bool parseSingleMatrix(const std::vector<std::string>& args, Matrix* out,
                       const std::string& variable = "x");

Ex exactQuotient(const Ex& numerator, const Ex& denominator);

Ex determinant(const Matrix& A);

bool invert(const Matrix& A, Matrix* out);

Ex rankOf(Matrix A);

Matrix transpose(const Matrix& A);

Matrix multiply(const Matrix& A, const Matrix& B);

Matrix addMatrices(const Matrix& A, const Matrix& B, bool subtract);

Matrix scaleMatrix(const Matrix& A, const Ex& scalar);

IRPtr matrixIR(const Matrix& A);

Matrix reduceRows(Matrix A);

Ex traceOf(const Matrix& A);

bool eigenValues(const Matrix& A, std::vector<Ex>* roots);

std::string matrixText(const Matrix& A);

std::vector<std::string> listElements(const std::string& text);

bool solveLinearSystem(const std::vector<std::string>& equations,
                       const std::vector<std::string>& vars,
                       std::vector<Ex>* solution);

bool solveNonlinearSystem(const std::vector<std::string>& equations,
                          const std::vector<std::string>& vars,
                          std::vector<std::vector<Ex>>* solutions);

std::string cleanToken(const std::string& raw);

bool parseDoubleText(const std::string& raw, double& out);

SolveOutcome geometryOutcome(const ode::Result& r, const SolveRequest& req);

SolveOutcome runAdvancedAction(const SolveRequest& req, const std::string& call,
                               const std::vector<std::string>& callArgs);

} // namespace workbench_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace calc_kernel
