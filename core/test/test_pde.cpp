// PDE curriculum topics: first-order transport, characteristics,
// classification and separation of variables.
//
// The tests cover several equation forms per topic and, where a closed form
// exists, compare the native answer with an independently evaluated formula.
#include "foundation/numeric/numeric.hpp"
#include "foundation/model/solver.hpp"
#include "workbenches/topics.hpp"

#include <cmath>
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

static Result solve(const std::string& topic, const std::map<std::string, double>& nums,
                    const std::map<std::string, std::string>& strs = {}) {
    TopicRequest req;
    req.topic = topic;
    req.lang = "en";
    req.nums = nums;
    req.strs = strs;
    return solveTopic(req);
}

static bool allChecksOk(const Result& r) {
    if (r.checks.empty()) return false;
    for (const auto& c : r.checks) {
        if (!c.ok) return false;
    }
    return true;
}

static bool hasStep(const Result& r, const std::string& titleKey) {
    for (const auto& s : r.steps) {
        if (s.titleKey == titleKey) return true;
    }
    return false;
}

static bool hasCheck(const Result& r, const std::string& nameKey) {
    for (const auto& c : r.checks) {
        if (c.nameKey == nameKey) return true;
    }
    return false;
}

static std::string plain(const Ex& e) { return e ? toPlain(e) : std::string(); }

// Evaluate an expression in x and y and compare with an expected value.
static bool closeAt(const Ex& e, double x, double y, double expected, double tol = 1e-7) {
    std::map<std::string, double> vars{{"x", x}, {"y", y}};
    bool ok = false;
    const double got = evalReal(e, vars, &ok);
    return ok && std::isfinite(got) && std::fabs(got - expected) <= tol * (1.0 + std::fabs(expected));
}

static void testFirstOrder() {
    // Pure transport: the profile is translated, not distorted.
    {
        Result r = solve("pde_first_order", {{"a", 1}, {"b", 1}, {"c", 0}},
                         {{"f", "sin(x)"}});
        expect(r.ok, "transport u_x + u_y = 0 solves");
        expect(plain(r.solution) == "sin(x - y)", "transport of sin(x) gives sin(x - y)");
        expect(allChecksOk(r), "transport residual and initial curve agree");
        expect(hasStep(r, "step.title.write_the_characteristic_system"),
               "transport shows the characteristic system");
    }
    // Constant source with a negative characteristic slope and a polynomial.
    {
        Result r = solve("pde_first_order", {{"a", 2}, {"b", -3}, {"c", 1}},
                         {{"f", "x^2"}});
        expect(r.ok, "2 u_x - 3 u_y = 1 solves");
        expect(closeAt(r.solution, 0.0, -3.0, 5.0),
               "2 u_x - 3 u_y = 1 evaluates at (0,-3)");
        expect(closeAt(r.solution, 1.0, 0.0, 1.0), "source solution keeps u(x,0) = x^2");
        expect(allChecksOk(r), "constant-source checks pass");
    }
    // a = 0: the flow is purely in y.
    {
        Result r = solve("pde_first_order", {{"a", 0}, {"b", 2}, {"c", 3}},
                         {{"f", "exp(x)"}});
        expect(r.ok, "u_y-only equation solves");
        expect(closeAt(r.solution, 0.0, 4.0, 1.0 + 6.0),
               "u_y-only solution is exp(x) + 3y/2");
    }
    // Negative source and an even profile.
    {
        Result r = solve("pde_first_order", {{"a", 1}, {"b", 2}, {"c", -4}},
                         {{"f", "cos(x)"}});
        expect(r.ok, "negative-source transport solves");
        expect(closeAt(r.solution, 0.3, 1.1, std::cos(0.3 - 0.55) - 2.2),
               "negative-source transport matches cos(x - y/2) - 2y");
    }
    // Differentiated profile: the residual must still vanish.
    {
        Result r = solve("pde_first_order", {{"a", -1}, {"b", 3}, {"c", 2}},
                         {{"f", "x^3 - 2*x"}});
        expect(r.ok, "cubic profile solves");
        expect(allChecksOk(r), "cubic profile residual is zero");
        expect(hasCheck(r, "check.initial_curve"), "cubic profile checks the initial curve");
    }
    // Degenerate data: the initial line is itself a characteristic.
    {
        Result r = solve("pde_first_order", {{"a", 1}, {"b", 0}, {"c", 1}},
                         {{"f", "x"}});
        expect(!r.ok, "b = 0 is refused");
        expect(r.errorCode == "degenerate_characteristics",
               "b = 0 reports degenerate_characteristics");
    }
    // A misspelled function is an input error, not a silent zero.
    {
        Result r = solve("pde_first_order", {{"a", 1}, {"b", 1}, {"c", 0}},
                         {{"f", "wibble(x)"}});
        expect(!r.ok, "unknown initial profile is refused");
        expect(r.errorCode == "unknown_function", "unknown profile reports unknown_function");
    }
}

