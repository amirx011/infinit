// infinit — workbench bridge: linear and nonlinear system solvers.
// SPDX-License-Identifier: Apache-2.0

#include "workbenches/internal.hpp"

#include "kernel/internal.hpp"

#include "foundation/numeric/numeric.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace calc_kernel {
namespace workbench_detail {

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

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

namespace {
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
} // namespace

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

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace workbench_detail
} // namespace calc_kernel
