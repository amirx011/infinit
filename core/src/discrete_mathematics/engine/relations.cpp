// Infinit Lab — exact discrete mathematics engines: relations implementation.
// SPDX-License-Identifier: Apache-2.0

#include "discrete_mathematics/engine/internal.hpp"

namespace infinit {
namespace discrete {

using namespace detail;

// ---------------------------------------------------------------- relations
bool analyzeRelation(const std::vector<std::vector<int>>& matrix,
                     RelationAnalysis* out) {
    if (!out) return false;
    const std::size_t n = matrix.size();
    if (n > kMaxRelationSize) return false;
    for (const auto& row : matrix)
        if (row.size() != n) return false;
    for (const auto& row : matrix)
        for (int value : row)
            if (value != 0 && value != 1) return false;
    out->n = static_cast<int>(n);
    out->reflexive = true;
    out->irreflexive = true;
    out->symmetric = true;
    out->antisymmetric = true;
    out->transitive = true;
    for (std::size_t i = 0; i < n; ++i) {
        if (!matrix[i][i]) out->reflexive = false;
        if (matrix[i][i]) out->irreflexive = false;
        for (std::size_t j = 0; j < n; ++j) {
            if (matrix[i][j] != matrix[j][i]) out->symmetric = false;
            if (i != j && matrix[i][j] && matrix[j][i]) out->antisymmetric = false;
            for (std::size_t k = 0; k < n; ++k)
                if (matrix[i][j] && matrix[j][k] && !matrix[i][k])
                    out->transitive = false;
        }
    }
    out->equivalence = out->reflexive && out->symmetric && out->transitive;
    out->partialOrder = out->reflexive && out->antisymmetric && out->transitive;
    out->totalOrder = out->partialOrder;
    if (out->totalOrder) {
        for (std::size_t i = 0; i < n; ++i)
            for (std::size_t j = 0; j < n; ++j)
                if (!matrix[i][j] && !matrix[j][i]) out->totalOrder = false;
    }

    out->transitiveClosure = matrix;
    for (std::size_t k = 0; k < n; ++k)
        for (std::size_t i = 0; i < n; ++i)
            if (out->transitiveClosure[i][k])
                for (std::size_t j = 0; j < n; ++j)
                    if (out->transitiveClosure[k][j])
                        out->transitiveClosure[i][j] = 1;

    out->equivalenceClasses.clear();
    if (out->equivalence) {
        std::vector<int> parent(n);
        std::iota(parent.begin(), parent.end(), 0);
        std::function<int(int)> find = [&](int x) {
            while (parent[static_cast<std::size_t>(x)] != x) {
                parent[static_cast<std::size_t>(x)] =
                    parent[static_cast<std::size_t>(parent[static_cast<std::size_t>(x)])];
                x = parent[static_cast<std::size_t>(x)];
            }
            return x;
        };
        for (std::size_t i = 0; i < n; ++i)
            for (std::size_t j = i + 1; j < n; ++j)
                if (matrix[i][j]) {
                    const int a = find(static_cast<int>(i));
                    const int b = find(static_cast<int>(j));
                    if (a != b) parent[static_cast<std::size_t>(b)] = a;
                }
        std::map<int, std::vector<int>> groups;
        for (std::size_t i = 0; i < n; ++i)
            groups[find(static_cast<int>(i))].push_back(static_cast<int>(i));
        for (const auto& [root, members] : groups) {
            (void)root;
            out->equivalenceClasses.push_back(members);
        }
    }

    out->hasseEdges.clear();
    out->minimal.clear();
    out->maximal.clear();
    out->least.clear();
    out->greatest.clear();
    out->lattice = false;
    if (out->partialOrder) {
        for (std::size_t i = 0; i < n; ++i) {
            for (std::size_t j = 0; j < n; ++j) {
                if (i == j || !matrix[i][j]) continue;
                bool cover = true;
                for (std::size_t k = 0; k < n; ++k) {
                    if (k == i || k == j) continue;
                    if (matrix[i][k] && matrix[k][j]) {
                        cover = false;
                        break;
                    }
                }
                if (cover) out->hasseEdges.push_back(
                    {static_cast<int>(i), static_cast<int>(j)});
            }
        }
        for (std::size_t i = 0; i < n; ++i) {
            bool minimal = true, maximal = true;
            for (std::size_t j = 0; j < n; ++j) {
                if (i == j) continue;
                if (matrix[j][i]) minimal = false;
                if (matrix[i][j]) maximal = false;
            }
            if (minimal) out->minimal.push_back(static_cast<int>(i));
            if (maximal) out->maximal.push_back(static_cast<int>(i));
        }
        for (std::size_t i = 0; i < n; ++i) {
            bool least = true;
            for (std::size_t j = 0; j < n; ++j)
                if (!matrix[i][j]) least = false;
            if (least) out->least.push_back(static_cast<int>(i));
            bool greatest = true;
            for (std::size_t j = 0; j < n; ++j)
                if (!matrix[j][i]) greatest = false;
            if (greatest) out->greatest.push_back(static_cast<int>(i));
        }
        out->lattice = true;
        for (std::size_t a = 0; a < n && out->lattice; ++a) {
            for (std::size_t b = 0; b < n && out->lattice; ++b) {
                std::vector<int> upper, lower;
                for (std::size_t x = 0; x < n; ++x) {
                    if (matrix[a][x] && matrix[b][x]) upper.push_back(static_cast<int>(x));
                    if (matrix[x][a] && matrix[x][b]) lower.push_back(static_cast<int>(x));
                }
                auto uniqueBound = [&](const std::vector<int>& set, bool upperBound) {
                    std::vector<int> candidates;
                    for (int x : set) {
                        bool bound = true;
                        for (int y : set) {
                            if (x == y) continue;
                            const bool le = upperBound ? matrix[x][y] : matrix[y][x];
                            if (!le) { bound = false; break; }
                        }
                        if (bound) candidates.push_back(x);
                    }
                    return candidates.size() == 1;
                };
                if (!uniqueBound(upper, true) || !uniqueBound(lower, false))
                    out->lattice = false;
            }
        }
    }
    return true;
}

} // namespace discrete
} // namespace infinit