static void testCharacteristics() {
    // Growth along the characteristics: u = e^y sin(x-y).
    {
        Result r = solve("pde_characteristics",
                         {{"a", 1}, {"b", 1}, {"p", 1}, {"q", 0}},
                         {{"f", "sin(x)"}});
        expect(r.ok, "u_x + u_y = u solves");
        expect(closeAt(r.solution, 0.4, 0.7, std::exp(0.7) * std::sin(-0.3)),
               "growth solution is e^y sin(x-y)");
        expect(allChecksOk(r), "growth residual and initial curve agree");
    }
    // Affine source with p ≠ 0: u + q/p grows exponentially.
    {
        Result r = solve("pde_characteristics",
                         {{"a", 2}, {"b", 1}, {"p", 3}, {"q", 1}},
                         {{"f", "x^2"}});
        expect(r.ok, "2 u_x + u_y = 3u + 1 solves");
        expect(closeAt(r.solution, 0.0, 1.0,
                       (4.0 + 1.0 / 3.0) * std::exp(3.0) - 1.0 / 3.0),
               "affine growth matches (f + 1/3) e^(3y) - 1/3");
        expect(allChecksOk(r), "affine growth checks pass");
    }
    // p = 0 reduces to the transport equation with source q.
    {
        Result r = solve("pde_characteristics",
                         {{"a", 1}, {"b", 1}, {"p", 0}, {"q", 2}},
                         {{"f", "x"}});
        expect(r.ok, "p = 0 characteristics solve");
        expect(closeAt(r.solution, 1.0, 3.0, 1.0 - 3.0 + 6.0),
               "p = 0 solution is f(x-y) + 2y");
    }
    // Decay (p < 0) and q = 0.
    {
        Result r = solve("pde_characteristics",
                         {{"a", -1}, {"b", 2}, {"p", -0.5}, {"q", 0}},
                         {{"f", "cos(x)"}});
        expect(r.ok, "decaying characteristics solve");
        expect(closeAt(r.solution, 0.2, 1.5,
                       std::cos(0.2 + 0.75) * std::exp(-0.375)),
               "decay solution is e^(-y/4) cos(x + y/2)");
    }
    // Negative q with a shifted profile.
    {
        Result r = solve("pde_characteristics",
                         {{"a", 3}, {"b", 1}, {"p", 2}, {"q", -4}},
                         {{"f", "x^2 + 1"}});
        expect(r.ok, "negative affine source solves");
        expect(allChecksOk(r), "negative affine source checks pass");
    }
    // Degenerate characteristic direction.
    {
        Result r = solve("pde_characteristics",
                         {{"a", 1}, {"b", 0}, {"p", 1}, {"q", 0}},
                         {{"f", "x"}});
        expect(!r.ok && r.errorCode == "degenerate_characteristics",
               "characteristics refuse b = 0");
    }
}

static void testClassification() {
    // Elliptic, parabolic and hyperbolic representative equations.
    {
        Result r = solve("pde_classify", {{"A", 1}, {"B", 0}, {"C", 1}});
        expect(r.ok, "Laplace equation solves");
        expect(plain(r.solution) == "elliptic", "Laplace equation is elliptic");
        expect(allChecksOk(r), "elliptic discriminant and canonical checks pass");
        expect(hasStep(r, "step.title.write_the_canonical_form"),
               "elliptic equation shows its canonical form");
    }
    {
        Result r = solve("pde_classify", {{"A", 1}, {"B", 2}, {"C", 1}});
        expect(r.ok, "parabolic equation solves");
        expect(plain(r.solution) == "parabolic", "u_xx + 2u_xy + u_yy is parabolic");
        expect(allChecksOk(r), "parabolic checks pass");
    }
    // A rotated parabolic form: the zero direction misses a coarse sampling
    // grid, so the check must use the exact eigenvalue instead.
    {
        Result r = solve("pde_classify", {{"A", 1}, {"B", 1}, {"C", 0.25}});
        expect(r.ok && plain(r.solution) == "parabolic",
               "u_xx + u_xy + u_yy/4 is parabolic");
        expect(allChecksOk(r),
               "rotated parabolic check does not miss the zero direction");
        bool canonical = false;
        for (const auto& s : r.steps) {
            if (s.titleKey == "step.title.write_the_canonical_form" &&
                toPlain(s.math).find("u_etaeta") != std::string::npos) {
                canonical = true;
            }
        }
        expect(canonical, "parabolic canonical form quotes u_etaeta");
    }
    {
        Result r = solve("pde_classify", {{"A", 1}, {"B", 4}, {"C", 1}});
        expect(r.ok, "hyperbolic equation solves");
        expect(plain(r.solution) == "hyperbolic", "u_xx + 4u_xy + u_yy is hyperbolic");
        expect(allChecksOk(r), "hyperbolic checks pass");
        expect(hasStep(r, "step.title.find_the_characteristic_curves"),
               "hyperbolic equation shows both characteristic families");
    }
    // Wave-like equation with a positive discriminant.
    {
        Result r = solve("pde_classify", {{"A", 1}, {"B", 0}, {"C", -1}});
        expect(r.ok && plain(r.solution) == "hyperbolic", "u_xx - u_yy is hyperbolic");
        expect(allChecksOk(r), "wave-like discriminant checks pass");
        bool coeff = false;
        for (const auto& s : r.steps) {
            if (s.titleKey == "step.title.write_the_canonical_form" &&
                toPlain(s.math).find("-4 u_xieta") != std::string::npos) {
                coeff = true;
            }
        }
        expect(coeff, "canonical form quotes the transformed mixed coefficient");
    }
    // A = 0 but B ≠ 0 is still hyperbolic.
    {
        Result r = solve("pde_classify", {{"A", 0}, {"B", 2}, {"C", 1}});
        expect(r.ok && plain(r.solution) == "hyperbolic",
               "2u_xy + u_yy is hyperbolic");
        expect(allChecksOk(r), "A = 0 canonical check passes");
    }
    // A = B = 0 leaves only u_yy.
    {
        Result r = solve("pde_classify", {{"A", 0}, {"B", 0}, {"C", 1}});
        expect(r.ok && plain(r.solution) == "parabolic",
               "u_yy = 0 is parabolic");
        expect(allChecksOk(r), "degenerate parabolic check passes");
    }
    // Lower-order terms do not change the type.
    {
        Result r = solve("pde_classify",
                         {{"A", 1}, {"B", 0}, {"C", 1}, {"D", 5}, {"E", -2}, {"F", 7}});
        expect(r.ok && plain(r.solution) == "elliptic",
               "lower-order terms keep the equation elliptic");
        expect(allChecksOk(r), "lower-order terms keep all checks green");
    }
    // Elliptic with unequal coefficients.
    {
        Result r = solve("pde_classify", {{"A", 2}, {"B", 0}, {"C", 8}});
        expect(r.ok && plain(r.solution) == "elliptic", "2u_xx + 8u_yy is elliptic");
        expect(allChecksOk(r), "unequal elliptic coefficients check out");
    }
    // No principal part at all.
    {
        Result r = solve("pde_classify",
                         {{"A", 0}, {"B", 0}, {"C", 0}, {"D", 1}, {"E", 1}, {"F", 1}});
        expect(!r.ok && r.errorCode == "bad_principal_part",
               "zero principal part is refused");
    }
}

