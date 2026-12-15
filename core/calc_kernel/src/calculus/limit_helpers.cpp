// Infinit Lab — exact calculus solver plugin: limit_helpers implementation.
// SPDX-License-Identifier: Apache-2.0

#include "calculus/internal.hpp"

namespace calc_kernel {

using namespace calculus_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace calculus_detail {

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
                                 double lo, double hi, bool hasLoInf,
                                 bool hasHiInf, int maxPoles) {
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

} // namespace calculus_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace calc_kernel
