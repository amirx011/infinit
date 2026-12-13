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
#include <iomanip>
#include <limits>
#include <sstream>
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

// Denominators that have no polynomial root routine here: 1 - cos x, sin x,
// sqrt(x) - 1, and polynomials of degree above four.  Sampled below.
std::vector<Ex> nonPolynomialDenominators(const Ex& f, const std::string& var) {
    std::vector<Ex> dens;
    std::function<void(const Ex&, bool)> walk = [&](const Ex& e, bool inDen) {
        if (!e) return;
        if (e->isMul()) {
            for (const auto& a : e->args) walk(a, inDen);
            return;
        }
        if (e->isPow() && e->args.size() == 2 && e->args[1]->isNum() &&
            e->args[1]->num.n < 0) {
            walk(e->args[0], true);
            return;
        }
        if (inDen) {
            ode::Poly p;
            if (!(ode::toPoly(ode::expand(e), var, p) && p.deg() <= 4 && p.deg() >= 1))
                dens.push_back(e);
        }
    };
    walk(ode::together(f), false);
    return dens;
}

// True when |f| grows at least like 1/|x - r| as r is approached, i.e. the
// singularity is not integrable.  A removable zero, a domain boundary or an
// integrable 1/sqrt(x - r) singularity does not pass this test.
bool divergesNear(const Ex& f, const std::string& var, double r, double scale) {
    std::vector<double> magnitudes;
    for (int decade = 2; decade <= 8; ++decade) {
        const double delta = scale * std::pow(10.0, -decade);
        double largest = 0.0;
        bool any = false;
        for (int side = -1; side <= 1; side += 2) {
            bool ok = false;
            double v = 0.0;
            try {
                v = ode::evalReal(f, {{var, r + side * delta}}, &ok);
            } catch (...) {
                ok = false;
            }
            if (!ok || !std::isfinite(v)) continue;
            largest = std::max(largest, std::fabs(v));
            any = true;
        }
        if (!any) return false; // undefined on both sides: not evidence of a pole
        magnitudes.push_back(largest);
    }
    if (magnitudes.size() < 4) return false;
    const double first = magnitudes.front(), last = magnitudes.back();
    if (!(first > 0.0) || !(last > first)) return false;
    const double decades = double(magnitudes.size() - 1);
    return std::log10(last / first) >= 0.85 * decades;
}

