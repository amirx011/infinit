// infinit — probability & statistics: Markov chains.
// SPDX-License-Identifier: Apache-2.0
#include "probability/engine/internal.hpp"

namespace infinit {
namespace probability {

using ode::Rational;
using Matrix = std::vector<std::vector<Rational>>;

namespace {

// --------------------------------------------------------------- rational

Matrix identityMatrix(std::size_t n) {
    Matrix out(n, std::vector<Rational>(n, Rational(0)));
    for (std::size_t i = 0; i < n; ++i) out[i][i] = Rational(1);
    return out;
}

Matrix multiply(const Matrix& a, const Matrix& b) {
    const std::size_t n = a.size();
    Matrix out(n, std::vector<Rational>(n, Rational(0)));
    for (std::size_t i = 0; i < n; ++i)
        for (std::size_t k = 0; k < n; ++k) {
            if (a[i][k].isZero()) continue;
            for (std::size_t j = 0; j < n; ++j)
                if (!b[k][j].isZero())
                    out[i][j] = out[i][j] + a[i][k] * b[k][j];
        }
    return out;
}

// Reduced row echelon form and a nullspace basis.
bool rref(Matrix& a, std::vector<int>* pivots) {
    const std::size_t rows = a.size();
    const std::size_t cols = rows == 0 ? 0 : a[0].size();
    pivots->clear();
    std::size_t pivotRow = 0;
    for (std::size_t col = 0; col < cols && pivotRow < rows; ++col) {
        std::size_t found = pivotRow;
        while (found < rows && a[found][col].isZero()) ++found;
        if (found == rows) continue;
        if (found != pivotRow) std::swap(a[found], a[pivotRow]);
        const Rational inv = a[pivotRow][col].inv();
        for (std::size_t j = col; j < cols; ++j) a[pivotRow][j] = a[pivotRow][j] * inv;
        for (std::size_t r = 0; r < rows; ++r) {
            if (r == pivotRow || a[r][col].isZero()) continue;
            const Rational factor = a[r][col];
            for (std::size_t j = col; j < cols; ++j)
                a[r][j] = a[r][j] - factor * a[pivotRow][j];
        }
        pivots->push_back(static_cast<int>(col));
        ++pivotRow;
    }
    return true;
}

bool invertMatrix(const Matrix& matrix, Matrix* out) {
    if (!out) return false;
    out->clear();
    const std::size_t n = matrix.size();
    if (n == 0) return false;
    for (const auto& row : matrix)
        if (row.size() != n) return false;
    Matrix augmented(n, std::vector<Rational>(2 * n, Rational(0)));
    for (std::size_t i = 0; i < n; ++i) {
        for (std::size_t j = 0; j < n; ++j) augmented[i][j] = matrix[i][j];
        augmented[i][n + i] = Rational(1);
    }
    for (std::size_t col = 0; col < n; ++col) {
        std::size_t pivot = col;
        while (pivot < n && augmented[pivot][col].isZero()) ++pivot;
        if (pivot == n) return false;
        if (pivot != col) std::swap(augmented[pivot], augmented[col]);
        const Rational inverse = augmented[col][col].inv();
        for (std::size_t j = 0; j < 2 * n; ++j)
            augmented[col][j] = augmented[col][j] * inverse;
        for (std::size_t row = 0; row < n; ++row) {
            if (row == col || augmented[row][col].isZero()) continue;
            const Rational factor = augmented[row][col];
            for (std::size_t j = 0; j < 2 * n; ++j)
                augmented[row][j] =
                    augmented[row][j] - factor * augmented[col][j];
        }
    }
    out->assign(n, std::vector<Rational>(n, Rational(0)));
    for (std::size_t i = 0; i < n; ++i)
        for (std::size_t j = 0; j < n; ++j)
            (*out)[i][j] = augmented[i][n + j];
    return true;
}

Matrix multiplyRect(const Matrix& a, const Matrix& b) {
    Matrix out(a.size(), std::vector<Rational>(b.empty() ? 0 : b[0].size(),
                                              Rational(0)));
    for (std::size_t i = 0; i < a.size(); ++i)
        for (std::size_t k = 0; k < a[i].size(); ++k) {
            if (a[i][k].isZero()) continue;
            for (std::size_t j = 0; j < out[i].size(); ++j)
                if (!b[k][j].isZero())
                    out[i][j] = out[i][j] + a[i][k] * b[k][j];
        }
    return out;
}

bool nullspaceBasis(const Matrix& matrix, std::vector<std::vector<Rational>>* basis) {
    if (basis == nullptr || matrix.empty()) return false;
    const std::size_t n = matrix.size();
    Matrix reduced = matrix;
    std::vector<int> pivots;
    rref(reduced, &pivots);
    std::vector<bool> isPivot(n, false);
    for (int p : pivots) isPivot[static_cast<std::size_t>(p)] = true;
    basis->clear();
    for (std::size_t freeCol = 0; freeCol < n; ++freeCol) {
        if (isPivot[freeCol]) continue;
        std::vector<Rational> vector(n, Rational(0));
        vector[freeCol] = Rational(1);
        for (std::size_t row = 0; row < pivots.size(); ++row)
            vector[static_cast<std::size_t>(pivots[row])] = -reduced[row][freeCol];
        basis->push_back(std::move(vector));
    }
    return true;
}

} // namespace

// ---------------------------------------------------------------- Markov chains

bool analyzeMarkovChain(const std::vector<std::vector<Rational>>& transition,
                        MarkovChainResult* out) {
    try {
        if (!out) return false;
        // A failed analysis must not leave the previous chain's answer in the
        // caller's struct.
        *out = MarkovChainResult{};
        const std::size_t n = transition.size();
        if (n == 0) return false;
        for (const auto& row : transition) {
            if (row.size() != n) return false;
            Rational sum(0);
            for (const auto& value : row) {
                if (value.isNeg()) return false;
                sum = sum + value;
            }
            if (!sum.isOne()) return false;
        }
        out->ok = true;
        out->stochastic = true;
        out->stationary.clear();
        out->closedClasses.clear();

        std::vector<std::pair<int, int>> edges;
        for (std::size_t i = 0; i < n; ++i)
            for (std::size_t j = 0; j < n; ++j)
                if (!transition[i][j].isZero())
                    edges.push_back({static_cast<int>(i), static_cast<int>(j)});
        const auto components = discrete::stronglyConnectedComponents(
            static_cast<int>(n), edges);

        for (const auto& component : components) {
            std::vector<bool> inside(n, false);
            for (int v : component) inside[static_cast<std::size_t>(v)] = true;
            bool closed = true;
            for (int v : component)
                for (std::size_t to = 0; to < n; ++to)
                    if (!transition[static_cast<std::size_t>(v)][to].isZero() &&
                        !inside[to])
                        closed = false;
            if (!closed) continue;

            const std::size_t size = component.size();
            Matrix sub(size, std::vector<Rational>(size, Rational(0)));
            for (std::size_t i = 0; i < size; ++i)
                for (std::size_t j = 0; j < size; ++j)
                    sub[i][j] = transition[static_cast<std::size_t>(component[i])]
                                          [static_cast<std::size_t>(component[j])];
            Matrix system(size, std::vector<Rational>(size, Rational(0)));
            for (std::size_t i = 0; i < size; ++i)
                for (std::size_t j = 0; j < size; ++j) {
                    system[i][j] = sub[j][i];
                    if (i == j) system[i][j] = system[i][j] - Rational(1);
                }
            std::vector<std::vector<Rational>> basis;
            if (!nullspaceBasis(system, &basis) || basis.size() != 1) continue;
            std::vector<Rational> distribution = basis[0];
            Rational sum(0);
            for (const auto& value : distribution) sum = sum + value;
            if (sum.isZero()) continue;
            for (auto& value : distribution) value = value / sum;
            std::vector<Rational> full(n, Rational(0));
            bool nonnegative = true;
            for (std::size_t i = 0; i < size; ++i) {
                full[static_cast<std::size_t>(component[i])] = distribution[i];
                if (distribution[i].isNeg()) nonnegative = false;
            }
            if (!nonnegative) continue;

            // The period of a strongly connected class is the gcd of the
            // differences between edge lengths and shortest-path levels.
            std::vector<int> local(n, -1);
            for (std::size_t i = 0; i < size; ++i)
                local[static_cast<std::size_t>(component[i])] =
                    static_cast<int>(i);
            std::vector<int> distance(size, -1);
            std::queue<int> bfs;
            distance[0] = 0;
            bfs.push(0);
            while (!bfs.empty()) {
                const int u = bfs.front();
                bfs.pop();
                const int from = component[static_cast<std::size_t>(u)];
                for (std::size_t to = 0; to < n; ++to) {
                    if (transition[static_cast<std::size_t>(from)][to].isZero())
                        continue;
                    const int v = local[to];
                    if (v < 0 || distance[static_cast<std::size_t>(v)] >= 0)
                        continue;
                    distance[static_cast<std::size_t>(v)] =
                        distance[static_cast<std::size_t>(u)] + 1;
                    bfs.push(v);
                }
            }
            int period = 0;
            for (std::size_t u = 0; u < size; ++u) {
                const int from = component[u];
                for (std::size_t to = 0; to < n; ++to) {
                    if (transition[static_cast<std::size_t>(from)][to].isZero())
                        continue;
                    const int v = local[to];
                    if (v < 0 || distance[u] < 0 ||
                        distance[static_cast<std::size_t>(v)] < 0)
                        continue;
                    period = std::gcd(
                        period,
                        distance[u] + 1 - distance[static_cast<std::size_t>(v)]);
                }
            }
            if (period == 0) period = 1;
            out->stationary.push_back(std::move(full));
            out->closedClasses.push_back(component);
            out->periods.push_back(period);
        }
        out->unique = out->stationary.size() == 1;
        return out->ok;

    } catch (const std::exception&) {
        // Exact arithmetic is int64: a value that cannot be represented is
        // reported as unavailable instead of throwing across the C ABI.
        return false;
    }
}

bool markovPower(const std::vector<std::vector<Rational>>& transition,
                 int steps, std::vector<std::vector<Rational>>* out) {
    try {
        if (!out || steps < 0) return false;
        out->clear();
        const std::size_t n = transition.size();
        if (n == 0) return false;
        for (const auto& row : transition)
            if (row.size() != n) return false;
        Matrix result = identityMatrix(n);
        Matrix base = transition;
        int exponent = steps;
        while (exponent > 0) {
            if (exponent & 1) result = multiply(result, base);
            exponent >>= 1;
            if (exponent) base = multiply(base, base);
        }
        *out = std::move(result);
        return true;

    } catch (const std::exception&) {
        // Exact arithmetic is int64: a value that cannot be represented is
        // reported as unavailable instead of throwing across the C ABI.
        return false;
    }
}

bool markovAbsorption(const std::vector<std::vector<Rational>>& transition,
                      MarkovAbsorptionResult* out) {
    try {
        if (!out) return false;
        *out = MarkovAbsorptionResult{};
        MarkovChainResult chain;
        if (!analyzeMarkovChain(transition, &chain)) return false;
        const std::size_t n = transition.size();
        out->ok = true;
        out->absorbing = false;

        std::vector<bool> absorbingState(n, false);
        for (std::size_t i = 0; i < n; ++i) {
            bool selfOnly = transition[i][i].isOne();
            for (std::size_t j = 0; j < n && selfOnly; ++j)
                if (j != i && !transition[i][j].isZero()) selfOnly = false;
            absorbingState[i] = selfOnly;
            if (selfOnly) out->absorbingStates.push_back(static_cast<int>(i));
        }
        for (std::size_t i = 0; i < n; ++i)
            if (!absorbingState[i]) out->transientStates.push_back(static_cast<int>(i));

        // A chain is absorbing only when every closed class is a single
        // absorbing state; otherwise (I-Q) is singular.
        for (const auto& closed : chain.closedClasses) {
            if (closed.size() != 1 ||
                !absorbingState[static_cast<std::size_t>(closed[0])]) {
                return true;
            }
        }
        if (out->absorbingStates.empty() || out->transientStates.empty())
            return true;

        const std::size_t t = out->transientStates.size();
        const std::size_t a = out->absorbingStates.size();
        Matrix q(t, std::vector<Rational>(t, Rational(0)));
        Matrix r(t, std::vector<Rational>(a, Rational(0)));
        for (std::size_t i = 0; i < t; ++i)
            for (std::size_t j = 0; j < t; ++j)
                q[i][j] =
                    transition[static_cast<std::size_t>(out->transientStates[i])]
                              [static_cast<std::size_t>(out->transientStates[j])];
        for (std::size_t i = 0; i < t; ++i)
            for (std::size_t j = 0; j < a; ++j)
                r[i][j] =
                    transition[static_cast<std::size_t>(out->transientStates[i])]
                              [static_cast<std::size_t>(out->absorbingStates[j])];
        Matrix identity = identityMatrix(t);
        for (std::size_t i = 0; i < t; ++i)
            for (std::size_t j = 0; j < t; ++j)
                identity[i][j] = identity[i][j] - q[i][j];
        Matrix expected;
        if (!invertMatrix(identity, &expected)) return true;
        out->expectedVisits = expected;
        out->absorptionProbabilities = multiplyRect(expected, r);
        out->expectedSteps.assign(t, Rational(0));
        for (std::size_t i = 0; i < t; ++i)
            for (std::size_t j = 0; j < t; ++j)
                out->expectedSteps[i] =
                    out->expectedSteps[i] + expected[i][j];
        out->absorbing = true;
        return true;

    } catch (const std::exception&) {
        return false;
    }
}

} // namespace probability
} // namespace infinit