static void testSeparation() {
    // Laplace: sinh and cosh in y.
    {
        Result r = solve("pde_separation",
                         {{"A", 1}, {"C", 1}, {"L", 3.141592653589793}, {"n", 1}});
        expect(r.ok, "separation for Laplace solves");
        const std::string s = plain(r.solution);
        expect(s.find("sinh(y)") != std::string::npos, "Laplace modes use sinh(y)");
        expect(s.find("cosh(y)") != std::string::npos, "Laplace modes use cosh(y)");
        expect(s.find("sin(x)") != std::string::npos, "Laplace modes use sin(x)");
        expect(allChecksOk(r), "mode residual and eigenfunction checks pass");
    }
    // A/C < 0: oscillatory in y.
    {
        Result r = solve("pde_separation",
                         {{"A", -1}, {"C", 1}, {"L", 3.141592653589793}, {"n", 1}});
        expect(r.ok, "oscillatory separation solves");
        const std::string s = plain(r.solution);
        expect(s.find("cos(y)") != std::string::npos, "A/C < 0 uses cos(y)");
        expect(s.find("sin(y)") != std::string::npos, "A/C < 0 uses sin(y)");
        expect(allChecksOk(r), "oscillatory checks pass");
    }
    // Unequal coefficients and two modes.
    {
        Result r = solve("pde_separation",
                         {{"A", 4}, {"C", 1}, {"L", 2}, {"n", 2}});
        expect(r.ok, "two-mode separation solves");
        const std::string s = plain(r.solution);
        expect(s.find("A_1") != std::string::npos && s.find("A_2") != std::string::npos,
               "two modes carry independent coefficients");
        expect(s.find("sinh(2") != std::string::npos,
               "frequency ratio A/C = 4 gives sinh(2 ...)");
    }
    // L is not pi: the eigenfunctions must still vanish at both ends.
    {
        Result r = solve("pde_separation", {{"A", 1}, {"C", 4}, {"L", 1.5}, {"n", 3}});
        expect(r.ok, "separation with L = 1.5 solves");
        const std::string s = plain(r.solution);
        expect(s.find("A_3") != std::string::npos, "three modes are shown");
        expect(allChecksOk(r), "boundary values vanish for L = 1.5");
    }
    // Truncated series with a single mode still satisfies the PDE.
    {
        Result r = solve("pde_separation",
                         {{"A", 1}, {"C", 1}, {"L", 3.141592653589793}, {"n", 1}});
        expect(r.ok && hasCheck(r, "check.pde_residual"),
               "the first mode carries an independent residual check");
    }
    // Degenerate coefficients and lengths.
    {
        Result r = solve("pde_separation", {{"A", 1}, {"C", 0}, {"L", 1}, {"n", 1}});
        expect(!r.ok && r.errorCode == "bad_principal_part",
               "C = 0 is refused by separation");
    }
    {
        Result r = solve("pde_separation", {{"A", 1}, {"C", 1}, {"L", 0}, {"n", 1}});
        expect(!r.ok && r.errorCode == "bad_length", "L = 0 is refused by separation");
    }
}

// ---------------------------------------------------------------- series PDEs
// The heat, wave and Laplace topics share the same sine-series machinery as
// the Fourier topic; these tests pin down that it validates its input and
// reports real boundary values.
static void testSeriesPdes() {
    const double pi = 3.141592653589793;
    {
        Result r = solve("heat", {{"alpha", 1}, {"L", pi}, {"n", 3}},
                         {{"f", "sin(pi*x/L)"}});
        expect(r.ok, "heat equation with its default profile solves");
        expect(plain(r.solution).find("exp(-t)") != std::string::npos,
               "the first heat mode decays as exp(-t)");
        expect(allChecksOk(r), "heat boundary check is computed");
    }
    {
        Result r = solve("heat", {{"alpha", 1}, {"L", pi}, {"n", 3}},
                         {{"f", "tan(x)"}});
        expect(!r.ok && (r.errorCode == "singular" || r.errorCode == "not_integrable"),
               "heat refuses a profile with a pole");
    }
    {
        Result r = solve("wave", {{"a", 1}, {"L", pi}, {"n", 3}},
                         {{"f", "x^2"}});
        expect(r.ok, "wave equation with x^2 solves");
        expect(plain(r.solution).find("cos(t)") != std::string::npos,
               "the first wave mode oscillates as cos(t)");
        expect(allChecksOk(r), "wave boundary check is computed");
    }
    {
        Result r = solve("wave", {{"a", 1}, {"L", pi}, {"n", 3}},
                         {{"f", "sec(x)"}});
        expect(!r.ok && (r.errorCode == "singular" || r.errorCode == "not_integrable"),
               "wave refuses a profile with a pole");
    }
    {
        Result r = solve("laplace_pde", {{"a", pi}, {"b", pi}, {"n", 2}},
                         {{"f", "sin(pi*x/a)"}});
        expect(r.ok, "Laplace on a square solves");
        expect(plain(r.solution).find("sinh") != std::string::npos,
               "the Laplace solution uses sinh in y");
        expect(allChecksOk(r), "Laplace boundary check is computed");
    }
    {
        Result r = solve("laplace_pde", {{"a", pi}, {"b", pi}, {"n", 2}},
                         {{"f", "1/(x - 1)"}});
        expect(!r.ok && (r.errorCode == "singular" || r.errorCode == "not_integrable"),
               "Laplace refuses a profile with an interior pole");
    }
    {
        Result r = solve("heat", {{"alpha", 1}, {"L", -1}, {"n", 2}},
                         {{"f", "x"}});
        expect(!r.ok && r.errorCode == "bad_length",
               "a negative heat length is refused");
    }
    {
        Result r = solve("laplace_pde", {{"a", 0}, {"b", 1}, {"n", 2}},
                         {{"f", "x"}});
        expect(!r.ok && r.errorCode == "bad_sides",
               "a zero Laplace side is refused");
    }
}

