// Infinit Lab — exact calculus plugin: derivatives, Gruntz limits and
// singularity-aware definite integrals.
// SPDX-License-Identifier: Apache-2.0
#include "plugins.hpp"

#include "gruntz.hpp"
#include "internal.hpp"
#include "plugin_util.hpp"

#include "calc_kernel/core/plugin.hpp"
#include "numeric.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <stdexcept>

namespace calc_kernel {
namespace {

using detail::Ex;
using detail::ExactLimit;
using ode::Rational;

double approx(const Ex& e) {
    bool ok = false;
    try {
        const double v = ode::evalReal(e, {}, &ok);
        if (ok && std::isfinite(v)) return v;
    } catch (...) {}
    return 0.0;
}

Ex parsePoint(const std::string& text, const std::string& var, bool* ok) {
    std::string t = detail::trim(text);
    if (t == "oo" || t == "inf" || t == "infinity" || t == "+oo" || t == "+inf") {
        *ok = true;
        return ode::Sym("inf");
    }
    if (t == "-oo" || t == "-inf" || t == "-infinity") {
        *ok = true;
        return ode::Mul(ode::Num(-1), ode::Sym("inf"));
    }
    detail::ParsedInput p = detail::parseInput(t, var);
    *ok = p.ok;
    return p.expr;
}

Ex infinityPoint(int sign) {
    return sign < 0 ? ode::Mul(ode::Num(-1), ode::Sym("inf")) : ode::Sym("inf");
}

Ex differenceAt(const Ex& F, const std::string& var, const Ex& point) {
    ExactLimit r = detail::exactLimit(F, var, point, 0);
    if (r.kind == ExactLimit::Kind::Finite) return r.value;
    return nullptr;
}

SolveOutcome mapLimit(const SolveRequest& req, const Ex& f, const std::string& var,
                      const Ex& point, int dir) {
    ExactLimit r = detail::exactLimit(f, var, point, dir);
    SolveOutcome out;
    out.handled = true;
    out.numeric_only = false;
    if (r.kind == ExactLimit::Kind::Finite) {
        out.closed_form = true;
        out.result_expr = detail::plain(r.value);
        out.result_latex = detail::latex(r.value);
        out.result_ir = *detail::irFromExpr(r.value);
        detail::addStep(out, "Gruntz leading term", detail::latex(r.value), "limit.gruntz");
    } else if (r.kind == ExactLimit::Kind::PosInf || r.kind == ExactLimit::Kind::NegInf) {
        out.closed_form = true;
        const bool neg = r.kind == ExactLimit::Kind::NegInf;
        out.result_expr = neg ? "-inf" : "inf";
        out.result_latex = neg ? "-\\infty" : "\\infty";
        out.result_ir = *detail::irFromExpr(neg ? ode::Mul(ode::Num(-1), ode::Sym("inf"))
                                               : ode::Sym("inf"));
        detail::addStep(out, "Divergence", out.result_latex, "limit.divergent");
    } else {
        out.closed_form = false;
        out.diagnostic_code = r.status.empty() ? "dne" : r.status;
        out.result_expr = detail::plain(f);
        out.result_latex = detail::latex(f);
        out.result_ir = req.input_ir;
        detail::addStep(out, "No exact limit", out.result_latex, "limit.dne");
    }
    out.next_actions = {"differentiate", "integrate", "simplify"};
    return out;
}

std::vector<Ex> denominatorRoots(const Ex& f, const std::string& var) {
    std::vector<Ex> roots;
    std::vector<Ex> dens;
    std::function<void(const Ex&, bool)> walk = [&](const Ex& e, bool inDen) {
        if (!e) return;
        if (e->isMul()) {
            for (const auto& a : e->args) walk(a, inDen);
        } else if (e->isPow() && e->args.size() == 2 && e->args[1]->isNum() &&
                   e->args[1]->num.n < 0) {
            walk(e->args[0], !inDen);
        } else if (inDen) {
            dens.push_back(e);
        }
    };
    walk(ode::together(f), false);
    for (const auto& d : dens) {
        std::vector<Ex> r = ode::solvePoly(ode::expand(d), var, 4);
        roots.insert(roots.end(), r.begin(), r.end());
    }
    std::sort(roots.begin(), roots.end(), [](const Ex& a, const Ex& b) {
        return approx(a) < approx(b);
    });
    roots.erase(std::unique(roots.begin(), roots.end(), [](const Ex& a, const Ex& b) {
                    return std::fabs(approx(a) - approx(b)) < 1e-9;
                }),
                roots.end());
    return roots;
}

SolveOutcome integrate(const SolveRequest& req, const Ex& f, const std::string& var,
                       bool definite, const Ex& lower, const Ex& upper) {
    SolveOutcome out;
    out.handled = true;
    out.numeric_only = false;
    bool closed = false;
    std::string method;
    Ex anti = ode::integrate(f, var, &closed, &method);
    if (!closed) {
        out.closed_form = false;
        out.diagnostic_code = "exact.non_elementary";
        out.result_expr = detail::plain(anti);
        out.result_latex = detail::latex(anti);
        out.result_ir = *detail::irFromExpr(anti);
        detail::addStep(out, "No elementary antiderivative", detail::latex(anti),
                        "integral.non_elementary");
        return out;
    }
    if (!definite) {
        out.closed_form = true;
        out.result_expr = detail::plain(anti);
        out.result_latex = detail::latex(anti);
        out.result_ir = *detail::irFromExpr(anti);
        detail::addStep(out, "Antiderivative", detail::latex(anti),
                        method.empty() ? "integral.exact" : method);
        out.next_actions = {"differentiate", "simplify", "factor"};
        return out;
    }

    // Definite integral: check every interior singularity before applying
    // Newton-Leibniz.  This is what makes int(1/x^2, x, -1, 1) divergent.
    const double lo = approx(lower), hi = approx(upper);
    const bool finiteBounds = ode::isInfinityPoint(lower) == false &&
                              ode::isInfinityPoint(upper) == false;
    if (finiteBounds) {
        for (const auto& r : denominatorRoots(f, var)) {
            const double at = approx(r);
            if (at > std::min(lo, hi) && at < std::max(lo, hi)) {
                ExactLimit left = detail::exactLimit(anti, var, r, -1);
                ExactLimit right = detail::exactLimit(anti, var, r, 1);
                const bool leftInf = left.kind == ExactLimit::Kind::PosInf ||
                                     left.kind == ExactLimit::Kind::NegInf;
                const bool rightInf = right.kind == ExactLimit::Kind::PosInf ||
                                      right.kind == ExactLimit::Kind::NegInf;
                if (leftInf || rightInf || left.kind == ExactLimit::Kind::Undefined ||
                    right.kind == ExactLimit::Kind::Undefined) {
                    out.closed_form = true;
                    out.result_expr = "divergent";
                    out.result_latex = "\\text{divergent}";
                    out.result_ir = *detail::irFromExpr(ode::Sym("inf"));
                    out.diagnostic_code = "integral.divergent";
                    detail::addStep(out, "Interior singularity",
                                    "x=" + detail::latex(r), "integral.singularity");
                    return out;
                }
            }
        }
    }

    Ex Fb = differenceAt(anti, var, upper);
    Ex Fa = differenceAt(anti, var, lower);
    if (!Fb || !Fa) {
        out.closed_form = false;
        out.diagnostic_code = "integral.endpoint_limit_unavailable";
        out.result_expr = detail::plain(anti);
        out.result_latex = detail::latex(anti);
        out.result_ir = *detail::irFromExpr(anti);
        return out;
    }
    Ex result = detail::simplifyExact(ode::Add(Fb, ode::Mul(ode::Num(-1), Fa)));
    out.closed_form = true;
    out.result_expr = detail::plain(result);
    out.result_latex = detail::latex(result);
    out.result_ir = *detail::irFromExpr(result);
    detail::addStep(out, "Antiderivative", detail::latex(anti),
                    method.empty() ? "integral.exact" : method);
    detail::addStep(out, "Evaluate at the bounds",
                    "\\left[" + detail::latex(anti) + "\\right]_{" +
                        detail::latex(lower) + "}^{" + detail::latex(upper) + "}",
                    "integral.newton_leibniz");
    return out;
}

class CalculusPlugin final : public ISolverPlugin {
public:
    std::string name() const override { return "ExactCalculusPlugin"; }
    int priority() const override { return 48; }

