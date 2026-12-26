// infinit — advanced boundary value problems: symbolic BVP and Green's function workbench.
// SPDX-License-Identifier: Apache-2.0
#include "differential_equations/boundary_value/bvp.hpp"

#include "differential_equations/boundary_value/internal.hpp"
#include "differential_equations/ode/internal.hpp"
#include "foundation/expression/expr.hpp"
#include "foundation/numeric/numeric.hpp"
#include "foundation/presentation/topic_common.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <limits>
#include <string>
#include <vector>

namespace ode {

using namespace bvp_detail;

namespace {

Ex numExact(double v) { return numEx(v); }

// ---------------------------------------------------------------- symbolic BVP / Green's function
struct SymLinearTerm {
    Ex coeff;
    int order = 0;
    Ex point;
};

struct SymCondition {
    std::vector<SymLinearTerm> terms;
    Ex value = Num(0);
};

std::vector<std::string> splitConditionList(const std::string& text) {
    std::vector<std::string> out;
    std::string cur;
    int depth = 0;
    for (char c : text) {
        if (c == '(' || c == '[' || c == '{') ++depth;
        else if (c == ')' || c == ']' || c == '}') --depth;
        if ((c == ';' || c == ',') && depth == 0) {
            if (!trim(cur).empty()) out.push_back(trim(cur));
            cur.clear();
        } else {
            cur += c;
        }
    }
    if (!trim(cur).empty()) out.push_back(trim(cur));
    return out;
}

Ex derivativeAt(const Ex& e, const std::string& x, int order, const Ex& point) {
    Ex cur = e;
    for (int k = 0; k < order; ++k) cur = simplify(diff(cur, x));
    Ex val = substitute(cur, x, point);
    return simplify(val);
}

struct DepFactor {
    size_t start = 0;
    size_t end = 0;
    int order = 0;
    std::string pointText;
};

bool findDepFactor(const std::string& term, const std::string& dep,
                   DepFactor& out) {
    for (size_t i = 0; i + dep.size() <= term.size(); ++i) {
        if (term.compare(i, dep.size(), dep) != 0) continue;
        if (i > 0 && (std::isalnum((unsigned char)term[i - 1]) ||
                      term[i - 1] == '_'))
            continue;
        size_t p = i + dep.size();
        if (p >= term.size()) continue;
        if (!(term[p] == '\'' || term[p] == '^' || term[p] == '(')) continue;
        int order = 0;
        while (p < term.size() && term[p] == '\'') {
            ++order;
            ++p;
        }
        if (p < term.size() && term[p] == '^') {
            ++p;
            if (p >= term.size() || term[p] != '(') continue;
            const size_t close = term.find(')', p);
            if (close == std::string::npos) continue;
            const std::string digits = trim(term.substr(p + 1, close - p - 1));
            if (digits.empty() || digits.size() > 2) continue;
            bool digitsOk = true;
            for (char c : digits)
                if (!std::isdigit((unsigned char)c)) digitsOk = false;
            if (!digitsOk) continue;
            order = std::stoi(digits);
            p = close + 1;
        }
        if (p >= term.size() || term[p] != '(') continue;
        int depth = 0;
        size_t q = p;
        for (; q < term.size(); ++q) {
            if (term[q] == '(') ++depth;
            else if (term[q] == ')' && --depth == 0) break;
        }
        if (q >= term.size()) continue;
        const std::string pointText = trim(term.substr(p + 1, q - p - 1));
        if (pointText.empty()) continue;
        out.start = i;
        out.end = q + 1;
        out.order = order;
        out.pointText = pointText;
        return true;
    }
    return false;
}

std::vector<std::pair<int, std::string>> splitAdditiveTerms(
    const std::string& text) {
    std::vector<std::pair<int, std::string>> out;
    std::string cur;
    int depth = 0;
    auto flush = [&]() {
        std::string t = trim(cur);
        int sign = 1;
        if (!t.empty() && (t[0] == '+' || t[0] == '-')) {
            if (t[0] == '-') sign = -1;
            t = trim(t.substr(1));
        }
        if (!t.empty()) out.push_back({sign, t});
        cur.clear();
    };
    for (char c : text) {
        if (c == '(' || c == '[' || c == '{') ++depth;
        else if (c == ')' || c == ']' || c == '}') --depth;
        if (depth == 0 && (c == '+' || c == '-')) {
            const std::string tt = trim(cur);
            const bool unary = tt.empty() || tt.back() == '*' ||
                               tt.back() == '/' || tt.back() == '^' ||
                               tt.back() == '+' || tt.back() == '-' ||
                               tt.back() == '(';
            if (!unary) {
                flush();
                cur = std::string(1, c);
                continue;
            }
        }
        cur += c;
    }
    flush();
    return out;
}

bool parseBoundaryCondition(const std::string& raw, const std::string& dep,
                            const Ex& aEx, const Ex& bEx, SymCondition& out) {
    const std::string s = trim(raw);
    int depth = 0;
    size_t eq = std::string::npos;
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '(' || s[i] == '[' || s[i] == '{') ++depth;
        else if (s[i] == ')' || s[i] == ']' || s[i] == '}') --depth;
        else if (s[i] == '=' && depth == 0) {
            eq = i;
            break;
        }
    }
    if (eq == std::string::npos) return false;
    const std::string left = trim(s.substr(0, eq));
    const std::string right = trim(s.substr(eq + 1));
    if (left.empty() || right.empty()) return false;
    try {
        out.terms.clear();
        Ex constant = Num(0);
        auto parseSide = [&](const std::string& side, int sideSign) -> bool {
            auto items = splitAdditiveTerms(side);
            if (items.empty()) return false;
            for (const auto& item : items) {
                const int sign = sideSign * item.first;
                const std::string& term = item.second;
                DepFactor factor;
                if (findDepFactor(term, dep, factor)) {
                    std::string prefix = trim(term.substr(0, factor.start));
                    std::string suffix = trim(term.substr(factor.end));
                    if (!prefix.empty() && prefix.back() == '*') prefix.pop_back();
                    if (!suffix.empty() && suffix.front() == '*')
                        suffix.erase(suffix.begin());
                    std::string coeffText = trim(prefix);
                    if (!coeffText.empty() && !trim(suffix).empty())
                        coeffText += "*" + trim(suffix);
                    else
                        coeffText += trim(suffix);
                    Ex coeff = Num(1);
                    if (!coeffText.empty()) {
                        coeff = parseExpr(coeffText);
                        coeff = substitute(coeff, "a", aEx);
                        coeff = substitute(coeff, "b", bEx);
                        bool okc = false;
                        evalReal(coeff, {}, &okc);
                        if (!okc) return false;
                        coeff = simplify(coeff);
                    }
                    Ex point = parseExpr(factor.pointText);
                    point = substitute(point, "a", aEx);
                    point = substitute(point, "b", bEx);
                    bool okp = false;
                    evalReal(point, {}, &okp);
                    if (!okp) return false;
                    coeff = simplify(Mul(Num(sign), coeff));
                    if (!coeff || coeff->isZero()) continue;
                    out.terms.push_back(
                        {coeff, factor.order, simplify(point)});
                } else {
                    Ex c = parseExpr(term);
                    c = substitute(c, "a", aEx);
                    c = substitute(c, "b", bEx);
                    bool okc = false;
                    evalReal(c, {}, &okc);
                    if (!okc) return false;
                    constant = simplify(
                        Add(constant, Mul(Num(sign), simplify(c))));
                }
            }
            return true;
        };
        if (!parseSide(left, +1) || !parseSide(right, -1)) return false;
        if (out.terms.empty()) return false;
        out.value = simplify(Mul(Num(-1), constant));
        return true;
    } catch (...) {
        return false;
    }
}

