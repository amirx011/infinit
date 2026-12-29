// infinit — exact calculus solver plugin: plugin implementation.
// SPDX-License-Identifier: Apache-2.0

#include "calculus/internal.hpp"

namespace calc_kernel {

using namespace calculus_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace calculus_detail {

namespace {

// Brent's method on a bracket with a sign change.  f is a prepared one-variable
// program; tol is an absolute x tolerance (with a two-ulp floor).
bool brentRoot(ode::PreparedReal& f, const std::string& var, double a, double b,
               double fa, double fb, double tol, double* out) {
    auto evalAt = [&](double x, bool* ok) {
        f.set(var, x);
        return f.eval(ok);
    };
    double c = a, fc = fa, d = b - a, e = d;
    for (int iter = 0; iter < 200; ++iter) {
        if ((fb > 0 && fc > 0) || (fb < 0 && fc < 0)) {
            c = a;
            fc = fa;
            d = b - a;
            e = d;
        }
        if (std::fabs(fc) < std::fabs(fb)) {
            a = b; b = c; c = a;
            fa = fb; fb = fc; fc = fa;
        }
        const double tol1 = 2.0 * std::numeric_limits<double>::epsilon() *
                                 std::fabs(b) + 0.5 * tol;
        const double xm = 0.5 * (c - b);
        if (std::fabs(xm) <= tol1 || fb == 0.0) {
            *out = b;
            return true;
        }
        if (std::fabs(e) >= tol1 && std::fabs(fa) > std::fabs(fb)) {
            const double s = fb / fa;
            double p = 0, q = 0;
            if (a == c) {
                p = 2.0 * xm * s;
                q = 1.0 - s;
            } else {
                q = fa / fc;
                const double r = fb / fc;
                p = s * (2.0 * xm * q * (q - r) - (b - a) * (r - 1.0));
                q = (q - 1.0) * (r - 1.0) * (s - 1.0);
            }
            if (p > 0) q = -q;
            p = std::fabs(p);
            const double min1 = 3.0 * xm * q - std::fabs(tol1 * q);
            const double min2 = std::fabs(e * q);
            if (2.0 * p < std::min(min1, min2)) {
                e = d;
                d = p / q;
            } else {
                d = xm;
                e = d;
            }
        } else {
            d = xm;
            e = d;
        }
        a = b;
        fa = fb;
        if (std::fabs(d) > tol1)
            b += d;
        else
            b += (xm >= 0.0 ? tol1 : -tol1);
        bool ok = false;
        fb = evalAt(b, &ok);
        if (!ok) return false;
    }
    *out = b;
    return std::isfinite(b);
}

bool isTerminatingDecimalDen(long long d) {
    while (d % 2 == 0) d /= 2;
    while (d % 5 == 0) d /= 5;
    return d == 1;
}

// Long decimal literals parse as exact rationals whose denominator is a large
// power of ten.  Exact integration and differentiation can overflow int64 on
// those coefficients, so compact them to a nearby rational with a small
// denominator.  Genuine fractions (with non-terminating denominators) and short
// decimals stay exact.
Ex compactDecimalCoefficients(const Ex& e) {
    if (!e) return e;
    if (e->isNum()) {
        const Rational& r = e->num;
        if (r.d > 1000000 && isTerminatingDecimalDen(r.d)) {
            try {
                return Num(Rational::fromDouble(r.toDouble(), 10000));
            } catch (...) {
                return e;
            }
        }
        return e;
    }
    if (e->args.empty()) return e;
    std::vector<Ex> args;
    args.reserve(e->args.size());
    bool changed = false;
    for (const auto& a : e->args) {
        Ex next = compactDecimalCoefficients(a);
        changed = changed || next != a;
        args.push_back(std::move(next));
    }
    if (!changed) return e;
    switch (e->kind) {
        case ode::Kind::Add: return ode::Add(args);
        case ode::Kind::Mul: return ode::Mul(args);
        case ode::Kind::Pow: return ode::Pow(args[0], args[1]);
        case ode::Kind::Func: return ode::Fn(e->name, args);
        default: return e;
    }
}

} // namespace

class CalculusPlugin final : public ISolverPlugin {
public:
    std::string name() const override { return "ExactCalculusPlugin"; }
    int priority() const override { return 48; }

    bool can_handle(const SolveRequest& req) const override {
        const std::string& a = req.requested_action;
        return a == "differentiate" || a == "integrate" || a == "limit" ||
               a == "sum" || a == "product" || a == "taylor" || a == "series" ||
               a == "subs" || a == "evalf" || a == "nsolve" ||
               a == "implicit_diff" || a == "parametric_diff" ||
               a == "series_test";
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
            const Ex compact = compactDecimalCoefficients(sub.expr);
            Ex d = ode::simplifyStrong(ode::diff(compact, var));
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
            const Ex compact = compactDecimalCoefficients(sub.expr);
            if (p.call_args.size() >= 4) {
                bool okLo = false, okHi = false;
                Ex lo = parsePoint(p.call_args[2], var, &okLo);
                Ex hi = parsePoint(p.call_args[3], var, &okHi);
                if (!okLo || !okHi) return {};
                return integrate(req, compact, var, true,
                                 compactDecimalCoefficients(lo),
                                 compactDecimalCoefficients(hi));
            }
            return integrate(req, compact, var, false, ode::Num(0), ode::Num(1));
        }

        if (p.is_call && (p.call == "implicit_diff" || p.call == "parametric_diff")) {
            if (p.call == "implicit_diff") {
                if (p.call_args.size() < 3) return {};
                detail::ParsedInput F = detail::parseInput(p.call_args[0], req.variable);
                if (!F.ok || !F.expr) return {};
                const std::string xvar = detail::trim(p.call_args[1]);
                const std::string yvar = detail::trim(p.call_args[2]);
                if (xvar.empty() || yvar.empty() || xvar == yvar) return {};
                int order = 1;
                if (p.call_args.size() >= 4) {
                    try { order = std::stoi(detail::trim(p.call_args[3])); }
                    catch (...) { order = 1; }
                }
                Ex Fx = ode::simplifyStrong(ode::diff(F.expr, xvar));
                Ex Fy = ode::simplifyStrong(ode::diff(F.expr, yvar));
                Ex yp = ode::simplifyStrong(ode::Mul(
                    ode::Num(-1), ode::Mul(Fx, ode::Pow(Fy, ode::Num(-1)))));
                Ex value = yp;
                if (order >= 2) {
                    Ex dydx = ode::simplifyStrong(ode::diff(yp, xvar));
                    Ex dydy = ode::simplifyStrong(ode::diff(yp, yvar));
                    value = ode::simplifyStrong(
                        ode::Add(dydx, ode::Mul(dydy, yp)));
                }
                auto out = detail::outcomeFor(req, value);
                detail::addStep(out, "Implicit differentiation",
                                value ? detail::latex(value) : "",
                                "calculus.implicit_diff");
                return out;
            }
            if (p.call_args.size() < 3) return {};
            detail::ParsedInput xs = detail::parseInput(p.call_args[0], req.variable);
            detail::ParsedInput ys = detail::parseInput(p.call_args[1], req.variable);
            if (!xs.ok || !ys.ok || !xs.expr || !ys.expr) return {};
            const std::string tvar = detail::trim(p.call_args[2]);
            if (tvar.empty()) return {};
            int order = 1;
            if (p.call_args.size() >= 4) {
                try { order = std::stoi(detail::trim(p.call_args[3])); }
                catch (...) { order = 1; }
            }
            Ex dx = ode::simplifyStrong(ode::diff(xs.expr, tvar));
            Ex dy = ode::simplifyStrong(ode::diff(ys.expr, tvar));
            Ex first = ode::simplifyStrong(
                ode::Mul(dy, ode::Pow(dx, ode::Num(-1))));
            Ex value = first;
            if (order >= 2) {
                Ex ddx = ode::simplifyStrong(ode::diff(dx, tvar));
                Ex ddy = ode::simplifyStrong(ode::diff(dy, tvar));
                Ex num = ode::simplifyStrong(
                    ode::Add(ode::Mul(dx, ddy),
                             ode::Mul(ode::Num(-1), ode::Mul(dy, ddx))));
                value = ode::simplifyStrong(
                    ode::Mul(num, ode::Pow(dx, ode::Num(-3))));
            }
            auto out = detail::outcomeFor(req, value);
            detail::addStep(out, "Parametric differentiation",
                            value ? detail::latex(value) : "",
                            "calculus.parametric_diff");
            return out;
        }

        if (p.is_call && p.call == "series_test") {
            if (p.call_args.size() < 2) return {};
            detail::ParsedInput sub = detail::parseInput(p.call_args[0], req.variable);
            if (!sub.ok || !sub.expr) return {};
            std::string spec = detail::trim(p.call_args[1]);
            std::string index = req.variable;
            Rational start(1);
            const size_t eq = spec.find('=');
            if (eq != std::string::npos) {
                index = detail::trim(spec.substr(0, eq));
                try {
                    start = Rational(std::stoll(detail::trim(spec.substr(eq + 1))));
                } catch (...) { return {}; }
            } else if (!spec.empty()) {
                index = spec;
            }
            if (p.call_args.size() >= 3 && !detail::trim(p.call_args[2]).empty()) {
                try {
                    start = Rational(std::stoll(detail::trim(p.call_args[2])));
                } catch (...) { return {}; }
            }
            if (index.empty()) index = "k";
            detail::ParsedInput term = detail::parseInput(p.call_args[0], index);
            if (!term.ok || !term.expr) return {};
            bool converges = false;
            std::string rule;
            if (!classifySeries(term.expr, index, start, &converges, &rule))
                return {};
            auto out = detail::outcomeFor(req,
                                          ode::Sym(converges ? "convergent"
                                                             : "divergent"));
            out.closed_form = true;
            out.result_expr = converges ? "convergent" : "divergent";
            out.result_latex = converges ? "\\text{convergent}" : "\\text{divergent}";
            out.result_ir = *detail::irFromExpr(
                ode::Sym(converges ? "convergent" : "divergent"));
            detail::addStep(out, "Convergence test",
                            converges ? "\\text{convergent}" : "\\text{divergent}",
                            rule);
            return out;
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
                if (Ex value =
                        alternatingHarmonicSum(core, coeff, index, start)) {
                    out.closed_form = true;
                    out.result_expr = detail::plain(value);
                    out.result_latex = detail::latex(value);
                    out.result_ir = *detail::irFromExpr(value);
                    detail::addStep(out, "Alternating harmonic series",
                                    detail::latex(value),
                                    "series.alternating_harmonic");
                    return out;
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

        if (p.is_call && (p.call == "nsolve" || p.call == "numeric_solve")) {
            if (p.call_args.empty()) return {};
            std::string var = req.variable;
            if (p.call_args.size() >= 2 && !detail::trim(p.call_args[1]).empty())
                var = detail::trim(p.call_args[1]);
            detail::ParsedInput sub = detail::parseInput(p.call_args[0], var);
            if (!sub.ok || !sub.expr) return {};
            Ex f = sub.expr; // a relation parses to lhs - rhs
            double lo = -20.0, hi = 20.0;
            if (p.call_args.size() >= 4) {
                try {
                    lo = std::stod(detail::trim(p.call_args[2]));
                    hi = std::stod(detail::trim(p.call_args[3]));
                } catch (...) {
                    return {};
                }
            }
            if (!(lo < hi) || !std::isfinite(lo) || !std::isfinite(hi)) return {};
            ode::PreparedReal prog(f);
            if (!prog.ok()) return {};
            auto evalAt = [&](double x, bool* ok) {
                prog.set(var, x);
                return prog.eval(ok);
            };
            const int steps = 2000;
            const double dx = (hi - lo) / steps;
            double root = 0;
            bool found = false;
            double prevX = lo, prevF = 0;
            bool hasPrev = false;
            // Prefer a bracket around/near the origin when several roots exist.
            double bestRoot = 0, bestDist = std::numeric_limits<double>::infinity();
            for (int i = 0; i <= steps; ++i) {
                const double x = lo + i * dx;
                bool ok = false;
                const double fx = evalAt(x, &ok);
                if (!ok) {
                    hasPrev = false;
                    continue;
                }
                if (fx == 0.0) {
                    if (std::fabs(x) < bestDist) {
                        bestDist = std::fabs(x);
                        bestRoot = x;
                        found = true;
                    }
                    hasPrev = true;
                    prevX = x;
                    prevF = fx;
                    continue;
                }
                if (hasPrev && std::isfinite(prevF) && prevF != 0.0 &&
                    ((prevF < 0 && fx > 0) || (prevF > 0 && fx < 0))) {
                    double r = 0;
                    if (brentRoot(prog, var, prevX, x, prevF, fx, 1e-12, &r)) {
                        if (std::fabs(r) < bestDist) {
                            bestDist = std::fabs(r);
                            bestRoot = r;
                            found = true;
                        }
                    }
                }
                prevX = x;
                prevF = fx;
                hasPrev = true;
            }
            if (!found) return {};
            root = bestRoot;
            // Residual check with the exact derivative of f at the root.
            bool fOk = false;
            const double fAtRoot = evalAt(root, &fOk);
            if (!fOk || !std::isfinite(fAtRoot)) return {};
            Ex df = ode::simplifyStrong(ode::diff(f, var));
            ode::PreparedReal dprog(df);
            double dAtRoot = 0.0;
            if (dprog.ok()) {
                dprog.set(var, root);
                bool dOk = false;
                dAtRoot = dprog.eval(&dOk);
                if (!dOk) dAtRoot = 0.0;
            }
            if (std::fabs(fAtRoot) > 1e-10 * (1.0 + std::fabs(dAtRoot))) return {};

            std::ostringstream oss;
            oss << std::setprecision(13) << root;
            SolveOutcome out;
            out.handled = true;
            out.closed_form = false;
            out.numeric_only = true;
            out.result_expr = oss.str();
            out.result_latex = oss.str();
            out.result_ir = req.input_ir;
            out.finite_solutions.push_back(oss.str());
            out.finite_solutions_latex.push_back(oss.str());
            detail::addStep(out, "Numerical root (Brent)", oss.str(),
                            "calculus.nsolve");
            out.next_actions = {"subs", "evalf"};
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
            Ex d = ode::simplifyStrong(
                ode::diff(compactDecimalCoefficients(p.expr), req.variable));
            auto out = detail::outcomeFor(req, d);
            detail::addStep(out, "Differentiate exactly", detail::latex(d), "calculus.diff");
            return out;
        }
        if (action == "limit") {
            return mapLimit(req, p.expr, req.variable, ode::Num(0), 0);
        }
        if (action == "integrate") {
            return integrate(req, compactDecimalCoefficients(p.expr), req.variable,
                             false, ode::Num(0), ode::Num(1));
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

std::unique_ptr<ISolverPlugin> makeCalculusPluginImpl() {
    return std::make_unique<CalculusPlugin>();
}

} // namespace calculus_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace calc_kernel