// ---------------------------------------------------------------- free-form PDEs
// The notebook sends one textbook string (equation plus conditions) and the
// front-end maps it onto the workbenches above.
static void testFreeFormPdes() {
    {
        Result r = solvePDE("u_t = 4*u_xx, u(x,0)=sin(x), u(0,t)=u(pi,t)=0");
        expect(r.ok && r.mode == "pde" && r.typeId == "heat",
               "free-form heat equation dispatches to the heat workbench");
        expect(plain(r.solution).find("exp(-4*t)*sin(x)") != std::string::npos,
               "heat equation with alpha = 4 decays as exp(-4t) sin(x)");
        expect(hasStep(r, "step.title.separate_the_variables"),
               "free-form heat keeps the localized proof steps");
    }
    {
        // Unicode partials and superscript orders.
        Result r = solvePDE(
            "\xE2\x88\x82u/\xE2\x88\x82t = \xE2\x88\x82\xC2\xB2u/"
            "\xE2\x88\x82x\xC2\xB2, u(x,0)=sin(x), u(0,t)=u(pi,t)=0");
        expect(r.ok && r.typeId == "heat",
               "unicode partial-derivative notation is accepted");
        expect(plain(r.solution) == "exp(-t)*sin(x)",
               "unicode heat equation gives exp(-t) sin(x)");
    }
    {
        Result r = solvePDE(
            "u_tt = 4*u_xx, u(x,0)=sin(3*x), u_t(x,0)=0, "
            "u(0,t)=u(pi,t)=0");
        expect(r.ok && r.typeId == "wave",
               "free-form wave equation dispatches to the wave workbench");
        expect(plain(r.solution).find("cos(6*t)*sin(3*x)") != std::string::npos,
               "wave equation with a = 2 and mode 3 oscillates as cos(6t) sin(3x)");
    }
    {
        Result r = solvePDE(
            "u_xx + u_yy = 0, u(0,y)=0, u(1,y)=0, u(x,0)=0, "
            "u(x,1)=sin(pi*x)");
        expect(r.ok && r.typeId == "laplace_pde",
               "Dirichlet Laplace problem with numeric sides solves");
        expect(plain(r.solution).find("sinh") != std::string::npos,
               "Laplace solution uses the sinh factor");
    }
    {
        Result r = solvePDE(
            "u_xx + u_yy = 0, u(0,y)=0, u(pi,y)=0, u(x,0)=0, "
            "u(x,pi)=sin(x)");
        expect(r.ok && plain(r.solution) == "sin(x)*sinh(y)/sinh(pi)",
               "Laplace on the unit square recovers sin(x)sinh(y)/sinh(pi)");
    }
    {
        Result r = solvePDE(
            "2*u_xx + u_yy = 0, u(0,y)=0, u(pi,y)=0");
        expect(r.ok && r.typeId == "pde_separation",
               "unequal Laplacian coefficients use the separation workbench");
    }
    {
        Result r = solvePDE("u_t + 2*u_x = 0, u(x,0)=sin(x)");
        expect(r.ok && r.typeId == "pde_first_order",
               "first-order equation in (x,t) dispatches to transport");
        expect(plain(r.solution).find("t") != std::string::npos &&
                   plain(r.solution).find("sin") != std::string::npos,
               "transport keeps the time variable in the answer");
    }
    {
        Result r = solvePDE("u_x + u_y = 2, u(x,0)=x^2");
        expect(r.ok && r.typeId == "pde_first_order",
               "transport with a constant source solves");
        expect(plain(r.solution).find("y") != std::string::npos,
               "constant source contributes a y term");
    }
    {
        Result r = solvePDE("u_x + u_y = u + 1, u(x,0)=x");
        expect(r.ok && r.typeId == "pde_characteristics",
               "nonzero growth term uses the characteristics workbench");
        expect(plain(r.solution).find("exp(y)") != std::string::npos,
               "growth along characteristics produces exp(y)");
    }
    {
        Result r = solvePDE("u_xx + 4*u_xy + 4*u_yy = 0");
        expect(r.ok && r.typeId == "pde_parabolic",
               "parabolic classification uses the discriminant");
    }
    {
        Result r = solvePDE(
            "d\xC2\xB2u/dx\xC2\xB2 + d\xC2\xB2u/dy\xC2\xB2 = 0, "
            "u(0,y)=0, u(pi,y)=0, u(x,0)=0, u(x,pi)=sin(x)");
        expect(r.ok && r.typeId == "laplace_pde",
               "Leibniz partial notation is accepted");
    }
    {
        Result r = solvePDE("u_{xx} + u_{yy} = 0");
        expect(r.ok && r.typeId == "laplace_pde",
               "braced subscripts are accepted");
    }
    {
        // Symbolic side names (`L`, `a`) may appear in the profile too.
        Result r = solvePDE(
            "u_t = u_xx, u(x,0)=sin(pi*x/a), u(0,t)=u(a,t)=0");
        expect(r.ok && plain(r.solution) == "exp(-t)*sin(x)",
               "heat profile using a symbolic side length solves");
    }
    {
        Result r = solvePDE(
            "u_tt = u_xx, u(x,0)=sin(pi*x/a), u_t(x,0)=0, "
            "u(0,t)=u(a,t)=0");
        expect(r.ok && plain(r.solution) == "cos(t)*sin(x)",
               "wave profile using a symbolic side length solves");
    }
    {
        Result r = solvePDE(
            "u_xx + u_yy = 0, u(0,y)=0, u(L,y)=0, u(x,0)=0, "
            "u(x,pi)=sin(pi*x/L)");
        expect(r.ok && plain(r.solution) == "sin(x)*sinh(y)/sinh(pi)",
               "Laplace profile using a symbolic side length solves");
    }
    {
        Result r = solvePDE(
            "u_xx + u_yy = 0, u(0,y)=0, u(pi,y)=0, u(x,0)=0, "
            "u(x,pi)=0");
        expect(r.ok && plain(r.solution) == "0",
               "Laplace with zero boundary data returns the zero solution");
    }
    // Polar/spherical natural syntax routes to the advanced workbenches.
    {
        Result r = solvePDE(
            "u_rr + (1/r)*u_r + (1/r^2)*u_thetatheta = 0, "
            "u(1,theta)=sin(theta)");
        expect(r.ok && r.typeId == "pde_disk",
               "polar Laplace on a disk routes to pde_disk");
        expect(allChecksOk(r), "free-form disk Laplace checks pass");
    }
    {
        Result r = solvePDE(
            "u_rr + (1/r)*u_r + (1/r^2)*u_thetatheta = 0, "
            "u(1,theta)=0, u(2,theta)=sin(theta)");
        expect(r.ok && r.typeId == "pde_annulus",
               "polar Laplace on an annulus routes to pde_annulus");
        expect(allChecksOk(r), "free-form annulus Laplace checks pass");
    }
    {
        Result r = solvePDE(
            "u_rr + (2/r)*u_r + (1/r^2)*u_thetatheta + "
            "cot(theta)/r^2*u_theta = 0, u(1,theta)=cos(theta)");
        expect(r.ok && r.typeId == "pde_sphere",
               "spherical Laplace routes to pde_sphere");
        expect(allChecksOk(r), "free-form sphere Laplace checks pass");
    }
    {
        Result r = solvePDE(
            "u_rr + (1/r)*u_r + (1/r^2)*u_thetatheta = -4, u(1,theta)=0");
        expect(r.ok && r.typeId == "pde_poisson",
               "polar Poisson on a disk routes to pde_poisson");
        expect(allChecksOk(r), "free-form disk Poisson checks pass");
    }
    {
        Result r = solvePDE(
            "u_rr + (1/r)*u_r + (1/r^2)*u_thetatheta + 4*u = sin(theta), "
            "u(1,theta)=0");
        expect(r.ok && r.typeId == "pde_helmholtz",
               "polar Helmholtz on a disk routes to pde_helmholtz");
        expect(allChecksOk(r), "free-form disk Helmholtz checks pass");
    }
    {
        Result r = solvePDE("u_t = u_xx, u(x,0)=exp(-x^2)");
        expect(r.ok && r.typeId == "pde_heat_kernel",
               "whole-line heat with no boundaries routes to the heat kernel");
        expect(plain(r.solution).find("4*t + 1") != std::string::npos,
               "Gaussian heat profile widens as 1 + 4 alpha^2 t");
        expect(allChecksOk(r), "free-form heat kernel checks pass");
    }
    {
        Result r = solvePDE("u_t + (2*u+1)*u_x = 0, u(x,0)=sin(x)");
        expect(r.ok && r.typeId == "pde_quasilinear",
               "affine quasilinear transport routes to pde_quasilinear");
        expect(allChecksOk(r), "free-form quasilinear checks pass");
    }
    // Refusals are explicit, never a guessed answer.
    {
        Result r = solvePDE("u_x^2 + u_yy = 0");
        expect(!r.ok && r.errorCode == "unsupported_form",
               "nonlinear PDE is refused as unsupported_form");
    }
    {
        Result r = solvePDE("u_xxx = 0");
        expect(!r.ok && r.errorCode == "unsupported_form",
               "third-order PDE is refused");
    }
    {
        Result r = solvePDE("u_x = 0");
        expect(!r.ok && r.errorCode == "degenerate_characteristics",
               "missing transverse derivative is degenerate");
    }
    {
        Result r = solvePDE("u_xx + u_yy = 0, u(0,y)=5");
        expect(!r.ok && r.errorCode == "unsupported_form",
               "non-homogeneous side data is refused");
    }
    {
        Result r = solvePDE(
            "u_tt = 4*u_xx, u(x,0)=sin(x), u_t(x,0)=1");
        expect(r.ok && r.typeId == "wave_derivation",
               "nonzero initial velocity without boundaries uses d'Alembert");
        expect(allChecksOk(r),
               "infinite-line wave with nonzero initial velocity verifies");
    }
    {
        Result r = solvePDE(
            "u_tt = 4*u_xx, u(x,0)=sin(x), u_t(x,0)=sin(x), "
            "u(0,t)=u(pi,t)=0");
        expect(r.ok && r.typeId == "wave",
               "nonzero initial velocity with boundaries uses the wave series");
        expect(hasCheck(r, "check.initial_velocity") && allChecksOk(r),
               "finite-domain wave verifies its initial velocity");
    }
    {
        Result r = solvePDE(
            "u_t = u_xx + sin(x), u(x,0)=0, u(0,t)=u(pi,t)=0");
        expect(r.ok && r.typeId == "heat", "inhomogeneous heat equation solves");
        expect(plain(r.solution).find("exp(-t)") != std::string::npos,
               "heat source produces the expected transient");
        expect(allChecksOk(r), "inhomogeneous heat checks pass");
    }
    {
        Result r = solvePDE(
            "u_tt = u_xx + sin(x), u(x,0)=0, u_t(x,0)=0, "
            "u(0,t)=u(pi,t)=0");
        expect(r.ok && r.typeId == "wave", "inhomogeneous wave equation solves");
        expect(plain(r.solution).find("cos(t)") != std::string::npos,
               "wave source produces the expected forced mode");
        expect(allChecksOk(r), "inhomogeneous wave checks pass");
    }
    {
        Result r = solvePDE(
            "u_xx + u_yy = -2*sin(x)*sin(y), u(0,y)=0, u(pi,y)=0, "
            "u(x,0)=0, u(x,pi)=0");
        expect(r.ok && r.typeId == "pde_poisson", "free-form Poisson solves");
        expect(plain(r.solution) == "sin(x)*sin(y)",
               "Poisson recovers sin(x)sin(y)");
        expect(allChecksOk(r), "free-form Poisson checks pass");
    }
    {
        Result r = solvePDE(
            "u_xx + u_yy + 4*u = sin(x)*sin(y), u(0,y)=0, u(pi,y)=0, "
            "u(x,0)=0, u(x,pi)=0");
        expect(r.ok && r.typeId == "pde_helmholtz",
               "free-form Helmholtz solves");
        expect(allChecksOk(r), "free-form Helmholtz checks pass");
    }
    {
        Result r = solvePDE("u_t + u*u_x = 0, u(x,0)=sin(x)");
        expect(r.ok && r.typeId == "pde_burgers",
               "free-form Burgers routes to the shock-time workbench");
        expect(allChecksOk(r), "free-form Burgers checks pass");
    }
    {
        Result r = solvePDE(
            "u_t = u_xx, u(x,0)=sin(x), u(0,t)=1");
        expect(!r.ok && r.errorCode == "unsupported_form",
               "nonzero heat boundary is refused");
    }
    {
        Result r = solvePDE("u_t + u_x = 0");
        expect(r.ok && r.typeId == "pde_first_order",
               "a PDE without extra data uses the workbench default profile");
    }
    {
        Result r = solvePDE("u_t = u_xx, u(x,t)=sin(x)");
        expect(!r.ok && r.errorCode == "unsupported_form",
               "a condition that is not on an initial/boundary line is refused");
    }
    {
        Result r = solvePDE("u_t");
        expect(!r.ok && r.errorCode == "bad_expression",
               "a PDE must contain an equation");
    }
}