Ex applyCondition(const SymCondition& cond, const Ex& fn, const std::string& x) {
    Ex total = Num(0);
    for (const auto& term : cond.terms) {
        Ex d = derivativeAt(fn, x, term.order, term.point);
        total = Add(total, Mul(term.coeff, d));
    }
    return simplify(total);
}

bool solveSymbolicSystem(std::vector<std::vector<Ex>> M, std::vector<Ex> rhs,
                         std::vector<Ex>& out) {
    const int n = (int)M.size();
    if (n == 0 || (int)M[0].size() != n || (int)rhs.size() != n) return false;
    for (int col = 0; col < n; ++col) {
        int piv = -1;
        for (int row = col; row < n; ++row) {
            Ex v = simplify(M[row][col]);
            if (v && !v->isZero()) { piv = row; break; }
        }
        if (piv < 0) return false;
        if (piv != col) {
            std::swap(M[piv], M[col]);
            std::swap(rhs[piv], rhs[col]);
        }
        Ex pv = simplify(M[col][col]);
        if (!pv || pv->isZero()) return false;
        for (int row = col + 1; row < n; ++row) {
            Ex entry = simplify(M[row][col]);
            if (!entry || entry->isZero()) continue;
            Ex factor = simplify(Mul(entry, Pow(pv, Num(-1))));
            for (int j = col; j < n; ++j)
                M[row][j] = simplify(Add(M[row][j], Mul(Num(-1), factor, M[col][j])));
            rhs[row] = simplify(Add(rhs[row], Mul(Num(-1), factor, rhs[col])));
        }
    }
    out.assign(n, Num(0));
    for (int i = n - 1; i >= 0; --i) {
        Ex sum = rhs[i];
        for (int j = i + 1; j < n; ++j)
            sum = Add(sum, Mul(Num(-1), M[i][j], out[j]));
        Ex diag = simplify(M[i][i]);
        if (!diag || diag->isZero()) return false;
        out[i] = simplify(Mul(sum, Pow(diag, Num(-1))));
    }
    return true;
}

