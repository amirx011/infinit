// Phase 4 regression tests: higher-order symbolic ODEs, D-operator, log
// Frobenius, rational power series, singular solutions, Abel equations, Lie
// symmetries, Picard iteration and symbolic transforms.
#include "foundation/expression/expr.hpp"
#include "foundation/model/solver.hpp"
#include "foundation/numeric/numeric.hpp"
#include "workbenches/topics.hpp"

#include <cmath>
#include <complex>
#include <iostream>
#include <map>
#include <string>

using namespace ode;

static int failures = 0;

static void expect(bool condition, const std::string& what) {
    if (!condition) {
        ++failures;
        std::cout << "FAIL: " << what << "\n";
    }
}

static Result topic(const std::string& name,
                    const std::map<std::string, double>& nums = {},
                    const std::map<std::string, std::string>& strs = {}) {
    TopicRequest req;
    req.topic = name;
    req.lang = "en";
    req.nums = nums;
    req.strs = strs;
    return solveTopic(req);
}

static bool checksOk(const Result& r) {
    if (r.checks.empty()) return false;
    for (const auto& c : r.checks)
        if (!c.ok) return false;
    return true;
}

static bool hasCheck(const Result& r, const std::string& key) {
    for (const auto& c : r.checks)
        if (c.nameKey == key) return true;
    return false;
}

static bool hasWarning(const Result& r, const std::string& key) {
    for (const auto& w : r.warnings)
        if (w == key) return true;
    return false;
}

static std::string plain(const Ex& e) { return e ? toPlain(e) : std::string(); }

static bool near(double a, double b, double tol = 1e-6) {
    return std::isfinite(a) && std::isfinite(b) &&
           std::fabs(a - b) <= tol * (1.0 + std::fabs(b));
}

static void testHigherOrderOde() {
    // Non-homogeneous Cauchy-Euler of order 3 via the curriculum topic.
    {
        Result r = topic("euler_equations", {},
                         {{"equation", "x^3*y''' + x^2*y'' - 2*x*y' + 2*y = x^4"}});
        expect(r.ok, "order-3 non-homogeneous Cauchy-Euler solves");
        expect(r.verified, "order-3 Cauchy-Euler solution passes verification");
        expect(r.solution && plain(r.solution).find("C3") != std::string::npos,
               "order-3 solution carries three constants");
        expect(r.solution && plain(r.solution).find("x^4") != std::string::npos,
               "order-3 solution includes the polynomial particular term");
        bool residual = false;
        for (const auto& c : r.checks)
            if (c.nameKey == "check.substitution" || c.nameKey == "check.the_solution_satisfies_the_ode")
                residual = residual || c.ok;
        expect(checksOk(r), "Cauchy-Euler checks agree");
        (void)residual;
    }
    // Logarithmic Frobenius for a repeated indicial root.
    {
        Result r = topic("series_frobenius", {}, {{"p", "1/x"}, {"q", "0"}});
        expect(r.ok, "repeated-root Frobenius solves");
        expect(r.verified, "repeated-root Frobenius solution verifies");
        std::string joined;
        for (const auto& f : r.functions) joined += f;
        if (r.solution) joined += plain(r.solution);
        expect(joined.find("ln") != std::string::npos,
               "repeated root produces a logarithmic second solution");
        expect(joined.find("x") != std::string::npos,
               "repeated-root solution keeps the power-series factor");
    }
    // Logarithmic Frobenius at an integer resonance.
    {
        Result r = topic("series_frobenius", {}, {{"p", "-1/x"}, {"q", "1/x^2"}});
        expect(r.ok, "resonant Frobenius solves");
        expect(r.verified, "resonant Frobenius solution verifies");
        std::string joined;
        for (const auto& f : r.functions) joined += f;
        if (r.solution) joined += plain(r.solution);
        expect(joined.find("ln") != std::string::npos,
               "integer resonance produces a logarithmic solution");
    }
    // Rational-coefficient analytic power series via series division.
    {
        Result r = topic("series_power", {}, {{"p", "1/(1-x)"}, {"q", "1/(1+x)"}});
        expect(r.ok, "rational-coefficient power series solves");
        expect(r.verified, "rational-coefficient power series verifies");
    }
}

