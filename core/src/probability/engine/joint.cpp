// Infinit Lab — probability workbenches: joint implementation.
// SPDX-License-Identifier: Apache-2.0

#include "probability/engine/internal.hpp"

namespace infinit {
namespace probability {

using namespace detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace detail {

//
// A joint pmf is a finite grid of exact rationals.  Everything the workbench
// reports (marginals, means, variances, covariance, the independence witness)
// is a rational function of those cells; only the correlation takes a square
// root and is therefore numeric.
Rational jointCell(const JointPmfTable& table, std::size_t i, std::size_t j) {
    return table.probabilities[i][j];
}

bool jointGridSound(const JointPmfTable& table) {
    const std::size_t rows = table.probabilities.size();
    if (rows == 0 || rows > 12) return false;
    const std::size_t columns = table.probabilities.front().size();
    if (columns == 0 || columns > 12) return false;
    if (table.xValues.size() != rows || table.yValues.size() != columns)
        return false;
    for (std::size_t i = 0; i < rows; ++i) {
        if (table.probabilities[i].size() != columns) return false;
        for (std::size_t j = 0; j < columns; ++j)
            if (table.probabilities[i][j].isNeg()) return false;
    }
    // Two cells with the same label would describe the same event twice, so
    // the label lists have to be free of duplicates.
    for (std::size_t i = 0; i < rows; ++i)
        for (std::size_t j = i + 1; j < rows; ++j)
            if (table.xValues[i].n == table.xValues[j].n &&
                table.xValues[i].d == table.xValues[j].d)
                return false;
    for (std::size_t i = 0; i < columns; ++i)
        for (std::size_t j = i + 1; j < columns; ++j)
            if (table.yValues[i].n == table.yValues[j].n &&
                table.yValues[i].d == table.yValues[j].d)
                return false;
    Rational total;
    for (std::size_t i = 0; i < rows; ++i)
        for (std::size_t j = 0; j < columns; ++j)
            total = total + table.probabilities[i][j];
    return total.isOne();
}

} // namespace detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

bool analyzeJointPmf(const JointPmfTable& table, JointPmfAnalysis* out) {
    if (!out || !jointGridSound(table)) return false;
    const std::size_t rows = table.probabilities.size();
    const std::size_t columns = table.probabilities.front().size();

    JointPmfAnalysis analysis;
    analysis.xMarginal.assign(rows, Rational(0));
    analysis.yMarginal.assign(columns, Rational(0));
    Rational expectedX, expectedY, expectedXX, expectedYY, expectedXY;
    try {
        for (std::size_t i = 0; i < rows; ++i) {
            for (std::size_t j = 0; j < columns; ++j) {
                const Rational p = jointCell(table, i, j);
                analysis.xMarginal[i] = analysis.xMarginal[i] + p;
                analysis.yMarginal[j] = analysis.yMarginal[j] + p;
                expectedX = expectedX + table.xValues[i] * p;
                expectedY = expectedY + table.yValues[j] * p;
                expectedXX = expectedXX + table.xValues[i] * table.xValues[i] * p;
                expectedYY = expectedYY + table.yValues[j] * table.yValues[j] * p;
                expectedXY = expectedXY + table.xValues[i] * table.yValues[j] * p;
            }
        }
        analysis.expectedX = expectedX;
        analysis.expectedY = expectedY;
        analysis.varianceX = expectedXX - expectedX * expectedX;
        analysis.varianceY = expectedYY - expectedY * expectedY;
        analysis.covariance = expectedXY - expectedX * expectedY;

        analysis.independent = true;
        for (std::size_t i = 0; i < rows && analysis.independent; ++i) {
            for (std::size_t j = 0; j < columns; ++j) {
                const Rational product = analysis.xMarginal[i] *
                                         analysis.yMarginal[j];
                if (jointCell(table, i, j).n == product.n &&
                    jointCell(table, i, j).d == product.d)
                    continue;
                analysis.independent = false;
                analysis.witnessX = static_cast<int>(i);
                analysis.witnessY = static_cast<int>(j);
                analysis.witnessJoint = jointCell(table, i, j);
                analysis.witnessProduct = product;
                break;
            }
        }
    } catch (const std::exception&) {
        // A product of large rationals can overflow int64; the caller gets a
        // refusal instead of a wrapped probability.
        return false;
    }
    *out = std::move(analysis);
    return true;
}

bool jointCorrelation(const JointPmfAnalysis& analysis, double* out) {
    if (!out) return false;
    if (analysis.varianceX.isZero() || analysis.varianceY.isZero()) return false;
    const double vx = analysis.varianceX.toDouble();
    const double vy = analysis.varianceY.toDouble();
    if (!(vx > 0.0) || !(vy > 0.0)) return false;
    const double value = analysis.covariance.toDouble() / std::sqrt(vx * vy);
    if (!std::isfinite(value)) return false;
    *out = value;
    return true;
}

} // namespace probability
} // namespace infinit