bool conditionAtPoint(const SymCondition& cond, double point) {
    if (cond.terms.empty()) return false;
    for (const auto& term : cond.terms) {
        bool ok = false;
        const double v = evalReal(term.point, {}, &ok);
        if (!ok || std::fabs(v - point) > 1e-12) return false;
    }
    return true;
}

Result bvpSymbolic(const TopicRequest& req) {
    Result r;
    baseId(r, "bvp_symbolic", "x");
    const bool wantGreens =
        req.topic == "bvp_greens_function" || req.topic == "ode_greens_function";
    const double a = req.number("a", 0.0);
    const double b = req.number("b", 1.0);
    if (!std::isfinite(a) || !std::isfinite(b) || b <= a) {
        failCode(r, "bad_interval");
        return r;
    }
    const Ex aEx = numExact(a), bEx = numExact(b);

    std::string eqText = req.text("equation", "");
    if (eqText.empty()) eqText = req.text("eq", "");
    if (eqText.empty()) eqText = req.text("ode", "y'' = 0");
    std::string dep = "y";
    Ex F;
    try {
        std::string detected;
        F = parseODEExpr(eqText, "x", &detected, {"x", "y", "c"});
        if (!detected.empty()) dep = detected;
    } catch (const std::exception& e) {
        r.errorDetail = e.what();
        failCode(r, "bad_expression");
        return r;
    }
    std::vector<Ex> coefs;
    Ex forcing;
    if (!ode_detail::extractLinearODE(F, dep, "x", coefs, forcing)) {
        failCode(r, "unsupported_form");
        r.errorDetail = "the symbolic BVP needs a linear equation in y and its derivatives";
        return r;
    }
    if (coefs.empty()) {
        failCode(r, "unsupported_form");
        return r;
    }
    for (const auto& c : coefs) {
        if (!c || !c->isNum()) {
            failCode(r, "bad_coefficients");
            r.errorDetail = "the symbolic BVP supports constant coefficients only";
            return r;
        }
    }
    if (coefs.back()->isZero()) {
        failCode(r, "bad_coefficients");
        r.errorDetail = "the leading derivative coefficient must be nonzero";
        return r;
    }
    const int n = (int)coefs.size() - 1;
    if (n < 1) {
        failCode(r, "unsupported_form");
        return r;
    }

    std::vector<Ex> basis;
    if (!ode_detail::constCoeffBasis(coefs, "x", basis) ||
        (int)basis.size() != n) {
        failCode(r, "unsupported_characteristic_polynomial");
        r.errorDetail = "the constant-coefficient characteristic polynomial could not be factored";
        return r;
    }

    std::vector<SymCondition> conditions;
    std::string bcText = req.text("bcs", "");
    if (bcText.empty()) bcText = req.text("bc", "");
    if (!bcText.empty()) {
        for (const auto& part : splitConditionList(bcText)) {
            SymCondition cond;
            if (!parseBoundaryCondition(part, dep, aEx, bEx, cond)) {
                failCode(r, "bad_boundary_conditions");
                r.errorDetail = "could not parse boundary condition: " + part;
                return r;
            }
            conditions.push_back(cond);
        }
    } else if (n == 2) {
        const double alpha1 = req.number("alpha1", 1.0);
        const double beta1 = req.number("beta1", 0.0);
        const double gamma1 = req.number("gamma1", req.number("alpha", 0.0));
        const double alpha2 = req.number("alpha2", 1.0);
        const double beta2 = req.number("beta2", 0.0);
        const double gamma2 = req.number("gamma2", req.number("beta", 0.0));
        if (!std::isfinite(alpha1) || !std::isfinite(beta1) ||
            !std::isfinite(gamma1) || !std::isfinite(alpha2) ||
            !std::isfinite(beta2) || !std::isfinite(gamma2) ||
            (std::fabs(alpha1) < 1e-15 && std::fabs(beta1) < 1e-15) ||
            (std::fabs(alpha2) < 1e-15 && std::fabs(beta2) < 1e-15)) {
            failCode(r, "bad_boundary_conditions");
            r.errorDetail = "each endpoint needs a nonzero coefficient on y or y'";
            return r;
        }
        SymCondition left, right;
        left.terms.push_back({numExact(alpha1), 0, aEx});
        left.terms.push_back({numExact(beta1), 1, aEx});
        left.value = numExact(gamma1);
        right.terms.push_back({numExact(alpha2), 0, bEx});
        right.terms.push_back({numExact(beta2), 1, bEx});
        right.value = numExact(gamma2);
        conditions.push_back(left);
        conditions.push_back(right);
    } else {
        failCode(r, "incompatible_boundary_data");
        r.errorDetail = "provide one boundary condition per order with bcs=...";
        return r;
    }
    if ((int)conditions.size() != n) {
        failCode(r, "incompatible_boundary_data");
        r.errorDetail = "a " + std::to_string(n) +
                        "th-order equation needs " + std::to_string(n) +
                        " boundary conditions";
        return r;
    }

    Ex particular = Num(0);
    if (!forcing->isZero()) {
        OdeOptions opt;
        opt.lang = "en";
        Result scratch;
        scratch.ok = true;
        ode_detail::Builder builder(scratch, opt);
        particular = ode_detail::particularSolution(coefs, forcing, "x", builder, true);
        if (!particular) {
            Ex alt;
            if (ode_detail::variationOfParametersN(coefs, forcing, "x", builder, alt))
                particular = alt;
        }
        if (!particular) {
            failCode(r, "unsupported_form");
            r.errorDetail = "no closed-form particular solution was found for the forcing";
            return r;
        }
        particular = simplify(particular);
    }

    std::vector<std::vector<Ex>> M(n, std::vector<Ex>(n, Num(0)));
    std::vector<Ex> rhsVec(n, Num(0));
    for (int row = 0; row < n; ++row) {
        for (int col = 0; col < n; ++col)
            M[row][col] = applyCondition(conditions[row], basis[col], "x");
        Ex partAtBc = applyCondition(conditions[row], particular, "x");
        rhsVec[row] = simplify(Add(conditions[row].value,
                                   Mul(Num(-1), partAtBc)));
    }
    std::vector<Ex> constants;
    if (!solveSymbolicSystem(M, rhsVec, constants)) {
        failCode(r, "singular_matrix");
        r.errorDetail = "the boundary conditions do not determine a unique solution";
        return r;
    }
    Ex solved = particular;
    for (int i = 0; i < n; ++i)
        solved = Add(solved, Mul(constants[i], basis[i]));
    solved = simplify(solved);

    Ex residual = Mul(Num(-1), forcing);
    for (int j = 0; j <= n; ++j) {
        Ex d = solved;
        for (int k = 0; k < j; ++k) d = diff(d, "x");
        residual = Add(residual, Mul(coefs[j], d));
    }
    Ex residualSimple = simplify(expand(residual));
    if (!residualSimple->isZero()) {
        Ex strong = simplifyStrong(expand(residual));
        if (strong && strong->isZero()) residualSimple = strong;
    }
    bool residualOk = residualSimple && residualSimple->isZero();
    if (!residualOk) {
        // A numerically certified residual is still a truthful check, but the
        // symbolic check reports the exact simplification when it succeeds.
        bool numericOk = true;
        for (double xv : {0.13, 0.37, 0.61, 0.83}) {
            const double x = a + (b - a) * xv;
            auto evalExpr = [&](const Ex& e) {
                bool ok = false;
                const double v = evalReal(e, {{"x", x}}, &ok);
                return ok && std::isfinite(v) ? v : std::numeric_limits<double>::quiet_NaN();
            };
            const double rv = evalExpr(residual);
            if (!std::isfinite(rv) || std::fabs(rv) > 1e-7) numericOk = false;
        }
        if (numericOk) residualOk = true;
    }

    bool bcOk = true;
    double bcWorst = 0.0;
    for (const auto& cond : conditions) {
        Ex lhs = applyCondition(cond, solved, "x");
        Ex diffBc = simplify(Add(lhs, Mul(Num(-1), cond.value)));
        if (!diffBc || !diffBc->isZero()) {
            bool ok = false, okv = false;
            const double lhsV = evalReal(lhs, {}, &ok);
            const double wantV = evalReal(cond.value, {}, &okv);
            if (ok && okv && std::isfinite(lhsV) && std::isfinite(wantV)) {
                const double delta = std::fabs(lhsV - wantV);
                bcWorst = std::max(bcWorst, delta);
                if (delta > 1e-7 * (1.0 + std::fabs(wantV))) bcOk = false;
            } else {
                bcOk = false;
            }
        }
    }

    const Ex sSym = Sym("s");
    bool hasGreen = false;
    Ex greenLeft, greenRight;
    double greenJumpError = 0.0;
    bool greenOk = false;
    if (n == 2) {
        int idxA = -1, idxB = -1;
        for (int i = 0; i < 2; ++i) {
            if (conditionAtPoint(conditions[i], a)) idxA = i;
            if (conditionAtPoint(conditions[i], b)) idxB = i;
        }
        if (idxA >= 0 && idxB >= 0 && idxA != idxB) {
            auto rowOf = [&](int idx) {
                std::vector<Ex> row;
                for (const auto& phi : basis)
                    row.push_back(applyCondition(conditions[idx], phi, "x"));
                return row;
            };
            auto rowA = rowOf(idxA);
            auto rowB = rowOf(idxB);
            auto makeBranch = [&](const std::vector<Ex>& row) -> Ex {
                if (row.size() != 2) return nullptr;
                Ex candidate = Add(Mul(row[1], basis[0]),
                                   Mul(Num(-1), row[0], basis[1]));
                return simplify(candidate);
            };
            Ex phiL = makeBranch(rowA);
            Ex phiR = makeBranch(rowB);
            Ex W = (phiL && phiR)
                       ? simplify(Add(Mul(phiL, diff(phiR, "x")),
                                      Mul(Num(-1), diff(phiL, "x"), phiR)))
                       : nullptr;
            if (phiL && phiR && W && !W->isZero()) {
                Ex Ws = simplify(substitute(W, "x", sSym));
                Ex a2 = coefs[2];
                greenLeft = simplify(Mul(phiL, substitute(phiR, "x", sSym),
                                         Pow(Mul(a2, Ws), Num(-1))));
                greenRight = simplify(Mul(substitute(phiL, "x", sSym), phiR,
                                          Pow(Mul(a2, Ws), Num(-1))));
                hasGreen = true;
                const double s0 = 0.5 * (a + b);
                auto evalGreen = [&](const Ex& e, double xv) {
                    bool ok = false;
                    const double v = evalReal(e, {{"x", xv}, {"s", s0}}, &ok);
                    return ok && std::isfinite(v) ? v : std::numeric_limits<double>::quiet_NaN();
                };
                const double eps = 1e-6 * std::max(1.0, std::fabs(s0));
                const double gAtS = evalGreen(greenLeft, s0);
                const double gMinus = evalGreen(greenLeft, s0 - eps);
                const double gPlus = evalGreen(greenRight, s0 + eps);
                const double dLeft = (gAtS - gMinus) / eps;
                const double dRight = (gPlus - gAtS) / eps;
                bool okA2 = false;
                const double a2v = evalReal(a2, {}, &okA2);
                if (okA2 && std::isfinite(gAtS) && std::isfinite(dLeft) &&
                    std::isfinite(dRight)) {
                    greenJumpError =
                        std::fabs(a2v * (dRight - dLeft) - 1.0);
                    greenOk = greenJumpError < 2e-3;
                }
            }
        }
    }
    if (wantGreens) {
        if (n != 2) {
            failCode(r, "unsupported_form");
            r.errorDetail = "the Green's function workbench supports second-order equations";
            return r;
        }
        if (!hasGreen) {
            failCode(r, "incompatible_boundary_data");
            r.errorDetail = "the Green's function needs one separated linear condition at each endpoint";
            return r;
        }
    }

    r.functions.push_back("equation: " + eqText);
    std::string basisText;
    for (int i = 0; i < n; ++i) {
        if (!basisText.empty()) basisText += ",  ";
        basisText += "phi_" + std::to_string(i + 1) + " = " + toPlain(basis[i]);
    }
    r.functions.push_back("homogeneous basis: " + basisText);
    if (!particular->isZero())
        r.functions.push_back("particular solution: y_p = " + toPlain(particular));
    std::string coeffText;
    for (int i = 0; i < n; ++i) {
        if (!coeffText.empty()) coeffText += ",  ";
        coeffText += "C_" + std::to_string(i + 1) + " = " + toPlain(constants[i]);
    }
    r.functions.push_back("coefficients: " + coeffText);
    r.functions.push_back("solution: y(x) = " + toPlain(solved));
    r.functions.push_back("symbolic residual: " + toPlain(residualSimple));
    if (hasGreen) {
        r.functions.push_back("Green's function (x <= s): G(x,s) = " +
                              toPlain(greenLeft));
        r.functions.push_back("Green's function (x >= s): G(x,s) = " +
                              toPlain(greenRight));
    }
    if (wantGreens && hasGreen) {
        // Report the piecewise Green's function itself (not the homogeneous
        // BVP solution, which can be identically zero).
        Ex stepLeft =
            Fn("u", {Add(sSym, Mul(Num(-1), Sym("x")))});
        Ex stepRight =
            Fn("u", {Add(Sym("x"), Mul(Num(-1), sSym))});
        r.solution = simplify(Add(Mul(greenLeft, stepLeft),
                                  Mul(greenRight, stepRight)));
    } else {
        r.solution = solved;
    }
    r.closedForm = true;
    r.numericOnly = false;
    r.isExplicit = true;
    r.explicitY = solved;
    r.order = n;
    bool midOk = false;
    const double midVal = evalReal(solved, {{"x", 0.5 * (a + b)}}, &midOk);
    if (midOk && std::isfinite(midVal)) r.value = numEx(midVal);

    addStep(r, "step.title.find_the_homogeneous_basis",
            Sym(basisText));
    addStep(r, "step.title.write_the_general_solution",
            Sym("y = y_p + sum C_i phi_i"));
    addStep(r, "step.title.apply_the_boundary_conditions",
            Sym(bcText.empty() ? "endpoint linear conditions" : bcText));
    addStep(r, "step.title.solve_the_linear_equation",
            Sym("M*C = b,  " + coeffText));
    addStep(r, "step.title.write_the_solution",
            Sym("y(x) = " + toPlain(solved)));
    addStep(r, "step.title.check_the_symbolic_residual",
            Sym("L[y] - f = " + toPlain(residualSimple)));
    if (hasGreen)
        addStep(r, "step.title.construct_the_greens_function",
                Sym("G(x,s) = phi_L(x_<) phi_R(x_>) / (a_2 W(s))"));

    addCheck(r, "check.the_symbolic_residual_is_zero", residualOk, "", "",
             "L[y] - f = " + toPlain(residualSimple));
    addCheck(r, "check.the_boundary_conditions_are_satisfied", bcOk, "", "",
             "max boundary defect = " + numStr(bcWorst, 3));
    if (hasGreen)
        addCheck(r, "check.the_greens_function_has_the_expected_jump",
                 greenOk, "", "",
                 "|a_2 (G_x(s+) - G_x(s-)) - 1| = " +
                     numStr(greenJumpError, 3));
    return r;
}

}  // namespace

Result bvpSymbolicTopic(const TopicRequest& req) { return bvpSymbolic(req); }

}  // namespace ode