static void testSymbolicWorkbenches() {
    // D-operator and inverse operator.
    {
        Result r = topic("d_operator", {}, {{"operator", "D^2+1"}, {"f", "sin(x)"}});
        expect(r.ok, "D-operator resonant forcing solves");
        expect(r.verified, "D-operator solution checks pass");
        expect(hasCheck(r, "check.the_solution_satisfies_the_ode"),
               "D-operator checks the residual");
        expect(plain(r.solution).find("cos") != std::string::npos,
               "D^2+1 on sin(x) produces the resonant cos term");
    }
    {
        Result r = topic("inverse_operator", {},
                         {{"operator", "1/(D^2+1)"}, {"f", "exp(x)"}});
        expect(r.ok, "inverse operator 1/(D^2+1) solves");
        expect(r.verified, "inverse operator result verifies");
        expect(r.solution && near(evalReal(Mul(r.solution, Num(2)), {{"x", 0.3}}, nullptr),
                                   std::exp(0.3), 1e-9),
               "1/(D^2+1) exp(x) = exp(x)/2");
    }
    // Singular solutions: p-discriminant and c-discriminant substitution filter.
    {
        Result r = topic("singular_solutions", {},
                         {{"ode", "y = x*y' + (y')^2"}});
        expect(r.ok, "Clairaut singular solution found");
        expect(r.verified, "Clairaut singular branch passes substitution filter");
        expect(plain(r.solution) == "-1/4*x^2", "Clairaut envelope is y = -x^2/4");
        expect(!r.singular.empty(), "singular branch is listed");
    }
    {
        Result r = topic("singular_solutions", {},
                         {{"ode", "y = x*y' + (y')^2"},
                          {"family", "y = c*x + c^2"}});
        expect(r.ok, "c-discriminant singular solution found");
        expect(r.verified, "c-discriminant branch passes substitution filter");
        expect(plain(r.solution) == "-1/4*x^2",
               "c-discriminant envelope agrees with p-discriminant");
        bool listed = false;
        for (const auto& f : r.functions)
            if (f.find("c-discriminant") != std::string::npos) listed = true;
        expect(listed, "c-discriminant is reported");
    }
    // Abel equations: Chiellini invariant and canonical shift.
    {
        Result r = topic("abel_ode", {}, {{"ode", "y' = y^2 + y^3"}});
        expect(r.ok, "Abel equation with constant Chiellini invariant solves");
        expect(r.verified, "Abel implicit solution verifies");
        expect(hasCheck(r, "check.abel_identity") && checksOk(r),
               "Abel canonical form check passes");
        expect(plain(r.solution).find("ln") != std::string::npos,
               "Abel solution is an implicit quadrature");
    }
    {
        Result r = topic("abel_ode", {}, {{"ode", "y' = y^2 + x*y^3"}});
        expect(r.ok, "Abel equation with k=1 solves");
        expect(r.verified, "Abel k=1 solution verifies");
        expect(plain(r.solution).find("atan") != std::string::npos,
               "Abel k=1 quadrature includes arctan");
    }
    {
        Result r = topic("abel_ode", {}, {{"ode", "y' = x*y^2 + x^2*y^3"}});
        expect(r.ok, "non-Chiellini Abel equation still returns canonical diagnostics");
        expect(hasWarning(r, "not_chiellini"),
               "non-constant Chiellini invariant is reported as a warning");
    }
    // Lie point symmetries.
    {
        Result r = topic("lie_symmetry", {}, {{"ode", "y' = y/x"}});
        expect(r.ok, "scaling Lie symmetry solves y' = y/x");
        expect(r.verified, "Lie symmetry solution verifies");
        expect(r.solution && plain(r.solution).find("y") != std::string::npos,
               "Lie symmetry returns an implicit quadrature");
    }
    {
        Result r = topic("lie_symmetry", {},
                         {{"ode", "y' = y"}, {"xi", "1"}, {"eta", "0"}});
        expect(r.ok, "supplied translation symmetry is accepted");
        expect(r.verified, "supplied symmetry's implicit solution verifies");
    }
    // Picard-Lindelof iteration.
    {
        Result r = topic("picard_lindelof", {{"x0", 0.0}, {"y0", 1.0},
                                             {"iterations", 6}, {"x", 0.5}},
                         {{"ode", "y' = y"}});
        expect(r.ok, "Picard iteration for y' = y succeeds");
        expect(r.verified, "Picard iteration checks pass");
        expect(r.hasNumeric && near(r.numericValue, std::exp(0.5), 1e-3),
               "six Picard iterations approximate exp(0.5)");
    }
}

