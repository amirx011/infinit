// infinit — exact polynomial algebra: expand, factor, partial fractions.
// SPDX-License-Identifier: Apache-2.0
#include "kernel/plugins.hpp"

#include "kernel/internal.hpp"
#include "kernel/plugin_util.hpp"

#include "calc_kernel/core/plugin.hpp"

#include "foundation/numeric/numeric.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <map>
#include <set>
#include <stdexcept>

namespace calc_kernel {
namespace {

using detail::Ex;
using ode::Add;
using ode::Mul;
using ode::Num;
using ode::Pow;
using ode::Poly;
using ode::Rational;
using ode::Sqrt;
using ode::evalReal;
using ode::parseExpr;
using ode::simplify;
using ode::simplifyStrong;

bool samePoly(const Poly& a, const Poly& b) {
    if (a.c.size() != b.c.size()) return false;
    for (size_t i = 0; i < a.c.size(); ++i)
        if (!(a.c[i] == b.c[i])) return false;
    return true;
}

Ex product(const std::vector<Ex>& factors) {
    if (factors.empty()) return ode::Num(1);
    return ode::Mul(factors);
}

Ex polyToExprScaled(const Poly& p, const std::string& x, const Rational& scale) {
    Poly q = p;
    for (auto& c : q.c) c = c * scale;
    return ode::polyToExpr(q, x);
}

// Factor expression using the exact univariate factorizer and, when that
// fails, common-monomial and difference-of-squares identities.
Ex factorExact(const Ex& expr, const std::string& var) {
    Ex expanded = ode::expand(expr);
    Poly p;
    if (ode::toPoly(expanded, var, p) && p.deg() >= 1) {
        std::vector<ode::Factor> factors;
        if (ode::factorPolynomial(p, factors)) {
            Rational lead = p.lead();
            std::vector<Ex> parts;
            if (!(lead == Rational(1))) parts.push_back(ode::Num(lead));
            for (const auto& f : factors) {
                Ex fe = ode::polyToExpr(f.p, var);
                if (f.mult > 1) fe = ode::Pow(fe, ode::Num(f.mult));
                parts.push_back(fe);
            }
            Ex result = product(parts);
            if (result) return result;
        }
    }

    // Common monomial across additive terms.
    if (expanded->isAdd()) {
        std::vector<Ex> terms = expanded->args;
        std::map<std::string, int> minPowers;
        bool first = true;
        for (const auto& term : terms) {
            std::map<std::string, int> powers;
            std::vector<Ex> fs = term->isMul() ? term->args : std::vector<Ex>{term};
            for (const auto& f : fs) {
                if (f->isSym()) ++powers[f->name];
                else if (f->isPow() && f->args[0]->isSym() && f->args[1]->isNum() &&
                         f->args[1]->num.isInt() && f->args[1]->num.n > 0)
                    powers[f->args[0]->name] += int(f->args[1]->num.n);
            }
            if (first) {
                minPowers = powers;
                first = false;
            } else {
                for (auto it = minPowers.begin(); it != minPowers.end();) {
                    auto found = powers.find(it->first);
                    if (found == powers.end()) it = minPowers.erase(it);
                    else {
                        it->second = std::min(it->second, found->second);
                        ++it;
                    }
                }
            }
        }
        std::vector<Ex> common;
        for (const auto& [name, power] : minPowers) {
            if (power <= 0) continue;
            Ex base = ode::Sym(name);
            common.push_back(power == 1 ? base : ode::Pow(base, ode::Num(power)));
        }
        if (!common.empty()) {
            std::vector<Ex> rest;
            for (const auto& term : terms) {
                Ex t = term;
                for (const auto& c : common) {
                    Ex base = c;
                    int power = 1;
                    if (c->isPow()) {
                        base = c->args[0];
                        power = int(c->args[1]->num.n);
                    }
                    // Divide once by base^power instead of simplifying power
                    // times: a large common power must stay O(1), not O(power).
                    Ex q = ode::simplify(ode::Mul(t, ode::Pow(base, ode::Num(-power))));
                    if (q) t = q;
                }
                rest.push_back(t);
            }
            Ex inner = ode::Add(rest);
            Ex innerFact = factorExact(inner, var);
            if (innerFact) return ode::Mul({product(common), innerFact});
            return ode::Mul({product(common), inner});
        }
    }

    // Difference of squares: A^2 - B^2.
    if (expanded->isAdd() && expanded->args.size() == 2) {
        // A numeric coefficient only belongs in a difference of squares when
        // it is an exact rational square.  Dropping it (as the old code did)
        // turned 4x^2 - 9y^2 into (x+y)(x-y); refusing it keeps 2x^2 - 5y^2
        // intact instead of inventing a factorisation.
        const auto exactRatSqrt = [](const Rational& r, Rational* root) -> bool {
            if (r.n <= 0 || r.d <= 0) return false;
            const auto isqrt = [](long long v) -> long long {
                if (v <= 0) return -1;
                long long s = static_cast<long long>(
                    std::llround(std::sqrt(static_cast<double>(v))));
                // Divide instead of multiplying so a value near LLONG_MAX
                // cannot overflow the comparison itself.
                while (s > 0 && s > v / s) --s;
                while (s + 1 <= v / (s + 1)) ++s;
                return (s <= v / s && s * s == v) ? s : -1;
            };
            const long long sn = isqrt(r.n);
            const long long sd = isqrt(r.d);
            if (sn <= 0 || sd <= 0) return false;
            *root = Rational(sn, sd);
            return true;
        };
        Ex a, b;
        for (const auto& term : expanded->args) {
            std::vector<Ex> fs = term->isMul() ? term->args : std::vector<Ex>{term};
            Rational sign(1);
            if (!fs.empty() && fs[0]->isNum()) {
                sign = fs[0]->num;
                fs.erase(fs.begin());
            }
            if (sign.isZero()) continue;
            if (fs.size() == 1 && fs[0]->isPow() && fs[0]->args[1]->isNum() &&
                fs[0]->args[1]->num.n == 2 && fs[0]->args[1]->num.d == 1) {
                Rational rSqrt;
                if (!exactRatSqrt(sign.abs(), &rSqrt)) continue;
                Ex base = rSqrt.isOne()
                              ? fs[0]->args[0]
                              : ode::Mul(ode::Num(rSqrt), fs[0]->args[0]);
                if (sign.n > 0) a = base;
                else b = base;
            }
        }
        if (a && b) {
            return ode::Mul({ode::Add(a, b), ode::Add(a, ode::Mul(ode::Num(-1), b))});
        }
    }
    return expanded;
}

// ---------------------------------------------------------- partial fractions
struct DecompTerm {
    Poly numerator; // over Q
    Poly base;      // linear or quadratic factor
    int power{1};
};

bool solveLinear(std::vector<std::vector<Rational>> A, std::vector<Rational> b,
                 std::vector<Rational>* x) {
    const int n = int(b.size());
    if (n == 0) return true;
    const int m = int(A[0].size());
    int row = 0;
    for (int col = 0; col < m && row < n; ++col) {
        int piv = -1;
        for (int i = row; i < n; ++i)
            if (!A[i][col].isZero()) { piv = i; break; }
        if (piv < 0) continue;
        std::swap(A[piv], A[row]);
        std::swap(b[piv], b[row]);
        const Rational pv = A[row][col];
        for (int j = col; j < m; ++j) A[row][j] = A[row][j] / pv;
        b[row] = b[row] / pv;
        for (int i = 0; i < n; ++i) {
            if (i == row || A[i][col].isZero()) continue;
            const Rational f = A[i][col];
            for (int j = col; j < m; ++j) A[i][j] = A[i][j] - f * A[row][j];
            b[i] = b[i] - f * b[row];
        }
        ++row;
    }
    for (int i = 0; i < n; ++i) {
        bool allZero = true;
        for (int j = 0; j < m; ++j)
            if (!A[i][j].isZero()) { allZero = false; break; }
        if (allZero && !b[i].isZero()) return false;
    }
    x->assign(m, Rational(0));
    for (int i = int(std::min(n, m)) - 1; i >= 0; --i) {
        int piv = -1;
        for (int j = 0; j < m; ++j)
            if (!A[i][j].isZero()) { piv = j; break; }
        if (piv < 0) continue;
        Rational v = b[i];
        for (int j = piv + 1; j < m; ++j) v = v - A[i][j] * (*x)[j];
        (*x)[piv] = v;
    }
    return true;
}

Ex partialFractions(const Ex& expr, const std::string& var) {
    Ex together = ode::together(expr);
    Poly num, den;
    // split numerator / denominator
    std::vector<Ex> nums, dens;
    std::function<void(const Ex&, bool)> walk = [&](const Ex& e, bool inDen) {
        if (!e) return;
        if (e->isMul()) {
            for (const auto& a : e->args) walk(a, inDen);
        } else if (e->isPow() && e->args.size() == 2 && e->args[1]->isNum() &&
                   e->args[1]->num.d == 1 && e->args[1]->num.n < 0) {
            const Rational ex = e->args[1]->num;
            if (ex.n == -1) {
                walk(e->args[0], !inDen);
            } else {
                // base^(-k) contributes base^k to the other side.
                Ex powered =
                    ode::Pow(e->args[0], ode::Num(Rational(-ex.n, ex.d)));
                (inDen ? nums : dens).push_back(powered);
            }
        } else {
            (inDen ? dens : nums).push_back(e);
        }
    };
    walk(together, false);
    if (dens.empty()) return together;
    Ex N = nums.empty() ? ode::Num(1) : ode::Mul(nums);
    Ex D = dens.size() == 1 ? dens[0] : ode::Mul(dens);
    if (!ode::toPoly(ode::expand(N), var, num) ||
        !ode::toPoly(ode::expand(D), var, den) || den.deg() < 1)
        return together;
    if (num.deg() >= den.deg()) {
        Poly q, r;
        ode::polyDivMod(num, den, q, r);
        num = r;
        Ex polyPart = ode::polyToExpr(q, var);
        Ex rest = partialFractions(ode::Mul({ode::polyToExpr(num, var),
                                             ode::Pow(ode::polyToExpr(den, var), ode::Num(-1))}),
                                   var);
        return ode::Add(polyPart, rest);
    }

    std::vector<ode::Factor> factors;
    if (!ode::factorPolynomial(den, factors)) return together;

    std::vector<DecompTerm> terms;
    for (const auto& f : factors) {
        if (f.p.deg() == 1) {
            for (int k = 1; k <= f.mult; ++k)
                terms.push_back({Poly{}, f.p, k});
        } else if (f.p.deg() == 2) {
            for (int k = 1; k <= f.mult; ++k)
                terms.push_back({Poly{}, f.p, k});
        } else {
            return together; // irreducible higher degree: keep the compact form
        }
    }
    if (terms.empty()) return together;

    // Unknown numerators: constant for linear base, linear for quadratic.
    std::vector<int> offset;
    int unknowns = 0;
    for (const auto& t : terms) {
        offset.push_back(unknowns);
        unknowns += t.base.deg() == 1 ? 1 : 2;
    }
    const int rows = den.deg();
    std::vector<std::vector<Rational>> A(rows, std::vector<Rational>(unknowns, Rational(0)));
    std::vector<Rational> b(rows, Rational(0));
    for (int i = 0; i <= num.deg(); ++i) b[i] = num.c[i];

    for (size_t ti = 0; ti < terms.size(); ++ti) {
        Poly basisNum;
        // Linear factor: a constant numerator.  Quadratic factor: A + B*x.
        basisNum.c = {Rational(1)};
        // term = basisNum / base^power; multiply by den / base^power.
        Poly divisor = ode::polyPow(terms[ti].base, terms[ti].power);
        Poly quotient;
        Poly rem;
        ode::polyDivMod(den, divisor, quotient, rem);
        if (!rem.isZero()) return together;
        Poly contribution = ode::polyMul(basisNum, quotient);
        for (int c = 0; c <= contribution.deg() && c < rows; ++c)
            A[c][offset[ti]] = contribution.c[c];
        if (terms[ti].base.deg() == 2) {
            Poly contribution2 = ode::polyMul(Poly{{Rational(0), Rational(1)}},
                                              quotient);
            for (int c = 0; c <= contribution2.deg() && c < rows; ++c)
                A[c][offset[ti] + 1] = contribution2.c[c];
        }
    }

    std::vector<Rational> solution;
    if (!solveLinear(A, b, &solution)) return together;

    std::vector<Ex> result;
    for (size_t ti = 0; ti < terms.size(); ++ti) {
        Poly n;
        if (terms[ti].base.deg() == 1) {
            n.c = {solution[offset[ti]]};
        } else {
            n.c = {solution[offset[ti]], solution[offset[ti] + 1]};
        }
        if (n.isZero()) continue;
        Ex numerator = ode::polyToExpr(n, var);
        Ex base = ode::polyToExpr(terms[ti].base, var);
        Ex denominator = terms[ti].power == 1 ? base : ode::Pow(base, ode::Num(terms[ti].power));
        result.push_back(ode::Mul({numerator, ode::Pow(denominator, ode::Num(-1))}));
    }
    return result.empty() ? ode::Num(0) : ode::Add(result);
}

// ------------------------------------------------------- quaternion algebra
struct QEx {
    Ex w, x, y, z;
};

std::vector<Ex> quatComponents(const std::string& raw) {
    std::string body = raw;
    auto trimLocal = [](std::string& t) {
        const auto a = t.find_first_not_of(" \t\r\n");
        if (a == std::string::npos) { t.clear(); return; }
        const auto b = t.find_last_not_of(" \t\r\n");
        t = t.substr(a, b - a + 1);
    };
    trimLocal(body);
    if (body.size() >= 2 && body.front() == '[' && body.back() == ']')
        body = body.substr(1, body.size() - 2);
    std::vector<Ex> out;
    std::string cur;
    for (char c : body) {
        if (c == ',' || c == ';' || c == ' ' || c == '\t' || c == '\n') {
            trimLocal(cur);
            if (!cur.empty()) {
                Ex e = simplify(parseExpr(cur));
                if (!e) throw std::string("bad_quaternion_component");
                out.push_back(simplifyStrong(e));
                cur.clear();
            }
        } else {
            cur.push_back(c);
        }
    }
    trimLocal(cur);
    if (!cur.empty()) {
        Ex e = simplify(parseExpr(cur));
        if (!e) throw std::string("bad_quaternion_component");
        out.push_back(simplifyStrong(e));
    }
    if (out.size() != 4) throw std::string("bad_quaternion_size");
    return out;
}

QEx toQuat(const std::vector<Ex>& v) {
    return {v[0], v[1], v[2], v[3]};
}

QEx qMulEx(const QEx& a, const QEx& b) {
    auto S = [](const Ex& e) { return simplifyStrong(e); };
    const Ex w = S(Add({Mul(a.w, b.w), Mul(Num(-1), Mul(a.x, b.x)),
                        Mul(Num(-1), Mul(a.y, b.y)),
                        Mul(Num(-1), Mul(a.z, b.z))}));
    const Ex x = S(Add({Mul(a.w, b.x), Mul(a.x, b.w), Mul(a.y, b.z),
                        Mul(Num(-1), Mul(a.z, b.y))}));
    const Ex y = S(Add({Mul(a.w, b.y), Mul(Num(-1), Mul(a.x, b.z)),
                        Mul(a.y, b.w), Mul(a.z, b.x)}));
    const Ex z = S(Add({Mul(a.w, b.z), Mul(a.x, b.y),
                        Mul(Num(-1), Mul(a.y, b.x)), Mul(a.z, b.w)}));
    return {w, x, y, z};
}

QEx qConjEx(const QEx& q) {
    return {q.w, simplifyStrong(Mul(Num(-1), q.x)),
            simplifyStrong(Mul(Num(-1), q.y)),
            simplifyStrong(Mul(Num(-1), q.z))};
}

Ex qNormSqEx(const QEx& q) {
    return simplifyStrong(Add({Mul(q.w, q.w), Mul(q.x, q.x),
                               Mul(q.y, q.y), Mul(q.z, q.z)}));
}

Ex qNormEx(const QEx& q) {
    return simplifyStrong(Sqrt(qNormSqEx(q)));
}

QEx qInvEx(const QEx& q) {
    const Ex n2 = qNormSqEx(q);
    const QEx c = qConjEx(q);
    return {simplifyStrong(Mul(c.w, Pow(n2, Num(-1)))),
            simplifyStrong(Mul(c.x, Pow(n2, Num(-1)))),
            simplifyStrong(Mul(c.y, Pow(n2, Num(-1)))),
            simplifyStrong(Mul(c.z, Pow(n2, Num(-1))))};
}

std::string qText(const QEx& q) {
    return "[" + detail::plain(q.w) + ", " + detail::plain(q.x) + ", " +
           detail::plain(q.y) + ", " + detail::plain(q.z) + "]";
}

bool qEqual(const QEx& a, const QEx& b) {
    auto zero = [](const Ex& e) { return simplifyStrong(e)->isZero(); };
    return zero(Add(a.w, Mul(Num(-1), b.w))) &&
           zero(Add(a.x, Mul(Num(-1), b.x))) &&
           zero(Add(a.y, Mul(Num(-1), b.y))) &&
           zero(Add(a.z, Mul(Num(-1), b.z)));
}

SolveOutcome quaternionAction(const SolveRequest& req, const std::string& action,
                              const detail::ParsedInput& p) {
    SolveOutcome out;
    out.handled = true;
    out.closed_form = false;
    out.numeric_only = false;
    out.result_ir = req.input_ir;
    if (p.call_args.empty()) {
        out.diagnostic_code = "quat.bad_arguments";
        return out;
    }
    try {
        auto getQuat = [&](size_t index) {
            return toQuat(quatComponents(p.call_args[index]));
        };
        if (action == "qmul") {
            if (p.call_args.size() != 2) {
                out.diagnostic_code = "quat.bad_arguments";
                return out;
            }
            const QEx a = getQuat(0);
            const QEx b = getQuat(1);
            const QEx prod = qMulEx(a, b);
            const Ex lhsNorm = qNormEx(prod);
            const Ex rhsNorm = simplifyStrong(Mul(qNormEx(a), qNormEx(b)));
            // Independent norm-multiplicativity verification.
            const Ex diff = simplifyStrong(Add(lhsNorm, Mul(Num(-1), rhsNorm)));
            bool ok = false;
            const double diffVal = evalReal(diff, {}, &ok);
            if (!ok || std::fabs(diffVal) > 1e-9) {
                out.diagnostic_code = "quat.norm_identity_failed";
                return out;
            }
            out.closed_form = true;
            out.result_expr = qText(prod);
            out.result_latex = qText(prod);
            detail::addStep(out, "Quaternion product", qText(prod),
                            "quat.qmul", "|q_1 q_2| = |q_1| |q_2|");
            return out;
        }
        if (action == "qconj") {
            if (p.call_args.size() != 1) {
                out.diagnostic_code = "quat.bad_arguments";
                return out;
            }
            const QEx q = getQuat(0);
            const QEx c = qConjEx(q);
            const QEx back = qConjEx(c);
            if (!qEqual(back, q)) {
                out.diagnostic_code = "quat.conjugation_involution_failed";
                return out;
            }
            out.closed_form = true;
            out.result_expr = qText(c);
            out.result_latex = qText(c);
            detail::addStep(out, "Quaternion conjugate", qText(c),
                            "quat.qconj", "conj(conj(q)) = q");
            return out;
        }
        if (action == "qnorm") {
            if (p.call_args.size() != 1) {
                out.diagnostic_code = "quat.bad_arguments";
                return out;
            }
            const QEx q = getQuat(0);
            const Ex norm = qNormEx(q);
            out.closed_form = true;
            out.result_expr = detail::plain(norm);
            out.result_latex = detail::latex(norm);
            out.result_ir = *detail::irFromExpr(norm);
            detail::addStep(out, "Quaternion norm", detail::plain(norm),
                            "quat.qnorm", "|q|^2 = q conj(q)");
            return out;
        }
        if (action == "qinv") {
            if (p.call_args.size() != 1) {
                out.diagnostic_code = "quat.bad_arguments";
                return out;
            }
            const QEx q = getQuat(0);
            const Ex n2 = qNormSqEx(q);
            if (simplifyStrong(n2)->isZero()) {
                out.diagnostic_code = "quat.zero_quaternion";
                return out;
            }
            const QEx inv = qInvEx(q);
            const QEx identity = qMulEx(q, inv);
            const QEx expected{Num(1), Num(0), Num(0), Num(0)};
            if (!qEqual(identity, expected)) {
                out.diagnostic_code = "quat.inverse_identity_failed";
                return out;
            }
            out.closed_form = true;
            out.result_expr = qText(inv);
            out.result_latex = qText(inv);
            detail::addStep(out, "Quaternion inverse", qText(inv),
                            "quat.qinv", "q q^{-1} = (1, 0, 0, 0)");
            return out;
        }
    } catch (const std::string& code) {
        out.diagnostic_code = "quat." + code;
        return out;
    } catch (...) {
        out.diagnostic_code = "quat.parse_failed";
        return out;
    }
    out.diagnostic_code = "quat.unknown_action";
    return out;
}

class PolyAlgebraPlugin final : public ISolverPlugin {
public:
    std::string name() const override { return "PolyAlgebraPlugin"; }
    int priority() const override { return 50; }

