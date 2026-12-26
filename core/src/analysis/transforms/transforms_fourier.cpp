// infinit — calculus workbench topics: convolution and Fourier transform implementation.
// SPDX-License-Identifier: Apache-2.0

#include "workbenches/internal.hpp"

namespace ode {

using namespace topics_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace topics_detail {

bool containsIntegralNode(const Ex& e) {
    if (!e) return false;
    if (e->isFunc("Integral")) return true;
    for (const auto& a : e->args) {
        if (containsIntegralNode(a)) return true;
    }
    return false;
}

double midpointIntegral(const Ex& f, const std::string& x, double a, double b, int n,
                        const std::map<std::string, double>& fixed) {
    if (!(b > a) || n < 1) return 0.0;
    const double h = (b - a) / n;
    bool ok = true;
    double sum = 0.0;
    for (int i = 0; i < n; ++i) {
        std::map<std::string, double> vars = fixed;
        vars[x] = a + (i + 0.5) * h;
        const double v = evalReal(f, vars, &ok);
        if (!ok) return std::numeric_limits<double>::quiet_NaN();
        sum += v;
    }
    return sum * h;
}

std::string complexStr(double re, double im) {
    if (std::fabs(im) < 1e-12) return numStr(re);
    if (std::fabs(re) < 1e-12) return numStr(im) + " i";
    return numStr(re) + (im < 0 ? " - " : " + ") + numStr(std::fabs(im)) + " i";
}

Result convolution(const TopicRequest& req, bool en) {
    Result r;
    baseId(r, "topic", "convolution", "t");
    const double t = req.number("t", 1.0);
    if (t < 0.0) {
        failCode(r, "bad_convolution_time");
        return r;
    }
    Ex f, g;
    if (!parseProfile(r, req.text("f", "t"), f, "convolution")) return r;
    if (!parseProfile(r, req.text("g", "sin(t)"), g, "convolution")) return r;
    r.normalized = Sym("(f * g)(t) = int_0^t f(tau) g(t - tau) dtau");

    const Ex ft = substitute(f, "t", Sym("tau"));
    const Ex gt = substitute(g, "t", Add(Sym("t"), Mul(Num(-1), Sym("tau"))));
    const Ex integrand = simplify(Mul(ft, gt));
    DomainIssue issue;
    if (t > 0.0 && checkDomain(integrand, "tau", {{"t", t}}, 0.0, t, &issue)) {
        failDomain(r, en, issue);
        return r;
    }

    const double numeric = t == 0.0
        ? 0.0
        : quadratureAdaptive(
              [&](double tau) {
                  bool ok = false;
                  return evalReal(integrand, {{"tau", tau}, {"t", t}}, &ok);
              }, 0.0, t, 1e-11);
    if (!std::isfinite(numeric)) {
        failCode(r, "not_integrable");
        return r;
    }

    // Try the exact antiderivative; fall back to the numeric value when the
    // integrator cannot close it.
    Ex exact;
    bool closed = false;
    Ex antiderivative = integrate(integrand, "tau", &closed);
    if (closed && antiderivative && !containsIntegralNode(antiderivative)) {
        exact = simplify(Add(substitute(antiderivative, "tau", Sym("t")),
                             Mul(Num(-1), substitute(antiderivative, "tau", Num(0)))));
    }
    if (exact) {
        bool exactOk = false;
        const double atT = evalReal(exact, {{"t", t}}, &exactOk);
        if (!exactOk || !std::isfinite(atT) ||
            std::fabs(atT - numeric) > 1e-6 * (1.0 + std::fabs(numeric))) {
            exact = nullptr;
        }
    }

    r.solution = exact ? exact : smartNum(numeric);
    r.hasNumeric = true;
    r.numericValue = numeric;
    r.point = "t=" + numStr(t);

    addStep(r, "step.title.write_the_convolution_definition",
            Sym("(f * g)(t) = int_0^t f(tau) g(t - tau) dtau"),
            "step.note.the_convolution_folds_one_function_onto_the_other");
    addStep(r, "step.title.form_the_integrand", integrand,
            "step.note.replace_t_by_tau_in_f_and_by_t_minus_tau_in_g");
    addStep(r, "step.title.evaluate_the_convolution", r.solution,
            "step.note.integrate_over_tau_from_zero_to_t", "",
            "t = " + numStr(t));

    // Simpson against the swapped midpoint rule: an independent quadrature
    // and the commutativity of convolution in one check.
    const Ex swapped = simplify(Mul(substitute(g, "t", Sym("tau")),
                                    substitute(f, "t", Add(Sym("t"), Mul(Num(-1), Sym("tau"))))));
    const double other = t == 0.0
        ? 0.0
        : midpointIntegral(swapped, "tau", 0.0, t, 4001, {{"t", t}});
    const bool convOk = std::isfinite(other) &&
                        std::fabs(other - numeric) <= 2e-6 * (1.0 + std::fabs(numeric));
    addCheck(r, "check.convolution_value", convOk, "", "",
             "integral = " + numStr(numeric) + ", swapped = " + numStr(other));
    return r;
}

// ---------------------------------------------------------------- Fourier transform
bool fourierWindow(const Ex& f, double w, double T, double& re, double& im) {
    const Ex cosine = Mul(f, cosEx(Mul(numEx(w), Sym("x"))));
    const Ex sine = Mul(f, sinEx(Mul(numEx(w), Sym("x"))));
    int intervals = 4000;
    if (T > 16.0 || std::fabs(w) > 4.0) {
        const double wanted = 2.0 * T * std::max(1.0, std::fabs(w)) * 8.0;
        intervals = (int)std::min(400000.0, std::max(4000.0, wanted));
    }
    if (intervals % 2) ++intervals;
    re = simpson(cosine, "x", -T, T, intervals);
    im = -simpson(sine, "x", -T, T, intervals);
    return std::isfinite(re) && std::isfinite(im);
}

Result fourierTransform(const TopicRequest& req, bool en) {
    Result r;
    baseId(r, "topic", "fourier_transform", "x");
    const double w = req.number("w", 1.0);
    Ex f;
    if (!parseProfile(r, req.text("f", "exp(-abs(x))"), f, "fourier transform")) return r;
    r.normalized = f;

    double re = 0.0, im = 0.0, prevRe = 0.0, prevIm = 0.0;
    bool converged = false;
    double T = 8.0;
    for (int step = 0; step < 10; ++step, T *= 2.0) {
        // A pole or runaway growth anywhere in the window means the integral
        // over the whole line cannot converge to a finite value.
        DomainIssue issue;
        if (checkDomain(f, "x", {}, -T, T, &issue, 801)) {
            r.ok = false;
            r.verified = false;
            r.errorCode = "fourier_not_convergent";
            r.errorDetail = issue.detail;
            return r;
        }
        if (!fourierWindow(f, w, T, re, im)) {
            r.ok = false;
            r.verified = false;
            r.errorCode = "fourier_not_convergent";
            r.errorDetail = "non-finite Fourier integral on [" + numStr(-T) + ", " +
                            numStr(T) + "]";
            return r;
        }
        if (step > 0) {
            const double tolRe = 2e-3 * std::fabs(re) + 1e-7;
            const double tolIm = 2e-3 * std::fabs(im) + 1e-7;
            if (std::fabs(re - prevRe) <= tolRe && std::fabs(im - prevIm) <= tolIm) {
                converged = true;
                break;
            }
        }
        prevRe = re;
        prevIm = im;
    }
    if (!converged) {
        r.ok = false;
        r.verified = false;
        r.errorCode = "fourier_not_convergent";
        r.errorDetail = "the windowed integral did not settle by T = " + numStr(T);
        return r;
    }

    const double magnitude = std::hypot(re, im);
    const double phase = std::atan2(im, re);
    r.solution = Sym(complexStr(re, im));
    r.hasNumeric = true;
    r.numericValue = magnitude;
    r.point = "w=" + numStr(w);

    addStep(r, "step.title.write_the_fourier_definition",
            Sym("F(w) = int_{-inf}^{inf} f(x) e^(-i w x) dx"),
            "step.note.eulers_formula_turns_the_complex_exponential_into_cosines_and_sines");
    addStep(r, "step.title.split_into_real_and_imaginary_parts",
            Sym("Re F(w) = " + numStr(re) + ",  Im F(w) = " + numStr(im)),
            "step.note.the_cosine_part_is_real_and_the_sine_part_is_imaginary");
    addStep(r, "step.title.evaluate_the_transform",
            Sym("F(" + numStr(w) + ") = " + complexStr(re, im)),
            "step.note.the_magnitude_and_phase_describe_the_complex_value", "",
            "|F| = " + numStr(magnitude) + ", phase = " + numStr(phase));

    // Independent quadrature for the real part: midpoint versus Simpson.
    const Ex cosine = Mul(f, cosEx(Mul(numEx(w), Sym("x"))));
    const double midRe = midpointIntegral(cosine, "x", -T, T, 4001);
    const bool valueOk = std::isfinite(midRe) &&
                         std::fabs(midRe - re) <= 1e-3 * (1e-6 + std::fabs(re));
    addCheck(r, "check.fourier_value", valueOk, "", "",
             "Simpson = " + numStr(re) + ", midpoint = " + numStr(midRe));

    // F(-w) is the complex conjugate of F(w).
    double negRe = 0.0, negIm = 0.0;
    const bool negOk = fourierWindow(f, -w, T, negRe, negIm);
    const bool symOk = negOk &&
                       std::fabs(negRe - re) <= 1e-3 * (1e-6 + std::fabs(re)) &&
                       std::fabs(negIm + im) <= 1e-3 * (1e-6 + std::fabs(im));
    addCheck(r, "check.fourier_symmetry", symOk, "", "",
             "F(-w) = " + complexStr(negRe, negIm));
    return r;
}

} // namespace topics_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