static void testTransforms() {
    // Laplace transform of a coupled linear system with forcing.
    {
        Result r = topic("laplace_system", {},
                         {{"A", "1, 2; 3, 2"},
                          {"y0", "1, 0"},
                          {"f", "0, exp(t)"}});
        expect(r.ok, "Laplace system with forcing solves");
        expect(r.verified, "Laplace system checks pass");
        expect(hasCheck(r, "check.initial_conditions"), "system checks y(0)");
        expect(hasCheck(r, "check.substitution"), "system checks the ODE residual");
        expect(r.functions.size() >= 2, "system lists both component solutions");
    }
    // Higher-order IVP through the general Laplace path.
    {
        Result r = topic("laplace_ivp", {{"order", 3.0}},
                         {{"coeffs", "1, 0, 0, 1"},
                          {"y0", "0"}, {"v0", "0"}, {"w0", "1"}, {"g", "0"}});
        expect(r.ok, "order-3 Laplace IVP solves");
        expect(r.verified, "order-3 Laplace IVP verifies");
        expect(plain(r.solution).find("exp") != std::string::npos &&
                   plain(r.solution).find("cos") != std::string::npos,
               "y''' + y = 0 with y''(0)=1 has exponential and trigonometric terms");
    }
    // Periodic Laplace formula.
    {
        Result r = topic("laplace_periodic",
                         {{"T", 3.14159265358979323846}}, {{"f", "cos(2*t)"}});
        expect(r.ok, "periodic cosine Laplace transform solves");
        expect(r.verified, "periodic cosine transform checks pass");
        expect(plain(r.solution).find("s^2 + 4") != std::string::npos,
               "periodic cos(2t) transform is s/(s^2+4)");
    }
    // Volterra integro-differential and integral equations.
    {
        Result r = topic("volterra", {{"lambda", 1.0}},
                         {{"ode", "y' = y"}, {"kernel", "1"},
                          {"f", "y"}, {"y0", "1"}});
        expect(r.ok, "Volterra integro-differential equation solves");
        expect(r.verified, "Volterra integro-differential checks pass");
    }
    {
        Result r = topic("volterra", {{"lambda", 1.0}},
                         {{"kind", "integral"}, {"kernel", "t"}, {"f", "1"}});
        expect(r.ok, "Volterra integral equation solves");
        expect(r.verified, "Volterra integral checks pass");
        bool nearCosh = false;
        if (r.solution) {
            bool ok = false;
            const double v = evalReal(r.solution, {{"t", 0.4}}, &ok);
            nearCosh = ok && near(v, std::cosh(0.4), 1e-7);
        }
        expect(nearCosh, "y = 1 + integral_0^t (t-s) y(s) ds gives cosh(t)");
    }
    // Symbolic Fourier table entries and conventions.
    {
        Result r = topic("fourier_symbolic", {{"sign", -1.0}},
                         {{"f", "exp(-x^2)"}});
        expect(r.ok, "Gaussian Fourier transform solves");
        expect(r.verified, "Gaussian Fourier transform verifies numerically");
        expect(plain(r.solution).find("sqrt(pi)") != std::string::npos,
               "Gaussian transform is sqrt(pi) exp(-w^2/4)");
    }
    {
        Result r = topic("fourier_symbolic", {},
                         {{"f", "1/(x^2+1)"}});
        expect(r.ok, "Lorentzian Fourier transform solves");
        expect(r.verified, "Lorentzian transform verifies");
        expect(plain(r.solution).find("pi") != std::string::npos &&
                   plain(r.solution).find("abs(w)") != std::string::npos,
               "Lorentzian transform is pi e^{-|w|}");
    }
    {
        Result r = topic("fourier_symbolic", {},
                         {{"f", "sin(x)/x"}});
        expect(r.ok, "sin(x)/x Fourier transform solves");
        expect(r.verified, "sinc table entry is accepted");
        expect(plain(r.solution).find("u(w + 1)") != std::string::npos &&
                   plain(r.solution).find("u(w - 1)") != std::string::npos,
               "sin(x)/x transforms to pi on |w| < 1");
    }
    {
        Result r = topic("fourier_symbolic", {}, {{"f", "rect(x)"}});
        expect(r.ok && r.verified, "rect(x) Fourier transform solves");
        expect(plain(r.solution).find("sin") != std::string::npos,
               "rect(x) transforms to 2 sin(w/2)/w");
    }
    {
        Result r = topic("fourier_symbolic", {}, {{"f", "rect(2*x+1)"}});
        expect(r.ok && r.verified, "shifted/scaled rect Fourier transform solves");
        expect(plain(r.solution).find("exp") != std::string::npos,
               "shifted rect retains a phase factor");
    }
    {
        Result r = topic("fourier_symbolic", {}, {{"f", "sinc(x)"}});
        expect(r.ok && r.verified, "sinc(x) Fourier transform solves");
        expect(plain(r.solution).find("u(w + 1)") != std::string::npos &&
                   plain(r.solution).find("u(w - 1)") != std::string::npos,
               "sinc(x) transforms to pi on |w| < 1");
    }
    {
        Result r = topic("fourier_symbolic", {}, {{"f", "sinc(2*x)"}});
        expect(r.ok && r.verified, "sinc(2x) Fourier transform solves");
        expect(plain(r.solution).find("1/2*pi") != std::string::npos &&
                   plain(r.solution).find("u(w + 2)") != std::string::npos,
               "sinc(2x) transforms to (pi/2) on |w| < 2");
    }
    {
        Result r = topic("fourier_symbolic", {}, {{"f", "sinc(x-1)"}});
        expect(r.ok && r.verified, "shifted sinc Fourier transform solves");
        expect(plain(r.solution).find("exp") != std::string::npos,
               "shifted sinc gains a phase factor");
    }
    {
        Result r = topic("fourier_symbolic", {},
                         {{"f", "exp(-2*abs(x-1))"}});
        expect(r.ok && r.verified, "shifted two-sided exponential transform solves");
        expect(plain(r.solution).find("exp(-i*w)") != std::string::npos &&
                   plain(r.solution).find("w^2 + 4") != std::string::npos,
               "exp(-2|x-1|) transforms to 4 e^{-iw}/(w^2+4)");
    }
    {
        Result r = topic("fourier_symbolic", {}, {{"f", "exp(-(2*x-1)^2)"}});
        expect(r.ok && r.verified, "shifted/scaled Gaussian transform verifies");
        expect(plain(r.solution).find("exp") != std::string::npos,
               "shifted/scaled Gaussian keeps exponential form");
    }
    {
        Result r = topic("fourier_symbolic", {},
                         {{"f", "derivative(exp(-x^2),x)"}});
        expect(r.ok && r.verified, "derivative Fourier rule applies");
        expect(plain(r.solution).find("i*w") != std::string::npos,
               "F{f'} = i w F{f}");
    }
    {
        Result r = topic("fourier_symbolic", {},
                         {{"f", "exp(-x^2)"}, {"convention", "unitary"}});
        expect(r.ok && r.verified, "unitary Fourier convention verifies");
        expect(plain(r.solution).find("sqrt") != std::string::npos,
               "unitary convention includes the 1/sqrt(2 pi) factor");
    }
    {
        Result r = topic("fourier_symbolic", {},
                         {{"f", "exp(-x^2)"}, {"convention", "frequency"}});
        expect(r.ok && r.verified, "frequency Fourier convention verifies");
        expect(plain(r.solution).find("pi") != std::string::npos,
               "frequency convention expresses the transform in 2*pi*w");
    }
    {
        Result r = topic("fourier_symbolic", {},
                         {{"f", "exp(-x^2)"}, {"convention", "unitary_frequency"}});
        expect(r.ok && r.verified, "unitary-frequency Fourier convention verifies");
    }
}

int main() {
    testHigherOrderOde();
    testSymbolicWorkbenches();
    testTransforms();
    if (failures) {
        std::cout << failures << " failure(s)\n";
        return 1;
    }
    std::cout << "advanced ODE/transform tests passed\n";
    return 0;
}