// A denominator that is not a polynomial in the variable can still vanish
// inside the interval.  Sample |d|, refine every local minimum by ternary
// search and confirm the integrand really blows up there.  Confirmation keeps
// removable zeros from being reported as divergent.
bool sampledInteriorSingularity(const Ex& f, const std::string& var, double low,
                                double high) {
    if (!(high > low) || !std::isfinite(low) || !std::isfinite(high)) return false;
    const std::vector<Ex> dens = nonPolynomialDenominators(f, var);
    if (dens.empty()) return false;
    const double span = high - low;
    if (!(span > 0.0)) return false;
    constexpr int kSamples = 512;
    const double spacing = span / kSamples;
    for (const Ex& d : dens) {
        auto magnitudeAt = [&](double t) {
            bool ok = false;
            double v = 0.0;
            try {
                v = ode::evalReal(d, {{var, t}}, &ok);
            } catch (...) {
                ok = false;
            }
            return (ok && std::isfinite(v)) ? std::fabs(v)
                                            : std::numeric_limits<double>::infinity();
        };
        std::vector<double> magnitudes(kSamples + 1);
        for (int i = 0; i <= kSamples; ++i)
            magnitudes[i] = magnitudeAt(low + spacing * double(i));
        for (int i = 1; i < kSamples; ++i) {
            if (!(magnitudes[i] <= magnitudes[i - 1] &&
                  magnitudes[i] <= magnitudes[i + 1]))
                continue;
            double a = low + spacing * double(i - 1);
            double b = low + spacing * double(i + 1);
            for (int it = 0; it < 80; ++it) {
                const double m1 = a + (b - a) / 3.0;
                const double m2 = b - (b - a) / 3.0;
                if (magnitudeAt(m1) < magnitudeAt(m2)) b = m2;
                else a = m1;
            }
            const double r = 0.5 * (a + b);
            const double at = magnitudeAt(r);
            if (!std::isfinite(at)) continue;
            // A zero of the denominator, not merely a small value.
            if (at > 1e-9 * (1.0 + magnitudes[i])) continue;
            if (r - low < 1e-6 * span || high - r < 1e-6 * span) continue;
            if (divergesNear(f, var, r, spacing)) return true;
        }
    }
    return false;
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
        // Non-polynomial denominators (1 - cos x, sin x, sqrt(x) - 1, ...) have
        // no exact root routine here.  Scan a finite window: on a bounded
        // interval the interval itself, otherwise 64 units from the finite end.
        double windowLo = low, windowHi = high;
        if (!std::isfinite(windowLo) && !std::isfinite(windowHi)) {
            windowLo = -32.0;
            windowHi = 32.0;
        } else if (!std::isfinite(windowLo)) {
            windowLo = windowHi - 64.0;
        } else if (!std::isfinite(windowHi)) {
            windowHi = windowLo + 64.0;
        }
        if (sampledInteriorSingularity(f, var, windowLo, windowHi)) {
            out.closed_form = true;
            out.result_expr = "divergent";
            out.result_latex = "\\text{divergent}";
            out.result_ir = *detail::irFromExpr(ode::Sym("inf"));
            out.diagnostic_code = "integral.divergent";
            detail::addStep(out, "Interior pole", "\\text{sampled singularity}",
                            "integral.singularity");
            return out;
        }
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

// Binomial coefficient as an exact rational; zero outside 0..n.
Rational chooseRational(long long n, long long k) {
    if (k < 0 || k > n) return Rational(0);
    Rational out(1);
    for (long long i = 0; i < k; ++i) out = out * Rational(n - i, i + 1);
    return out;
}

// Bernoulli numbers with B1 = -1/2, as used by the (n+1) form of Faulhaber's
// identity: sum_{m=0}^{n} m^p = 1/(p+1) sum_j C(p+1,j) B_j (n+1)^(p+1-j).
std::vector<Rational> bernoulliNumbers(int upto) {
    std::vector<Rational> B(static_cast<size_t>(upto) + 1, Rational(0));
    B[0] = Rational(1);
    for (int k = 1; k <= upto; ++k) {
        Rational sum(0);
        for (int j = 0; j < k; ++j) sum = sum + B[size_t(j)] * chooseRational(k + 1, j);
        B[size_t(k)] = -sum * Rational(1, k + 1);
    }
    return B;
}

Ex powerSumSymbolic(int degree, const Ex& nSym, const std::vector<Rational>& B) {
    const Ex np1 = ode::Add(nSym, ode::Num(1));
    Ex total = ode::Num(0);
    for (int j = 0; j <= degree; ++j) {
        const Rational c = B[size_t(j)] * chooseRational(degree + 1, j) /
                           Rational(degree + 1);
        if (c.isZero()) continue;
        total = ode::Add(total,
                         ode::Mul(ode::Num(c),
                                  ode::Pow(np1, ode::Num(degree + 1 - j))));
    }
    return ode::simplify(total);
}

// For a rational term whose partial fractions pair up as a(k) - a(k+1),
// sum_{k=lower}^{upper} term = a(lower) - a(upper + 1).  Returns nullptr when
// the term does not telescope.
Ex telescopingSum(const Ex& term, const std::string& index, const Ex& lower,
                  const Ex& upper) {
    if (!term) return nullptr;
    Ex pf = detail::decomposePartialFractions(term, index);
    if (!pf) return nullptr;
    std::vector<Ex> parts = pf->isAdd() ? pf->args : std::vector<Ex>{pf};
    if (parts.size() < 2) return nullptr;
    std::vector<bool> used(parts.size(), false);
    Ex total = ode::Num(0);
    const Ex next = ode::Add(ode::Sym(index), ode::Num(1));
    const Ex prev = ode::Add(ode::Sym(index), ode::Num(-1));
    for (size_t i = 0; i < parts.size(); ++i) {
        if (used[i]) continue;
        const Ex shiftedFwd = ode::simplify(ode::substitute(parts[i], index, next));
        const Ex shiftedBwd = ode::simplify(ode::substitute(parts[i], index, prev));
        bool paired = false;
        for (size_t j = 0; j < parts.size(); ++j) {
            if (i == j || used[j]) continue;
            const Ex fwd = ode::simplify(ode::Add(shiftedFwd, parts[j]));
            if (fwd && fwd->isNum() && fwd->num.isZero()) {
                const Ex startVal = ode::simplify(ode::substitute(parts[i], index, lower));
                const Ex endVal = ode::simplify(
                    ode::substitute(parts[i], index, ode::Add(upper, ode::Num(1))));
                total = ode::Add(total, ode::Add(startVal, ode::Mul(ode::Num(-1), endVal)));
                used[i] = used[j] = true;
                paired = true;
                break;
            }
            const Ex bwd = ode::simplify(ode::Add(shiftedBwd, parts[j]));
            if (bwd && bwd->isNum() && bwd->num.isZero()) {
                const Ex startVal = ode::simplify(ode::substitute(parts[j], index, lower));
                const Ex endVal = ode::simplify(
                    ode::substitute(parts[j], index, ode::Add(upper, ode::Num(1))));
                total = ode::Add(total, ode::Add(startVal, ode::Mul(ode::Num(-1), endVal)));
                used[i] = used[j] = true;
                paired = true;
                break;
            }
        }
        if (!paired) return nullptr;
    }
    return ode::simplify(total);
}

// A term c * b^(s*k + t) sums geometrically.  Returns nullptr when the shape
// or the convergence condition does not apply.
Ex geometricSum(const Ex& core, const Ex& coeff, const std::string& index,
                const Rational& start, const Ex& upper, bool toInfinity) {
    if (!core || !core->isPow() || core->args.size() != 2) return nullptr;
    if (!core->args[0]->isNum()) return nullptr;
    const Rational b = core->args[0]->num;
    if (b.isZero()) return nullptr;
    ode::Poly exponent;
    if (!ode::toPoly(core->args[1], index, exponent) || exponent.deg() != 1 ||
        exponent.c[1].isZero())
        return nullptr;
    const Rational slope = exponent.c[1];
    const Rational shift = exponent.c[0];
    // ratio = b^slope; its magnitude must be below one for a convergent
    // infinite sum.  It stays symbolic when slope is not an integer.
    const Ex ratio = ode::Pow(ode::Num(b), ode::Num(slope));
    if (toInfinity) {
        bool ok = false;
        double value = 0.0;
        try { value = ode::evalReal(ratio, {}, &ok); } catch (...) { ok = false; }
        if (!ok || std::fabs(value) >= 1.0) return nullptr;
    }
    Ex value = ode::Mul(
        coeff, ode::Pow(ode::Num(b), ode::Num(shift)),
        ode::Pow(ratio, ode::Num(start)));
    if (toInfinity) {
        value = ode::Mul(value,
                         ode::Pow(ode::Add(ode::Num(1),
                                           ode::Mul(ode::Num(-1), ratio)),
                                  ode::Num(-1)));
    } else {
        value = ode::Mul(
            value,
            ode::Add(ode::Num(1),
                     ode::Mul(ode::Num(-1),
                              ode::Pow(ratio, ode::Add(upper,
                                                       ode::Num(Rational(1) - start))))),
            ode::Pow(ode::Add(ode::Num(1), ode::Mul(ode::Num(-1), ratio)),
                     ode::Num(-1)));
    }
    return ode::simplify(value);
}

// Taylor/Maclaurin expansion around `center` to `order`, exact coefficients.
Ex computeTaylor(const Ex& f, const std::string& var, const Ex& center, int order) {
    Ex cur = f;
    Ex sum = ode::Num(0);
    long long fact = 1;
    const Ex dx = ode::simplify(ode::Add(ode::Sym(var), ode::Mul(ode::Num(-1), center)));
    for (int k = 0; k <= order; ++k) {
        if (k > 1) fact *= k;
        const Ex val = ode::simplify(ode::substitute(cur, var, center));
        // A derivative that does not evaluate to a finite number (ln at 0,
        // an unevaluated limit, ...) has no exact Taylor coefficient here.
        // A free parameter such as `a` is fine: the coefficients stay exact
        // in that parameter, so only an all-constant coefficient is checked
        // numerically.
        std::vector<std::string> syms;
        ode::collectSymbols(val, syms);
        bool hasFreeParam = false;
        for (const auto& s : syms) {
            if (s != "pi" && s != "e") {
                hasFreeParam = true;
                break;
            }
        }
        if (!hasFreeParam) {
            bool ok = false;
            try { ode::evalReal(val, {}, &ok); } catch (...) { ok = false; }
            if (!ok) return nullptr;
        }
        if (!(val->isNum() && val->num.isZero())) {
            Ex term = ode::Mul(val, ode::Num(Rational(1, fact)));
            if (k > 0) term = ode::Mul(term, ode::Pow(dx, ode::Num(k)));
            sum = ode::Add(sum, term);
        }
        if (k < order) cur = ode::simplify(ode::diff(cur, var));
    }
    return ode::simplify(sum);
}

// `subs(diff(f, x), x=a)` arrives from a notebook where the prime expanded to
// a `diff` node.  Differentiate those nodes before substituting, otherwise
// `diff(...)` would be treated as an unknown function of a.
Ex evalNestedDiff(const Ex& e, const std::string& fallbackVar) {
    if (!e) return e;
    if (e->kind == ode::Kind::Func &&
        (e->name == "diff" || e->name == "derivative" ||
         e->name == "differentiate") &&
        !e->args.empty()) {
        std::string v = fallbackVar;
        if (e->args.size() >= 2 && e->args[1]->isSym()) v = e->args[1]->name;
        int order = 1;
        if (e->args.size() >= 3 && e->args[2]->isNum())
            order = std::max(1, int(e->args[2]->num.n));
        Ex body = evalNestedDiff(e->args[0], v);
        for (int i = 0; i < order; ++i)
            body = ode::simplifyStrong(ode::diff(body, v));
        return body;
    }
    if (e->kind == ode::Kind::Func && e->name == "Deriv" &&
        e->args.size() == 3) {
        const std::string v = e->args[1]->isSym() ? e->args[1]->name : fallbackVar;
        const int order = e->args[2]->isNum() ? int(e->args[2]->num.n) : 1;
        Ex body = evalNestedDiff(e->args[0], v);
        for (int i = 0; i < (order < 1 ? 1 : order); ++i)
            body = ode::simplifyStrong(ode::diff(body, v));
        return body;
    }
    if (e->args.empty()) return e;
    std::vector<Ex> args;
    args.reserve(e->args.size());
    for (const auto& a : e->args) args.push_back(evalNestedDiff(a, fallbackVar));
    if (e->isAdd()) return ode::Add(args);
    if (e->isMul()) return ode::Mul(args);
    if (e->isPow() && args.size() == 2) return ode::Pow(args[0], args[1]);
    if (e->isFunc()) return ode::Fn(e->name, args);
    return e;
}

class CalculusPlugin final : public ISolverPlugin {
public:
    std::string name() const override { return "ExactCalculusPlugin"; }
    int priority() const override { return 48; }

    bool can_handle(const SolveRequest& req) const override {
        const std::string& a = req.requested_action;
        return a == "differentiate" || a == "integrate" || a == "limit" ||
               a == "sum" || a == "product" || a == "taylor" || a == "series" ||
               a == "subs" || a == "evalf";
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

            if (infinite) {
                // c * b^(s*k + t) with |b^s| < 1, including b^(-k) forms such
                // as 1/2^k parsed as 2^(-k).
                if (Ex value = geometricSum(core, coeff, index, start, ode::Num(0), true)) {
                    out.closed_form = true;
                    out.result_expr = detail::plain(value);
                    out.result_latex = detail::latex(value);
                    out.result_ir = *detail::irFromExpr(value);
                    detail::addStep(out, "Geometric series", detail::latex(value),
                                    "series.geometric");
                    return out;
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

            // A single-symbol upper bound (n) keeps the result exact in n.
            Ex upperSym;
            {
                const std::string& u = upperTrim;
                const bool identifier =
                    !u.empty() &&
                    (std::isalpha(static_cast<unsigned char>(u[0])) || u[0] == '_') &&
                    std::all_of(u.begin() + 1, u.end(), [](unsigned char c) {
                        return std::isalnum(c) || c == '_';
                    });
                if (identifier && u != index && u != "pi" && u != "e") upperSym = ode::Sym(u);
            }
            if (upperSym) {
                if (Ex value =
                        telescopingSum(term.expr, index, ode::Num(start), upperSym)) {
                    out.closed_form = true;
                    out.result_expr = detail::plain(value);
                    out.result_latex = detail::latex(value);
                    out.result_ir = *detail::irFromExpr(value);
                    detail::addStep(out, "Telescoping sum", detail::latex(value),
                                    "series.telescoping");
                    return out;
                }
                if (Ex value =
                        geometricSum(core, coeff, index, start, upperSym, false)) {
                    out.closed_form = true;
                    out.result_expr = detail::plain(value);
                    out.result_latex = detail::latex(value);
                    out.result_ir = *detail::irFromExpr(value);
                    detail::addStep(out, "Geometric sum", detail::latex(value),
                                    "series.geometric");
                    return out;
                }
                ode::Poly poly;
                if (ode::toPoly(core, index, poly) && !poly.isZero() &&
                    poly.deg() <= 64) {
                    const int degree = poly.deg();
                    const auto B = bernoulliNumbers(degree + 1);
                    Ex total = ode::Num(0);
                    for (int k = 0; k <= degree; ++k) {
                        if (poly.c[size_t(k)].isZero()) continue;
                        Ex part = ode::Add(
                            powerSumSymbolic(k, upperSym, B),
                            ode::Mul(ode::Num(-1),
                                     powerSumSymbolic(k, ode::Num(start - Rational(1)), B)));
                        total = ode::Add(total, ode::Mul(ode::Num(poly.c[size_t(k)]), part));
                    }
                    Ex value = ode::simplify(ode::Mul(coeff, total));
                    out.closed_form = true;
                    out.result_expr = detail::plain(value);
                    out.result_latex = detail::latex(value);
                    out.result_ir = *detail::irFromExpr(value);
                    detail::addStep(out, "Faulhaber sum", detail::latex(value),
                                    "series.faulhaber");
                    return out;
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

            // Finite geometric sum, including a nonzero slope in the exponent
            // such as c * b^(2*k + 1).
            if (Ex value = geometricSum(core, coeff, index, start, ode::Num(last), false)) {
                out.closed_form = true;
                out.result_expr = detail::plain(value);
                out.result_latex = detail::latex(value);
                out.result_ir = *detail::irFromExpr(value);
                detail::addStep(out, "Finite geometric sum", detail::latex(value),
                                "series.geometric");
                return out;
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

            // A rational term may telescope even when it is not a polynomial.
            if (Ex value = telescopingSum(term.expr, index, ode::Num(start),
                                          ode::Num(last))) {
                out.closed_form = true;
                out.result_expr = detail::plain(value);
                out.result_latex = detail::latex(value);
                out.result_ir = *detail::irFromExpr(value);
                detail::addStep(out, "Telescoping sum", detail::latex(value),
                                "series.telescoping");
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

        if (p.is_call && (p.call == "taylor" || p.call == "maclaurin" ||
                          p.call == "series")) {
            if (p.call_args.empty()) return {};
            detail::ParsedInput sub = detail::parseInput(p.call_args[0], req.variable);
            if (!sub.ok) return {};
            std::string var = req.variable;
            if (p.call_args.size() >= 2 && !detail::trim(p.call_args[1]).empty())
                var = detail::trim(p.call_args[1]);
            Ex center = ode::Num(0);
            int order = 6;
            if (p.call_args.size() >= 3) {
                bool ok = false;
                center = parsePoint(p.call_args[2], var, &ok);
                if (!ok) return {};
            }
            if (p.call_args.size() >= 4) {
                try { order = std::stoi(p.call_args[3]); } catch (...) { return {}; }
                if (order < 0 || order > 20) return {};
            }
            Ex value = computeTaylor(sub.expr, var, center, order);
            if (!value) return {};
            auto out = detail::outcomeFor(req, value);
            detail::addStep(out, "Taylor expansion", detail::latex(value),
                            "calculus.taylor");
            out.next_actions = {"simplify", "differentiate", "integrate"};
            return out;
        }

        if (p.is_call && p.call == "subs") {
            if (p.call_args.size() < 2) return {};
            detail::ParsedInput sub = detail::parseInput(p.call_args[0], req.variable);
            if (!sub.ok) return {};
            const std::string spec = detail::trim(p.call_args[1]);
            const size_t eq = spec.find('=');
            if (eq == std::string::npos) return {};
            const std::string var = detail::trim(spec.substr(0, eq));
            detail::ParsedInput rep = detail::parseInput(spec.substr(eq + 1), req.variable);
            if (var.empty() || !rep.ok) return {};
            Ex prepared = evalNestedDiff(sub.expr, var);
            Ex value = detail::simplifyExact(ode::substitute(prepared, var, rep.expr));
            auto out = detail::outcomeFor(req, value);
            detail::addStep(out, "Substitute", detail::latex(value), "calculus.subs");
            return out;
        }

        if (p.is_call && p.call == "evalf") {
            if (p.call_args.empty()) return {};
            detail::ParsedInput sub = detail::parseInput(p.call_args[0], req.variable);
            if (!sub.ok) return {};
            int digits = 10;
            if (p.call_args.size() >= 2) {
                try { digits = std::stoi(p.call_args[1]); } catch (...) { return {}; }
            }
            digits = std::clamp(digits, 1, 15);
            bool ok = false;
            double v = 0.0;
            try { v = ode::evalReal(sub.expr, {}, &ok); } catch (...) { ok = false; }
            if (!ok || !std::isfinite(v)) return {};
            std::ostringstream oss;
            oss << std::setprecision(digits) << v;
            SolveOutcome out;
            out.handled = true;
            out.closed_form = false;
            out.numeric_only = true;
            out.result_expr = oss.str();
            out.result_latex = oss.str();
            out.result_ir = req.input_ir;
            detail::addStep(out, "Numeric evaluation", oss.str(), "calculus.evalf");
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
        if (action == "taylor") {
            Ex value = computeTaylor(p.expr, req.variable, ode::Num(0), 6);
            if (!value) return {};
            auto out = detail::outcomeFor(req, value);
            detail::addStep(out, "Taylor expansion", detail::latex(value),
                            "calculus.taylor");
            return out;
        }
        if (action == "evalf") {
            bool ok = false;
            double v = 0.0;
            try { v = ode::evalReal(p.expr, {}, &ok); } catch (...) { ok = false; }
            if (!ok || !std::isfinite(v)) return {};
            std::ostringstream oss;
            oss << std::setprecision(10) << v;
            SolveOutcome out;
            out.handled = true;
            out.closed_form = false;
            out.numeric_only = true;
            out.result_expr = oss.str();
            out.result_latex = oss.str();
            out.result_ir = req.input_ir;
            return out;
        }
        return {};
    }
};

} // namespace

std::unique_ptr<ISolverPlugin> makeCalculusPlugin() {
    return std::make_unique<CalculusPlugin>();
}

} // namespace calc_kernel