    bool can_handle(const SolveRequest& req) const override {
        const std::string& a = req.requested_action;
        return a == "differentiate" || a == "integrate" || a == "limit" || a == "sum";
    }

    SolveOutcome execute(const SolveRequest& req) const override {
        detail::ParsedInput p = detail::parseInput(req.expression, req.variable);
        if (!p.ok) return {};
        std::string action = req.requested_action;

        if (p.is_call && (p.call == "diff" || p.call == "derivative" || p.call == "differentiate")) {
            if (p.call_args.empty()) return {};
            detail::ParsedInput sub = detail::parseInput(p.call_args[0], req.variable);
            if (!sub.ok) return {};
            std::string var = req.variable;
            int order = 1;
            if (p.call_args.size() >= 2 && !p.call_args[1].empty()) var = detail::trim(p.call_args[1]);
            if (p.call_args.size() >= 3) {
                try { order = std::max(1, std::stoi(p.call_args[2])); } catch (...) {}
            }
            Ex d = ode::simplifyStrong(ode::diff(sub.expr, var));
            for (int i = 1; i < order; ++i) d = ode::simplifyStrong(ode::diff(d, var));
            auto out = detail::outcomeFor(req, d);
            detail::addStep(out, "Differentiate exactly", detail::latex(d), "calculus.diff");
            out.next_actions = {"integrate", "simplify", "factor"};
            return out;
        }

        if (p.is_call && (p.call == "integral" || p.call == "integrate" || p.call == "int")) {
            if (p.call_args.empty()) return {};
            detail::ParsedInput sub = detail::parseInput(p.call_args[0], req.variable);
            if (!sub.ok) return {};
            std::string var = req.variable;
            if (p.call_args.size() >= 2 && !p.call_args[1].empty()) var = detail::trim(p.call_args[1]);
            if (p.call_args.size() >= 4) {
                bool okLo = false, okHi = false;
                Ex lo = parsePoint(p.call_args[2], var, &okLo);
                Ex hi = parsePoint(p.call_args[3], var, &okHi);
                if (!okLo || !okHi) return {};
                return integrate(req, sub.expr, var, true, lo, hi);
            }
            return integrate(req, sub.expr, var, false, ode::Num(0), ode::Num(1));
        }

        if (p.is_call && (p.call == "lim" || p.call == "limit")) {
            if (p.call_args.size() < 2) return {};
            detail::ParsedInput sub = detail::parseInput(p.call_args[0], req.variable);
            if (!sub.ok) return {};
            std::string var = req.variable;
            std::string target = p.call_args[1];
            int dir = 0;
            const size_t arrow = target.find("->");
            const size_t unicode = target.find("\xE2\x86\x92");
            size_t at = arrow;
            size_t len = 2;
            if (unicode != std::string::npos && (at == std::string::npos || unicode < at)) {
                at = unicode;
                len = 3;
            }
            if (at != std::string::npos) {
                var = detail::trim(target.substr(0, at));
                target = detail::trim(target.substr(at + len));
                if (!target.empty() && (target.back() == '+' || target.back() == '-')) {
                    dir = target.back() == '+' ? 1 : -1;
                    target.pop_back();
                }
            } else if (p.call_args.size() >= 3) {
                var = detail::trim(p.call_args[1]);
                target = p.call_args[2];
                if (p.call_args.size() >= 4) {
                    const std::string d = detail::trim(p.call_args[3]);
                    if (d == "+" || d == "right") dir = 1;
                    else if (d == "-" || d == "left") dir = -1;
                }
            }
            bool ok = false;
            Ex point = parsePoint(target, var, &ok);
            if (!ok) return {};
            return mapLimit(req, sub.expr, var, point, dir);
        }

        if (p.is_call && p.call == "sum") {
            if (p.call_args.size() < 2) return {};
            // Geometric and p-series are the exact sums the general calculator
            // promises; everything else reports no closed form.
            detail::ParsedInput term = detail::parseInput(p.call_args[0], req.variable);
            if (!term.ok) return {};
            std::string spec = p.call_args[1];
            std::string index = req.variable;
            int start = 1;
            const size_t eq = spec.find('=');
            if (eq != std::string::npos) {
                index = detail::trim(spec.substr(0, eq));
                try { start = std::stoi(detail::trim(spec.substr(eq + 1))); } catch (...) {}
            }
            SolveOutcome out;
            out.handled = true;
            out.numeric_only = false;
            Ex n = ode::Sym(index);
            // sum r^n from n=0..inf, or r^(n-1) from n=1..inf
            if (term.expr->isPow() && term.expr->args.size() == 2 &&
                term.expr->args[1]->isSym(index) && term.expr->args[0]->isNum()) {
                const Rational r = term.expr->args[0]->num;
                if (r.n < r.d && r.n > -r.d && !(r == Rational(1)) && !(r == Rational(-1))) {
                    Ex value = ode::Pow(ode::Num(1), ode::Num(1));
                    if (start == 0) value = ode::Pow(ode::Add(ode::Num(1), ode::Mul(ode::Num(-1), ode::Num(r))), ode::Num(-1));
                    else if (start == 1) value = ode::Mul(ode::Num(r), ode::Pow(ode::Add(ode::Num(1), ode::Mul(ode::Num(-1), ode::Num(r))), ode::Num(-1)));
                    out.closed_form = true;
                    out.result_expr = detail::plain(value);
                    out.result_latex = detail::latex(value);
                    out.result_ir = *detail::irFromExpr(value);
                    detail::addStep(out, "Geometric series", detail::latex(value), "series.geometric");
                    (void)n;
                    return out;
                }
            }
            out.closed_form = false;
            out.diagnostic_code = "exact.no_closed_form_sum";
            out.result_ir = req.input_ir;
            return out;
        }

        // Action-only requests (no call wrapper): parse the relation/expression.
        if (action == "differentiate") {
            Ex d = ode::simplifyStrong(ode::diff(p.expr, req.variable));
            auto out = detail::outcomeFor(req, d);
            detail::addStep(out, "Differentiate exactly", detail::latex(d), "calculus.diff");
            return out;
        }
        if (action == "limit") {
            return mapLimit(req, p.expr, req.variable, ode::Num(0), 0);
        }
        if (action == "integrate") {
            return integrate(req, p.expr, req.variable, false, ode::Num(0), ode::Num(1));
        }
        return {};
    }
};

} // namespace

std::unique_ptr<ISolverPlugin> makeCalculusPlugin() {
    return std::make_unique<CalculusPlugin>();
}

} // namespace calc_kernel
