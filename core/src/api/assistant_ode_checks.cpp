// infinit — assistant core bridge: ODE validation (substitution, conditions,
// domain and arbitrary-constant checks).
// SPDX-License-Identifier: Apache-2.0

#include "api/assistant_internal.hpp"

#include "foundation/expression/expr.hpp"
#include "foundation/model/solver.hpp"
#include "foundation/numeric/numeric.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <exception>
#include <map>
#include <string>
#include <vector>

using namespace api_detail;

namespace assistant_detail {

std::string stringifyScalar(const JVal& value) {
    if (value.kind == JVal::Str) return trim(value.s);
    if (value.kind == JVal::Num) {
        char buf[64];
        std::snprintf(buf, sizeof(buf), "%.17g", value.n);
        return buf;
    }
    if (value.kind == JVal::Bool) return value.b ? "1" : "0";
    return "";
}

struct OdeOdeCondition {
    std::string x;
    std::string y;
};

bool parseOdeConditionList(const JVal& request, const char* key,
                        std::vector<OdeCondition>* out, std::string* error) {
    const JVal* list = request.get(key);
    if (!list) return true;
    const JVal* single = nullptr;
    if (list->kind == JVal::Obj) {
        single = list;
    } else if (list->kind == JVal::Arr) {
        for (const auto& item : list->arr) {
            if (item.kind != JVal::Obj) {
                *error = std::string(key) + " entries must be objects";
                return false;
            }
            const JVal* x = item.get("x");
            const JVal* y = item.get("y");
            if (!x || !y) {
                *error = std::string(key) + " entries need x and y";
                return false;
            }
            const std::string xs = stringifyScalar(*x);
            const std::string ys = stringifyScalar(*y);
            if (xs.empty() || ys.empty()) {
                *error = std::string(key) + " entries need scalar x and y";
                return false;
            }
            out->push_back({xs, ys});
        }
        return true;
    } else {
        *error = std::string(key) + " must be an object or array";
        return false;
    }
    if (single) {
        const JVal* x = single->get("x");
        const JVal* y = single->get("y");
        if (!x || !y) {
            *error = std::string(key) + " needs x and y";
            return false;
        }
        const std::string xs = stringifyScalar(*x);
        const std::string ys = stringifyScalar(*y);
        if (xs.empty() || ys.empty()) {
            *error = std::string(key) + " needs scalar x and y";
            return false;
        }
        out->push_back({xs, ys});
    }
    return true;
}

std::string odeCheckOutcomeJson(const std::string& status, const OdeCheckOutcome& o) {
    return "{\"ok\":" + std::string(o.ok ? "true" : "false") +
           ",\"checked\":" + std::string(o.checked ? "true" : "false") +
           ",\"status\":" + q(status) + ",\"detail\":" + q(o.detail) + "}";
}

bool parsePointExpr(const std::string& text, const std::string& x,
                    ode::Ex* out) {
    try {
        const std::string t = trim(text);
        if (t.empty()) return false;
        *out = ode::parseODEExpr(t, x);
        return *out != nullptr;
    } catch (...) {
        return false;
    }
}

void setFixedSymbols(ode::PreparedReal& prep,
                     const std::vector<std::string>& symbols,
                     const std::string& x, const std::string& y,
                     double xValue,
                     const std::vector<std::string>& unknowns,
                     const std::vector<double>& values) {
    double seed = 1.13;
    for (const auto& sym : symbols) {
        if (sym == x) {
            prep.set(sym, xValue);
        } else if (sym == y) {
            prep.set(sym, 0.0);
        } else {
            bool isUnknown = false;
            for (std::size_t i = 0; i < unknowns.size(); ++i) {
                if (unknowns[i] == sym) {
                    prep.set(sym, values[i]);
                    isUnknown = true;
                    break;
                }
            }
            if (!isUnknown) {
                prep.set(sym, seed);
                seed += 0.47;
            }
        }
    }
}

OdeCheckOutcome checkOdeConditions(const ode::Ex& solution,
                        const std::vector<OdeCondition>& conditions,
                        const std::string& x, const std::string& y) {
    OdeCheckOutcome out;
    if (conditions.empty()) {
        out.detail = "not provided";
        return out;
    }
    out.checked = true;
    std::vector<std::string> allSyms;
    ode::collectSymbols(solution, allSyms);
    std::vector<std::string> unknowns;
    for (const auto& sym : allSyms) {
        if (sym == x || sym == y) continue;
        if (isOdeArbitraryConstantName(sym)) unknowns.push_back(sym);
    }

    // Exact check first: every condition holds identically after substituting.
    bool allExact = true;
    for (const auto& cond : conditions) {
        ode::Ex x0, y0;
        if (!parsePointExpr(cond.x, x, &x0) || !parsePointExpr(cond.y, x, &y0)) {
            out.ok = false;
            out.indeterminate = true;
            out.status = "unverified";
            out.detail = "condition point could not be parsed";
            return out;
        }
        try {
            ode::Ex shifted = ode::substitute(solution, x, x0);
            ode::Ex residual =
                ode::simplifyStrong(ode::Add(shifted, ode::Mul(ode::Num(-1), y0)));
            if (!residual || !residual->isZero()) allExact = false;
        } catch (...) {
            allExact = false;
        }
    }
    if (allExact) {
        out.ok = true;
        out.status = "passed";
        out.detail = "all conditions hold after substitution";
        return out;
    }

    const int eqCount = (int)conditions.size();
    const int unknownCount = (int)unknowns.size();
    std::vector<std::vector<double>> matrix(eqCount,
                                            std::vector<double>(unknownCount + 1, 0.0));
    for (int row = 0; row < eqCount; ++row) {
        ode::Ex x0, y0;
        if (!parsePointExpr(conditions[row].x, x, &x0) ||
            !parsePointExpr(conditions[row].y, x, &y0)) {
            out.ok = false;
            out.indeterminate = true;
            out.status = "unverified";
            out.detail = "condition point could not be parsed";
            return out;
        }
        double xv = 0.0;
        {
            std::vector<std::string> syms;
            ode::collectSymbols(x0, syms);
            if (!syms.empty()) {
                out.ok = false;
                out.indeterminate = true;
                out.status = "unverified";
                out.detail = "condition x must be a constant";
                return out;
            }
            ode::PreparedReal xp(x0);
            bool finite = false;
            xv = xp.ok() ? xp.eval(&finite) : 0.0;
            if (!finite) {
                out.ok = false;
                out.indeterminate = true;
                out.status = "unverified";
                out.detail = "condition x is not finite";
                return out;
            }
        }
        ode::Ex residual = ode::Add(
            ode::substitute(solution, x, x0), ode::Mul(ode::Num(-1), y0));
        std::vector<std::string> syms;
        ode::collectSymbols(residual, syms);
        ode::PreparedReal prep(residual);
        if (!prep.ok()) {
            out.ok = false;
            out.indeterminate = true;
            out.status = "unverified";
            out.detail = "condition residual could not be evaluated";
            return out;
        }
        auto evaluate = [&](const std::vector<double>& vals, double* value) -> bool {
            setFixedSymbols(prep, syms, x, y, xv, unknowns, vals);
            bool finite = false;
            *value = prep.eval(&finite);
            return finite;
        };
        std::vector<double> zero(std::max(1, unknownCount), 0.0);
        double r0 = 0.0;
        if (!evaluate(zero, &r0)) {
            out.ok = false;
            out.status = "failed";
            out.detail = "candidate is not finite at a condition point";
            return out;
        }
        double sum = 0.0;
        for (int c = 0; c < unknownCount; ++c) {
            std::vector<double> basis(std::max(1, unknownCount), 0.0);
            if (unknownCount > 0) basis[c] = 1.0;
            double r1 = 0.0;
            if (!evaluate(basis, &r1)) {
                out.ok = false;
                out.status = "failed";
                out.detail = "candidate is not finite at a condition point";
                return out;
            }
            const double coeff = r1 - r0;
            matrix[row][c] = coeff;
            sum += coeff;
        }
        std::vector<double> ones(std::max(1, unknownCount), unknownCount > 0 ? 1.0 : 0.0);
        double actual = 0.0;
        if (unknownCount > 0 && evaluate(ones, &actual)) {
            if (std::fabs(actual - (r0 + sum)) > 1e-6 * (1.0 + std::fabs(actual))) {
                out.ok = false;
                out.indeterminate = true;
                out.status = "unverified";
                out.detail = "condition is nonlinear in the arbitrary constants";
                return out;
            }
        }
        matrix[row][unknownCount] = -r0;
    }

    // Gaussian elimination over the arbitrary constants.
    int pivotRow = 0;
    for (int col = 0; col < unknownCount && pivotRow < eqCount; ++col) {
        int best = pivotRow;
        for (int r = pivotRow + 1; r < eqCount; ++r) {
            if (std::fabs(matrix[r][col]) > std::fabs(matrix[best][col])) best = r;
        }
        if (std::fabs(matrix[best][col]) < 1e-12) continue;
        std::swap(matrix[pivotRow], matrix[best]);
        const double pivot = matrix[pivotRow][col];
        for (int c = col; c <= unknownCount; ++c) matrix[pivotRow][c] /= pivot;
        for (int r = 0; r < eqCount; ++r) {
            if (r == pivotRow) continue;
            const double factor = matrix[r][col];
            if (std::fabs(factor) < 1e-14) continue;
            for (int c = col; c <= unknownCount; ++c)
                matrix[r][c] -= factor * matrix[pivotRow][c];
        }
        ++pivotRow;
    }
    std::vector<double> solutionValues(std::max(1, unknownCount), 0.0);
    for (int r = 0; r < eqCount; ++r) {
        bool allZero = true;
        int pivotCol = -1;
        for (int c = 0; c < unknownCount; ++c) {
            if (std::fabs(matrix[r][c]) > 1e-9) {
                allZero = false;
                pivotCol = c;
                break;
            }
        }
        if (allZero) {
            if (std::fabs(matrix[r][unknownCount]) > 1e-7) {
                out.ok = false;
                out.status = "failed";
                out.detail = "conditions are inconsistent with the candidate family";
                return out;
            }
            continue;
        }
        if (pivotCol >= 0) solutionValues[pivotCol] = matrix[r][unknownCount];
    }
    out.ok = true;
    out.status = "passed";
    out.detail = "conditions are satisfiable by the candidate";
    return out;
}

OdeCheckOutcome checkOdeDomainRange(const ode::Ex& solution, const std::string& x,
                    const std::string& y, const DomainRange& range) {
    OdeCheckOutcome out;
    if (!range.present) {
        out.detail = "not provided";
        return out;
    }
    out.checked = true;
    if (!range.valid) {
        out.ok = false;
        out.status = "failed";
        out.detail = "invalid domain bounds";
        return out;
    }
    std::vector<std::string> syms;
    ode::collectSymbols(solution, syms);
    std::map<std::string, double> fixed;
    double seed = 1.29;
    for (const auto& sym : syms) {
        if (sym == x) continue;
        if (sym == y) {
            fixed[sym] = 0.0;
            continue;
        }
        if (!fixed.count(sym)) {
            fixed[sym] = seed;
            seed += 0.63;
        }
    }
    try {
        ode::DomainIssue issue;
        const bool bad = ode::checkDomain(solution, x, fixed, range.lo, range.hi,
                                          &issue, 401);
        if (bad) {
            char buf[128];
            std::snprintf(buf, sizeof(buf), "domain violation (%s) at x = %.6g",
                          issue.code.c_str(), issue.point);
            out.ok = false;
            out.status = "failed";
            out.detail = buf;
            return out;
        }
    } catch (const std::exception& e) {
        out.ok = false;
        out.indeterminate = true;
        out.status = "unverified";
        out.detail = e.what();
        return out;
    }
    out.ok = true;
    out.status = "passed";
    out.detail = "candidate is finite across the requested domain";
    return out;
}

} // namespace assistant_detail
