// Infinit Lab — exact calculus plugin: derivatives, Gruntz limits and
// singularity-aware definite integrals.
// SPDX-License-Identifier: Apache-2.0
#include "plugins.hpp"

#include "gruntz.hpp"
#include "internal.hpp"
#include "plugin_util.hpp"

#include "calc_kernel/core/plugin.hpp"
#include "numeric.hpp"

#include "poly.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <functional>
#include <limits>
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

double boundValue(const Ex& e) {
    int sign = 1;
    if (ode::isInfinityPoint(e, &sign)) {
        return sign < 0 ? -std::numeric_limits<double>::infinity()
                        : std::numeric_limits<double>::infinity();
    }
    return approx(e);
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
    // A regular endpoint is just a substitution; the limit machinery is only
    // needed at infinity or at a pole.  Substituting first keeps atan/asin
    // endpoints exact instead of asking Gruntz for a finite limit it does not
    // classify.
    if (!ode::isInfinityPoint(point)) {
        try {
            Ex value = ode::simplifyStrong(ode::substitute(F, var, point));
            bool numeric = false;
            const double v = ode::evalReal(value, {}, &numeric);
            if (numeric && std::isfinite(v) && !ode::dependsOn(value, var))
                return value;
        } catch (...) {
        }
    }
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

bool linearArgument(const Ex& arg, const std::string& var, Ex* a, Ex* b) {
    Ex derivative;
    try { derivative = ode::simplifyStrong(ode::diff(arg, var)); } catch (...) { return false; }
    if (!derivative || ode::dependsOn(derivative, var)) return false;
    Ex offset = ode::simplifyStrong(ode::Add(
        arg, ode::Mul(ode::Num(-1), ode::Mul(derivative, ode::Sym(var)))));
    if (ode::dependsOn(offset, var)) return false;
    *a = derivative;
    *b = offset;
    return true;
}

// Candidate points where the integrand can be discontinuous: zeros of
// denominator factors, trigonometric poles, and logarithmic singularities.
// They are only candidates; the caller checks the one-sided limits.
std::vector<Ex> denominatorRoots(const Ex& f, const std::string& var,
                                 double lo, double hi, bool hasLoInf = false,
                                 bool hasHiInf = false, int maxPoles = 64) {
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

    const double low = hasLoInf ? -std::numeric_limits<double>::infinity()
                                : std::min(lo, hi);
    const double high = hasHiInf ? std::numeric_limits<double>::infinity()
                                 : std::max(lo, hi);
    std::function<void(const Ex&)> scan = [&](const Ex& e) {
        if (!e) return;
        if (e->isFunc() && e->args.size() == 1) {
            const std::string& n = e->name;
            if (n == "tan" || n == "cot" || n == "sec" || n == "csc") {
                // An interval with an infinite end has infinitely many trig
                // poles; unboundedTrigPole already reports those as divergent
                // before this scan runs, so do not try to enumerate them.
                if (hasLoInf || hasHiInf) {
                    for (const auto& a : e->args) scan(a);
                    return;
                }
                Ex a, b;
                if (linearArgument(e->args[0], var, &a, &b)) {
                    const double av = approx(a), bv = approx(b);
                    if (std::isfinite(av) && std::isfinite(bv) && av != 0.0) {
                        const bool atHalfPi = (n == "tan" || n == "sec");
                        const double base = atHalfPi ? 3.14159265358979323846 / 2.0 : 0.0;
                        const double step = 3.14159265358979323846 / std::fabs(av);
                        const double center = (base - bv) / av;
                        const long long first =
                            (long long)std::floor((low - center) / step) - 1;
                        const long long last =
                            (long long)std::ceil((high - center) / step) + 1;
                        int collected = 0;
                        for (long long k = first; k <= last && collected < maxPoles;
                             ++k) {
                            Ex angle = ode::Add(
                                atHalfPi ? ode::Mul(ode::Num(Rational(1, 2)),
                                                    ode::Sym("pi"))
                                         : ode::Num(0),
                                ode::Mul(ode::Num(Rational(k)), ode::Sym("pi")));
                            Ex point = ode::simplify(ode::Mul(
                                ode::Add(angle, ode::Mul(ode::Num(-1), b)),
                                ode::Pow(a, ode::Num(-1))));
                            const double at = approx(point);
                            if (at >= low - 1e-9 && at <= high + 1e-9) {
                                roots.push_back(point);
                                ++collected;
                            }
                        }
                    }
                }
            } else if (n == "log" || n == "ln") {
                std::vector<Ex> r = ode::solvePoly(ode::expand(e->args[0]), var, 4);
                roots.insert(roots.end(), r.begin(), r.end());
            }
        }
        for (const auto& a : e->args) scan(a);
    };
    scan(f);

    std::sort(roots.begin(), roots.end(), [](const Ex& a, const Ex& b) {
        return approx(a) < approx(b);
    });
    roots.erase(std::unique(roots.begin(), roots.end(), [](const Ex& a, const Ex& b) {
                    return std::fabs(approx(a) - approx(b)) < 1e-9;
                }),
                roots.end());
    return roots;
}

// A finite-order pole at an interior point or a bound makes the improper
// integral diverge.  An integrable singularity such as 1/sqrt(x) has no finite
// nonzero limit for (x-r)^k f(x), so it does not trigger this test.
bool poleDiverges(const Ex& f, const std::string& var, const Ex& point) {
    if (ode::isInfinityPoint(point)) return false;
    Ex g;
    try { g = ode::simplifyStrong(ode::together(f)); } catch (...) { g = f; }
    const Ex offset = ode::Add(ode::Sym(var), ode::Mul(ode::Num(-1), point));
    for (int k = 1; k <= 8; ++k) {
        Ex scaled = ode::Mul(ode::Pow(offset, ode::Num(k)), g);
        for (int dir : {-1, 1}) {
            ExactLimit lim = detail::exactLimit(scaled, var, point, dir);
            if (lim.kind != ExactLimit::Kind::Finite) continue;
            bool numeric = false;
            const double value = ode::evalReal(lim.value, {}, &numeric);
            if (numeric && std::isfinite(value) && std::fabs(value) > 1e-12)
                return true;
        }
    }
    return false;
}

// Over a semi-infinite interval an unbounded trigonometric argument crosses
// poles infinitely often, so the improper integral cannot converge.  A finite
// limit (for example tan(1/x) as x -> infinity) does not trigger this test.
bool unboundedTrigPole(const Ex& f, const std::string& var, const Ex& bound) {
    bool found = false;
    std::function<void(const Ex&)> scan = [&](const Ex& e) {
        if (!e || found) return;
        if (e->isFunc() && e->args.size() == 1 &&
            (e->name == "tan" || e->name == "cot" ||
             e->name == "sec" || e->name == "csc")) {
            ExactLimit lim = detail::exactLimit(e->args[0], var, bound, 0);
            if (lim.kind != ExactLimit::Kind::Finite) {
                found = true;
                return;
            }
        }
        for (const auto& a : e->args) scan(a);
    };
    scan(f);
    return found;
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
    const double lo = boundValue(lower), hi = boundValue(upper);
    const bool hasLoInf = ode::isInfinityPoint(lower);
    const bool hasHiInf = ode::isInfinityPoint(upper);
    const bool finiteBounds = !hasLoInf && !hasHiInf;
    const double low = std::min(lo, hi), high = std::max(lo, hi);
    if (!finiteBounds &&
        (unboundedTrigPole(f, var, lower) || unboundedTrigPole(f, var, upper))) {
        out.closed_form = true;
        out.result_expr = "divergent";
        out.result_latex = "\\text{divergent}";
        out.result_ir = *detail::irFromExpr(ode::Sym("inf"));
        out.diagnostic_code = "integral.divergent";
        detail::addStep(out, "Infinitely many poles", "x\\to\\infty",
                        "integral.singularity");
        return out;
    }
    {
        // Interior poles matter on infinite ranges too: int(1/x^2,-inf,inf)
        // and int(1/(x-1)^2,0,inf) diverge even though their antiderivatives
        // have finite endpoint limits.
        constexpr int kMaxInteriorPoles = 64;
        for (const auto& r : denominatorRoots(f, var, low, high, hasLoInf, hasHiInf,
                                              kMaxInteriorPoles)) {
            const double at = approx(r);
            if (!std::isfinite(at)) continue;
            if (at > low && at < high) {
                if (poleDiverges(f, var, r)) {
                    out.closed_form = true;
                    out.result_expr = "divergent";
                    out.result_latex = "\\text{divergent}";
                    out.result_ir = *detail::irFromExpr(ode::Sym("inf"));
                    out.diagnostic_code = "integral.divergent";
                    detail::addStep(out, "Interior pole",
                                    "x=" + detail::latex(r), "integral.singularity");
                    return out;
                }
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

    // A pole exactly at a bound makes the integral improper there.  Check the
    // one-sided limit from inside the interval: infinite means divergent,
    // finite means the improper integral converges to that value.
    Ex Fb, Fa;
    bool haveB = false, haveA = false;
    if (finiteBounds) {
        const int loDir = hi > lo ? 1 : -1;
        auto endpoint = [&](const Ex& point, int dir, Ex* value, bool* have) {
            for (const auto& r : denominatorRoots(f, var, lo, hi)) {
                if (std::fabs(approx(r) - approx(point)) > 1e-9) continue;
                if (poleDiverges(f, var, r)) {
                    out.closed_form = true;
                    out.result_expr = "divergent";
                    out.result_latex = "\\text{divergent}";
                    out.result_ir = *detail::irFromExpr(ode::Sym("inf"));
                    out.diagnostic_code = "integral.divergent";
                    detail::addStep(out, "Endpoint pole",
                                    "x=" + detail::latex(r), "integral.singularity");
                    return true;
                }
                ExactLimit lim = detail::exactLimit(anti, var, r, dir);
                if (lim.kind == ExactLimit::Kind::PosInf ||
                    lim.kind == ExactLimit::Kind::NegInf) {
                    out.closed_form = true;
                    out.result_expr = "divergent";
                    out.result_latex = "\\text{divergent}";
                    out.result_ir = *detail::irFromExpr(ode::Sym("inf"));
                    out.diagnostic_code = "integral.divergent";
                    detail::addStep(out, "Endpoint singularity",
                                    "x=" + detail::latex(r), "integral.singularity");
                    return true;
                }
                if (lim.kind == ExactLimit::Kind::Finite) {
                    *value = lim.value;
                    *have = true;
                }
                return false;
            }
            return false;
        };
        if (endpoint(lower, loDir, &Fa, &haveA)) return out;
        if (endpoint(upper, -loDir, &Fb, &haveB)) return out;
    }
    auto resolveEndpoint = [&](const Ex& point, int dir, Ex* value, bool* have) {
        if (*have) return false;
        if (poleDiverges(f, var, point)) {
            out.closed_form = true;
            out.result_expr = "divergent";
            out.result_latex = "\\text{divergent}";
            out.result_ir = *detail::irFromExpr(ode::Sym("inf"));
            out.diagnostic_code = "integral.divergent";
            detail::addStep(out, "Endpoint pole",
                            "x=" + detail::latex(point), "integral.singularity");
            return true;
        }
        Ex v = differenceAt(anti, var, point);
        if (v) { *value = v; *have = true; return false; }
        ExactLimit lim = detail::exactLimit(anti, var, point, dir);
        if (lim.kind == ExactLimit::Kind::PosInf ||
            lim.kind == ExactLimit::Kind::NegInf) {
            out.closed_form = true;
            out.result_expr = "divergent";
            out.result_latex = "\\text{divergent}";
            out.result_ir = *detail::irFromExpr(ode::Sym("inf"));
            out.diagnostic_code = "integral.divergent";
            detail::addStep(out, "Endpoint singularity",
                            "x=" + detail::latex(point), "integral.singularity");
            return true;
        }
        if (lim.kind == ExactLimit::Kind::Finite) {
            *value = lim.value;
            *have = true;
        }
        return false;
    };
    {
        const int loDir = hi > lo ? 1 : -1;
        if (resolveEndpoint(lower, loDir, &Fa, &haveA)) return out;
        if (resolveEndpoint(upper, -loDir, &Fb, &haveB)) return out;
    }
    if (!haveB) Fb = differenceAt(anti, var, upper);
    if (!haveA) Fa = differenceAt(anti, var, lower);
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
        return a == "differentiate" || a == "integrate" || a == "limit" ||
               a == "sum" || a == "product";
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
            // Exact summation: geometric series, even p-series and finite
            // polynomial sums have closed forms; everything else is reported
            // as having none, never as a numeric estimate.
            detail::ParsedInput term = detail::parseInput(p.call_args[0], req.variable);
            if (!term.ok) return {};
            std::string spec = detail::trim(p.call_args[1]);
            std::string index = req.variable;
            Rational start(1);
            std::string upper = "inf";
            const size_t eq = spec.find('=');
            if (eq != std::string::npos) {
                index = detail::trim(spec.substr(0, eq));
                const std::string first = detail::trim(spec.substr(eq + 1));
                try { start = Rational(std::stoll(first)); } catch (...) { return {}; }
                if (p.call_args.size() >= 3) upper = detail::trim(p.call_args[2]);
            } else {
                index = spec;
                if (p.call_args.size() >= 3) {
                    try { start = Rational(std::stoll(detail::trim(p.call_args[2]))); }
                    catch (...) { return {}; }
                }
                if (p.call_args.size() >= 4) upper = detail::trim(p.call_args[3]);
            }
            if (index.empty()) index = "n";
            term = detail::parseInput(p.call_args[0], index);
            if (!term.ok) return {};

            SolveOutcome out;
            out.handled = true;
            out.numeric_only = false;
            const std::string upperTrim = detail::trim(upper);
            const bool infinite = upperTrim == "inf" || upperTrim == "oo" ||
                                  upperTrim == "infinity" || upperTrim == "+inf" ||
                                  upperTrim == "∞";

            // Split a numeric coefficient from the term and require the index
            // to appear exactly once.
            Ex coeff = ode::Num(1);
            Ex core = term.expr;
            if (core->isMul()) {
                std::vector<Ex> rest;
                for (const auto& f : core->args) {
                    if (f->isNum()) coeff = ode::Mul(coeff, f);
                    else rest.push_back(f);
                }
                core = rest.empty() ? ode::Num(1) : (rest.size() == 1 ? rest[0] : ode::Mul(rest));
            }
            Ex indexSym = ode::Sym(index);

            if (infinite) {
                // c * r^(n + k), |r| < 1.
                if (core->isPow() && core->args.size() == 2 &&
                    core->args[0]->isNum() && !core->args[0]->num.isZero()) {
                    const Rational r = core->args[0]->num;
                    if (std::llabs(r.n) < r.d) {
                        Ex exponent = ode::simplify(ode::Add(core->args[1],
                                                            ode::Mul(ode::Num(-1), indexSym)));
                        if (exponent->isNum()) {
                            const Rational shift = exponent->num;
                            Ex value = ode::Mul(
                                coeff,
                                ode::Pow(ode::Num(r), ode::Num(start + shift)),
                                ode::Pow(ode::Add(ode::Num(1), ode::Mul(ode::Num(-1), ode::Num(r))),
                                         ode::Num(-1)));
                            value = ode::simplify(value);
                            out.closed_form = true;
                            out.result_expr = detail::plain(value);
                            out.result_latex = detail::latex(value);
                            out.result_ir = *detail::irFromExpr(value);
                            detail::addStep(out, "Geometric series", detail::latex(value),
                                            "series.geometric");
                            return out;
                        }
                    }
                }
                // c / n^p for the even p-series, start = 1.
                if (start == Rational(1) && core->isPow() && core->args.size() == 2 &&
                    core->args[0]->isSym(index) && core->args[1]->isNum()) {
                    const Rational e = core->args[1]->num;
                    if (e.d == 1 && e.n < 0) {
                        const int p = (int)-e.n;
                        Ex zeta = nullptr;
                        if (p == 2) zeta = ode::Mul(ode::Num(Rational(1, 6)),
                                                    ode::Pow(ode::Sym("pi"), ode::Num(2)));
                        else if (p == 4) zeta = ode::Mul(ode::Num(Rational(1, 90)),
                                                         ode::Pow(ode::Sym("pi"), ode::Num(4)));
                        else if (p == 6) zeta = ode::Mul(ode::Num(Rational(1, 945)),
                                                         ode::Pow(ode::Sym("pi"), ode::Num(6)));
                        else if (p == 8) zeta = ode::Mul(ode::Num(Rational(1, 9450)),
                                                         ode::Pow(ode::Sym("pi"), ode::Num(8)));
                        if (zeta) {
                            Ex value = ode::simplify(ode::Mul(coeff, zeta));
                            out.closed_form = true;
                            out.result_expr = detail::plain(value);
                            out.result_latex = detail::latex(value);
                            out.result_ir = *detail::irFromExpr(value);
                            detail::addStep(out, "Exact p-series", detail::latex(value),
                                            "series.basel");
                            return out;
                        }
                    }
                }
                out.closed_form = false;
                out.diagnostic_code = "exact.no_closed_form_sum";
                out.result_ir = req.input_ir;
                return out;
            }

            long long upperValue = 0;
            bool finiteOk = true;
            size_t used = 0;
            try { upperValue = std::stoll(upperTrim, &used); }
            catch (...) { finiteOk = false; }
            if (finiteOk && used != upperTrim.size()) finiteOk = false;
            if (!finiteOk) {
                out.closed_form = false;
                out.diagnostic_code = "exact.no_closed_form_sum";
                out.result_ir = req.input_ir;
                return out;
            }
            const long long last = upperValue;
            if (last < start.n) {
                out.closed_form = true;
                out.result_expr = "0";
                out.result_latex = "0";
                out.result_ir = *detail::irFromExpr(ode::Num(0));
                return out;
            }

            // Finite geometric sum.
            if (core->isPow() && core->args.size() == 2 && core->args[0]->isNum() &&
                !core->args[0]->num.isZero() && core->args[0]->num != Rational(1)) {
                const Rational r = core->args[0]->num;
                Ex exponent = ode::simplify(ode::Add(core->args[1],
                                                    ode::Mul(ode::Num(-1), indexSym)));
                if (exponent->isNum()) {
                    const Rational shift = exponent->num;
                    Ex value = ode::Mul(
                        coeff,
                        ode::Pow(ode::Num(r), ode::Num(start + shift)),
                        ode::Add(ode::Num(1), ode::Mul(ode::Num(-1), ode::Pow(ode::Num(r),
                            ode::Num(Rational(last + 1) - start)))),
                        ode::Pow(ode::Add(ode::Num(1), ode::Mul(ode::Num(-1), ode::Num(r))),
                                 ode::Num(-1)));
                    value = ode::simplify(value);
                    out.closed_form = true;
                    out.result_expr = detail::plain(value);
                    out.result_latex = detail::latex(value);
                    out.result_ir = *detail::irFromExpr(value);
                    detail::addStep(out, "Finite geometric sum", detail::latex(value),
                                    "series.geometric");
                    return out;
                }
            }

            // Finite polynomial sum through the Bernoulli/Faulhaber identity.
            ode::Poly poly;
            if (ode::toPoly(core, index, poly) && !poly.isZero()) {
                const int d = poly.deg();
                std::vector<Rational> B(d + 2, Rational(0));
                B[0] = Rational(1);
                for (int k = 1; k <= d + 1; ++k) {
                    Rational sum(0);
                    for (int j = 0; j < k; ++j) {
                        long long c = 1;
                        for (int i = 0; i < j; ++i) c = c * (k + 1 - i) / (i + 1);
                        sum = sum + B[j] * Rational(c);
                    }
                    B[k] = -sum * Rational(1, k + 1);
                }
                auto ratPow = [](Rational base, int exp) {
                    Rational out(1);
                    for (int i = 0; i < exp; ++i) out = out * base;
                    return out;
                };
                auto powerSum = [&](int deg, const Rational& n) {
                    Rational total(0);
                    for (int j = 0; j <= deg; ++j) {
                        long long c = 1;
                        for (int i = 0; i < j; ++i) c = c * (deg + 1 - i) / (i + 1);
                        total = total + B[j] * Rational(c) *
                                            ratPow(n + Rational(1), deg + 1 - j) *
                                            Rational(1, deg + 1);
                    }
                    return total;
                };
                Rational total(0);
                for (int k = 0; k <= d; ++k) {
                    if (poly.c[k].isZero()) continue;
                    total = total + poly.c[k] *
                            (powerSum(k, Rational(last)) - powerSum(k, start - Rational(1)));
                }
                Ex value = ode::Mul(coeff, ode::Num(total));
                value = ode::simplify(value);
                out.closed_form = true;
                out.result_expr = detail::plain(value);
                out.result_latex = detail::latex(value);
                out.result_ir = *detail::irFromExpr(value);
                detail::addStep(out, "Finite polynomial sum", detail::latex(value),
                                "series.polynomial");
                return out;
            }

            out.closed_form = false;
            out.diagnostic_code = "exact.no_closed_form_sum";
            out.result_ir = req.input_ir;
            return out;
        }

        if (p.is_call && p.call == "product") {
            if (p.call_args.size() < 2) return {};
            detail::ParsedInput term = detail::parseInput(p.call_args[0], req.variable);
            if (!term.ok) return {};
            std::string spec = detail::trim(p.call_args[1]);
            std::string index = req.variable;
            Rational start(1);
            std::string upper = "inf";
            const size_t eq = spec.find('=');
            if (eq != std::string::npos) {
                index = detail::trim(spec.substr(0, eq));
                const std::string first = detail::trim(spec.substr(eq + 1));
                try { start = Rational(std::stoll(first)); } catch (...) { return {}; }
                if (p.call_args.size() >= 3) upper = detail::trim(p.call_args[2]);
            } else {
                index = spec;
                if (p.call_args.size() >= 3) {
                    try { start = Rational(std::stoll(detail::trim(p.call_args[2]))); }
                    catch (...) { return {}; }
                }
                if (p.call_args.size() >= 4) upper = detail::trim(p.call_args[3]);
            }
            if (index.empty()) index = "k";
            term = detail::parseInput(p.call_args[0], index);
            if (!term.ok) return {};

            SolveOutcome out;
            out.handled = true;
            out.numeric_only = false;
            auto finish = [&](const Ex& value, const char* rule) {
                out.closed_form = true;
                out.result_expr = detail::plain(value);
                out.result_latex = detail::latex(value);
                out.result_ir = *detail::irFromExpr(value);
                detail::addStep(out, "Exact product", detail::latex(value), rule);
                return out;
            };
            auto noClosedForm = [&]() {
                out.closed_form = false;
                out.diagnostic_code = "exact.no_closed_form_product";
                out.result_ir = req.input_ir;
                return out;
            };

            const std::string upperTrim = detail::trim(upper);
            const bool infinite = upperTrim == "inf" || upperTrim == "oo" ||
                                  upperTrim == "infinity" || upperTrim == "+inf" ||
                                  upperTrim == "∞";
            // A symbolic upper bound must be a plain identifier.  Otherwise
            // "n + 1" would become the literal symbol Sym("n + 1").
            auto isSimpleIdentifier = [](const std::string& s) {
                if (s.empty() ||
                    !(std::isalpha(static_cast<unsigned char>(s[0])) || s[0] == '_'))
                    return false;
                for (unsigned char ch : s)
                    if (!(std::isalnum(ch) || ch == '_')) return false;
                return true;
            };
            const bool symbolicUpper =
                !infinite && isSimpleIdentifier(upperTrim);

            long long last = 0;
            const bool integerUpper = !infinite && !symbolicUpper;
            if (integerUpper) {
                size_t used = 0;
                try { last = std::stoll(upperTrim, &used); }
                catch (...) { return noClosedForm(); }
                if (used != upperTrim.size()) return noClosedForm();
                // An empty range has the empty product 1, before any constant
                // term is raised to a negative count.
                if (last < start.n)
                    return finish(ode::Num(1), "product.empty_range");
            }

            // A factor independent of the index multiplies to a power.
            if (!ode::dependsOn(term.expr, index)) {
                if (infinite) {
                    if (term.expr->isNum() && term.expr->num.isOne())
                        return finish(ode::Num(1), "product.constant");
                    return noClosedForm();
                }
                Ex count;
                if (symbolicUpper) {
                    count = ode::Add(ode::Add(ode::Sym(upperTrim), ode::Num(-start.n)),
                                     ode::Num(1));
                } else {
                    count = ode::Num(last - start.n + 1);
                }
                Ex value = ode::simplify(ode::Pow(term.expr, count));
                return finish(value, "product.constant");
            }

            // product(k, k, 1, n) = n!
            if (term.expr->isSym(index) && start == Rational(1) && symbolicUpper &&
                !infinite)
                return finish(ode::Fn("fact", {ode::Sym(upperTrim)}), "product.factorial");
            // Any unhandled symbolic bound must not fall through to the finite
            // integer loop, where a default `last = 0` would return the empty
            // product 1 for product(k^2,k,1,n).
            if (infinite || symbolicUpper) return noClosedForm();

            if (last - start.n > 100000) return noClosedForm();
            Ex acc = ode::Num(1);
            for (long long k = start.n; k <= last; ++k) {
                Ex value = ode::simplifyStrong(ode::substitute(term.expr, index, ode::Num(k)));
                acc = detail::simplifyExact(ode::Mul(acc, value));
            }
            return finish(acc, "product.finite");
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