static void testAdvancedPdes() {
    // Burgers: sin(x) has min f' = -1, so t_s = 1.
    {
        Result r = solve("pde_burgers", {});
        expect(r.ok, "Burgers with sin(x) solves");
        bool valueOk = false;
        const double v = evalReal(r.value, {}, &valueOk);
        expect(valueOk && std::fabs(v - 1.0) < 1e-6,
               "Burgers shock time for sin(x) is 1");
        expect(allChecksOk(r), "Burgers residual and shock checks pass");
        expect(hasStep(r, "step.title.find_the_characteristic_curves"),
               "Burgers shows the characteristic curves");
    }
    {
        Result r = solve("pde_burgers", {{"c", -1}}, {{"f", "sin(x)"}});
        expect(r.ok, "Burgers with negative speed solves");
        bool valueOk = false;
        const double v = evalReal(r.value, {}, &valueOk);
        expect(valueOk && std::fabs(v - 1.0) < 1e-6,
               "negative speed still gives shock time 1 for sin(x)");
        expect(allChecksOk(r), "negative-speed Burgers checks pass");
    }
    {
        Result r = solve("pde_burgers", {{"xmin", 0}, {"xmax", 3}},
                         {{"f", "x - 0.5*x^2"}});
        expect(r.ok, "Burgers with a quadratic profile solves");
        bool valueOk = false;
        const double v = evalReal(r.value, {}, &valueOk);
        // min f' = 1 - x = -2 at x = 3, so t_s = 0.5.
        expect(valueOk && std::fabs(v - 0.5) < 1e-5,
               "quadratic profile shock time matches -1/min f'");
    }
    {
        Result r = solve("pde_quasilinear", {},
                         {{"speed", "2*u + 1"}, {"f", "sin(x)"}});
        expect(r.ok, "affine quasilinear transport solves");
        bool valueOk = false;
        const double v = evalReal(r.value, {}, &valueOk);
        expect(valueOk && std::fabs(v - 0.5) < 1e-6,
               "speed 2u+1 gives shock time 1/2");
        expect(allChecksOk(r), "quasilinear checks pass");
    }
    {
        Result r = solve("pde_quasilinear", {}, {{"speed", "u^2"}});
        expect(!r.ok && r.errorCode == "unsupported_form",
               "non-affine speed is refused honestly");
    }

    // Disk and annulus Laplace problems.
    {
        Result r = solve("pde_disk", {{"R", 2}}, {{"f", "sin(theta)"}});
        expect(r.ok, "disk Laplace problem solves");
        expect(plain(r.solution).find("r") != std::string::npos &&
                   plain(r.solution).find("sin(theta)") != std::string::npos,
               "disk harmonic mode is proportional to r sin(theta)");
        expect(allChecksOk(r), "disk boundary and polar residual checks pass");
    }
    {
        Result r = solve("pde_annulus", {{"R1", 1}, {"R2", 2}},
                         {{"f1", "0"}, {"f2", "sin(theta)"}});
        expect(r.ok, "annulus Laplace problem solves");
        expect(allChecksOk(r), "annulus boundary and polar residual checks pass");
    }
    {
        Result r = solve("pde_annulus", {{"R1", 2}, {"R2", 1}});
        expect(!r.ok && r.errorCode == "bad_length",
               "annulus refuses an inverted radial range");
    }
    {
        Result r = solve("pde_disk", {{"R", 2}, {"bc", 1}},
                         {{"bc", "neumann"}, {"f", "cos(theta)"}});
        expect(r.ok, "disk Neumann problem solves");
        expect(plain(r.solution).find("r") != std::string::npos &&
                   plain(r.solution).find("cos(theta)") != std::string::npos,
               "disk Neumann mode grows linearly in r");
        expect(allChecksOk(r), "disk Neumann boundary and residual checks pass");
    }
    {
        Result r = solve("pde_disk", {},
                         {{"bc", "neumann"}, {"f", "1"}});
        expect(!r.ok && r.errorCode == "incompatible_boundary_data",
               "disk Neumann data with nonzero mean are refused");
    }
    {
        Result r = solve("pde_annulus",
                         {{"R1", 1}, {"R2", 2}, {"bc", 1}},
                         {{"bc", "neumann"}, {"f1", "cos(theta)"},
                          {"f2", "2*cos(theta)"}});
        expect(r.ok, "annulus Neumann problem solves");
        expect(allChecksOk(r), "annulus Neumann boundary and residual checks pass");
    }
    {
        Result r = solve("pde_annulus",
                         {{"R1", 1}, {"R2", 2}},
                         {{"bc", "dirichlet_neumann"}, {"f1", "0"},
                          {"f2", "cos(theta)"}});
        expect(r.ok, "mixed annulus problem solves");
        expect(allChecksOk(r), "mixed annulus boundary and residual checks pass");
    }
    {
        Result r = solve("pde_annulus",
                         {{"R1", 1}, {"R2", 2}},
                         {{"bc", "neumann"}, {"f1", "1"}, {"f2", "1"}});
        expect(!r.ok && r.errorCode == "incompatible_boundary_data",
               "annulus Neumann compatibility condition is enforced");
    }

    // Circular membrane heat and wave (with initial velocity).
    {
        Result r = solve("pde_membrane", {{"N", 8}}, {{"f", "1 - r^2/R^2"}});
        expect(r.ok, "circular membrane heat problem solves");
        expect(allChecksOk(r), "membrane heat checks pass");
    }
    {
        Result r = solve("pde_membrane", {{"N", 8}},
                         {{"kind", "wave"}, {"f", "1 - r^2/R^2"}, {"g", "r"}});
        expect(r.ok, "circular membrane wave with initial velocity solves");
        expect(hasCheck(r, "check.initial_velocity"),
               "membrane wave reports its initial-velocity check");
        expect(allChecksOk(r), "membrane wave checks pass");
    }

    // Axisymmetric Laplace on a sphere.
    {
        Result r = solve("pde_sphere", {{"R", 2}}, {{"f", "cos(theta)"}});
        expect(r.ok, "spherical Laplace problem solves");
        expect(plain(r.solution).find("cos(theta)") != std::string::npos,
               "spherical mode P_1 gives r cos(theta)");
        expect(allChecksOk(r), "sphere boundary, residual and Legendre checks pass");
    }

    // Poisson and Helmholtz on rectangles and disks.
    {
        Result r = solve("pde_poisson", {},
                         {{"f", "-2*sin(x)*sin(y)"}});
        expect(r.ok, "symbolic rectangle Poisson solves");
        expect(plain(r.solution) == "sin(x)*sin(y)",
               "rectangle Poisson with -2 sin(x)sin(y) gives sin(x)sin(y)");
        expect(allChecksOk(r), "rectangle Poisson checks pass");
    }
    {
        Result r = solve("pde_poisson", {{"R", 1}, {"N", 14}, {"m", 2}},
                         {{"domain", "disk"}, {"f", "-4"}});
        expect(r.ok, "disk Poisson solves with Bessel eigenfunctions");
        bool valueOk = false;
        const double v = evalReal(r.value, {}, &valueOk);
        // u(0.4, 0.3) = 1 - 0.4^2 = 0.84 for Delta u = -4.
        expect(valueOk && std::fabs(v - 0.84) < 2e-2,
               "disk Poisson recovers 1 - r^2 for constant source -4");
        expect(allChecksOk(r), "disk Poisson boundary and residual checks pass");
    }
    {
        Result r = solve("pde_helmholtz", {{"k", 2}},
                         {{"f", "sin(x)*sin(y)"}});
        expect(r.ok, "symbolic rectangle Helmholtz solves");
        expect(plain(r.solution) == "1/2*sin(x)*sin(y)",
               "rectangle Helmholtz divides by k^2 - lambda");
        expect(allChecksOk(r), "rectangle Helmholtz checks pass");
    }
    {
        Result r = solve("pde_helmholtz",
                         {{"k", 1.4142135623730951}},
                         {{"f", "sin(x)*sin(y)"}});
        expect(!r.ok && r.errorCode == "resonance_not_solvable",
               "resonant Helmholtz forcing is refused explicitly");
    }
    {
        Result r = solve("pde_helmholtz_disk",
                         {{"R", 1}, {"k", 2.4048255577}, {"N", 4}, {"m", 1}},
                         {{"f", "1"}});
        expect(!r.ok && r.errorCode == "resonance_not_solvable",
               "disk Helmholtz resonance is reported");
    }
    {
        Result r = solve("pde_helmholtz_disk", {{"R", 1}, {"k", 2}, {"N", 12}, {"m", 2}},
                         {{"f", "r*cos(theta)"}});
        expect(r.ok && allChecksOk(r), "nonresonant disk Helmholtz solves and verifies");
    }

    // Variable-coefficient classification: Tricomi and constant limits.
    {
        Result r = solve("pde_classify_var", {});
        expect(r.ok, "Tricomi classification solves");
        const std::string s = plain(r.solution);
        expect(s.find("hyperbolic for y < 0") != std::string::npos &&
                   s.find("elliptic for y > 0") != std::string::npos,
               "Tricomi is hyperbolic below y = 0 and elliptic above");
        expect(allChecksOk(r), "Tricomi discriminant sign check passes");
    }
    {
        Result r = solve("pde_classify_var",
                         {{"A", 1}, {"B", 0}, {"C", -1}});
        expect(r.ok && plain(r.solution).find("hyperbolic everywhere") != std::string::npos,
               "constant positive discriminant is hyperbolic everywhere");
    }
    {
        Result r = solve("pde_classify_var",
                         {{"A", 1}, {"B", 0}, {"C", 1}});
        expect(r.ok && plain(r.solution).find("elliptic everywhere") != std::string::npos,
               "constant negative discriminant is elliptic everywhere");
    }
    {
        Result r = solve("pde_classify_var", {{"A", 1}, {"B", 0}},
                         {{"C", "x"}});
        expect(r.ok &&
                   plain(r.solution).find("hyperbolic for x < 0") != std::string::npos,
               "x-dependent discriminant reports its parabolic line");
    }

    // Heat equation on the whole line: polynomial, Gaussian, trigonometric
    // and general heat-kernel quadrature profiles.
    {
        Result r = solve("pde_heat_kernel", {{"x", 1}, {"t", 1}},
                         {{"f", "x^2"}});
        expect(r.ok && plain(r.solution) == "x^2 + 2*t",
               "heat kernel maps x^2 to x^2 + 2 alpha^2 t");
        expect(allChecksOk(r), "polynomial heat-kernel checks pass");
    }
    {
        Result r = solve("pde_heat_kernel", {{"x", 0}, {"t", 0.5}},
                         {{"f", "exp(-x^2)"}});
        expect(r.ok && plain(r.solution).find("4*t + 1") != std::string::npos,
               "Gaussian heat-kernel profile widens with 1 + 4 alpha^2 t");
        expect(allChecksOk(r), "Gaussian heat-kernel checks pass");
    }
    {
        Result r = solve("pde_heat_kernel", {{"x", 0}, {"t", 1}},
                         {{"f", "sin(x) + 2*cos(3*x)"}});
        expect(r.ok && plain(r.solution).find("exp(-9*t)") != std::string::npos,
               "trigonometric heat-kernel modes decay at alpha^2 k^2");
        expect(allChecksOk(r), "trigonometric heat-kernel checks pass");
    }
    {
        Result r = solve("pde_heat_kernel", {{"x", 0}, {"t", 1}},
                         {{"f", "1/(1+x^2)"}});
        expect(r.ok && r.numericOnly, "general heat-kernel profile uses quadrature");
        expect(allChecksOk(r), "general heat-kernel checks pass");
    }
}