    bool can_handle(const SolveRequest& req) const override {
        const std::string& a = req.requested_action;
        return a == "expand" || a == "factor" || a == "partial_fractions" ||
               a == "simplify" || a == "conj" || a == "re" || a == "im" ||
               a == "arg" || a == "qmul" || a == "qconj" ||
               a == "qnorm" || a == "qinv";
    }

    SolveOutcome execute(const SolveRequest& req) const override {
        detail::ParsedInput p = detail::parseInput(req.expression, req.variable);
        if (!p.ok) return {};
        const std::string action = req.requested_action;
        if (action == "qmul" || action == "qconj" || action == "qnorm" ||
            action == "qinv")
            return quaternionAction(req, action, p);

        if (p.is_call && (p.call == "apart" || p.call == "partial_fractions")) {
            if (p.call_args.empty()) return {};
            auto sub = detail::parseInput(p.call_args[0], req.variable);
            if (!sub.ok) return {};
            Ex r = partialFractions(sub.expr, req.variable);
            auto out = detail::outcomeFor(req, r);
            detail::addStep(out, "Partial fraction decomposition", detail::latex(r),
                            "poly.partial_fractions");
            return out;
        }

        Ex input = p.expr;
        if (p.is_call && !p.call_args.empty()) {
            auto sub = detail::parseInput(p.call_args[0], req.variable);
            if (!sub.ok) return {};
            input = sub.expr;
        }

        if ((action == "conj" || action == "re" || action == "im" ||
             action == "arg") &&
            !(input && input->isFunc(action))) {
            input = ode::Fn(action, {input});
        }
        if (action == "factor") {
            Ex result = factorExact(input, req.variable);
            auto out = detail::outcomeFor(req, result);
            detail::addStep(out, "Factor exactly", detail::latex(result), "poly.factor");
            out.next_actions = {"expand", "solve", "differentiate", "integrate"};
            return out;
        }
        if (action == "partial_fractions") {
            Ex result = partialFractions(input, req.variable);
            auto out = detail::outcomeFor(req, result);
            detail::addStep(out, "Partial fraction decomposition", detail::latex(result),
                            "poly.partial_fractions");
            return out;
        }
        if (action == "expand") {
            Ex result = detail::simplifyExact(ode::expand(input));
            auto out = detail::outcomeFor(req, result);
            detail::addStep(out, "Expand exactly", detail::latex(result), "poly.expand");
            out.next_actions = {"factor", "solve", "differentiate", "integrate"};
            return out;
        }

        // Simplify: keep the shortest exact shape of expanded, factored and
        // canonical forms.  The explicit simplify action opts into logarithm
        // expansion, which is not a global identity on negative arguments.
        Ex expanded = detail::simplifyExact(ode::expand(input));
        Ex canonical = detail::simplifyExact(input);
        Ex logs = detail::simplifyExact(ode::expandLogIdentities(input));
        Ex best = canonical;
        for (const Ex& cand : {expanded, logs}) {
            if (cand && (!best || detail::plain(cand).size() < detail::plain(best).size()))
                best = cand;
        }
        auto out = detail::outcomeFor(req, best);
        out.next_actions = {"factor", "expand", "differentiate", "integrate", "solve"};
        return out;
    }
};

} // namespace

std::unique_ptr<ISolverPlugin> makePolyAlgebraPlugin() {
    return std::make_unique<PolyAlgebraPlugin>();
}

namespace detail {

Ex decomposePartialFractions(const Ex& expr, const std::string& var) {
    return partialFractions(expr, var);
}

} // namespace detail

} // namespace calc_kernel
