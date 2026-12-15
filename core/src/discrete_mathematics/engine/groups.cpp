// Infinit Lab — exact discrete mathematics engines: groups implementation.
// SPDX-License-Identifier: Apache-2.0

#include "discrete_mathematics/engine/internal.hpp"

namespace infinit {
namespace discrete {

using namespace detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace detail {

// Permutations, Cayley tables and the group-axiom verifier.  Everything here
// is exact integer arithmetic: permutations are image vectors, products are
// table lookups, and no step falls back to floating point.
std::string groupTrim(std::string text) {
    while (!text.empty() &&
           (text.front() == ' ' || text.front() == '\t' ||
            text.front() == '\n' || text.front() == '\r'))
        text.erase(text.begin());
    while (!text.empty() &&
           (text.back() == ' ' || text.back() == '\t' ||
            text.back() == '\n' || text.back() == '\r'))
        text.pop_back();
    return text;
}

bool groupIsDigit(char c) { return c >= '0' && c <= '9'; }

} // namespace detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

bool parsePermutationCycles(const std::string& text, int degree,
                            Permutation* out) {
    if (!out || degree < 1 || degree > 12) return false;
    out->image.assign(static_cast<std::size_t>(degree), 0);
    for (int i = 0; i < degree; ++i)
        out->image[static_cast<std::size_t>(i)] = i;
    const std::string source = groupTrim(text);
    if (source.empty() || source == "()" || source == "e" || source == "id")
        return true;

    std::vector<std::vector<int>> cycles;
    if (source.find('(') != std::string::npos) {
        std::size_t i = 0;
        while (i < source.size()) {
            while (i < source.size() &&
                   std::isspace(static_cast<unsigned char>(source[i])))
                ++i;
            if (i >= source.size()) break;
            if (source[i] != '(') return false;
            ++i;
            std::vector<int> cycle;
            while (i < source.size() && source[i] != ')') {
                if (std::isspace(static_cast<unsigned char>(source[i]))) {
                    ++i;
                    continue;
                }
                if (!groupIsDigit(source[i])) return false;
                int value = 0;
                while (i < source.size() && groupIsDigit(source[i])) {
                    value = value * 10 + (source[i] - '0');
                    if (value > degree) return false;
                    ++i;
                }
                if (value < 1) return false;
                if (std::find(cycle.begin(), cycle.end(), value - 1) !=
                    cycle.end())
                    return false;
                cycle.push_back(value - 1);
            }
            if (i >= source.size() || cycle.empty()) return false;
            ++i;
            cycles.push_back(cycle);
        }
        if (cycles.empty()) return false;
    } else {
        std::vector<int> cycle;
        std::size_t i = 0;
        while (i < source.size()) {
            if (std::isspace(static_cast<unsigned char>(source[i])) ||
                source[i] == ',') {
                ++i;
                continue;
            }
            if (!groupIsDigit(source[i])) return false;
            int value = 0;
            while (i < source.size() && groupIsDigit(source[i])) {
                value = value * 10 + (source[i] - '0');
                if (value > degree) return false;
                ++i;
            }
            if (value < 1) return false;
            if (std::find(cycle.begin(), cycle.end(), value - 1) !=
                cycle.end())
                return false;
            cycle.push_back(value - 1);
        }
        if (cycle.empty()) return false;
        cycles.push_back(cycle);
    }

    // Products are composed right to left: applying a cycle on the left maps
    // every current image through that cycle.
    std::vector<int> next(static_cast<std::size_t>(degree), -1);
    for (auto it = cycles.rbegin(); it != cycles.rend(); ++it) {
        std::fill(next.begin(), next.end(), -1);
        const auto& cycle = *it;
        for (std::size_t i = 0; i < cycle.size(); ++i)
            next[static_cast<std::size_t>(cycle[i])] =
                cycle[(i + 1) % cycle.size()];
        for (int point = 0; point < degree; ++point) {
            const int mapped = out->image[static_cast<std::size_t>(point)];
            if (next[static_cast<std::size_t>(mapped)] != -1)
                out->image[static_cast<std::size_t>(point)] =
                    next[static_cast<std::size_t>(mapped)];
        }
    }
    return true;
}

Permutation composePermutations(const Permutation& left,
                                const Permutation& right) {
    Permutation out;
    if (left.image.size() != right.image.size() || left.image.empty())
        return out;
    out.image.resize(left.image.size());
    for (std::size_t i = 0; i < left.image.size(); ++i) {
        const int mapped = right.image[i];
        if (mapped < 0 ||
            static_cast<std::size_t>(mapped) >= left.image.size()) {
            out.image.clear();
            return out;
        }
        out.image[i] = left.image[static_cast<std::size_t>(mapped)];
    }
    return out;
}

Permutation inversePermutation(const Permutation& permutation) {
    Permutation out;
    out.image.resize(permutation.image.size(), -1);
    for (std::size_t i = 0; i < permutation.image.size(); ++i) {
        const int mapped = permutation.image[i];
        if (mapped < 0 ||
            static_cast<std::size_t>(mapped) >= permutation.image.size())
            continue;
        out.image[static_cast<std::size_t>(mapped)] = static_cast<int>(i);
    }
    return out;
}

bool permutationsEqual(const Permutation& a, const Permutation& b) {
    return a.image == b.image && !a.image.empty();
}

std::string permutationCycleNotation(const Permutation& permutation) {
    const std::size_t degree = permutation.image.size();
    std::vector<char> visited(degree, 0);
    std::ostringstream out;
    bool any = false;
    for (std::size_t start = 0; start < degree; ++start) {
        if (visited[start]) continue;
        std::vector<int> cycle;
        std::size_t point = start;
        while (!visited[point]) {
            visited[point] = 1;
            cycle.push_back(static_cast<int>(point));
            const int next = permutation.image[point];
            if (next < 0 || static_cast<std::size_t>(next) >= degree) break;
            point = static_cast<std::size_t>(next);
        }
        if (cycle.size() < 2) continue;
        any = true;
        out << "(";
        for (std::size_t i = 0; i < cycle.size(); ++i) {
            if (i) out << " ";
            out << cycle[i] + 1;
        }
        out << ")";
    }
    return any ? out.str() : "()";
}

int permutationOrder(const Permutation& permutation) {
    const std::size_t degree = permutation.image.size();
    std::vector<char> visited(degree, 0);
    int order = 1;
    for (std::size_t start = 0; start < degree; ++start) {
        if (visited[start]) continue;
        int length = 0;
        std::size_t point = start;
        while (!visited[point]) {
            visited[point] = 1;
            ++length;
            const int next = permutation.image[point];
            if (next < 0 || static_cast<std::size_t>(next) >= degree) break;
            point = static_cast<std::size_t>(next);
        }
        if (length > 1) order = std::lcm(order, length);
    }
    return order;
}

int permutationParity(const Permutation& permutation) {
    const std::size_t degree = permutation.image.size();
    std::vector<char> visited(degree, 0);
    int transpositions = 0;
    for (std::size_t start = 0; start < degree; ++start) {
        if (visited[start]) continue;
        int length = 0;
        std::size_t point = start;
        while (!visited[point]) {
            visited[point] = 1;
            ++length;
            const int next = permutation.image[point];
            if (next < 0 || static_cast<std::size_t>(next) >= degree) break;
            point = static_cast<std::size_t>(next);
        }
        transpositions += length - 1;
    }
    return transpositions % 2 == 0 ? 1 : -1;
}

bool groupIsAbelian(const GroupTable& table) {
    const std::size_t order = table.product.size();
    for (std::size_t i = 0; i < order; ++i) {
        if (table.product[i].size() != order) return false;
        for (std::size_t j = 0; j < order; ++j) {
            if (table.product[i][j] != table.product[j][i]) return false;
        }
    }
    return true;
}

bool buildGroupTable(const std::string& family, int parameter,
                     GroupTable* out) {
    if (!out) return false;
    GroupTable table;
    table.family = family;
    table.parameter = parameter;

    if (family == "zn") {
        if (parameter < 2 || parameter > 12) return false;
        const std::size_t order = static_cast<std::size_t>(parameter);
        table.labels.resize(order);
        table.product.assign(order, std::vector<int>(order, 0));
        for (std::size_t i = 0; i < order; ++i) {
            table.labels[i] = std::to_string(i);
            for (std::size_t j = 0; j < order; ++j)
                table.product[i][j] =
                    static_cast<int>((i + j) % order);
        }
        table.identity = 0;
    } else if (family == "znstar") {
        if (parameter < 2 || parameter > 60) return false;
        std::vector<int> units;
        for (int value = 1; value < parameter; ++value)
            if (std::gcd(value, parameter) == 1) units.push_back(value);
        if (units.empty() || units.size() > 16) return false;
        const std::size_t order = units.size();
        table.labels.resize(order);
        table.product.assign(order, std::vector<int>(order, 0));
        for (std::size_t i = 0; i < order; ++i) {
            table.labels[i] = std::to_string(units[i]);
            for (std::size_t j = 0; j < order; ++j) {
                const int product = (units[i] * units[j]) % parameter;
                const auto found = std::find(units.begin(), units.end(),
                                             product);
                if (found == units.end()) return false;
                table.product[i][j] =
                    static_cast<int>(found - units.begin());
            }
            if (units[i] == 1)
                table.identity = static_cast<int>(i);
        }
    } else if (family == "sn") {
        if (parameter < 1 || parameter > 4) return false;
        std::vector<std::vector<int>> images;
        std::vector<int> current(static_cast<std::size_t>(parameter));
        for (int i = 0; i < parameter; ++i) current[static_cast<std::size_t>(i)] = i;
        do {
            images.push_back(current);
        } while (std::next_permutation(current.begin(), current.end()));
        const std::size_t order = images.size();
        table.labels.resize(order);
        table.product.assign(order, std::vector<int>(order, 0));
        for (std::size_t i = 0; i < order; ++i) {
            Permutation permutation;
            permutation.image = images[i];
            table.labels[i] = permutationCycleNotation(permutation);
        }
        for (std::size_t i = 0; i < order; ++i) {
            for (std::size_t j = 0; j < order; ++j) {
                Permutation left, right;
                left.image = images[i];
                right.image = images[j];
                const Permutation product = composePermutations(left, right);
                const auto found =
                    std::find(images.begin(), images.end(), product.image);
                if (found == images.end()) return false;
                table.product[i][j] =
                    static_cast<int>(found - images.begin());
            }
        }
        table.identity = 0;
    } else if (family == "dn") {
        if (parameter < 1 || parameter > 6) return false;
        const int n = parameter;
        const std::size_t order = static_cast<std::size_t>(2 * n);
        table.labels.resize(order);
        table.product.assign(order, std::vector<int>(order, 0));
        table.labels[0] = "e";
        for (int k = 1; k < n; ++k)
            table.labels[static_cast<std::size_t>(k)] =
                k == 1 ? "r" : "r^" + std::to_string(k);
        table.labels[static_cast<std::size_t>(n)] = "s";
        for (int k = 1; k < n; ++k)
            table.labels[static_cast<std::size_t>(n + k)] =
                k == 1 ? "s r" : "s r^" + std::to_string(k);
        for (int i = 0; i < 2 * n; ++i) {
            for (int j = 0; j < 2 * n; ++j) {
                const bool flipLeft = i >= n, flipRight = j >= n;
                const int kLeft = i % n, kRight = j % n;
                const bool flip = flipLeft != flipRight;
                int k = (flipRight ? kRight - kLeft : kLeft + kRight) % n;
                if (k < 0) k += n;
                table.product[static_cast<std::size_t>(i)]
                             [static_cast<std::size_t>(j)] =
                    flip ? n + k : k;
            }
        }
        table.identity = 0;
    } else {
        return false;
    }

    table.abelian = groupIsAbelian(table);
    *out = std::move(table);
    return true;
}

bool elementOrder(const GroupTable& table, int element, int* order) {
    if (!order || element < 0 ||
        static_cast<std::size_t>(element) >= table.labels.size())
        return false;
    int current = table.identity;
    for (int k = 1; k <= static_cast<int>(table.labels.size()); ++k) {
        current = table.product[static_cast<std::size_t>(current)]
                               [static_cast<std::size_t>(element)];
        if (current == table.identity) {
            *order = k;
            return true;
        }
    }
    return false;
}

bool generatedSubgroup(const GroupTable& table,
                       const std::vector<int>& generators,
                       std::vector<int>* elements) {
    if (!elements || generators.empty()) return false;
    const std::size_t order = table.labels.size();
    for (const int generator : generators)
        if (generator < 0 || static_cast<std::size_t>(generator) >= order)
            return false;
    std::vector<char> seen(order, 0);
    elements->clear();
    elements->push_back(table.identity);
    seen[static_cast<std::size_t>(table.identity)] = 1;
    for (std::size_t head = 0; head < elements->size(); ++head) {
        for (const int generator : generators) {
            const int next = table.product[static_cast<std::size_t>((*elements)[head])]
                                          [static_cast<std::size_t>(generator)];
            if (next < 0 || static_cast<std::size_t>(next) >= order)
                return false;
            if (seen[static_cast<std::size_t>(next)]) continue;
            seen[static_cast<std::size_t>(next)] = 1;
            elements->push_back(next);
        }
    }
    std::sort(elements->begin(), elements->end());
    return true;
}

bool verifyGroupTable(const std::vector<std::vector<int>>& rows,
                      GroupTable* out, GroupAxiomWitness* failure) {
    if (!out || !failure) return false;
    failure->axiom.clear();
    failure->witness.clear();
    const std::size_t order = rows.size();
    if (order < 1 || order > 8) return false;
    for (const auto& row : rows)
        if (row.size() != order) return false;

    GroupTable table;
    table.family = "table";
    table.parameter = static_cast<int>(order);
    table.labels.resize(order);
    table.product = rows;
    for (std::size_t i = 0; i < order; ++i)
        table.labels[i] = std::to_string(i);

    for (std::size_t i = 0; i < order; ++i) {
        for (std::size_t j = 0; j < order; ++j) {
            const int value = rows[i][j];
            if (value < 0 || static_cast<std::size_t>(value) >= order) {
                failure->axiom = "closure";
                failure->witness = table.labels[i] + "*" + table.labels[j] +
                                   " = " + std::to_string(value) +
                                   " is outside the label set";
                return false;
            }
        }
    }

    // Associativity: the first triple whose two bracketings differ is the
    // witness, so the report names the exact failure instead of a count.
    for (std::size_t a = 0; a < order; ++a) {
        for (std::size_t b = 0; b < order; ++b) {
            for (std::size_t c = 0; c < order; ++c) {
                const int left = rows[static_cast<std::size_t>(
                    rows[a][b])][c];
                const int right = rows[a][static_cast<std::size_t>(
                    rows[b][c])];
                if (left == right) continue;
                failure->axiom = "associativity";
                failure->witness = "(" + table.labels[a] + "*" +
                                   table.labels[b] + ")*" + table.labels[c] +
                                   " = " + table.labels[static_cast<std::size_t>(left)] +
                                   " but " + table.labels[a] + "*(" +
                                   table.labels[b] + "*" + table.labels[c] +
                                   ") = " + table.labels[static_cast<std::size_t>(right)];
                return false;
            }
        }
    }

    int identity = -1;
    for (std::size_t candidate = 0; candidate < order && identity < 0;
         ++candidate) {
        bool works = true;
        for (std::size_t a = 0; a < order && works; ++a) {
            if (rows[candidate][a] != static_cast<int>(a) ||
                rows[a][candidate] != static_cast<int>(a))
                works = false;
        }
        if (works) identity = static_cast<int>(candidate);
    }
    if (identity < 0) {
        failure->axiom = "identity";
        failure->witness =
            "no element e satisfies e*a = a*e = a for every a";
        return false;
    }

    for (std::size_t a = 0; a < order; ++a) {
        bool found = false;
        for (std::size_t b = 0; b < order && !found; ++b) {
            if (rows[a][b] == identity && rows[b][a] == identity)
                found = true;
        }
        if (!found) {
            failure->axiom = "inverse";
            failure->witness = "element " + table.labels[a] +
                               " has no two-sided inverse";
            return false;
        }
    }

    table.identity = identity;
    table.abelian = groupIsAbelian(table);
    *out = std::move(table);
    return true;
}

} // namespace discrete
} // namespace infinit