static void testNumericPdes() {
    {
        Result r = solve("pde_heat_numeric", {});
        expect(r.ok && r.numericOnly, "Crank-Nicolson heat topic solves numerically");
        expect(allChecksOk(r), "Crank-Nicolson heat checks pass");
        bool ok = false;
        const double v = evalReal(r.value, {}, &ok);
        // u(pi/2, 0.1) = exp(-0.1) for the default profile.
        expect(ok && std::fabs(v - std::exp(-0.1)) < 2e-3,
               "Crank-Nicolson heat matches exp(-t) at the midpoint");
    }
    {
        Result r = solve("pde_heat_numeric",
                         {{"nx", 40}, {"T", 0.1}},
                         {{"f", "0"}, {"Q", "sin(x)"}});
        expect(r.ok && allChecksOk(r), "Crank-Nicolson heat with source verifies");
        bool ok = false;
        const double v = evalReal(r.value, {}, &ok);
        expect(ok && std::fabs(v - (1.0 - std::exp(-0.1))) < 3e-3,
               "heat source sin(x) from rest gives 1 - exp(-t)");
    }
    {
        Result r = solve("pde_heat_numeric", {{"alpha", -1}});
        expect(!r.ok && r.errorCode == "bad_arguments",
               "negative diffusivity is refused");
    }
    {
        Result r = solve("pde_wave_numeric", {});
        expect(r.ok && r.numericOnly, "leapfrog wave topic solves numerically");
        expect(allChecksOk(r), "leapfrog wave checks pass");
        bool ok = false;
        const double v = evalReal(r.value, {}, &ok);
        // u(pi/2, 1) = cos(1) for c = 1, L = pi.
        expect(ok && std::fabs(v - std::cos(1.0)) < 5e-2,
               "leapfrog wave matches cos(t) sin(x)");
    }
    {
        Result r = solve("pde_wave_numeric",
                         {{"nx", 80}, {"nt", 64}, {"c", 1}},
                         {{"f", "sin(x)"}, {"g", "sin(x)"}});
        expect(r.ok && allChecksOk(r), "leapfrog wave with initial velocity verifies");
    }
    {
        Result r = solve("pde_wave_numeric", {{"cfl", 2}});
        expect(!r.ok && r.errorCode == "cfl_violation",
               "CFL above one is refused");
    }
    {
        Result r = solve("pde_wave_numeric", {{"nx", 10}, {"nt", 2}, {"T", 1}});
        expect(!r.ok && r.errorCode == "cfl_violation",
               "explicit time step violating CFL is refused");
    }
    for (const char* kind : {"heat", "wave"}) {
        Result r = solve("pde_mol", {{"nx", 40}, {"T", 0.1}},
                         {{"pde", kind}, {"f", "sin(x)"}, {"g", "sin(x)"}});
        expect(r.ok && allChecksOk(r),
               std::string("method of lines ") + kind + " verifies");
        bool ok = false;
        const double v = evalReal(r.value, {}, &ok);
        const double exact = std::string(kind) == "heat"
                                 ? std::exp(-0.1)
                                 : std::cos(0.1) + std::sin(0.1);
        expect(ok && std::fabs(v - exact) < 3e-2,
               std::string("method of lines ") + kind + " matches the series");
    }
    for (const char* solverName : {"cg", "sor"}) {
        Result r = solve("pde_poisson_numeric", {{"nx", 20}, {"ny", 20}},
                         {{"solver", solverName}});
        expect(r.ok && allChecksOk(r),
               std::string("2D Poisson ") + solverName + " verifies");
        bool ok = false;
        const double v = evalReal(r.value, {}, &ok);
        expect(ok && std::fabs(v - 1.0) < 2e-2,
               std::string("2D Poisson ") + solverName + " matches sin(x)sin(y)");
    }
    {
        Result r = solve("pde_poisson_numeric", {{"a", 0}});
        expect(!r.ok && r.errorCode == "bad_sides",
               "zero Poisson side is refused");
    }
    {
        Result r = solve("pde_heat_2d", {});
        expect(r.ok && r.numericOnly, "2D ADI heat topic solves numerically");
        expect(allChecksOk(r), "2D ADI heat checks pass");
        bool ok = false;
        const double v = evalReal(r.value, {}, &ok);
        expect(ok && std::fabs(v - std::exp(-0.2)) < 2e-2,
               "2D ADI heat matches exp(-2t) sin(x)sin(y)");
    }
    {
        Result r = solve("pde_heat_2d", {{"alpha", -1}});
        expect(!r.ok && r.errorCode == "bad_arguments",
               "negative 2D diffusivity is refused");
    }
    {
        Result r = solve("pde_wave_2d", {});
        expect(r.ok && r.numericOnly, "2D leapfrog wave topic solves numerically");
        expect(allChecksOk(r), "2D leapfrog wave checks pass");
        bool ok = false;
        const double v = evalReal(r.value, {}, &ok);
        expect(ok && std::fabs(v - std::cos(std::sqrt(2.0))) < 5e-2,
               "2D wave matches cos(sqrt(2) t) sin(x)sin(y)");
    }
    {
        Result r = solve("pde_wave_2d", {{"nx", 10}, {"ny", 10}, {"nt", 2}});
        expect(!r.ok && r.errorCode == "cfl_violation",
               "2D wave CFL violation is refused");
    }
}

int main() {
    testFirstOrder();
    testCharacteristics();
    testClassification();
    testSeparation();
    testSeriesPdes();
    testFreeFormPdes();
    testAdvancedPdes();
    testNumericPdes();
    if (failures == 0) {
        std::cout << "PDE topics: all tests passed\n";
    } else {
        std::cout << "PDE topics: " << failures << " failure(s)\n";
    }
    return failures == 0 ? 0 : 1;
}
