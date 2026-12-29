// Linear systems and numerical methods for systems (topics 75–80).
//
// The checks use reference formulas and reference values, never the engine's
// own intermediate strings.
#include "algebra/linear_algebra/internal.hpp"
#include "algebra/linear_algebra/advanced_linear.hpp"
#include "algebra/linear_algebra/advanced_linear_detail.hpp"
#include "foundation/expression/expr.hpp"
#include "foundation/expression/poly.hpp"
#include "foundation/numeric/numeric.hpp"
#include "foundation/model/solver.hpp"
#include "workbenches/topics.hpp"

#include <algorithm>
#include <cmath>
#include <complex>
#include <iostream>
#include <limits>
#include <map>
#include <string>
#include <vector>

using namespace ode;

static int failures = 0;

static void expect(bool condition, const std::string& what) {
    if (!condition) {
        ++failures;
        std::cout << "FAIL: " << what << "\n";
    }
}

static Result solve(const std::string& topic,
                    const std::map<std::string, std::string>& strs,
                    const std::map<std::string, double>& nums = {}) {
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

static void expectOk(const Result& r, const std::string& what) {
    expect(r.ok && r.verified && allChecksOk(r), what);
}

static void expectFail(const Result& r, const std::string& code,
                       const std::string& what) {
    expect(!r.ok && r.errorCode == code && !r.verified, what);
}

static bool hasFn(const Result& r, const std::string& entry) {
    return std::find(r.functions.begin(), r.functions.end(), entry) !=
           r.functions.end();
}

static std::string allFunctions(const Result& r) {
    std::string all;
    for (const auto& f : r.functions) all += f + "\n";
    return all;
}

static std::string allStepMath(const Result& r) {
    std::string all;
    for (const auto& s : r.steps) {
        if (s.math) all += toPlain(s.math) + "\n";
        all += s.note + "\n";
    }
    return all;
}

static double evalValue(const Ex& e) {
    std::map<std::string, double> vars;
    bool ok = false;
    const double v = evalReal(e, vars, &ok);
    return ok ? v : std::numeric_limits<double>::quiet_NaN();
}

static void testSystemTheory() {
    {
        Result r = solve("system_theory", {{"matrix", "1, 1; 4, 1"}});
        expect(r.ok, "A = [[1,1],[4,1]] is analysed");
        expect(allChecksOk(r), "the fundamental matrix checks pass");
        expect(r.independent, "the solution set is independent");
        expect(allFunctions(r).find("3") != std::string::npos,
               "the eigenvalue 3 is reported");
        expect(allFunctions(r).find("-1") != std::string::npos,
               "the eigenvalue -1 is reported");
        // Abel's formula must read as an expression, not as exp((2) t).
        expect(allStepMath(r).find("exp(2*t)") != std::string::npos,
               "the Wronskian is printed as exp(2*t)");
    }
    {
        Result r = solve("system_theory", {{"matrix", "0, 1; -2, -3"}});
        expect(r.ok, "a second 2x2 system is analysed");
        expect(allChecksOk(r), "the second system checks pass");
    }
    {
        Result r = solve("system_theory", {{"matrix", "1, 0, 0; 0, 2, 0; 0, 0, 3"}});
        expect(r.ok, "a diagonal 3x3 system is analysed");
        expect(allChecksOk(r), "the diagonal system checks pass");
    }
}

static void testComplexEigen() {
    {
        Result r = solve("system_complex_eigen", {{"matrix", "1, -1; 1, 1"}});
        expect(r.ok, "the rotation-like system is analysed");
        expect(allChecksOk(r), "complex eigen checks pass");
        expect(allFunctions(r).find("x1(t)") != std::string::npos,
               "the first real solution is reported");
        expect(allFunctions(r).find("cos") != std::string::npos,
               "the real solutions use cosine");
    }
    {
        Result r = solve("system_complex_eigen", {{"matrix", "0, -1; 1, 0"}});
        expect(r.ok, "the pure rotation is analysed");
        expect(allFunctions(r).find("sin") != std::string::npos,
               "the pure rotation uses sine");
    }
    {
        Result r = solve("system_complex_eigen", {{"matrix", "1, 0; 0, 2"}});
        expect(!r.ok && r.errorCode == "no_complex_eigenvalues",
               "a real spectrum is refused by this tool");
    }
}

static void testFundamental() {
    {
        Result r = solve("system_fundamental", {{"matrix", "0, 1; -1, 0"}});
        expect(r.ok, "the rotation matrix has a fundamental matrix");
        expect(allChecksOk(r), "Phi(0) = I and Phi' = A Phi hold");
        expect(allFunctions(r).find("cos") != std::string::npos,
               "the rotation matrix produces cosine entries");
        expect(r.wronskian != nullptr, "Abel's formula is reported");
    }
    {
        Result r = solve("system_fundamental", {{"matrix", "2, 0; 0, 5"}});
        expect(r.ok, "a diagonal matrix has a fundamental matrix");
        expect(allChecksOk(r), "the diagonal fundamental matrix checks pass");
    }
    {
        // The lambda = 1 block is defective while lambda = 2 is simple. The
        // old Lagrange projector left a resonance in the wrong place and
        // produced exp(t)*(t - 1) instead of t*exp(t).
        Result r = solve("system_fundamental",
                         {{"matrix", "1, 1, 0; 0, 1, 0; 0, 0, 2"}});
        expect(r.ok, "a defective block beside a simple root is supported");
        expect(allChecksOk(r), "the mixed defective system checks pass");
        const std::string phi = allFunctions(r);
        expect(phi.find("t*exp(t)") != std::string::npos,
               "the defective block keeps the t*exp(t) term");
        expect(phi.find("t - 1") == std::string::npos,
               "the projector no longer leaks the nilpotent direction");
    }
    {
        // Two defective blocks: both projectors must be independent.
        Result r = solve("system_fundamental",
                         {{"matrix", "1, 1, 0, 0; 0, 1, 0, 0; "
                                     "0, 0, 2, 0; 0, 0, 0, 2"}});
        expect(r.ok, "two defective blocks are supported");
        expect(allChecksOk(r), "the two-block defective system checks pass");
        const std::string phi = allFunctions(r);
        expect(phi.find("t*exp(t)") != std::string::npos,
               "the first block keeps its t*exp(t) term");
        expect(phi.find("(t - 2)") == std::string::npos &&
                   phi.find("t - 2") == std::string::npos,
               "the second projector does not disturb the first block");
    }
}

static void testRepeated() {
    {
        Result r = solve("system_repeated", {{"matrix", "3, 1; 0, 3"}});
        expect(r.ok, "a defective repeated eigenvalue is analysed");
        expect(allChecksOk(r), "the defective system checks pass");
        expect(allFunctions(r).find("t") != std::string::npos,
               "the defective solution contains a t factor");
        const std::string text = allFunctions(r) + allStepMath(r);
        expect(text.find("= x = ") == std::string::npos,
               "no vector is prefixed with a stray x =");
        expect(allFunctions(r).find("x1(t) = [1, 0]*exp(3*t)") != std::string::npos,
               "the eigenvector line reads x1(t) = [1, 0]*exp(3*t)");
        expect(allStepMath(r).find("c_1*x1(t)") != std::string::npos &&
                   allStepMath(r).find("...") == std::string::npos,
               "the general solution names the basis instead of a placeholder");
    }
    {
        Result r = solve("system_repeated", {{"matrix", "3, 0; 0, 3"}});
        expect(r.ok, "a diagonal repeated eigenvalue is analysed");
        expect(allChecksOk(r), "the diagonal repeated system checks pass");
    }
    {
        Result r = solve("system_repeated", {{"matrix", "1, 0; 0, 2"}});
        expect(!r.ok && r.errorCode == "no_repeated_eigenvalue",
               "a simple spectrum is refused by this tool");
    }
}

static void testNonhomogeneous() {
    {
        Result r = solve("system_nonhomogeneous",
                         {{"matrix", "1, 0; 0, 2"}, {"f", "1, 0"}});
        expect(r.ok, "a constant forcing is solved");
        expect(allChecksOk(r), "the particular solution checks pass");
        expect(r.closedForm, "a polynomial forcing has a closed form");
        expect(allFunctions(r).find("x_p1") != std::string::npos,
               "the particular solution is reported");
    }
    {
        Result r = solve("system_nonhomogeneous",
                         {{"matrix", "1, 0; 0, 2"}, {"f", "exp(t), 0"}});
        expect(r.ok, "a resonant exponential forcing is solved");
        expect(allFunctions(r).find("x_p1") != std::string::npos,
               "the resonant particular solution is reported");
    }
}

static void testSystemRk4() {
    {
        Result r = solve("system_rk4",
                         {{"f", "x"}, {"g", "y"}, {"method", "rk4"}},
                         {{"t0", 0.0}, {"T", 1.0}, {"h", 0.05},
                          {"x0", 1.0}, {"y0", 1.0}});
        expect(r.ok, "the decoupled system integrates");
        expect(allChecksOk(r), "the RK4 checks pass");
        expect(!r.closedForm, "the numerical answer is not labelled exact");
        const double x = evalValue(r.value);
        expect(std::fabs(x - std::exp(1.0)) < 1e-6, "x(1) matches e");
    }
    {
        Result r = solve("system_rk4",
                         {{"f", "x - 0.5*x*y"}, {"g", "-y + 0.1*x*y"},
                          {"method", "euler"}},
                         {{"t0", 0.0}, {"T", 2.0}, {"h", 0.02},
                          {"x0", 2.0}, {"y0", 1.0}});
        expect(r.ok, "the predator-prey example integrates with Euler");
        expect(r.method == "euler", "the method is reported");
        expect(!r.closedForm, "Euler output is numerical");
    }
}

static void testAlgebraicLinearSolve() {
    {
        Result r = solve("linear_solve",
                         {{"matrix", "2, 1; 1, -1"}, {"rhs", "5; 1"},
                          {"method", "gauss"}});
        expect(r.ok, "Gauss solves the 2x2 system");
        expect(allChecksOk(r), "the Gauss answer satisfies both equations");
        expect(allFunctions(r) == "x_1 = 2\nx_2 = 1\n",
               "Gauss gives x = (2, 1)");
        bool back = false;
        for (const auto& s : r.steps)
            if (s.titleKey == "step.title.back_substitution") back = true;
        expect(back, "Gauss shows a back-substitution step");
    }
    {
        Result gauss = solve("linear_solve",
                             {{"matrix", "2, 1; 1, -1"}, {"rhs", "5; 1"},
                              {"method", "gauss"}});
        Result cramer = solve("linear_solve",
                              {{"matrix", "2, 1; 1, -1"}, {"rhs", "5; 1"},
                               {"method", "cramer"}});
        expect(cramer.ok, "Cramer solves the same 2x2 system");
        expect(allFunctions(gauss) == allFunctions(cramer),
               "both methods agree on the answer");
        bool rule = false;
        for (const auto& s : cramer.steps)
            if (s.titleKey == "step.title.apply_cramers_rule") rule = true;
        expect(rule, "Cramer shows the determinant rule, not row operations");
    }
    {
        // A dependent system keeps a particular answer but must warn.
        Result r = solve("linear_solve",
                         {{"matrix", "1, 2; 2, 4"}, {"rhs", "3; 6"},
                          {"method", "gauss"}});
        expect(r.ok, "a dependent system is not an error");
        expect(!r.warnings.empty(), "a dependent system warns about free variables");
        expect(allChecksOk(r), "the particular answer still satisfies the system");
    }
    {
        Result r = solve("linear_solve",
                         {{"matrix", "1, 1; 1, 1"}, {"rhs", "1; 2"},
                          {"method", "gauss"}});
        expect(!r.ok, "a contradictory system fails");
        expect(r.errorCode == "linear_system_inconsistent",
               "the failure is reported as inconsistent");
    }
    {
        Result r = solve("linear_solve",
                         {{"matrix", "1, 2, 3; 0, 1, 4; 5, 6, 0"},
                          {"rhs", "14; 14; 17"}, {"method", "cramer"}});
        expect(r.ok, "Cramer handles a 3x3 system");
        expect(allFunctions(r) == "x_1 = 1\nx_2 = 2\nx_3 = 3\n",
               "Cramer gives x = (1, 2, 3)");
        expect(allChecksOk(r), "the 3x3 answer satisfies every equation");
    }
}

static void testLinearAlgebraTopics() {
    // Rank, null space and the two other fundamental subspaces.
    {
        Result r = solve("linalg_rank",
                         {{"matrix", "1, 2, 3; 2, 4, 6; 1, 1, 1"}});
        expect(r.ok, "rank of a dependent 3x3 matrix");
        expect(toPlain(r.solution) == "rank(A) = 2,  nullity(A) = 1",
               "rank and nullity are 2 and 1");
        expect(allChecksOk(r), "the null-space and pivot-column checks pass");
        expect(allStepMath(r).find("v_1 = [[1]; [-2]; [1]]") !=
                   std::string::npos,
               "the null-space basis vector is reported");
    }
    {
        Result r = solve("linalg_rank", {{"matrix", "1, 0; 0, 1"}});
        expect(r.ok && r.warnings.empty(), "a full-rank matrix does not warn");
        expect(allStepMath(r).find("{0}") != std::string::npos,
               "a trivial null space is reported as {0}");
    }
    {
        Result r = solve("linalg_rank", {{"matrix", "a, b; 2*a, 2*b"}});
        expect(r.ok, "symbolic rank");
        expect(toPlain(r.solution) == "rank(A) = 1,  nullity(A) = 1",
               "the generic symbolic rank is 1");
        expect(!r.assumptions.empty(), "symbolic pivots are flagged");
    }

    // Determinant, including the cofactor certificate.
    {
        Result r = solve("linalg_det", {{"matrix", "1, 2; 3, 4"}});
        expect(r.ok && toPlain(r.solution) == "det(A) = -2",
               "the 2x2 determinant is -2");
        expect(allChecksOk(r),
               "the determinant matches cofactor expansion");
    }
    {
        Result r = solve("linalg_det", {{"matrix", "a, b; c, d"}});
        expect(r.ok && toPlain(r.solution) == "det(A) = a*d - b*c",
               "the symbolic determinant is ad - bc");
    }
    {
        Result r = solve("linalg_det", {{"matrix", "1, 2; 2, 4"}});
        expect(r.ok && !r.warnings.empty(),
               "a singular determinant warns instead of failing");
    }
    {
        Result r = solve("linalg_det", {{"matrix", "1, 2; 3"}});
        expect(!r.ok && r.errorCode == "linalg_ragged_matrix",
               "a ragged matrix is rejected");
    }
    {
        Result r = solve("linalg_det", {{"matrix", "1, 2, 3; 4, 5, 6"}});
        expect(!r.ok && r.errorCode == "linalg_not_square",
               "a rectangular determinant is rejected");
    }
    {
        // Row operations on this 5x5 push intermediate numerators past int64
        // even though the determinant itself is only 15 digits.
        Result r = solve("linalg_det",
                         {{"matrix",
                           "123,456,789,321,654; 987,654,321,159,753; "
                           "135,792,468,246,579; 864,197,531,975,319; "
                           "258,369,147,852,741"}});
        expect(r.ok && toPlain(r.solution) == "det(A) = 228444694928703",
               "the 5x5 determinant stays exact past int64 intermediates");
        expect(allChecksOk(r), "the 5x5 determinant matches cofactors");
    }
    {
        Result r = solve("linalg_det",
                         {{"matrix",
                           "1,1/2,1/3,1/4; 1/2,1/3,1/4,1/5; "
                           "1/3,1/4,1/5,1/6; 1/4,1/5,1/6,1/7"}});
        expect(r.ok && toPlain(r.solution) == "det(A) = 1/6048000",
               "the Hilbert 4x4 determinant is exact");
        expect(allChecksOk(r), "the Hilbert determinant matches cofactors");
    }
    {
        // The elimination pivots are three fractions deep; expanding their
        // product has to reproduce the full 24-term cofactor expansion.
        Result r = solve("linalg_det",
                         {{"matrix", "a, b, c, d; f, g, h, j; k, l, m, n; "
                                     "p, q, r, s"}});
        expect(r.ok, "the 4x4 symbolic determinant is produced");
        expect(allChecksOk(r),
               "the 4x4 determinant matches cofactor expansion");
        const std::string sol = toPlain(r.solution);
        expect(sol.find("a*g*m*s") != std::string::npos &&
                   sol.find("d*h*l*p") != std::string::npos,
               "the 4x4 determinant keeps its leading and trailing terms");
        size_t terms = 0;
        std::string token;
        for (size_t i = 0; i <= sol.size(); ++i) {
            const char ch = i < sol.size() ? sol[i] : ' ';
            if (ch != ' ') { token += ch; continue; }
            if (!token.empty() && token != "+" && token != "-" && token != "=")
                ++terms;
            token.clear();
        }
        // The leading `det(A)` and `=` tokens are not terms.
        expect(terms == 25, "the 4x4 determinant has 24 terms");
    }

    // Inverse: numeric row reduction and the symbolic adjugate.
    {
        Result r = solve("linalg_inverse", {{"matrix", "2, 1; 1, 1"}});
        expect(r.ok && toPlain(r.solution) == "A^{-1} = [[1, -1]; [-1, 2]]",
               "the numeric inverse is exact");
        expect(allChecksOk(r), "A A^{-1} = I");
    }
    {
        Result r = solve("linalg_inverse", {{"matrix", "a, b; c, d"}});
        expect(r.ok, "the symbolic inverse is produced");
        expect(toPlain(r.solution) ==
                   "A^{-1} = 1/(a*d - b*c) * [[d, -b]; [-c, a]]",
               "the symbolic inverse is factored over the determinant");
        expect(allChecksOk(r), "the symbolic A A^{-1} = I holds");
    }
    {
        Result r = solve("linalg_inverse", {{"matrix", "1, 1; 1, 1"}});
        expect(r.ok && toPlain(r.solution) == "A^{-1} does not exist",
               "a singular matrix has no inverse");
        expect(!r.warnings.empty(), "the singular inverse warns");
    }
    {
        Result r = solve("linalg_inverse",
                         {{"matrix", "1, 2, 3; 2, 4, 6; 1, 1, 1"}});
        expect(r.ok, "the singular 3x3 inverse still answers");
        const std::string steps = allStepMath(r);
        expect(steps.find("rank(A) = 2 < 3") != std::string::npos,
               "the singular inverse reports the rank deficit");
        expect(steps.find("v_1") != std::string::npos,
               "the singular inverse gives a kernel vector");
    }
    {
        // The adjugate route keeps a 4x4 symbolic inverse at one common
        // denominator; Gauss-Jordan would nest fractions three levels deep.
        Result r = solve("linalg_inverse",
                         {{"matrix", "a, b, c, d; f, g, h, j; k, l, m, n; "
                                     "p, q, r, s"}});
        expect(r.ok, "the 4x4 symbolic inverse is produced");
        expect(allChecksOk(r), "the 4x4 symbolic A A^{-1} = I holds");
        const std::string sol = toPlain(r.solution);
        expect(sol.rfind("A^{-1} = 1/(", 0) == 0,
               "the 4x4 inverse is factored over the determinant");
        expect(sol.find("* [[") != std::string::npos,
               "the adjugate follows the determinant");
        expect(sol.size() < 2000,
               "the 4x4 inverse stays in a readable adjugate form");
    }

    // LU with and without a row swap.
    {
        Result r = solve("linalg_lu", {{"matrix", "4, 3; 6, 3"}});
        expect(r.ok, "the LU factorisation succeeds");
        expect(allChecksOk(r), "P A = L U is verified");
        expect(toPlain(r.solution).find("L = [[1, 0]; [3/2, 1]]") !=
                   std::string::npos,
               "the unit lower-triangular factor is reported");
        expect(toPlain(r.solution).find("U = [[4, 3]; [0, -3/2]]") !=
                   std::string::npos,
               "the upper-triangular factor is reported");
    }
    {
        Result r = solve("linalg_lu", {{"matrix", "0, 1; 1, 0"}});
        expect(r.ok, "LU with a row swap succeeds");
        expect(allChecksOk(r), "the permuted factorisation reconstructs A");
        expect(toPlain(r.solution).find("P = [[0, 1]; [1, 0]]") !=
                   std::string::npos,
               "the permutation is reported");
    }

    // Symbolic systems and free variables.
    {
        Result r = solve("linear_solve",
                         {{"matrix", "a, b; c, d"}, {"rhs", "1; 0"},
                          {"method", "gauss"}});
        expect(r.ok, "the symbolic system is solved by elimination");
        expect(allFunctions(r) ==
                   "x_1 = d/(a*d - b*c)\nx_2 = -c/(a*d - b*c)\n",
               "the symbolic solution is exact");
        expect(!r.assumptions.empty(), "symbolic pivots are flagged");
    }
    {
        Result r = solve("linear_solve",
                         {{"matrix", "1, 2, 3; 2, 4, 6"}, {"rhs", "1; 2"},
                          {"method", "gauss"}});
        expect(r.ok && !r.warnings.empty(),
               "an underdetermined system warns about free variables");
        expect(toPlain(r.solution).find("t_1") != std::string::npos,
               "free parameters appear in the general solution");
    }
    {
        Result r = solve("linear_solve",
                         {{"matrix", "a, b; c, d"}, {"rhs", "1; 0"},
                          {"method", "cramer"}});
        expect(r.ok, "the symbolic system is solved by Cramer");
        expect(allChecksOk(r), "the Cramer answer satisfies the system");
    }
}

static void testVectorSpaceTopics() {
    // Span membership: the coefficients reproduce the target.
    {
        Result r = solve("linalg_span",
                         {{"vectors", "1, 0; 0, 1"}, {"target", "3, 5"}});
        expect(r.ok && r.warnings.empty(), "the target lies in the span");
        expect(toPlain(r.solution) ==
                   "b = 3 v_1 + 5 v_2  lies in span{v_1, v_2},  dim span = 2",
               "the standard basis reproduces (3, 5)");
        expect(allChecksOk(r), "the combination check passes");
    }
    {
        Result r = solve("linalg_span",
                         {{"vectors", "1, 2; 2, 4"}, {"target", "1, 1"}});
        expect(r.ok && !r.warnings.empty(),
               "a vector outside the span warns instead of failing");
        expect(toPlain(r.solution) ==
                   "b is not in span{v_1, v_2},  dim span = 1",
               "the span of two dependent vectors is a line");
    }
    {
        Result r = solve("linalg_span", {{"vectors", "1, 2, 3; 2, 4, 6"}});
        expect(r.ok, "a span without a target is described");
        expect(toPlain(r.solution) ==
                   "span{v_1, v_2} has dimension 1,  basis = {[[1]; [2]; [3]]}",
               "the pivot vector is the reported basis");
    }
    {
        Result r = solve("linalg_span",
                         {{"vectors", "1, 0; 0, 1"}, {"target", "1, 2, 3"}});
        expect(!r.ok && r.errorCode == "linalg_dimension_mismatch",
               "a target of the wrong length is rejected");
    }

    // Independence: a free column gives an explicit relation.
    {
        Result r = solve("linalg_independence", {{"vectors", "1, 2; 2, 4"}});
        expect(r.ok && !r.warnings.empty(), "a dependent set warns");
        expect(toPlain(r.solution) ==
                   "v_1, v_2 are linearly dependent: -2 v_1 + v_2 = 0",
               "the dependence relation is -2 v_1 + v_2 = 0");
        expect(allChecksOk(r), "the relation evaluates to zero");
    }
    {
        Result r = solve("linalg_independence", {{"vectors", "1, 0; 0, 1"}});
        expect(r.ok && r.warnings.empty(), "a basis is independent");
        expect(toPlain(r.solution) ==
                   "v_1, v_2 are linearly independent",
               "the standard basis is independent");
    }
    {
        Result r = solve("linalg_independence", {{"vectors", "a, b; c, d"}});
        expect(r.ok, "symbolic independence is decided generically");
        expect(!r.assumptions.empty(), "symbolic pivots are flagged");
    }

    // Basis extraction.
    {
        Result r = solve("linalg_basis",
                         {{"vectors", "1, 2, 3; 2, 4, 6; 1, 1, 1"}});
        expect(r.ok, "a basis is extracted from a spanning set");
        expect(toPlain(r.solution) ==
                   "basis = {[[1]; [2]; [3]], [[1]; [1]; [1]]},  dim = 2",
               "the first and third vectors form the basis");
        expect(allChecksOk(r), "independence and spanning both hold");
    }
    {
        Result r = solve("linalg_basis", {{"vectors", "0, 0; 0, 0"}});
        expect(r.ok, "the zero span is described");
        expect(toPlain(r.solution) == "basis = { },  dim = 0",
               "the zero subspace has the empty basis");
        expect(allChecksOk(r), "the empty basis checks pass");
    }

    // Coordinates in an ordered basis.
    {
        Result r = solve("linalg_coordinates",
                         {{"basis", "1, 1; 0, 1"}, {"vector", "3, 5"}});
        expect(r.ok, "the coordinates are computed");
        expect(toPlain(r.solution) == "[v]_B = (3, 2)",
               "the coordinates solve B c = v");
        expect(allFunctions(r) == "c_1 = 3\nc_2 = 2\n",
               "the coordinate functions are reported");
        expect(allChecksOk(r), "the coordinates rebuild the vector");
    }
    {
        Result r = solve("linalg_coordinates",
                         {{"basis", "1, 1; 2, 2"}, {"vector", "3, 5"}});
        expect(!r.ok && r.errorCode == "linalg_not_a_basis",
               "a singular basis is rejected");
    }
    {
        Result r = solve("linalg_coordinates",
                         {{"basis", "1, 0; 0, 1"}, {"vector", "1, 2, 3"}});
        expect(!r.ok && r.errorCode == "linalg_dimension_mismatch",
               "a vector of the wrong length is rejected");
    }

    // Change of basis: P maps B-coordinates to C-coordinates.
    {
        Result r = solve("linalg_change_basis",
                         {{"basis_b", "1, 0; 0, 1"},
                          {"basis_c", "1, 1; 0, 1"}});
        expect(r.ok, "the transition matrix is computed");
        expect(toPlain(r.solution) == "P_{C<-B} = [[1, 0]; [-1, 1]]",
               "the transition matrix is C^{-1} B");
        expect(allChecksOk(r), "C P = B holds");
    }

    // Subspace axioms.
    {
        Result r = solve("linalg_subspace",
                         {{"vectors", "1, 0; 0, 1; 1, 1"}});
        expect(r.ok, "the span is verified as a subspace");
        expect(toPlain(r.solution) ==
                   "W is a subspace,  dim W = 2,  basis = {[[1]; [0]], "
                   "[[0]; [1]]}",
               "the plane has dimension 2");
        expect(r.checks.size() == 3 && allChecksOk(r),
               "zero, addition and scaling are all checked");
    }
}

static void testApplicationTopics() {
    // Orthogonal projection onto a plane in R^3.
    {
        Result r = solve("linalg_projection",
                         {{"basis", "1, 1, 0; 0, 1, 1"},
                          {"vector", "1, 2, 3"}});
        expect(r.ok, "the projection is computed");
        expect(toPlain(r.solution) ==
                   "proj_W(v) = (1/3, 8/3, 7/3),   v - proj_W(v) = (2/3, "
                   "-2/3, 2/3),   distance = 2/3*sqrt(3)",
               "the projection and residual match the reference values");
        expect(r.checks.size() == 2 && allChecksOk(r),
               "the residual is orthogonal and the projection is in W");
    }

    // A dependent basis makes the projection ambiguous.
    {
        Result r = solve("linalg_projection",
                         {{"basis", "1, 2; 2, 4"}, {"vector", "3, 4"}});
        expect(!r.ok && r.errorCode == "linalg_dependent_basis",
               "a dependent basis is rejected");
    }

    // Gram-Schmidt on two independent vectors.
    {
        Result r = solve("linalg_gram_schmidt", {{"vectors", "3, 4; 1, 0"}});
        expect(r.ok, "Gram-Schmidt succeeds");
        const std::string f = allFunctions(r);
        expect(f.find("u_2 = [[16/25]; [-12/25]]") != std::string::npos,
               "the second orthogonal vector is correct");
        expect(f.find("q_1 = [[3/5]; [4/5]]") != std::string::npos,
               "the first orthonormal vector is correct");
        expect(r.warnings.empty(), "independent vectors produce no warning");
        expect(r.checks.size() == 3 && allChecksOk(r),
               "orthogonality, unit length and spanning are checked");
    }

    // A dependent vector is dropped with a warning.
    {
        Result r = solve("linalg_gram_schmidt", {{"vectors", "1, 2; 2, 4"}});
        expect(r.ok, "Gram-Schmidt still returns the independent part");
        expect(r.warnings.size() == 1 &&
                   r.warnings.front() == "warning.linearly_dependent",
               "the dependent vector is reported");
        expect(r.functions.size() == 2,
               "only one orthogonal and one orthonormal vector remain");
    }

    // QR of a tall matrix.
    {
        Result r = solve("linalg_qr", {{"matrix", "1, 1; 1, 0; 0, 1"}});
        expect(r.ok, "the QR factorization succeeds");
        expect(r.checks.size() == 2 && allChecksOk(r),
               "Q R = A and Q^T Q = I are both verified");
    }
    {
        Result r = solve("linalg_qr", {{"matrix", "1, 2; 2, 4"}});
        expect(!r.ok && r.errorCode == "linalg_not_full_column_rank",
               "dependent columns are rejected by QR");
    }

    // Least squares with a nonzero residual.
    {
        Result r = solve("linalg_least_squares",
                         {{"matrix", "1, 0; 0, 1; 1, 1"}, {"rhs", "1; 2; 4"}});
        expect(r.ok, "the least-squares solution is computed");
        expect(toPlain(r.solution) ==
                   "x = (4/3, 7/3),   residual = (-1/3, -1/3, 1/3),   "
                   "||r|| = 1/3*sqrt(3)",
               "the normal equations give the reference solution");
        expect(r.checks.size() == 2 && allChecksOk(r),
               "the normal equations and the residual are verified");
    }
    {
        Result r = solve("linalg_least_squares",
                         {{"matrix", "1, 1; 1, 1"}, {"rhs", "1; 3"}});
        expect(!r.ok && r.errorCode == "linalg_not_full_column_rank",
               "a rank-deficient design matrix is rejected");
    }

    // Diagonalization with two distinct rational eigenvalues.
    {
        Result r = solve("linalg_diagonalize", {{"matrix", "2, 1; 1, 2"}});
        expect(r.ok, "the matrix is diagonalized");
        const std::string f = allFunctions(r);
        expect(f.find("D = [[1, 0]; [0, 3]]") != std::string::npos,
               "the diagonal holds the eigenvalues");
        expect(r.checks.size() == 2 && allChecksOk(r),
               "A P = P D and det(P) != 0 are checked");
    }
    {
        Result r = solve("linalg_diagonalize", {{"matrix", "1, 1; 0, 1"}});
        expect(!r.ok && r.errorCode == "linalg_not_diagonalizable",
               "a defective matrix is reported");
    }
    {
        Result r = solve("linalg_diagonalize", {{"matrix", "0, -1; 1, 0"}});
        expect(r.ok, "a complex spectrum is diagonalized numerically");
        expect(allFunctions(r).find("i") != std::string::npos,
               "complex eigenvalues are reported");
    }
    {
        Result r = solve("linalg_diagonalize", {{"matrix", "a, b; c, d"}});
        expect(!r.ok && r.errorCode == "linalg_numeric_required",
               "symbolic diagonalization asks for numbers");
    }

    // Matrix powers, positive and negative, with a diagonalization check.
    {
        Result r = solve("linalg_power",
                         {{"matrix", "2, 1; 1, 2"}, {"power", "3"}});
        expect(r.ok, "the power is computed");
        expect(toPlain(r.solution) == "A^3 = [[14, 13]; [13, 14]]",
               "A^3 matches the reference");
        expect(r.checks.size() == 1 && allChecksOk(r),
               "P D^3 P^{-1} matches direct multiplication");
    }
    {
        Result r = solve("linalg_power",
                         {{"matrix", "1, 1; 0, 1"}, {"power", "3"}});
        expect(r.ok, "a non-diagonalizable power still works");
        expect(toPlain(r.solution) == "A^3 = [[1, 3]; [0, 1]]",
               "direct multiplication handles the defective matrix");
        expect(r.checks.empty(),
               "no diagonal cross-check is offered for a defective matrix");
    }
    {
        Result r = solve("linalg_power",
                         {{"matrix", "2, 0; 0, 3"}, {"power", "-1"}});
        expect(r.ok, "a negative power uses the inverse");
        expect(toPlain(r.solution) == "A^-1 = [[1/2, 0]; [0, 1/3]]",
               "A^{-1} matches the reference");
    }
    {
        Result r = solve("linalg_power",
                         {{"matrix", "1, 1; 1, 1"}, {"power", "-1"}});
        expect(!r.ok && r.errorCode == "linalg_singular_matrix",
               "a negative power of a singular matrix is rejected");
    }
    {
        Result r = solve("linalg_power",
                         {{"matrix", "1, 1; 1, 1"}, {"power", "99"}});
        expect(!r.ok && r.errorCode == "linalg_bad_power",
               "an out-of-range exponent is rejected");
    }
}

static void testExtendedTopics() {
    // The orthogonal complement is the null space of the transpose.
    {
        Result r = solve("linalg_orthogonal_complement",
                         {{"matrix", "1, 2; 2, 4; 3, 6"}});
        expect(r.ok, "the orthogonal complement is computed");
        expect(toPlain(r.solution) ==
                   "N(A^T) = {v_1 = (-2, 1, 0),  v_2 = (-3, 0, 1)},   dim = 2",
               "the complement basis matches the reference");
        expect(r.checks.size() == 2 && allChecksOk(r),
               "orthogonality and independence are checked");
    }
    {
        Result r = solve("linalg_orthogonal_complement",
                         {{"matrix", "1, 0; 0, 1"}});
        expect(r.ok, "a full-rank square matrix has a trivial complement");
        expect(toPlain(r.solution) == "N(A^T) = {0},   dim = 0",
               "the complement is the zero space");
    }

    // A graph read through its incidence matrix.
    {
        Result r = solve("linalg_graph",
                         {{"nodes", "3"}, {"edges", "1-2, 2-3, 3-1"}});
        expect(r.ok, "the triangle graph is read");
        expect(toPlain(r.solution) ==
                   "components = 1,   rank(B) = 2,   cycle dimension = 1",
               "the triangle has one component and one cycle");
        expect(r.checks.size() == 2 && allChecksOk(r),
               "B x = 0 and B^T y = 0 are checked");
    }
    {
        Result r = solve("linalg_graph",
                         {{"nodes", "4"}, {"edges", "1-2, 3-4"}});
        expect(r.ok, "a disconnected graph is read");
        expect(toPlain(r.solution) ==
                   "components = 2,   rank(B) = 2,   cycle dimension = 0",
               "two edges give two components and no cycle");
    }
    {
        Result r = solve("linalg_graph",
                         {{"nodes", "3"}, {"edges", "1-4"}});
        expect(!r.ok && r.errorCode == "linalg_bad_matrix",
               "an edge outside the node range is rejected");
    }

    // The DFT and its inverse.
    {
        Result r = solve("linalg_fft", {{"signal", "1, 2, 3, 4"}});
        expect(r.ok, "the DFT of a length-4 signal is computed");
        expect(toPlain(r.solution) ==
                   "X_0 = 10,  X_1 = -2 + 2i,  X_2 = -2,  X_3 = -2 - 2i",
               "the transform matches the reference values");
        expect(r.checks.size() == 1 && allChecksOk(r),
               "the inverse DFT reconstructs the signal");
    }
    {
        Result r = solve("linalg_fft", {{"signal", "1, 2, 3, 4, 5"}});
        expect(!r.ok && r.errorCode == "linalg_fft_length",
               "a length other than 4 or 8 is rejected");
    }

    // Similarity preserves the trace and the determinant.
    {
        Result r = solve("linalg_similarity",
                         {{"matrix", "1, 2; 3, 4"}, {"change", "1, 1; 0, 1"}});
        expect(r.ok, "the similar matrix is computed");
        expect(toPlain(r.solution) == "B = P^{-1} A P = [[-2, -4]; [3, 7]]",
               "B matches the reference");
        expect(r.checks.size() == 3 && allChecksOk(r),
               "the trace, determinant and P P^{-1} invariants hold");
    }
    {
        Result r = solve("linalg_similarity",
                         {{"matrix", "1, 2; 3, 4"}, {"change", "1, 0; 0, 0"}});
        expect(!r.ok && r.errorCode == "linalg_singular_matrix",
               "a singular change of basis is rejected");
    }

    // The matrix exponential in three regimes.
    {
        Result r = solve("linalg_matrix_exp", {{"matrix", "0, 1; -1, 0"}});
        expect(r.ok, "the rotation exponential is computed");
        expect(toPlain(r.solution) ==
                   "e^{At} = [[cos(t), sin(t)]; [-sin(t), cos(t)]]",
               "a skew matrix gives a rotation");
        expect(r.checks.size() == 1 && allChecksOk(r),
               "the exponential is the identity at zero");
    }
    {
        Result r = solve("linalg_matrix_exp", {{"matrix", "1, 1; 0, 1"}});
        expect(r.ok, "the repeated eigenvalue case is computed");
        expect(toPlain(r.solution) ==
                   "e^{At} = [[exp(t), t*exp(t)]; [0, exp(t)]]",
               "a Jordan block adds the linear term");
    }
    {
        Result r = solve("linalg_matrix_exp",
                         {{"matrix", "1, 0, 0; 0, 2, 0; 0, 0, 3"}});
        expect(r.ok, "a diagonal matrix is exponentiated entry by entry");
        expect(toPlain(r.solution) ==
                   "e^{At} = [[exp(t), 0, 0]; [0, exp(2*t), 0]; [0, 0, "
                   "exp(3*t)]]",
               "the diagonal case is correct");
    }

    // Positive definite matrices and Cholesky.
    {
        Result r = solve("linalg_positive_definite",
                         {{"matrix", "4, 2; 2, 3"}});
        expect(r.ok, "the Cholesky factorization succeeds");
        expect(toPlain(r.solution) ==
                   "A = L L^T,   L = [[2, 0]; [1, sqrt(2)]]",
               "the Cholesky factor matches the reference");
        expect(r.checks.size() == 2 && allChecksOk(r),
               "L L^T = A and L is lower triangular");
    }
    {
        Result r = solve("linalg_positive_definite",
                         {{"matrix", "1, 2; 2, 1"}});
        expect(!r.ok && r.errorCode == "linalg_not_positive_definite",
               "an indefinite matrix is rejected");
    }
    {
        // The leading-minor threshold rejects a matrix whose Cholesky pivot
        // is tiny but still above the factorization's own numeric cutoff.
        Result r = solve("linalg_positive_definite",
                         {{"matrix", "1/100000000000, 0; 0, 1"}});
        expect(!r.ok && r.errorCode == "linalg_not_positive_definite",
               "a near-singular matrix is rejected as not positive definite");
    }
    {
        Result r = solve("linalg_positive_definite",
                         {{"matrix", "a, 0; 0, a"}});
        expect(r.ok, "a symbolic positive definite matrix is factored");
        expect(toPlain(r.solution) ==
                   "A = L L^T,   L = [[sqrt(a), 0]; [0, sqrt(a)]]",
               "the symbolic Cholesky factor is kept exact");
    }

    // The SVD, the rank and the pseudoinverse.
    {
        Result r = solve("linalg_svd", {{"matrix", "3, 0; 0, 2"}});
        expect(r.ok, "the SVD is computed");
        expect(toPlain(r.solution) ==
                   "sigma = (sigma_1 = 3,   sigma_2 = 2),   rank = 2,   "
                   "cond(A) = 1.5",
               "the singular values and condition number match");
        expect(r.checks.size() == 3 && allChecksOk(r),
               "U S V^T = A, U^T U = I and A A^+ A = A");
    }
    {
        Result r = solve("linalg_svd", {{"matrix", "1, 0; 0, 0"}});
        expect(r.ok, "a rank-deficient SVD is computed");
        expect(toPlain(r.solution) ==
                   "sigma = (sigma_1 = 1,   sigma_2 = 0),   rank = 1,   "
                   "cond(A) = inf",
               "the zero singular value makes the matrix singular");
        expect(allFunctions(r).find("A^+ = [[1, 0]; [0, 0]]") !=
                   std::string::npos,
               "the rank-deficient pseudoinverse drops zero singular directions");
        expect(r.checks.size() == 3 && allChecksOk(r),
               "the rank-deficient SVD still satisfies all checks");
    }
    {
        Result r = solve("linalg_svd", {{"matrix", "a, 0; 0, 1"}});
        expect(!r.ok && r.errorCode == "linalg_numeric_required",
               "a symbolic SVD asks for numbers");
    }

    // Norms and the condition number.
    {
        Result r = solve("linalg_norm", {{"matrix", "1, -2; 3, 4"}});
        expect(r.ok, "the norms are computed");
        const std::string f = allFunctions(r);
        expect(toPlain(r.solution).find("||A||_1 = 6") != std::string::npos,
               "the 1-norm is the largest column sum");
        expect(toPlain(r.solution).find("||A||_inf = 7") != std::string::npos,
               "the infinity-norm is the largest row sum");
        expect(r.checks.size() == 2 && allChecksOk(r),
               "the norm inequalities hold");
    }
    {
        Result r = solve("linalg_norm", {{"matrix", "3, 0; 0, 4"}});
        expect(r.ok, "a diagonal matrix's norms are computed");
        expect(allStepMath(r).find("||A||_F = 5") != std::string::npos,
               "the Frobenius norm takes the square root");
        expect(r.checks.size() == 2 && allChecksOk(r),
               "the norm inequalities hold for a diagonal matrix");
    }

    // Power iteration on a symmetric matrix.
    {
        Result r = solve("linalg_power_iteration",
                         {{"matrix", "2, 1; 1, 2"}, {"start", "1, 0"}});
        expect(r.ok, "power iteration converges");
        expect(toPlain(r.solution).find("lambda_1 = 3") != std::string::npos,
               "the dominant eigenvalue is 3");
        expect(r.warnings.empty(), "the iteration converges without a warning");
        expect(r.checks.size() == 1 && allChecksOk(r),
               "the eigenpair residual is small");
    }

    // The QR algorithm exposes the eigenvalues on the diagonal.
    {
        Result r = solve("linalg_qr_algorithm", {{"matrix", "2, 1; 1, 2"}});
        expect(r.ok, "the QR iteration runs");
        expect(toPlain(r.solution) == "lambda_1 = 3,   lambda_2 = 1",
               "the eigenvalues are read from the diagonal");
        expect(r.checks.size() == 1 && allChecksOk(r),
               "the off-diagonal part decreases");
    }
    {
        Result r = solve("linalg_qr_algorithm", {{"matrix", "1, 2; 3, 4"}});
        expect(!r.ok && r.errorCode == "linalg_not_symmetric",
               "the QR algorithm requires a symmetric matrix");
    }

    // Jacobi and Gauss-Seidel.
    {
        Result r = solve("linalg_iterative",
                         {{"matrix", "4, 1; 1, 3"}, {"rhs", "1, 2"}});
        expect(r.ok, "Jacobi converges");
        expect(toPlain(r.solution).find("x = (1/11, 7/11)") !=
                   std::string::npos,
               "the Jacobi solution matches the direct solve");
        expect(r.warnings.empty(), "no divergence warning");
    }
    {
        Result r = solve("linalg_iterative",
                         {{"matrix", "4, 1; 1, 3"},
                          {"rhs", "1, 2"},
                          {"method", "gauss_seidel"}});
        expect(r.ok, "Gauss-Seidel converges");
        expect(toPlain(r.solution).find("x = (1/11, 7/11)") !=
                   std::string::npos,
               "Gauss-Seidel reaches the same solution");
    }
    {
        Result r = solve("linalg_iterative",
                         {{"matrix", "1, 2; 2, 1"}, {"rhs", "3, 3"}});
        expect(!r.ok && r.errorCode == "linalg_iterative_diverged",
               "a diverging iteration is refused");
    }

    // Linear programming by the simplex method.
    {
        Result r = solve("linalg_lp",
                         {{"objective", "3, 2"},
                          {"constraints", "1, 1; 1, 0; 0, 1"},
                          {"bounds", "4, 2, 3"}});
        expect(r.ok, "the linear program is solved");
        expect(toPlain(r.solution) == "x = (2, 2),   z = 10",
               "the optimum matches the reference");
        expect(r.checks.size() == 1 && allChecksOk(r),
               "the vertex is feasible");
    }
    {
        Result r = solve("linalg_lp",
                         {{"objective", "1, 1"},
                          {"constraints", "-1, 0; 0, -1"},
                          {"bounds", "1, 1"}});
        expect(!r.ok && r.errorCode == "linalg_lp_unbounded",
               "an unbounded program is reported");
    }

    // 2x2 zero-sum games.
    {
        Result r = solve("linalg_game", {{"matrix", "3, 0; 0, 2"}});
        expect(r.ok, "the mixed game is solved");
        expect(toPlain(r.solution) ==
                   "value = 1.2,   row strategy = (0.4, 0.6),   column "
                   "strategy = (0.4, 0.6)",
               "the mixed strategies match the reference");
        expect(r.checks.size() == 1 && allChecksOk(r),
               "the mixed strategies attain the value");
    }
    {
        Result r = solve("linalg_game", {{"matrix", "3, 1; 2, 1"}});
        expect(r.ok, "the saddle point is found");
        expect(toPlain(r.solution) ==
                   "value = 1,   row strategy = (1, 0),   column strategy = "
                   "(0, 1)",
               "the pure equilibrium matches maximin = minimax");
    }

    // The spectral theorem.
    {
        Result r = solve("linalg_symmetric", {{"matrix", "2, 1; 1, 2"}});
        expect(r.ok, "the orthogonal diagonalization is computed");
        expect(r.checks.size() == 2 && allChecksOk(r),
               "Q^T Q = I and Q D Q^T = A");
        expect(allFunctions(r).find("Q = ") != std::string::npos,
               "the eigenvector matrix is reported");
    }
    {
        Result r = solve("linalg_symmetric", {{"matrix", "1, 2; 3, 4"}});
        expect(!r.ok && r.errorCode == "linalg_not_symmetric",
               "a non-symmetric matrix is rejected");
    }
}

// Phase 2 of the bug-hunt plan: 1x1–8x8 coverage, overflow, and the error
// codes the app relies on.  Every case here was a real failure before the fix.
static void testPhase2Regressions() {
    // 8x8 matrices are the exact size cap and must be accepted.
    const std::string diag8 =
        "2, 0, 0, 0, 0, 0, 0, 0; 0, 2, 0, 0, 0, 0, 0, 0;"
        " 0, 0, 2, 0, 0, 0, 0, 0; 0, 0, 0, 2, 0, 0, 0, 0;"
        " 0, 0, 0, 0, 2, 0, 0, 0; 0, 0, 0, 0, 0, 2, 0, 0;"
        " 0, 0, 0, 0, 0, 0, 2, 0; 0, 0, 0, 0, 0, 0, 0, 2";
    {
        Result r = solve("linalg_det", {{"matrix", diag8}});
        expect(r.ok, "an 8x8 determinant is computed");
        expect(toPlain(r.solution) == "det(A) = 256",
               "the 8x8 diagonal determinant is 2^8");
    }
    {
        Result r = solve("linalg_rank", {{"matrix", diag8}});
        expect(r.ok, "the rank of an 8x8 matrix is computed");
        expect(toPlain(r.solution).find("rank(A) = 8") != std::string::npos,
               "an 8x8 diagonal matrix has rank 8");
    }
    {
        Result r = solve("linalg_inverse", {{"matrix", diag8}});
        expect(r.ok, "the inverse of an 8x8 matrix is computed");
        expect(toPlain(r.solution).find("1/2") != std::string::npos,
               "the inverse of 2I is (1/2)I for 8x8");
    }
    {
        Result r = solve("linalg_lu", {{"matrix", diag8}});
        expect(r.ok, "the LU factorisation of an 8x8 matrix is computed");
    }
    {
        Result r = solve("linalg_gaussian",
                         {{"matrix", diag8},
                          {"rhs", "2; 2; 2; 2; 2; 2; 2; 2"}});
        expect(r.ok && r.errorCode.empty(), "the 8x8 linear solve completes");
    }
    // 6x6 matrices must be accepted by the exact workbenches.
    const std::string diag6 = "2, 0, 0, 0, 0, 0; 0, 2, 0, 0, 0, 0;"
                              " 0, 0, 2, 0, 0, 0; 0, 0, 0, 2, 0, 0;"
                              " 0, 0, 0, 0, 2, 0; 0, 0, 0, 0, 0, 2";
    {
        Result r = solve("linalg_det", {{"matrix", diag6}});
        expect(r.ok, "a 6x6 determinant is computed");
        expect(toPlain(r.solution) == "det(A) = 64",
               "the 6x6 diagonal determinant is 2^6");
    }
    {
        Result r = solve("linalg_rank", {{"matrix", diag6}});
        expect(r.ok, "the rank of a 6x6 matrix is computed");
        expect(toPlain(r.solution).find("rank(A) = 6") != std::string::npos,
               "a 6x6 diagonal matrix has rank 6");
    }
    {
        Result r = solve("linalg_inverse", {{"matrix", diag6}});
        expect(r.ok, "the inverse of a 6x6 matrix is computed");
        expect(toPlain(r.solution).find("1/2") != std::string::npos,
               "the inverse of 2I is (1/2)I");
    }
    {
        Result r = solve("linalg_lu", {{"matrix", diag6}});
        expect(r.ok, "the LU factorisation of a 6x6 matrix is computed");
    }
    {
        Result r = solve("linalg_det", {{"matrix", "5"}});
        expect(r.ok && toPlain(r.solution) == "det(A) = 5",
               "a 1x1 determinant is the entry");
    }

    // Whitespace-separated rows are rows of entries, not one number.
    {
        Result r = solve("linalg_det", {{"matrix", "1 2; 3 4"}});
        expect(r.ok && toPlain(r.solution) == "det(A) = -2",
               "a space-separated matrix is read entry by entry");
    }
    {
        Result r = solve("linalg_det", {{"matrix", "[1 2; 3 4]"}});
        expect(r.ok && toPlain(r.solution) == "det(A) = -2",
               "a bracketed space-separated matrix is read entry by entry");
    }

    // FFT accepts any power of two from 2 to 16 and rejects other lengths.
    {
        Result r = solve("linalg_fft", {{"signal", "1, 2"}});
        expect(r.ok, "a length-2 FFT is computed");
        expect(allFunctions(r).find("X_0 = 3") != std::string::npos &&
                   allFunctions(r).find("X_1 = -1") != std::string::npos,
               "the length-2 transform matches the reference");
    }
    {
        Result r = solve("linalg_fft", {{"signal", "1, 2, 3"}});
        expect(!r.ok && r.errorCode == "linalg_fft_length",
               "a non-power-of-two FFT length is refused");
    }

    // A wide matrix is not a rank failure.
    {
        Result r = solve("linalg_qr", {{"matrix", "1, 2, 3; 4, 5, 6"}});
        expect(!r.ok && r.errorCode == "linalg_requires_tall_matrix",
               "a wide QR is reported as needing a tall matrix");
    }

    // Irrational eigenvalues fall back to a verified numeric diagonalization.
    {
        Result r = solve("linalg_diagonalize", {{"matrix", "1, 2; 3, 4"}});
        expect(r.ok, "an irrational spectrum is diagonalized numerically");
        expect(r.checks.size() == 2 && allChecksOk(r),
               "A P = P D and P invertible are certified");
    }
    {
        Result r = solve("linalg_diagonalize", {{"matrix", "1, 1; 0, 1"}});
        expect(!r.ok && r.errorCode == "linalg_not_diagonalizable",
               "a defective matrix is refused");
    }

    // Power iteration restarts until the eigenpair is genuine.
    {
        Result r = solve("linalg_power_iteration",
                         {{"matrix", "0, 5, -6; 5, -6, -3; -6, -3, 0"}});
        expect(r.ok, "power iteration converges on a hard symmetric matrix");
        expect(r.checks.size() == 1 && allChecksOk(r),
               "the reported eigenpair satisfies A v = lambda v");
    }

    // A diverging iterative solver is an error, never a presented answer.
    {
        Result r = solve("linalg_iterative",
                         {{"matrix", "14, 8; 8, 2"}, {"rhs", "-6; -5"}});
        expect(!r.ok && r.errorCode == "linalg_iterative_diverged",
               "a diverging Jacobi iteration is refused");
    }

    // Exact arithmetic refuses to wrap on int64 overflow.
    {
        Result r = solve("linalg_det",
                         {{"matrix", "1099511627776, 1, 0; 1, 1099511627776,"
                                     " 1; 0, 1, 1099511627776"}});
        expect(!r.ok && r.errorCode == "integer_overflow",
               "a determinant that overflows int64 reports integer_overflow");
    }

    // A product of rationals is reduced once: (a/C)^2 * M stays exact even
    // when a^2/C^2 alone would exceed int64.  Gram-Schmidt's unit-length check
    // squares normalised radical vectors and hit exactly that case.
    {
        Result r = solve("linalg_gram_schmidt",
                         {{"vectors", "-3, -3, -2, -4, 4, -2;"
                                      " 4, 4, 0, -4, -1, 2;"
                                      " -2, -2, 4, 0, 1, 1;"
                                      " -2, -1, 2, -3, 1, -2"}});
        expect(r.ok, "Gram-Schmidt stays exact for 6-component vectors");
        expect(r.checks.size() == 3 && allChecksOk(r),
               "the orthogonal and orthonormal bases are certified");
    }
    {
        Result r = solve(
            "linalg_positive_definite",
            {{"matrix", "29, -8, -4, -7, -12, 31; -8, 41, -5, -26, -16, -28;"
                        " -4, -5, 30, 20, -1, 3; -7, -26, 20, 70, -7, -12;"
                        " -12, -16, -1, -7, 31, 9; 31, -28, 3, -12, 9, 56"}});
        expect(r.ok, "a 6x6 Cholesky factorisation stays exact");
        expect(r.checks.size() == 2 && allChecksOk(r),
               "L L^T = A is certified for the 6x6 factor");
    }

    // A 6x6 power goes through the numeric diagonalisation, but the displayed
    // A^k is still the exact integer product.
    {
        Result r = solve("linalg_power",
                         {{"matrix", "0, 3, -2, -2, -3, -3; 4, 2, 2, 2, -4, -3;"
                                     " -4, -4, 1, 4, 1, -3; 1, -4, -2, -2, -3, -1;"
                                     " -2, 3, 1, -3, 0, 4; -3, 3, 0, -1, 3, 0"},
                          {"power", "3"}});
        expect(r.ok, "a 6x6 matrix power is computed");
        expect(toPlain(r.solution).find("83, -59, -98") != std::string::npos,
               "the 6x6 power is the exact integer product");
        expect(r.checks.size() == 1 && allChecksOk(r),
               "P D^k P^{-1} = A^k is certified");
    }

    // A start vector orthogonal to the dominant eigenvector converges to the
    // next eigenvalue; the dominant one must still win.
    {
        Result r = solve("linalg_power_iteration",
                         {{"matrix", "8, -2, 1; -2, 8, 1; 1, 1, 4"}});
        expect(r.ok, "power iteration skips an orthogonal start");
        expect(toPlain(r.solution).find("lambda_1 = 10") != std::string::npos,
               "the reported eigenvalue is the dominant one");
    }

    // 19-digit entries are legal int64 values; the arithmetic decides whether
    // the result overflows.
    {
        Result r = solve("linalg_det", {{"matrix", "4611686018427387904"}});
        expect(r.ok &&
                   toPlain(r.solution) == "det(A) = 4611686018427387904",
               "a 19-digit entry is parsed exactly");
    }
    {
        Result r = solve("linalg_power",
                         {{"matrix", "4611686018427387904"}, {"power", "2"}});
        expect(!r.ok && r.errorCode == "integer_overflow",
               "squaring 2^62 reports integer_overflow");
    }
}


static bool hasWarning(const Result& r, const std::string& code) {
    for (const auto& w : r.warnings)
        if (w == code) return true;
    return false;
}

// Phase 4 of the deep audit: permanent regression tests for the linear
// algebra, dynamical-systems, ODE and polynomial findings.  Every successful
// case also asserts that verified matches the recorded checks.
static void testPhase4Regressions() {
    // ------------------------------------------------------------ LA-002
    {
        Result r = solve("linalg_numeric_eigen", {{"matrix", "0, -1; 1, 0"}});
        expectOk(r, "LA-002 rotation matrix eigenvalues converge");
        expect(toPlain(r.solution) == "lambda_1 = -1i,   lambda_2 = 1i",
               "LA-002 rotation eigenvalues are the expected imaginary pair");
    }
    {
        Result r = solve("linalg_numeric_eigen",
                         {{"matrix", "0, 0, 1; 1, 0, 0; 0, 1, 0"}});
        expectOk(r, "LA-002 3x3 cyclic permutation eigenvalues converge");
        expect(toPlain(r.solution) ==
                   "lambda_1 = -0.5 - 0.8660254i,   lambda_2 = -0.5 + 0.8660254i,   "
                   "lambda_3 = 1",
               "LA-002 cyclic permutation exposes all cube roots of unity");
    }
    {
        Result r = solve("linalg_numeric_eigen",
                         {{"matrix", "2e-15, 1e-15; 1e-15, 2e-15"}});
        expectOk(r, "LA-002 tiny scaled matrix eigenvalues converge");
        expect(toPlain(r.solution) == "lambda_1 = 3e-15,   lambda_2 = 1e-15",
               "LA-002 deflation threshold is scaled to the matrix");
    }
    {
        Result r = solve(
            "linalg_numeric_eigen",
            {{"matrix", "0, 0, 0, 0, 1; 1, 0, 0, 0, 0; 0, 1, 0, 0, 0; "
                        "0, 0, 1, 0, 0; 0, 0, 0, 1, 0"}});
        expectOk(r, "LA-002 5x5 cyclic shift (z^5 - 1) converges");
    }

    // ------------------------------------------------------------ LA-003
    {
        Result r = solve("linalg_iterative",
                         {{"matrix", "4, 1; 1, 3"},
                          {"rhs", "sin(pi/2), sqrt(4)"},
                          {"method", "jacobi"}},
                         {{"max_iter", 100}, {"tol", 1e-10}});
        expectOk(r, "LA-003 parenthesised trig/sqrt rhs is parsed");
        expect(toPlain(r.solution) == "x = (1/11, 7/11),   ||A x - b|| = 0",
               "LA-003 sin(pi/2), sqrt(4) gives the exact rational solution");
    }
    {
        Result r = solve("linalg_iterative",
                         {{"matrix", "4, 1; 1, 3"},
                          {"rhs", "1/(2+3), 2"}, {"method", "jacobi"}},
                         {{"max_iter", 100}, {"tol", 1e-10}});
        expectOk(r, "LA-003 rational expression rhs is parsed");
        expect(toPlain(r.solution) == "x = (-7/55, 39/55),   ||A x - b|| = 0",
               "LA-003 1/(2+3) stays a quotient instead of losing parentheses");
    }
    {
        Result r = solve("linalg_numeric_solve",
                         {{"matrix", "4, 1; 1, 3"},
                          {"rhs", "sqrt(2), 1/(2+3)"}});
        expectOk(r, "LA-003 numeric solver parses radical/quotient rhs");
        expect(toPlain(r.solution) ==
                   "x = (0.367513, -0.0558376),   ||A x - b|| = 0",
               "LA-003 numeric solve returns the expected solution");
    }

    // ------------------------------------------------------------ LA-004
    for (const char* method :
         {"cg", "bicgstab", "gmres", "jacobi", "gauss_seidel"}) {
        Result r = solve("linalg_sparse_solve",
                         {{"matrix", "1 1 4; 1 2 1; 2 1 1; 2 2 3"},
                          {"rhs", "1e-9, 2e-9"}, {"method", method}},
                         {{"max_iter", 100}});
        expectOk(r, std::string("LA-004 tiny rhs sparse ") + method +
                       " solves");
        expect(toPlain(r.solution) ==
                   "x = (9.09091e-11, 6.36364e-10),   ||A x - b|| = 0",
               std::string("LA-004 tiny rhs sparse ") + method +
                   " does not collapse to zero");
    }

    // ------------------------------------------------------------ LA-005
    {
        const std::string mm =
            "%%MatrixMarket matrix coordinate real symmetric\n"
            "% sym\n"
            "2 2 2\n"
            "1 1 2\n"
            "2 1 1\n";
        Result r = solve("linalg_sparse_solve",
                         {{"matrix", mm}, {"rhs", "3, 4"},
                          {"method", "gmres"}},
                         {{"max_iter", 20}});
        expectOk(r, "LA-005 MatrixMarket symmetric matrix solves");
        expect(toPlain(r.solution) == "x = (4, -5),   ||A x - b|| = 0",
               "LA-005 symmetric entry fills the mirrored position");
    }
    {
        const std::string mm =
            "%%MatrixMarket matrix coordinate real skew-symmetric\n"
            "2 2 1\n"
            "2 1 1\n";
        Result r = solve("linalg_sparse_solve",
                         {{"matrix", mm}, {"rhs", "1, 2"},
                          {"method", "gmres"}});
        expectOk(r, "LA-005 MatrixMarket skew-symmetric matrix solves");
        expect(toPlain(r.solution) == "x = (2, -1),   ||A x - b|| = 0",
               "LA-005 skew-symmetric entry fills with the opposite sign");
    }
    {
        const std::string mm =
            "%%MatrixMarket matrix coordinate pattern symmetric\n"
            "2 2 1\n"
            "2 1\n";
        Result r = solve("linalg_sparse_power", {{"matrix", mm}});
        expectFail(r, "linalg_power_iteration_not_converged",
                   "LA-005 MatrixMarket pattern symmetric is parsed as a "
                   "symmetric zero-diagonal matrix");
    }
    {
        const std::string mm =
            "%%MatrixMarket matrix coordinate complex general\n"
            "2 2 2\n"
            "1 1 2 1\n"
            "2 2 3 -1\n";
        Result r = solve("linalg_sparse_solve",
                         {{"matrix", mm}, {"rhs", "1, 2"},
                          {"method", "gmres"}},
                         {{"max_iter", 40}});
        expectOk(r, "LA-005 complex MatrixMarket entries solve iteratively");
        expect(toPlain(r.solution).find("||A x - b||") != std::string::npos,
               "LA-005 complex solve reports a residual certificate");
    }
    {
        const std::string mm =
            "%%MatrixMarket matrix coordinate real general\n"
            "2 3 1\n"
            "1 1 1\n";
        Result r = solve("linalg_sparse_solve",
                         {{"matrix", mm}, {"rhs", "1, 2"},
                          {"method", "gmres"}});
        expectFail(r, "linalg_not_square",
                   "LA-005 rectangular MatrixMarket header is refused");
    }

    // ------------------------------------------------------------ LA-006
    {
        Result r = solve("linalg_sparse_power",
                         {{"matrix", "1 2 1\n2 1 -1"},
                          {"method", "inverse"}});
        expectFail(r, "linalg_power_iteration_not_converged",
                   "LA-006 inverse iteration reports breakdown instead of "
                   "dividing by zero");
    }
    {
        Result r = solve("linalg_sparse_power", {{"matrix", "1 1 4; 2 2 1"}});
        expectOk(r, "LA-006 sparse power iteration finds the dominant value");
        expect(toPlain(r.solution).find("lambda = 4") != std::string::npos,
               "LA-006 power iteration eigenvalue is the dominant 4");
    }
    {
        Result r = solve("linalg_sparse_power",
                         {{"matrix", "1 1 4; 2 2 1"}, {"method", "inverse"}});
        expectOk(r, "LA-006 sparse inverse iteration finds the smallest value");
        expect(toPlain(r.solution).find("lambda = 1") != std::string::npos,
               "LA-006 inverse iteration eigenvalue is the smallest 1");
    }

    // ------------------------------------------------------------ LA-007
    {
        Result r = solve("linalg_sparse_solve",
                         {{"matrix", "1 1 4; 1 2 2; 2 1 3; 2 2 1"},
                          {"rhs", "1, 2"}, {"method", "gmres"}},
                         {{"max_iter", 1}});
        expectFail(r, "linalg_iterative_not_converged",
                   "LA-007 GMRES honours max_iter = 1");
    }
    {
        Result r = solve("linalg_sparse_solve",
                         {{"matrix", "1 1 4; 1 2 2; 2 1 3; 2 2 1"},
                          {"rhs", "1, 2"}, {"method", "gmres"}},
                         {{"max_iter", 2}});
        expectOk(r, "LA-007 GMRES converges with max_iter = 2");
        expect(toPlain(r.solution) == "x = (1.5, -2.5),   ||A x - b|| = 0",
               "LA-007 GMRES solution is exact at the allowed iteration");
    }

    // ------------------------------------------------------------ LA-008
    {
        Result r = solve("linalg_numeric_least_squares",
                         {{"matrix", "1e8, 0; 0, 1e8; 1e8, 1e8"},
                          {"rhs", "1e8, 2e8, 3e8"}});
        expectOk(r, "LA-008 large-scale least squares verifies");
        expect(toPlain(r.solution) == "x = (1, 2),   ||b - A x|| = 0",
               "LA-008 large-scale normal equations are satisfied");
    }
    {
        Result r = solve("linalg_numeric_least_squares",
                         {{"matrix", "1e-8, 0; 0, 1e-8; 1e-8, 1e-8"},
                          {"rhs", "1e-8, 2e-8, 3e-8"}});
        expectOk(r, "LA-008 tiny-scale least squares verifies");
        expect(toPlain(r.solution) == "x = (1, 2),   ||b - A x|| = 0",
               "LA-008 tiny-scale normal equations are satisfied");
    }

    // ------------------------------------------------------------ LA-009
    {
        Result r = solve("linalg_numeric_lu",
                         {{"matrix", "1e-12, 0; 0, 2e-12"}});
        expectOk(r, "LA-009 tiny-scale LU verifies");
        expect(toPlain(r.solution) ==
                   "P A = L U,   L = [[1, 0]; [0, 1]],   "
                   "U = [[1e-12, 0]; [0, 2e-12]]",
               "LA-009 tiny-scale LU keeps the scale");
    }
    {
        Result r = solve("linalg_numeric_cholesky",
                         {{"matrix", "1e-12, 0; 0, 2e-12"}});
        expectOk(r, "LA-009 tiny-scale Cholesky verifies");
        expect(toPlain(r.solution) ==
                   "L = [[1e-06, 0]; [0, 1.41421e-06]]",
               "LA-009 tiny-scale Cholesky keeps the scale");
    }
    {
        Result r = solve("linalg_numeric_svd",
                         {{"matrix", "1e-12, 0; 0, 2e-12"}});
        expectOk(r, "LA-009 tiny-scale numeric SVD verifies");
        expect(toPlain(r.solution) ==
                   "sigma = sigma_1 = 2e-12,   sigma_2 = 1e-12,   rank = 2",
               "LA-009 tiny-scale singular values keep rank 2");
    }
    {
        Result r = solve("linalg_numeric_qr",
                         {{"matrix", "1e-12, 0; 0, 2e-12"}});
        expectOk(r, "LA-009 tiny-scale numeric QR verifies");
        expect(toPlain(r.solution) ==
                   "Q = [[-1, 0]; [0, -1]],   "
                   "R = [[-1e-12, 0]; [0, -2e-12]]",
               "LA-009 tiny-scale QR keeps the scale");
    }

    // ------------------------------------------------------------ LA-010
    {
        Result r = solve("linalg_numeric_eigen",
                         {{"matrix", "4, 2; 2, 3"}});
        expectOk(r, "LA-010 numeric eigen records both checks");
        expect(r.checks.size() == 2,
               "LA-010 eigenvector and independence checks are both present");
        expect(toPlain(r.solution) ==
                   "lambda_1 = 5.5615528,   lambda_2 = 1.4384472",
               "LA-010 numeric eigen values are correct");
    }

    // ------------------------------------------------------------ LA-011
    {
        Result r = solve("linalg_gaussian",
                         {{"matrix", "1, 1; 1, 1"}, {"rhs", "1; 1"}});
        expectOk(r, "LA-011 underdetermined system verifies");
        expect(hasWarning(r, "warning.linear_system_infinite_solutions"),
               "LA-011 infinite solutions are labelled");
        expect(toPlain(r.solution) == "x = (1, 0) + t_1 [[-1]; [1]]",
               "LA-011 parametric solution is complete");
    }
    {
        Result r = solve("linalg_gaussian",
                         {{"matrix", "1, 1; 1, 1"}, {"rhs", "1; 2"}});
        expectFail(r, "linalg_inconsistent_system",
                   "LA-011 inconsistent parallel system is refused");
    }
    {
        Result r = solve("linalg_gaussian",
                         {{"matrix", "sin(pi), 1; 1, 0"}, {"rhs", "1; 2"}});
        expectOk(r, "LA-011 sin(pi) pivot is treated as exact zero");
        expect(toPlain(r.solution) == "x = (2, 1)",
               "LA-011 symbolic-zero pivot swaps rows correctly");
    }

    // ------------------------------------------------------------ LA-012
    {
        Result r = solve("linalg_matrix_scalar",
                         {{"matrix", "1, -2; 3, 4"},
                          {"scalar", "1e-10"}});
        expectOk(r, "LA-012 tiny scalar multiplication verifies");
        expect(toPlain(r.solution) ==
                   "c A = [[1/10000000000, -1/5000000000]; "
                   "[3/10000000000, 1/2500000000]]",
               "LA-012 tiny scalar is represented exactly");
        expect(r.assumptions.empty(),
               "LA-012 exact rational scaling needs no generic assumption");
        expect(r.checks.size() == 1 &&
                   r.checks[0].detailMath == "(1/c)(cA) = A",
               "LA-012 asserts the reciprocal scaling identity");
    }

    // ------------------------------------------------------------ LA-013
    {
        Result r = solve("linear_solve",
                         {{"matrix", "4, 1; 1, 3"}, {"rhs", "1, 2"},
                          {"method", "bogus"}});
        expectFail(r, "linalg_bad_method",
                   "LA-013 linear_solve rejects an unknown method");
    }
    {
        Result r = solve("linear_solve",
                         {{"matrix", "4, 1; 1, 3"}, {"rhs", "1, 2"},
                          {"method", "cramer"}});
        expectOk(r, "LA-013 linear_solve accepts Cramer's rule");
        expect(toPlain(r.solution) == "x = (1/11, 7/11)",
               "LA-013 Cramer solution is correct");
    }
    {
        Result r = solve("linalg_iterative",
                         {{"matrix", "4, 1; 1, 3"}, {"rhs", "1, 2"},
                          {"method", "typo"}});
        expectFail(r, "linalg_bad_method",
                   "LA-013 linalg_iterative rejects an unknown method");
    }
    {
        Result r = solve("linalg_sparse_solve",
                         {{"matrix", "1 1 4; 1 2 1; 2 1 1; 2 2 3"},
                          {"rhs", "5, 4"}, {"method", "typo"}});
        expectFail(r, "linalg_bad_method",
                   "LA-013 linalg_sparse_solve rejects an unknown method");
    }
    {
        Result r = solve("linalg_sparse_power",
                         {{"matrix", "1 1 2; 2 2 2"},
                          {"method", "typo"}});
        expectFail(r, "linalg_bad_method",
                   "LA-013 linalg_sparse_power rejects an unknown method");
    }

    // ------------------------------------------------------------ LA-014
    for (const char* text : {"[[2, 1], [1, -1]]", "[[1,2];[3,4]]",
                             "[1,2],[3,4]"}) {
        Result r = solve("linalg_det", {{"matrix", text}});
        expectOk(r, std::string("LA-014 determinant parses matrix ") + text);
        expect(toPlain(r.solution) ==
                   (std::string(text) == "[[2, 1], [1, -1]]"
                        ? "det(A) = -3"
                        : "det(A) = -2"),
               std::string("LA-014 determinant value for ") + text);
    }

    // ------------------------------------------------------- LA-015/LA-019
    {
        Result r = solve(
            "linalg_fft",
            {{"signal", "1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16"}});
        expectOk(r, "LA-015 FFT accepts 16 samples through signal");
        expect(toPlain(r.solution).find("X_15 = ") != std::string::npos,
               "LA-015 FFT reports all 16 frequency bins");
    }
    {
        Result r = solve("linalg_fft",
                         {{"signal",
                           "1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17"}});
        expectFail(r, "linalg_fft_length",
                   "LA-015 FFT rejects a 17-sample input");
    }
    {
        Result r = solve("linalg_svd", {{"matrix", "1e8, 0; 0, 5"}});
        expectOk(r, "LA-019 exact SVD keeps the small singular value");
        expect(toPlain(r.solution) ==
                   "sigma = (sigma_1 = 1e+08,   sigma_2 = 5),   rank = 2,   "
                   "cond(A) = 2e+07",
               "LA-019 exact SVD of diag(1e8, 5) is correct");
    }
    {
        Result r = solve("linalg_numeric_svd",
                         {{"matrix", "1e8, 0; 0, 5"}});
        expectOk(r, "LA-019 numeric SVD does not form A^T A");
        expect(toPlain(r.solution) ==
                   "sigma = sigma_1 = 1e+08,   sigma_2 = 5,   rank = 2",
               "LA-019 numeric SVD retains rank 2 for diag(1e8, 5)");
    }

    // ------------------------------------------------------- LA-016/LA-017
    {
        Result r = solve("linalg_det",
                         {{"matrix", "sin(pi), 1; 1, 0"}});
        expectOk(r, "LA-016 determinant treats sin(pi) as exact zero");
        expect(toPlain(r.solution) == "det(A) = -1",
               "LA-016 determinant with symbolic zero is -1");
    }
    {
        Result r = solve("linalg_rank",
                         {{"matrix", "sin(pi), 1; 1, 0"}});
        expectOk(r, "LA-016 rank treats sin(pi) as exact zero");
        expect(toPlain(r.solution) == "rank(A) = 2,  nullity(A) = 0",
               "LA-016 rank with symbolic zero is 2");
    }
    {
        Result r = solve("linalg_inverse",
                         {{"matrix", "sin(pi), 1; 1, 0"}});
        expectOk(r, "LA-016 inverse treats sin(pi) as exact zero");
        expect(toPlain(r.solution) == "A^{-1} = [[0, 1]; [1, 0]]",
               "LA-016 inverse with symbolic zero is the swap matrix");
    }
    {
        Result r = solve("linalg_lu",
                         {{"matrix", "sin(pi), 1; 1, 0"}});
        expectOk(r, "LA-016 LU treats sin(pi) as exact zero");
        expect(toPlain(r.solution) ==
                   "L = [[1, 0]; [0, 1]],  U = [[1, 0]; [0, 1]],  "
                   "P = [[0, 1]; [1, 0]]",
               "LA-016 LU with symbolic zero swaps the rows");
    }
    {
        Result r = solve("linalg_gaussian",
                         {{"matrix", "sin(pi), 1; 1, 0"},
                          {"rhs", "1; 2"}});
        expectOk(r, "LA-016 Gaussian solve treats sin(pi) as exact zero");
        expect(toPlain(r.solution) == "x = (2, 1)",
               "LA-016 Gaussian solution with symbolic zero is exact");
    }
    {
        Result r = solve("linalg_inverse", {{"matrix", "-1"}});
        expectOk(r, "LA-017 inverse of -1 verifies");
        expect(toPlain(r.solution) == "A^{-1} = [[-1]]",
               "LA-017 scalar -1 inverse is not treated as minus identity");
    }
    {
        Result r = solve("linalg_inverse",
                         {{"matrix", "-2, 0; 0, -1"}});
        expectOk(r, "LA-017 inverse of diag(-2, -1) verifies");
        expect(toPlain(r.solution) == "A^{-1} = [[-1/2, 0]; [0, -1]]",
               "LA-017 negative diagonal inverse keeps the rationals");
    }
    expect(linalg_detail::isProvablyZero(parseExpr("sin(pi)")),
           "LA-016 isProvablyZero recognises sin(pi)");
    expect(!linalg_detail::isProvablyZero(parseExpr("1+1")),
           "LA-016 isProvablyZero rejects a nonzero constant");

    // ------------------------------------------------------------ LA-018
    {
        Result r = solve(
            "matrix_eigen",
            {{"matrix", "500,0,0,0,0,0; 0,600,0,0,0,0; 0,0,700,0,0,0; "
                        "0,0,0,800,0,0; 0,0,0,0,900,0; 0,0,0,0,0,1000"}});
        expectFail(r, "matrix_too_large",
                   "LA-018 matrix_eigen refuses a 6x6 matrix");
    }
    {
        Result r = solve("matrix_eigen", {{"matrix", "500, 0; 0, 600"}});
        expectOk(r, "LA-018 matrix_eigen solves a large diagonal 2x2");
        const std::string plain = toPlain(r.solution);
        expect(plain.find("500") != std::string::npos &&
                   plain.find("600") != std::string::npos,
               "LA-018 matrix_eigen recovers 500 and 600");
    }
    {
        Poly ch;
        ch.c = {Rational(1)};
        const Rational roots[] = {Rational(500), Rational(600),
                                  Rational(700), Rational(800),
                                  Rational(900), Rational(1000)};
        for (const Rational& root : roots) {
            Poly factor;
            factor.c = {Rational(-root.n, root.d), Rational(1)};
            ch = polyMul(ch, factor);
        }
        bool converged = false;
        const std::vector<std::complex<double>> rootsOut =
            linalg_detail::charPolyRoots(ch, &converged);
        expect(rootsOut.size() == 6 && converged,
               "LA-018 charPolyRoots converges on diag(500..1000)");
        std::vector<double> realRoots;
        for (const auto& z : rootsOut) {
            expect(std::fabs(z.imag()) < 1e-6,
                   "LA-018 Fujiwara roots of a real diagonal matrix are real");
            realRoots.push_back(z.real());
        }
        std::sort(realRoots.begin(), realRoots.end());
        if (realRoots.size() == 6) {
            for (int i = 0; i < 6; ++i) {
                expect(std::fabs(realRoots[static_cast<size_t>(i)] -
                                 (500.0 + 100.0 * i)) < 1e-6,
                       "LA-018 charPolyRoots accuracy is better than 1e-6");
            }
        }
    }

    // ------------------------------------------------------------ LA-020
    {
        Result r = solve("linalg_lp",
                         {{"objective", "3, 2"},
                          {"constraints", "1, 1; 1, 0; 0, 1"},
                          {"bounds", "4, 2, 3"}});
        expectOk(r, "LA-020 standard LP verifies");
        expect(toPlain(r.solution) == "x = (2, 2),   z = 10",
               "LA-020 standard LP optimum is (2, 2) with z = 10");
    }
    {
        Result r = solve("linalg_lp",
                         {{"objective", "1e-10, 1e-10"},
                          {"constraints", "1, 1; 1, 0; 0, 1"},
                          {"bounds", "4, 2, 3"}});
        expectOk(r, "LA-020 tiny-objective LP verifies");
        expect(toPlain(r.solution) == "x = (2, 2),   z = 4e-10",
               "LA-020 tiny objective is not rounded away");
    }
    {
        Result r = solve("linalg_lp",
                         {{"objective", "1, 0"}, {"constraints", "0, 1"},
                          {"bounds", "1"}});
        expectFail(r, "linalg_lp_unbounded",
                   "LA-020 unbounded LP is detected");
    }
    {
        Result r = solve("linalg_lp",
                         {{"objective", "1, 0"},
                          {"constraints", "1, 0; 0, 1"},
                          {"bounds", "0, 0"}});
        expectOk(r, "LA-020 degenerate LP at the origin verifies");
        expect(toPlain(r.solution) == "x = (0, 0),   z = 0",
               "LA-020 degenerate LP optimum is the origin");
    }
    {
        // Beale's four-variable cycling example: Bland's rule exits at the
        // optimum x = (0.04, 0, 1, 0), z = 0.05 instead of cycling.
        Result r = solve(
            "linalg_lp",
            {{"objective", "3/4, -150, 1/50, -6"},
             {"constraints",
              "1/4, -60, -1/25, 9; 1/2, -90, -1/50, 3; 0, 0, 1, 0"},
             {"bounds", "0, 0, 1"}});
        expectOk(r, "LA-020 Beale four-variable cycling LP verifies");
        expect(toPlain(r.solution) == "x = (0.04, 0, 1, 0),   z = 0.05",
               "LA-020 Bland's rule reaches the Beale optimum without cycling");
    }

    // ------------------------------------------------------------ LA-021
    {
        Result r = solve("linalg_iterative",
                         {{"matrix", "14, 8; 8, 2"}, {"rhs", "1, 2"},
                          {"method", "jacobi"}},
                         {{"max_iter", 100}});
        expectFail(r, "linalg_iterative_diverged",
                   "LA-021 divergent Jacobi iteration is refused");
        expect(r.checks.size() == 1 && !r.checks[0].ok &&
                   r.checks[0].nameKey ==
                       "check.iterative_residual_is_small",
               "LA-021 divergence records the failed residual check");
    }
    {
        Result r = solve("linalg_iterative",
                         {{"matrix", "0, 0; 0, 0"}, {"rhs", "1, 2"}});
        expectFail(r, "linalg_singular_matrix",
                   "LA-021 singular iterative system is refused");
    }
    {
        Result r = solve("linalg_iterative",
                         {{"matrix", "1e308, 0; 0, 1e308"},
                          {"rhs", "1, 2"}});
        expectFail(r, "linalg_entry_invalid",
                   "LA-021 huge entry is refused instead of producing NaN");
    }
    {
        Result r = solve("linalg_iterative",
                         {{"matrix", "4, 1; 1, 3"}, {"rhs", "1, 2"},
                          {"method", "gauss_seidel"}},
                         {{"max_iter", 100}});
        expectOk(r, "LA-021 Gauss-Seidel on the small system verifies");
        expect(toPlain(r.solution) == "x = (1/11, 7/11),   ||A x - b|| = 0",
               "LA-021 Gauss-Seidel exact solution");
    }

    // ------------------------------------------------------------ LA-022
    {
        Result r = solve("linalg_power",
                         {{"matrix", "0, 1; -1, 0"}, {"power", "3"}});
        expectOk(r, "LA-022 matrix power cube verifies");
        expect(toPlain(r.solution) == "A^3 = [[0, -1]; [1, 0]]",
               "LA-022 rotation cubed is -rotation");
    }
    {
        Result r = solve("linalg_power",
                         {{"matrix", "1, 2; 3, 4"}, {"power", "2"}});
        expectOk(r, "LA-022 matrix square verifies");
        expect(toPlain(r.solution) == "A^2 = [[7, 10]; [15, 22]]",
               "LA-022 [[1,2],[3,4]] squared is correct");
    }
    {
        Result r = solve("linalg_power",
                         {{"matrix", "1e308, 0; 0, 1e308"},
                          {"power", "2"}});
        expectFail(r, "linalg_entry_invalid",
                   "LA-022 power rejects entries whose square overflows");
    }

    // ------------------------------------------------------------ LA-023
    {
        Result r = solve("linalg_positive_definite",
                         {{"matrix", "1e-8, 0; 0, 2e-8"}});
        expectOk(r, "LA-023 tiny positive definite matrix verifies");
        expect(toPlain(r.solution) ==
                   "A = L L^T,   L = [[1/10000, 0]; [0, 1/10000*sqrt(2)]]",
               "LA-023 tiny Cholesky factor is exact");
    }
    {
        Result r = solve("linalg_positive_definite",
                         {{"matrix", "1e-5, 0; 0, 2e-5"}});
        expectOk(r, "LA-023 1e-5 positive definite matrix verifies");
        expect(toPlain(r.solution) ==
                   "A = L L^T,   L = [[1/1000*sqrt(10), 0]; "
                   "[0, 1/500*sqrt(5)]]",
               "LA-023 1e-5 Cholesky factor is exact");
    }
    {
        Result r = solve("linalg_power_iteration",
                         {{"matrix", "2e-12, 0; 0, 3e-12"}});
        expectOk(r, "LA-023 tiny power iteration verifies");
        expect(toPlain(r.solution) == "lambda_1 = 3e-12,   v_1 = (0, 1)",
               "LA-023 tiny power iteration finds 3e-12");
    }
    {
        Result r = solve("linalg_qr_algorithm",
                         {{"matrix", "2e-12, 1e-12; 1e-12, 3e-12"}});
        expectOk(r, "LA-023 tiny QR algorithm verifies");
        expect(toPlain(r.solution) ==
                   "lambda_1 = 1.381966e-12,   lambda_2 = 3.618034e-12",
               "LA-023 tiny QR algorithm resolves both eigenvalues");
    }
    {
        Result r = solve("linalg_game",
                         {{"matrix", "3e-12, 0; 0, 2e-12"}});
        expectOk(r, "LA-023 tiny matrix game verifies");
        expect(toPlain(r.solution) ==
                   "value = 1.2e-12,   row strategy = (0.4, 0.6),   "
                   "column strategy = (0.4, 0.6)",
               "LA-023 tiny zero-sum game has value 1.2e-12");
    }
    {
        Result r = solve("linalg_matrix_exp",
                         {{"matrix", "1e-8, 0; 0, 2e-8"}});
        expectOk(r, "LA-023 tiny matrix exponential verifies");
        expect(r.checks.size() == 1 &&
                   r.checks[0].nameKey ==
                       "check.exponential_at_zero_is_the_identity",
               "LA-023 tiny matrix exponential records its check");
    }
    {
        Result r = solve("linalg_matrix_exp",
                         {{"matrix", "0, -1; 1, 0"}});
        expectOk(r, "LA-023 rotation matrix exponential verifies");
        expect(toPlain(r.solution) ==
                   "e^{At} = [[cos(t), -sin(t)]; [sin(t), cos(t)]]",
               "LA-023 rotation exponential is exact");
    }

    // ------------------------------------------------------------ LA-024
    {
        Result r = solve(
            "linalg_det",
            {{"matrix", "1, 2, 3, 4, 5, 6; 2, 4, 6, 8, 10, 12; "
                        "0, 1, 1, 1, 1, 1; 0, 1, 2, 3, 4, 5; "
                        "0, 1, 3, 5, 7, 9; 0, 1, 4, 7, 10, 13"}});
        expectOk(r, "LA-024 singular 6x6 determinant verifies without n!");
        expect(toPlain(r.solution) == "det(A) = 0",
               "LA-024 singular 6x6 determinant is zero");
        expect(hasWarning(r, "warning.singular_matrix"),
               "LA-024 singular 6x6 determinant is labelled");
    }

    // ------------------------------------------------------------ LA-025
    {
        std::string edges;
        for (int i = 0; i < 65; ++i)
            edges += (i ? ", 1-2" : "1-2");
        Result r = solve("linalg_graph",
                         {{"nodes", "3"}, {"edges", edges}});
        expectFail(r, "linalg_too_large",
                   "LA-025 more than 64 edges is refused");
    }
    {
        Result r = solve("linalg_graph",
                         {{"nodes", "3"}, {"edges", "1-2x"}});
        expectFail(r, "linalg_bad_matrix",
                   "LA-025 malformed edge text is refused");
    }
    {
        Result r = solve("linalg_graph",
                         {{"nodes", "3"}, {"edges", "1-4"}});
        expectFail(r, "linalg_bad_matrix",
                   "LA-025 out-of-range node is refused");
    }
    {
        Result r = solve("linalg_graph",
                         {{"nodes", "3"}, {"edges", "1-2, 2-3, 3-1"}});
        expectOk(r, "LA-025 triangle graph verifies");
        expect(toPlain(r.solution) ==
                   "components = 1,   rank(B) = 2,   cycle dimension = 1",
               "LA-025 triangle has one cycle");
        expect(r.checks.size() == 2,
               "LA-025 both null-space certificates are recorded");
    }

    // ------------------------------------------------------------ LA-026
    {
        Result r = solve("linalg_change_basis",
                         {{"basis_b", "1, 2; 2, 4"},
                          {"basis_c", "1, 0; 0, 1"},
                          {"vector", "1, 2"}});
        expectFail(r, "linalg_not_a_basis",
                   "LA-026 change of basis refuses a singular basis");
    }
    {
        Result r = solve("linalg_change_basis",
                         {{"basis_b", "1, 0; 0, 1"},
                          {"basis_c", "1, 1; 0, 1"},
                          {"vector", "1, 2"}});
        expectOk(r, "LA-026 legit change of basis verifies");
        expect(toPlain(r.solution) == "P_{C<-B} = [[1, 0]; [-1, 1]]",
               "LA-026 basis transition matrix is C^{-1} B");
    }
    {
        Result r = solve("linalg_similarity",
                         {{"matrix", "1, 2; 3, 4"},
                          {"change", "1, 1; 2, 2"}});
        expectFail(r, "linalg_singular_matrix",
                   "LA-026 similarity refuses a singular change matrix");
    }
    {
        Result r = solve("linalg_similarity",
                         {{"matrix", "1, 2; 3, 4"},
                          {"change", "1, 1; 0, 1"}});
        expectOk(r, "LA-026 legit similarity verifies");
        expect(toPlain(r.solution) ==
                   "B = P^{-1} A P = [[-2, -4]; [3, 7]]",
               "LA-026 similarity transform is correct");
        expect(hasFn(r, "P^{-1} = [[1, -1]; [0, 1]]"),
               "LA-026 similarity reports the inverse change matrix");
    }
    {
        Result r = solve("linalg_projection",
                         {{"basis", "1, 0; 0, 1"},
                          {"vector", "1, 2, 3"}});
        expectFail(r, "linalg_dimension_mismatch",
                   "LA-026 projection rejects a mismatched vector dimension");
    }
    {
        Result r = solve("linalg_projection",
                         {{"basis", "1, 0; 0, 1"}, {"vector", "1, 2"}});
        expectOk(r, "LA-026 projection onto R^2 verifies");
        expect(toPlain(r.solution) ==
                   "proj_W(v) = (1, 2),   v - proj_W(v) = (0, 0),   "
                   "distance = 0",
               "LA-026 projection of a vector already in the plane is itself");
    }
    {
        Result r = solve(
            "linalg_qr",
            {{"matrix", "1, 2, 3, 4, 5, 6; 0, 1, 1, 1, 1, 1; "
                        "0, 0, 2, 3, 4, 5; 0, 0, 0, 1, 2, 3; "
                        "0, 0, 0, 0, 1, 2; 0, 0, 0, 0, 0, 1"}});
        expectOk(r, "LA-026 QR supports 6x6 matrices");
        const std::string plain = toPlain(r.solution);
        expect(plain.find("Q = [[1, 0, 0, 0, 0, 0]") != std::string::npos &&
                   plain.find("R = [[1, 2, 3, 4, 5, 6]; [0, 1, 1, 1, 1, 1]; "
                              "[0, 0, 2, 3, 4, 5]") != std::string::npos,
               "LA-026 6x6 staircase QR is Q = I, R = A");
    }
    {
        Result r = solve(
            "linalg_gram_schmidt",
            {{"vectors", "1, 1, 0; 1, 0, 1; 1, 1, 1; 2, 2, 0"}});
        expectOk(r, "LA-026 Gram-Schmidt with a dependent vector verifies");
        expect(hasWarning(r, "warning.linearly_dependent"),
               "LA-026 Gram-Schmidt labels the dependent vector");
        expect(r.checks.size() == 3 && r.functions.size() == 6,
               "LA-026 Gram-Schmidt skips the duplicate and keeps 3 vectors");
        expect(hasFn(r, "u_2 = [[1/2]; [-1/2]; [1]]") &&
                   hasFn(r, "u_3 = [[-1/3]; [1/3]; [1/3]]"),
               "LA-026 Gram-Schmidt orthogonal basis is exact");
    }
    {
        std::vector<Ex> a = {parseExpr("1"), parseExpr("i")};
        std::vector<Ex> b = {parseExpr("i"), parseExpr("1")};
        const Ex d = linalg_detail::dotProduct(a, b);
        expect(linalg_detail::isProvablyZero(d),
               "LA-026 complex dot product conjugates its first argument");
        std::vector<Ex> c = {parseExpr("1"), parseExpr("i")};
        const Ex norm = linalg_detail::dotProduct(a, c);
        expect(toPlain(norm) == "2",
               "LA-026 (1, i) dot (1, i) conjugates i to -i and reduces i^2");
    }

    // ------------------------------------------- numerical scaling regressions
    {
        Result r = solve("linalg_diagonalize",
                         {{"matrix", "1e9, 1e9; 1e9, 2e9"}});
        expectOk(r, "large diagonalizable matrix verifies at 1e9 scale");
    }
    {
        Result r = solve("linalg_lp",
                         {{"objective", "1e-13, 1e-13"},
                          {"constraints", "1, 1"}, {"bounds", "1"}});
        expectOk(r, "LP with a 1e-13 objective verifies");
    }
    {
        Result r = solve("linalg_power_iteration",
                         {{"matrix", "2e-15, 1e-15; 1e-15, 2e-15"}});
        expectOk(r, "power iteration verifies at 1e-15 scale");
    }

    // --------------------------------------------------------- ODE-LA-001
    {
        Result r = solve("system_repeated",
                         {{"matrix", "3, 1, 0; 0, 3, 1; 0, 0, 3"}});
        expectOk(r, "ODE-LA-001 3x3 Jordan block verifies");
        expect(r.checks.size() == 2,
               "ODE-LA-001 Jordan block has both real checks");
        const std::string plain = toPlain(r.solution);
        expect(plain.find("x1(t) =") != std::string::npos &&
                   plain.find("x2(t) =") != std::string::npos &&
                   plain.find("x3(t) =") != std::string::npos &&
                   plain.find("x4(t) =") == std::string::npos,
               "ODE-LA-001 Jordan block reports exactly three solutions");
        expect(hasFn(r, "Phi(t) = [[exp(3*t), t*exp(3*t), "
                       "1/2*t^2*exp(3*t)]; [0, exp(3*t), t*exp(3*t)]; "
                       "[0, 0, exp(3*t)]]"),
               "ODE-LA-001 Jordan block fundamental matrix is exact");
    }
    {
        Result r = solve("system_repeated",
                         {{"matrix", "3, 1, 0; 0, 3, 0; 0, 0, 5"}});
        expectOk(r, "ODE-LA-001 mixed repeated block verifies");
        expect(r.checks.size() == 2,
               "ODE-LA-001 mixed block has both real checks");
        const std::string plain = toPlain(r.solution);
        expect(plain.find("x3(t) =") != std::string::npos &&
                   plain.find("x4(t) =") == std::string::npos,
               "ODE-LA-001 mixed block reports exactly three solutions");
        expect(hasFn(r, "Phi(t) = [[exp(3*t), t*exp(3*t), 0]; "
                       "[0, exp(3*t), 0]; [0, 0, exp(5*t)]]"),
               "ODE-LA-001 mixed fundamental matrix is exact");
    }

    // --------------------------------------------------------- ODE-LA-002
    {
        Result r = solve("system_repeated", {{"matrix", "inf, 0; 0, 1"}});
        expectFail(r, "bad_matrix",
                   "ODE-LA-002 inf entry is refused");
    }
    {
        Result r = solve("system_repeated", {{"matrix", "nan, 0; 0, 1"}});
        expectFail(r, "bad_matrix",
                   "ODE-LA-002 nan entry is refused");
    }
    {
        std::string diag10;
        for (int i = 0; i < 10; ++i) {
            if (i) diag10 += "; ";
            for (int j = 0; j < 10; ++j) {
                if (j) diag10 += ", ";
                diag10 += (i == j) ? "2" : "0";
            }
        }
        Result r = solve("system_repeated", {{"matrix", diag10}});
        expectFail(r, "bad_matrix",
                   "ODE-LA-002 10x10 system exceeds the dimension cap");
    }
    {
        Result r = solve("system_nonhomogeneous",
                         {{"matrix", "0, 1; -2, -3"}, {"f", "0, 1"}});
        expectOk(r, "ODE-LA-002 nonhomogeneous system verifies");
        expect(r.checks.size() == 3,
               "ODE-LA-002 nonhomogeneous system records all checks");
        expect(hasFn(r, "Phi(t) = [[-exp(-2*t) + 2*exp(-t), "
                       "exp(-t) - exp(-2*t)]; [2*(exp(-2*t) - exp(-t)), "
                       "-exp(-t) + 2*exp(-2*t)]]"),
               "ODE-LA-002 fundamental matrix is exact");
        expect(allFunctions(r).find("x_p1(t) =") != std::string::npos,
               "ODE-LA-002 reports the first particular component");
    }

    // ------------------------------------------------------- DYN-LA-001
    {
        Result r = solve("matrix_eigen",
                         {{"matrix", "1e-8, 0; 0, 2e-8"}});
        expectOk(r, "DYN-LA-001 tiny matrix_eigen verifies");
        const std::string plain = toPlain(r.solution);
        expect(plain.find("1/100000000") != std::string::npos &&
                   plain.find("1/50000000") != std::string::npos,
               "DYN-LA-001 tiny eigenvalues are exact rationals");
        expect(r.checks.size() == 3,
               "DYN-LA-001 matrix_eigen records all three checks");
    }
    {
        Result r = solve("matrix_eigen", {{"matrix", "0, -1; 1, 0"}});
        expectOk(r, "DYN-LA-001 rotation matrix_eigen verifies");
        expect(r.checks.size() == 3,
               "DYN-LA-001 rotation eigenvalues satisfy every check");
    }
    {
        Result r = solve("phase_portrait", {},
                         {{"a", 2e-8}, {"b", 0.0}, {"c", 0.0}, {"d", 1e-8}});
        expectOk(r, "DYN-LA-001 tiny unstable node portrait verifies");
        expect(toPlain(r.solution) == "unstable node",
               "DYN-LA-001 tiny positive trace/determinant is unstable");
        expect(r.checks.size() == 3,
               "DYN-LA-001 unstable node records all three checks");
    }
    {
        Result r = solve("phase_portrait", {},
                         {{"a", 0.0}, {"b", -2e-8}, {"c", 2e-8}, {"d", 0.0}});
        expectOk(r, "DYN-LA-001 tiny centre portrait verifies");
        expect(toPlain(r.solution) == "centre",
               "DYN-LA-001 tiny pure imaginary pair is a centre");
        expect(r.checks.size() == 2,
               "DYN-LA-001 centre records its two checks");
    }
    {
        Result r = solve("critical_points",
                         {{"f", "x - x^2 - x*y"},
                          {"g", "y*x - 0.5*y"}});
        expectOk(r, "DYN-LA-001 critical points verify");
        expect(toPlain(r.solution) ==
                   "P1 = (0, 0): saddle;  P2 = (0.5, 0.5): stable spiral;  "
                   "P3 = (1, 0): saddle",
               "DYN-LA-001 critical point classifications are correct");
        expect(r.checks.size() == 3,
               "DYN-LA-001 critical points record all three checks");
    }

    // ------------------------------------------------------- POLY-LA-001
    {
        auto samePoly = [](const Poly& lhs, const Poly& rhs) {
            Poly a = lhs;
            Poly b = rhs;
            a.trim();
            b.trim();
            if (a.c.size() != b.c.size()) return false;
            for (size_t i = 0; i < a.c.size(); ++i)
                if (a.c[i].n != b.c[i].n || a.c[i].d != b.c[i].d)
                    return false;
            return true;
        };
        auto rebuild = [](const std::vector<Factor>& factors) {
            Poly out;
            out.c = {Rational(1)};
            for (const auto& f : factors)
                for (int k = 0; k < f.mult; ++k)
                    out = polyMul(out, f.p);
            return out;
        };

        Poly p;
        p.c = {Rational(-9223372036854775807LL), Rational(0), Rational(1)};
        std::vector<Factor> out;
        expect(factorPolynomial(p, out) && !out.empty(),
               "POLY-LA-001 factorPolynomial handles INT64_MAX coefficient");
        expect(samePoly(rebuild(out), p.monic()),
               "POLY-LA-001 INT64_MAX factorisation reconstructs the monic form");

        Poly linear;
        linear.c = {Rational(1), Rational(8999999999999999999LL)};
        std::vector<Factor> linOut;
        expect(factorPolynomial(linear, linOut) && !linOut.empty(),
               "POLY-LA-001 19-digit leading coefficient factors");
        expect(samePoly(rebuild(linOut), linear.monic()),
               "POLY-LA-001 19-digit linear factorisation reconstructs monic");

        Poly minPoly;
        minPoly.c = {Rational(std::numeric_limits<long long>::min()),
                     Rational(0), Rational(1)};
        std::vector<Factor> minOut;
        bool minOk = false;
        try {
            minOk = factorPolynomial(minPoly, minOut);
        } catch (const std::exception&) {
            minOk = false;
        }
        expect(!minOk || !minOut.empty(),
               "POLY-LA-001 INT64_MIN coefficient is rejected or factored");
        if (minOk && !minOut.empty()) {
            expect(samePoly(rebuild(minOut), minPoly.monic()),
                   "POLY-LA-001 INT64_MIN factorisation reconstructs monic");
        }
    }
}

static void testAdvancedLinearAlgebra() {
    // Exact matrix arithmetic and elimination.
    {
        Result r = solve("linalg_matrix_add",
                         {{"matrix_a", "1, 2; 3, 4"},
                          {"matrix_b", "5, 6; 7, 8"},
                          {"operation", "add"}});
        expect(r.ok && allChecksOk(r),
               "matrix addition is certified by C - B = A");
    }
    {
        Result r = solve("linalg_matrix_subtract",
                         {{"matrix_a", "1, 2; 3, 4"},
                          {"matrix_b", "5, 6; 7, 8"}});
        expect(r.ok && allChecksOk(r),
               "matrix subtraction is certified by C + B = A");
        expect(toPlain(r.solution).find("-4") != std::string::npos,
               "the subtraction result is exact");
    }
    {
        Result r = solve("linalg_matrix_scalar",
                         {{"matrix", "1, 2; 3, 4"}, {"scalar", "0"}});
        expect(r.ok && allChecksOk(r),
               "a zero scalar certifies 0 A = 0 instead of dividing by zero");
    }
    {
        Result r = solve("linalg_matrix_scalar",
                         {{"matrix", "1, 2; 3, 4"}, {"scalar", "-1/2"}});
        expect(r.ok && allChecksOk(r),
               "a rational scalar is inverted exactly in the certificate");
    }
    {
        Result r = solve("linalg_matrix_multiply",
                         {{"matrix_a", "1, 2; 3, 4"},
                          {"matrix_b", "5, 6; 7, 8"}});
        expect(r.ok && allChecksOk(r),
               "matrix multiplication is certified by (AB)^T = B^T A^T");
        expect(toPlain(r.solution).find("19") != std::string::npos &&
                   toPlain(r.solution).find("50") != std::string::npos,
               "the matrix product is exact");
    }
    {
        Result r = solve("linalg_transpose",
                         {{"matrix", "1, 2, 3; 4, 5, 6"}});
        expect(r.ok && allChecksOk(r),
               "transpose is certified by (A^T)^T = A");
    }
    {
        Result r = solve("linalg_trace", {{"matrix", "1, 2; 3, 4"}});
        expect(r.ok && allChecksOk(r) &&
                   toPlain(r.solution) == "tr(A) = 5",
               "the trace is 5 and transpose-invariant");
    }
    {
        Result r = solve("linalg_rref",
                         {{"matrix", "1, 2, 3; 2, 4, 6; 1, 1, 1"}});
        expect(r.ok && allChecksOk(r),
               "rref is certified by rref(R) = R");
    }
    {
        Result r = solve("linalg_gaussian",
                         {{"matrix", "2, 1; 1, -1"}, {"rhs", "5; 1"}});
        expect(r.ok && allChecksOk(r),
               "Gaussian elimination certifies A x = b");
    }
    {
        Result r = solve("linalg_gaussian",
                         {{"matrix", "1, 2, 3; 2, 4, 6"},
                          {"rhs", "1; 2"}});
        expect(r.ok && hasWarning(r, "warning.linear_system_infinite_solutions"),
               "an underdetermined system reports infinite solutions");
    }
    {
        Result r = solve("linalg_gaussian",
                         {{"matrix", "1, 1; 1, 1"}, {"rhs", "1; 2"}});
        expect(!r.ok && r.errorCode == "linalg_inconsistent_system",
               "an inconsistent system is refused with a code");
    }
    {
        std::string nine = "1,1,1,1,1,1,1,1,1";
        std::string matrix = nine;
        for (int i = 1; i < 9; ++i) matrix += "; " + nine;
        Result r = solve("linalg_matrix_add",
                         {{"matrix_a", matrix}, {"matrix_b", matrix}});
        expect(!r.ok && r.errorCode == "linalg_too_large",
               "a 9x9 exact matrix is refused by the 8x8 budget");
    }

    // Dense numerical topics.
    {
        Result r = solve("linalg_numeric_solve",
                         {{"matrix", "4, 1; 1, 3"}, {"rhs", "1, 2"}});
        expect(r.ok && allChecksOk(r),
               "the dense LU solve certifies its residual");
    }
    {
        Result r = solve("linalg_numeric_inverse", {{"matrix", "2, 1; 1, 1"}});
        expect(r.ok && allChecksOk(r),
               "the dense inverse certifies A A^{-1} = I");
    }
    {
        Result r = solve("linalg_numeric_lu", {{"matrix", "4, 3; 6, 3"}});
        expect(r.ok && allChecksOk(r) && !hasWarning(r, "warning.singular_matrix"),
               "dense LU certifies P A = L U");
    }
    {
        Result r = solve("linalg_numeric_lu", {{"matrix", "1, 1; 1, 1"}});
        expect(r.ok && allChecksOk(r) &&
                   hasWarning(r, "warning.singular_matrix"),
               "singular dense LU still certifies P A = L U");
    }
    {
        Result r = solve("linalg_numeric_qr",
                         {{"matrix", "1, 1; 1, 0; 0, 1"}});
        expect(r.ok && allChecksOk(r),
               "dense QR certifies Q R = A and Q^T Q = I");
    }
    {
        Result r = solve("linalg_numeric_qr", {{"matrix", "1, 2, 3; 4, 5, 6"}});
        expect(!r.ok && r.errorCode == "linalg_requires_tall_matrix",
               "a wide dense QR is refused");
    }
    {
        Result r = solve("linalg_numeric_cholesky", {{"matrix", "4, 2; 2, 3"}});
        expect(r.ok && allChecksOk(r),
               "Cholesky certifies L L^T = A and triangularity");
    }
    {
        Result r = solve("linalg_numeric_cholesky", {{"matrix", "1, 2; 2, 1"}});
        expect(!r.ok && r.errorCode == "linalg_not_positive_definite",
               "an indefinite matrix is refused by Cholesky");
    }
    {
        Result r = solve("linalg_numeric_svd",
                         {{"matrix", "1, 2, 3; 4, 5, 6"}});
        expect(r.ok && allChecksOk(r),
               "a rectangular SVD certifies reconstruction and the Penrose identity");
    }
    {
        Result r = solve("linalg_numeric_svd", {{"matrix", "1, 0; 0, 0"}});
        expect(r.ok && allChecksOk(r) &&
                   toPlain(r.solution).find("rank = 1") != std::string::npos,
               "a rank-one SVD zeroes the second singular value");
    }
    {
        Result r = solve("linalg_numeric_eigen", {{"matrix", "2, 1; 1, 2"}});
        expect(r.ok && allChecksOk(r),
               "the symmetric eigen solver certifies orthonormal eigenvectors");
    }
    {
        Result r = solve("linalg_numeric_eigen", {{"matrix", "0, -1; 1, 0"}});
        expect(r.ok && allChecksOk(r) &&
                   toPlain(r.solution).find("i") != std::string::npos,
               "a rotation has the complex eigenvalues ±i");
    }
    {
        Result r = solve("linalg_numeric_eigen", {{"matrix", "1, 1; 0, 1"}});
        expect(r.ok && allChecksOk(r) &&
                   hasWarning(r, "warning.matrix_defective"),
               "a defective matrix reports its missing eigenvector");
    }
    {
        Result r = solve("linalg_numeric_least_squares",
                         {{"matrix", "1, 0; 0, 1; 1, 1"},
                          {"rhs", "1, 2, 3"}});
        expect(r.ok && allChecksOk(r),
               "least squares certifies the normal equations");
    }
    {
        Result r = solve("linalg_numeric_norm", {{"matrix", "1, -2; 3, 4"}});
        expect(r.ok && allChecksOk(r),
               "the norm bound ||A||_2 <= sqrt(||A||_1 ||A||_inf) holds");
    }
    {
        Result r = solve("linalg_numeric_solve",
                         {{"matrix", "a, 1; 1, 2"}, {"rhs", "1; 2"}});
        expect(!r.ok && r.errorCode == "linalg_numeric_required",
               "a symbolic entry is refused by the numeric path");
    }

    // Sparse storage and iterative methods.
    {
        Result r = solve("linalg_sparse_solve",
                         {{"matrix", "1 1 4; 1 2 1; 2 1 1; 2 2 3"},
                          {"rhs", "5, 4"}});
        expect(r.ok && allChecksOk(r),
               "BiCGSTAB solves a 2x2 sparse system with a residual certificate");
    }
    {
        Result r = solve("linalg_sparse_solve",
                         {{"matrix", "1 1 1; 1 2 2; 2 1 2; 2 2 1"},
                          {"rhs", "1, 1"},
                          {"method", "jacobi"},
                          {"max_iter", "100"}});
        expect(!r.ok && r.errorCode == "linalg_iterative_diverged" &&
                   r.checks.empty(),
               "a diverging sparse iteration is refused without a certificate");
    }
    {
        Result r = solve("linalg_sparse_power",
                         {{"matrix", "1 1 2; 1 2 1; 2 1 1; 2 2 2"}});
        expect(r.ok && allChecksOk(r) &&
                   toPlain(r.solution).find("lambda = 3") != std::string::npos,
               "sparse power iteration finds the dominant eigenvalue 3");
    }
    {
        Result r = solve("linalg_sparse_power",
                         {{"matrix", "1 1 2; 1 2 1; 2 1 1; 2 2 2"},
                          {"method", "inverse"}});
        expect(r.ok && allChecksOk(r) &&
                   toPlain(r.solution).find("lambda = 1") != std::string::npos,
               "sparse inverse iteration finds the smallest eigenvalue 1");
    }
    {
        Result r = solve("linalg_sparse_solve",
                         {{"matrix", "20001 20001 1; 1 1 1"},
                          {"rhs", "1"}});
        expect(!r.ok && r.errorCode == "linalg_too_large",
               "a sparse matrix over the dimension budget is refused");
    }
}

static void testAdvancedLinearAlgebraRoadmap() {
    using namespace ode::linalg_adv;
    using C = std::complex<double>;
    const C I(0.0, 1.0);

    auto relativeDifference = [](const CMat& A, const CMat& B) {
        const double scale = std::max({1e-300, frobeniusNorm(A),
                                        frobeniusNorm(B)});
        return frobeniusNorm(subtractC(A, B)) / scale;
    };
    auto identity = [](int n) {
        CMat out(n, std::vector<C>(n, C(0.0, 0.0)));
        for (int i = 0; i < n; ++i) out[i][i] = C(1.0, 0.0);
        return out;
    };
    auto diag = [](std::initializer_list<C> values) {
        const int n = static_cast<int>(values.size());
        CMat out(n, std::vector<C>(n, C(0.0, 0.0)));
        int i = 0;
        for (const C& v : values) out[i][i] = v, ++i;
        return out;
    };
    auto scaleMatrix = [](const CMat& A, double s) {
        CMat out = A;
        for (auto& row : out)
            for (C& z : row) z *= s;
        return out;
    };
    auto complexVector = [](std::initializer_list<C> values) {
        CVec out;
        for (const C& v : values) out.push_back(v);
        return out;
    };

    // ----------------------------------------------------- Phase 1: complex
    {
        const CMat H = {{C(2.0, 0.0), C(0.0, -1.0)},
                        {C(0.0, 1.0), C(3.0, 0.0)}};
        expect(adjoint(adjoint(H)).size() == H.size() &&
                   relativeDifference(adjoint(adjoint(H)), H) < 1e-14,
               "ADV-001 conjugate transpose is involutive");
        expect(isHermitian(H), "ADV-001 Hermitian matrix is accepted");
        const CMat notH = {{C(1.0, 0.0), C(2.0, 0.0)},
                           {C(3.0, 0.0), C(4.0, 0.0)}};
        expect(!isHermitian(notH), "ADV-001 non-Hermitian matrix is rejected");
        const CMat U = {{C(0.0, 0.0), I}, {I, C(0.0, 0.0)}};
        expect(isUnitary(U), "ADV-001 unitary matrix is accepted");
        expect(!isUnitary(notH), "ADV-001 non-unitary matrix is rejected");

        // Complex Householder QR, including reduced and full rectangular forms.
        const CMat A = {{C(1.0, 0.0), C(0.0, 1.0), C(2.0, 0.0)},
                        {C(0.0, 0.0), C(3.0, -1.0), C(0.0, 0.0)},
                        {C(2.0, 1.0), C(1.0, 0.0), C(0.0, 2.0)}};
        CMat Q, R;
        std::string code;
        expect(complexQr(A, Q, R) && code.empty(),
               "ADV-001 complex QR succeeds");
        if (Q.size() == 3 && Q.front().size() == 3 && R.front().size() == 3) {
            expect(relativeDifference(multiplyC(Q, R), A) < 1e-10,
                   "ADV-001 complex QR reconstructs A");
            expect(frobeniusNorm(subtractC(multiplyC(adjoint(Q), Q),
                                           identity(3))) < 1e-10,
                   "ADV-001 complex QR Q is unitary");
            bool lowerZero = true;
            for (int i = 1; i < 3; ++i)
                for (int j = 0; j < i; ++j)
                    if (std::abs(R[i][j]) > 1e-10) lowerZero = false;
            expect(lowerZero, "ADV-001 complex QR R is upper triangular");
        }
        CMat Qfull, Rfull;
        code.clear();
        expect(complexQr(A, Qfull, Rfull, &code, true) && Qfull.size() == 3 &&
                   Rfull.size() == 3 && Rfull.front().size() == 3,
               "ADV-001 full complex QR has the right dimensions");

        // Complex Cholesky accepts Hermitian positive definite and rejects
        // non-Hermitian and indefinite inputs with stable codes.
        const CMat spd = {{C(4.0, 0.0), C(1.0, -1.0)},
                          {C(1.0, 1.0), C(3.0, 0.0)}};
        CMat L;
        code.clear();
        expect(complexCholesky(spd, L, &code),
               "ADV-001 complex Cholesky accepts an HPD matrix");
        if (!L.empty()) {
            expect(relativeDifference(multiplyC(L, adjoint(L)), spd) < 1e-10,
                   "ADV-001 complex Cholesky reconstructs A = L L^H");
        }
        code.clear();
        expect(!complexCholesky(notH, L, &code) &&
                   code == "linalg_not_hermitian",
               "ADV-001 complex Cholesky rejects a non-Hermitian matrix");
        code.clear();
        const CMat indefinite = {{C(1.0, 0.0), C(0.0, 0.0)},
                                 {C(0.0, 0.0), C(-1.0, 0.0)}};
        expect(!complexCholesky(indefinite, L, &code) &&
                   code == "linalg_not_positive_definite",
               "ADV-001 complex Cholesky rejects an indefinite matrix");

        // Hermitian eigendecomposition, round-trip and scale invariance.
        for (double s : {1e-15, 1.0, 1e12}) {
            const CMat Hscaled = scaleMatrix(H, s);
            CVec values;
            CMat vectors;
            code.clear();
            expect(hermitianEigen(Hscaled, values, vectors, &code),
                   "ADV-001 Hermitian eigen succeeds at every scale");
            if (!values.empty() && vectors.size() == 2) {
                CMat rec = multiplyC(vectors, diag({values[0], values[1]}));
                const CMat Av = multiplyC(Hscaled, vectors);
                expect(relativeDifference(rec, Av) < 1e-9,
                       "ADV-001 Hermitian eigen round-trip A V = V Lambda");
                expect(frobeniusNorm(subtractC(multiplyC(adjoint(vectors),
                                                        vectors),
                                               identity(2))) < 1e-9,
                       "ADV-001 Hermitian eigenvectors are unitary");
            }
        }
        code.clear();
        CVec badValues;
        CMat badVectors;
        expect(!hermitianEigen(notH, badValues, badVectors, &code) &&
                   code == "linalg_not_hermitian",
               "ADV-001 Hermitian eigen rejects a non-Hermitian matrix");
    }

    // ----------------------------------------------------- Phase 2: forms
    {
        const CMat A = {{C(1.0, 2.0), C(3.0, -1.0)},
                        {C(0.0, 1.0), C(4.0, 0.0)}};
        CMat Q, T;
        std::string code;
        expect(complexSchur(A, Q, T, &code),
               "ADV-002 complex Schur succeeds");
        if (Q.size() == 2 && T.size() == 2) {
            expect(relativeDifference(multiplyC(multiplyC(Q, T), adjoint(Q)),
                                       A) < 1e-9,
                   "ADV-002 Schur reconstructs A = Q T Q^H");
            expect(frobeniusNorm(subtractC(multiplyC(adjoint(Q), Q),
                                           identity(2))) < 1e-9,
                   "ADV-002 Schur Q is unitary");
            bool upper = true;
            for (int i = 1; i < 2; ++i)
                for (int j = 0; j < i; ++j)
                    if (std::abs(T[i][j]) > 1e-9) upper = false;
            expect(upper, "ADV-002 Schur T is upper triangular");
        }

        // Polar decomposition A = U P with U unitary and P positive semidefinite.
        for (double s : {1e-15, 1.0, 1e12}) {
            const CMat As = scaleMatrix(A, s);
            CMat U, P;
            code.clear();
            expect(polarDecomposition(As, U, P, &code),
                   "ADV-002 polar decomposition succeeds at every scale");
            if (U.size() == 2 && P.size() == 2) {
                expect(relativeDifference(multiplyC(U, P), As) < 1e-9,
                       "ADV-002 polar decomposition reconstructs A = U P");
                expect(frobeniusNorm(subtractC(multiplyC(adjoint(U), U),
                                               identity(2))) < 1e-9,
                       "ADV-002 polar factor U is unitary");
                expect(isHermitian(P), "ADV-002 polar factor P is Hermitian");
                CVec ev;
                CMat vecs;
                expect(hermitianEigen(P, ev, vecs, &code) && !ev.empty() &&
                           ev.front().real() >= -1e-8 * std::max(1.0, s),
                       "ADV-002 polar factor P is positive semidefinite");
            }
        }

        // QZ decomposition for a pencil (A, B), including singular B.
        const CMat B = {{C(2.0, 0.0), C(0.0, 0.5)},
                        {C(0.0, 0.0), C(1.0, 0.0)}};
        CMat Qz, Z, S, Tv;
        code.clear();
        expect(qzDecomposition(A, B, Qz, Z, S, Tv, &code),
               "ADV-002 QZ decomposition succeeds");
        if (Qz.size() == 2 && Z.size() == 2) {
            expect(relativeDifference(multiplyC(multiplyC(Qz, S), adjoint(Z)),
                                       A) < 1e-9 &&
                       relativeDifference(multiplyC(multiplyC(Qz, Tv),
                                                     adjoint(Z)),
                                          B) < 1e-9,
                   "ADV-002 QZ reconstructs both A and B");
            expect(frobeniusNorm(subtractC(multiplyC(adjoint(Qz), Qz),
                                           identity(2))) < 1e-9 &&
                       frobeniusNorm(subtractC(multiplyC(adjoint(Z), Z),
                                               identity(2))) < 1e-9,
                   "ADV-002 QZ factors Q and Z are unitary");
            bool triangularS = std::abs(S[1][0]) <= 1e-9;
            bool triangularT = std::abs(Tv[1][0]) <= 1e-9;
            expect(triangularS && triangularT,
                   "ADV-002 QZ yields upper triangular S and T");
        }
        // Singular B is accepted and still reconstructs.
        const CMat zeroB(2, std::vector<C>(2, C(0.0, 0.0)));
        code.clear();
        expect(qzDecomposition(A, zeroB, Qz, Z, S, Tv, &code),
               "ADV-002 QZ accepts a singular B pencil");

        // Defective real Jordan block and complex defective block.
        const CMat realDefective = {{C(2.0, 0.0), C(1.0, 0.0)},
                                    {C(0.0, 0.0), C(2.0, 0.0)}};
        CMat P, J;
        code.clear();
        expect(jordanDecomposition(realDefective, P, J, &code),
               "ADV-002 Jordan decomposition handles a defective real block");
        if (P.size() == 2 && J.size() == 2) {
            CMat Pinv;
            double invRes = 0.0;
            expect(relativeDifference(realDefective, multiplyC(
                                                 multiplyC(P, J), Pinv)) < 1e-7 ||
                       (linalg_adv::detail::complexInverseGj(P, Pinv, &invRes) &&
                        relativeDifference(multiplyC(multiplyC(P, J), Pinv),
                                           realDefective) < 1e-7),
                   "ADV-002 real defective Jordan reconstructs A = P J P^{-1}");
            expect(std::abs(J[0][1]) > 1e-8 || std::abs(J[1][0]) > 1e-8,
                   "ADV-002 real defective Jordan keeps a superdiagonal 1");
        }
        const CMat complexDefective = {
            {I, C(1.0, 0.0), C(0.0, 0.0)},
            {C(0.0, 0.0), I, C(1.0, 0.0)},
            {C(0.0, 0.0), C(0.0, 0.0), I}};
        code.clear();
        expect(jordanDecomposition(complexDefective, P, J, &code),
               "ADV-002 Jordan decomposition handles a 3x3 complex defect");
        if (P.size() == 3 && J.size() == 3) {
            CMat Pinv;
            double invRes = 0.0;
            if (linalg_adv::detail::complexInverseGj(P, Pinv, &invRes)) {
                expect(relativeDifference(multiplyC(multiplyC(P, J), Pinv),
                                          complexDefective) < 1e-7,
                       "ADV-002 complex defective Jordan reconstructs A");
            }
        }
        // Real 4x4 defective matrix with complex conjugate eigenvalue pair:
        // companion matrix of (x^2 + 1)^2 = x^4 + 2x^2 + 1.
        const CMat realConjPair = {
            {C(0.0), C(0.0), C(0.0), C(-1.0)},
            {C(1.0), C(0.0), C(0.0), C(0.0)},
            {C(0.0), C(1.0), C(0.0), C(-2.0)},
            {C(0.0), C(0.0), C(1.0), C(0.0)}};
        code.clear();
        expect(jordanDecomposition(realConjPair, P, J, &code),
               "ADV-002 Jordan handles a real defective conjugate-pair block");
        if (P.size() == 4 && J.size() == 4) {
            CMat Pinv;
            double invRes = 0.0;
            if (linalg_adv::detail::complexInverseGj(P, Pinv, &invRes)) {
                expect(relativeDifference(multiplyC(multiplyC(P, J), Pinv),
                                          realConjPair) < 1e-5,
                       "ADV-002 conjugate-pair Jordan reconstructs A");
            }
            bool hasOffDiagonal = false;
            for (int i = 0; i + 1 < 4; ++i)
                if (std::abs(J[i][i + 1]) > 1e-6 ||
                    std::abs(J[i + 1][i]) > 1e-6)
                    hasOffDiagonal = true;
            expect(hasOffDiagonal,
                   "ADV-002 conjugate-pair Jordan is genuinely defective");
        }
    }

    // ----------------------------------------------------- Phase 3: sparse
    {
        // Symmetric indefinite LDL^T with a zero diagonal 2x2 pivot.
        const DMat A = {{0.0, 1.0}, {1.0, 0.0}};
        DMat L, D, P;
        std::string code;
        expect(ldltBunchKaufman(A, L, D, P, &code),
               "ADV-003 Bunch-Kaufman LDLT handles a 2x2 pivot");
        if (L.size() == 2 && D.size() == 2 && P.size() == 2) {
            // Reconstruct P A P^T = L D L^T using matrix products.
            DMat PA(2, std::vector<double>(2, 0.0)), rec(2, std::vector<double>(2, 0.0));
            for (int i = 0; i < 2; ++i)
                for (int j = 0; j < 2; ++j) {
                    for (int r = 0; r < 2; ++r)
                        for (int c = 0; c < 2; ++c)
                            PA[i][j] += P[i][r] * A[r][c] * P[j][c];
                    for (int r = 0; r < 2; ++r)
                        for (int c = 0; c < 2; ++c)
                            rec[i][j] += L[i][r] * D[r][c] * L[j][c];
                }
            double diff = 0.0;
            for (int i = 0; i < 2; ++i)
                for (int j = 0; j < 2; ++j)
                    diff = std::max(diff, std::fabs(PA[i][j] - rec[i][j]));
            expect(diff < 1e-12,
                   "ADV-003 LDLT reconstructs P A P^T = L D L^T");
        }
        // Ill-conditioned and scaled symmetric indefinite matrices.
        for (double s : {1e-15, 1.0, 1e12}) {
            const DMat As = {{s, 2.0 * s}, {2.0 * s, s}};
            code.clear();
            expect(ldltBunchKaufman(As, L, D, P, &code),
                   "ADV-003 LDLT succeeds at every scale");
        }
        code.clear();
        expect(!ldltBunchKaufman({{1.0, 2.0}, {3.0, 4.0}}, L, D, P, &code) &&
                   code == "linalg_not_symmetric",
               "ADV-003 LDLT rejects a non-symmetric matrix");
        code.clear();
        expect(!ldltBunchKaufman({{1.0, 2.0}, {2.0, 4.0}}, L, D, P, &code) &&
                   code == "linalg_singular_matrix",
               "ADV-003 LDLT rejects a singular matrix");
        code.clear();
        expect(!ldltBunchKaufman({{1.0, 0.0, 0.0},
                                  {0.0, 1e-300, 0.0},
                                  {0.0, 0.0, 1.0}},
                                 L, D, P, &code),
               "ADV-003 LDLT rejects a numerically singular pivot");

        // Preconditioned sparse/dense solve with IC(0) and ILU(0).
        const DMat S = {{4.0, 1.0, 0.0}, {1.0, 3.0, 1.0}, {0.0, 1.0, 2.0}};
        const DVec b = {5.0, 7.0, 5.0};
        for (const char* pre : {"ic0", "ilu0", "auto"}) {
            const SparseSolveResult solved =
                sparsePreconditionedSolve(S, b, "preconditioned", pre, 1e-10);
            expect(solved.ok && std::isfinite(solved.residual) &&
                       solved.residual < 1e-8 &&
                       !solved.preconditioner.empty() && solved.iterations >= 0,
                   std::string("ADV-003 preconditioned solve succeeds with ") +
                       pre);
            if (solved.ok && solved.x.size() == 3) {
                double r2 = 0.0;
                for (int i = 0; i < 3; ++i) {
                    double ax = 0.0;
                    for (int j = 0; j < 3; ++j) ax += S[i][j] * solved.x[j];
                    r2 += (ax - b[i]) * (ax - b[i]);
                }
                expect(std::sqrt(r2) < 1e-7,
                       "ADV-003 preconditioned solve residual is small");
            }
        }
        const SparseSolveResult textSolved = sparsePreconditionedSolveText(
            "4, 1, 0; 1, 3, 1; 0, 1, 2", "5, 7, 5", "pcg", "ic0", 1e-10);
        expect(textSolved.ok, "ADV-003 text preconditioned solve succeeds");
        const SparseSolveResult ill = sparsePreconditionedSolve(
            {{1e8, 1.0}, {1.0, 1.0}}, {1.0, 1.0}, "preconditioned", "auto",
            1e-8, 1000);
        expect(ill.ok && ill.x.size() == 2 && std::isfinite(ill.x[0]) && std::isfinite(ill.x[1]),
               "ADV-003 preconditioned solve handles an ill-conditioned system");
        const SparseSolveResult bad = sparsePreconditionedSolve(
            S, b, "not-a-method", "ic0");
        expect(!bad.ok && !bad.code.empty(),
               "ADV-003 invalid solver method fails cleanly");

        // Lanczos and Arnoldi on tiny/huge scales and a defective matrix.
        const CMat symmetric = {{C(4.0), C(1.0)}, {C(1.0), C(3.0)}};
        for (double s : {1e-15, 1.0, 1e12}) {
            const KrylovResult lr = lanczosEigen(scaleMatrix(symmetric, s), 4, 1e-10);
            expect(lr.ok && !lr.values.empty() &&
                       lr.residual <= 1e-7 * std::max(1.0, std::abs(s)) &&
                       lr.vectors.size() == 2,
                   "ADV-003 Lanczos converges at every scale");
            const CMat general = {{C(1.0, 0.0), C(2.0, 0.0)},
                                  {C(0.0, 0.0), C(1.0, 0.0)}};
            const KrylovResult ar =
                arnoldiEigen(scaleMatrix(general, s), 4, 1e-10);
            expect(ar.ok && !ar.values.empty() &&
                       std::isfinite(ar.residual),
                   "ADV-003 Arnoldi converges at every scale");
        }
        const CMat general = {{C(1.0), C(2.0)}, {C(3.0), C(4.0)}};
        const KrylovResult arn = arnoldiEigen(general, 4, 1e-10);
        expect(arn.ok && arn.values.size() == 2 &&
                   arn.vectors.size() == 2 && arn.vectors.front().size() == 2,
               "ADV-003 Arnoldi returns eigenpairs of a general matrix");
        expect(!lanczosEigen(general, 4, 1e-10).ok,
               "ADV-003 Lanczos rejects a non-Hermitian matrix");
        const CMat defective = {{C(1.0), C(1.0)}, {C(0.0), C(1.0)}};
        expect(arnoldiEigen(defective, 4, 1e-10).ok,
               "ADV-003 Arnoldi handles a defective matrix");

        // Randomized SVD of an exact low-rank matrix, deterministic and scaled.
        CMat lowRank = {{C(1.0), C(2.0), C(3.0), C(4.0)},
                        {C(2.0), C(4.0), C(6.0), C(8.0)},
                        {C(3.0), C(6.0), C(9.0), C(12.0)},
                        {C(7.0), C(14.0), C(21.0), C(28.0)}};
        for (double s : {1e-15, 1.0, 1e12}) {
            const CMat As = scaleMatrix(lowRank, s);
            const RandomizedSvd r1 = randomizedSvd(As, 1, 2, 2, 2024u);
            const RandomizedSvd r2 = randomizedSvd(As, 1, 2, 2, 2024u);
            expect(r1.ok && r1.rank == 1 && std::isfinite(r1.error) &&
                       r1.error <= 1e-6,
                   "ADV-003 randomized SVD finds a rank-1 low-rank matrix");
            if (r1.ok && r2.ok) {
                const CMat rec = multiplyC(multiplyC(r1.U, r1.S),
                                           adjoint(r1.V));
                expect(relativeDifference(rec, As) < 1e-6,
                       "ADV-003 randomized SVD reconstructs the low-rank matrix");
                expect(relativeDifference(r1.U, r2.U) < 1e-12 &&
                           relativeDifference(r1.S, r2.S) < 1e-12,
                       "ADV-003 randomized SVD is deterministic for a fixed seed");
            }
        }
    }

    // ----------------------------------------------------- Phase 4: equations
    {
        std::string code;
        // Tikhonov and TSVD on an ill-conditioned system.
        const CMat A = {{C(1.0), C(0.0)},
                        {C(0.0), C(1e-10)},
                        {C(0.0), C(0.0)}};
        const CVec b = complexVector({C(1.0), C(1.0), C(0.0)});
        CVec x;
        expect(tikhonovSolve(A, b, 1e-4, x, &code) && x.size() == 2 &&
                   x[0].real() < 1.0 && std::isfinite(x[0].real() + x[1].real()),
               "ADV-004 Tikhonov regularizes an ill-conditioned system");
        code.clear();
        int rank = 0;
        expect(tsvdSolve(A, b, 1e-6, x, rank, &code) && rank == 1,
               "ADV-004 TSVD truncates the tiny singular value");
        code.clear();
        expect(!tikhonovSolve(A, b, -1.0, x, &code) &&
                   code == "linalg_entry_invalid",
               "ADV-004 Tikhonov rejects a negative regularization parameter");
        code.clear();
        expect(!tsvdSolve(A, b, -1.0, x, rank, &code) &&
                   code == "linalg_entry_invalid",
               "ADV-004 TSVD rejects a negative cutoff");
        code.clear();
        expect(!tikhonovSolve(A, complexVector({C(1.0)}), 0.1, x, &code) &&
                   code == "linalg_dimension_mismatch",
               "ADV-004 Tikhonov rejects a mismatched right-hand side");

        // Sylvester equation AX + XB = C, including complex and singular.
        const CMat As = {{C(1.0, 1.0), C(2.0, 0.0)},
                         {C(0.0, 0.0), C(3.0, -1.0)}};
        const CMat Bs = {{C(-2.0, 0.0), C(1.0, 0.0)},
                         {C(0.0, 0.0), C(-4.0, 0.0)}};
        const CMat Cs = identity(2);
        CMat X;
        code.clear();
        expect(solveSylvester(As, Bs, Cs, X, &code),
               "ADV-004 Sylvester solves a complex matrix equation");
        if (X.size() == 2 && X.front().size() == 2) {
            const CMat lhs = linalg_adv::detail::addC(multiplyC(As, X), multiplyC(X, Bs));
            expect(relativeDifference(lhs, Cs) < 1e-8,
                   "ADV-004 Sylvester reconstruction residual is small");
        }
        code.clear();
        const CMat singularA = diag({C(1.0), C(2.0)});
        const CMat singularB = diag({C(-1.0), C(-3.0)});
        expect(!solveSylvester(singularA, singularB, identity(2), X, &code) &&
                   code == "linalg_sylvester_singular",
               "ADV-004 Sylvester rejects an intersection of spectra");

        // Continuous algebraic Riccati equation residual.
        const CMat Ac = {{C(-1.0), C(1.0)}, {C(0.0), C(-2.0)}};
        const CMat Bc = identity(2);
        const CMat Qc = identity(2);
        const CMat Rc = identity(2);
        CMat Xr;
        code.clear();
        expect(solveRiccatiCare(Ac, Bc, Qc, Rc, Xr, &code),
               "ADV-004 Riccati CARE solves the stabilizing equation");
        if (Xr.size() == 2 && Xr.front().size() == 2) {
            const CMat quad = multiplyC(Xr, multiplyC(Bc, Xr));
            const CMat lhs = linalg_adv::detail::addC(
                linalg_adv::detail::addC(multiplyC(adjoint(Ac), Xr),
                                         multiplyC(Xr, Ac)),
                subtractC(Qc, quad));
            expect(frobeniusNorm(lhs) /
                       std::max({1e-300, frobeniusNorm(Qc),
                                 frobeniusNorm(quad)}) <
                       1e-7,
                   "ADV-004 Riccati residual is small");
        }
        code.clear();
        expect(!solveRiccatiCare(Ac, Bc, Qc, diag({C(0.0), C(0.0)}), Xr,
                                 &code) &&
                   code == "linalg_singular_matrix",
               "ADV-004 Riccati rejects a singular control weight R");

        // Matrix square root and logarithm: scales, round-trips and cuts.
        const CMat positive = {{C(4.0), C(1.0)}, {C(1.0), C(3.0)}};
        for (double s : {1e-15, 1.0, 1e12}) {
            const CMat As = scaleMatrix(positive, s);
            CMat S;
            code.clear();
            expect(matrixSqrt(As, S, &code),
                   "ADV-004 matrix square root succeeds at every scale");
            if (S.size() == 2 && S.front().size() == 2) {
                expect(relativeDifference(multiplyC(S, S), As) < 1e-8,
                       "ADV-004 S^2 = A for the principal square root");
            }
            CMat L;
            code.clear();
            expect(matrixLog(As, L, &code),
                   "ADV-004 matrix log succeeds at every scale");
            if (L.size() == 2 && L.front().size() == 2) {
                CMat E;
                std::string ecode;
                expect(linalg_adv::detail::matrixExp(L, E, &ecode),
                       "ADV-004 exp evaluates for matrix log verification");
                if (!E.empty()) {
                    expect(relativeDifference(E, As) < 1e-7,
                           "ADV-004 exp(log(A)) = A at every scale");
                }
            }
        }
        code.clear();
        expect(!matrixSqrt(diag({C(-1.0), C(1.0)}), X, &code) &&
                   code == "linalg_matrix_sqrt_branch_cut",
               "ADV-004 matrix square root fails on the negative real branch");
        code.clear();
        expect(!matrixSqrt(diag({C(1.0), C(0.0)}), X, &code) &&
                   code == "linalg_matrix_sqrt_branch_cut",
               "ADV-004 matrix square root fails on a singular semidefinite input");
        code.clear();
        expect(!matrixLog(diag({C(-1.0), C(1.0)}), X, &code) &&
                   code == "linalg_matrix_log_branch_cut",
               "ADV-004 matrix log fails on the negative real branch");
        code.clear();
        expect(!matrixLog(diag({C(0.0), C(1.0)}), X, &code) &&
                   code == "linalg_matrix_log_domain",
               "ADV-004 matrix log fails on a singular matrix");
        // A complex matrix with a conjugate pair but no negative-real
        // eigenvalue has a principal logarithm.
        const CMat rotation = {{C(0.0), C(-1.0)}, {C(1.0), C(0.0)}};
        code.clear();
        expect(matrixLog(rotation, X, &code),
               "ADV-004 matrix log accepts a rotation with eigenvalues ±i");
        if (!X.empty()) {
            CMat E;
            std::string ecode;
            expect(linalg_adv::detail::matrixExp(X, E, &ecode) &&
                       relativeDifference(E, rotation) < 1e-7,
                   "ADV-004 exp(log(rotation)) = rotation");
        }
    }

    // ------------------------------------------ ill-conditioned matrices
    {
        std::string code;
        for (double kappa : {1e8, 1e12}) {
            const CMat A = diag({C(1.0), C(1.0 / kappa)});
            // QR and Schur stay accurate for a graded diagonal matrix.
            CMat Q, R;
            code.clear();
            expect(complexQr(A, Q, R, &code) &&
                       relativeDifference(multiplyC(Q, R), A) < 1e-9,
                   "ADV-006 complex QR handles an ill-conditioned matrix");
            CMat Qs, T;
            code.clear();
            expect(complexSchur(A, Qs, T, &code) &&
                       relativeDifference(multiplyC(multiplyC(Qs, T),
                                                   adjoint(Qs)),
                                          A) < 1e-9,
                   "ADV-006 Schur handles an ill-conditioned matrix");
            // Hermitian eigenproblem and SVD expose the condition number.
            const CMat H = diag({C(kappa), C(1.0)});
            CVec vals;
            CMat vecs;
            code.clear();
            expect(hermitianEigen(H, vals, vecs, &code) && vals.size() == 2,
                   "ADV-006 Hermitian eigen handles condition 1e8-1e12");
            if (vals.size() == 2) {
                const double ratio =
                    std::abs(vals[1].real()) / std::abs(vals[0].real());
                expect(std::isfinite(ratio) && ratio > 0.9 / kappa,
                       "ADV-006 Hermitian eigen preserves the tiny eigenvalue");
            }
            const ComplexSvd svd = complexSvd(diag({C(1.0), C(1.0 / kappa)}));
            expect(svd.ok && std::isfinite(svd.sv[0].real() / svd.sv[1].real()),
                   "ADV-006 SVD handles an ill-conditioned matrix");
            // Polar decomposition still reconstructs the tiny component.
            CMat U, P;
            code.clear();
            expect(polarDecomposition(A, U, P, &code) &&
                       relativeDifference(multiplyC(U, P), A) < 1e-9,
                   "ADV-006 polar decomposition handles an ill-conditioned matrix");
            // LDLT, Sylvester and matrix functions at the same condition.
            DMat L, D, Pm;
            code.clear();
            expect(ldltBunchKaufman({{kappa, 0.0}, {0.0, 1.0}}, L, D, Pm,
                                    &code),
                   "ADV-006 LDLT handles an ill-conditioned SPD matrix");
            CMat S, Lg;
            code.clear();
            expect(matrixSqrt(H, S, &code) &&
                       relativeDifference(multiplyC(S, S), H) < 1e-8,
                   "ADV-006 matrix square root handles condition 1e12");
            code.clear();
            expect(matrixLog(H, Lg, &code),
                   "ADV-006 matrix log handles condition 1e12");
            // Regularized solvers remain finite and TSVD truncates the small
            // singular value.
            const CVec b = complexVector({C(1.0), C(1.0)});
            CVec x;
            code.clear();
            expect(tikhonovSolve(A, b, 1e-3, x, &code) && x.size() == 2 &&
                       std::isfinite(x[0].real()) && std::isfinite(x[1].real()),
                   "ADV-006 Tikhonov handles an ill-conditioned matrix");
            int rank = 0;
            code.clear();
            expect(tsvdSolve(A, b, 1e-6, x, rank, &code) && rank == 1,
                   "ADV-006 TSVD truncates the ill-conditioned component");
            // Symmetric positive definite preconditioned solve.
            const DMat SPD = {{kappa, 0.0}, {0.0, 1.0}};
            const DVec rhs = {kappa, 1.0};
            const SparseSolveResult solved = sparsePreconditionedSolve(
                SPD, rhs, "preconditioned", "auto", 1e-10, 1000);
            expect(solved.ok && solved.x.size() == 2 &&
                       std::isfinite(solved.x[0]) && std::isfinite(solved.x[1]) &&
                       std::fabs(solved.x[0] - 1.0) < 1e-6 &&
                       std::fabs(solved.x[1] - 1.0) < 1e-6,
                   "ADV-006 preconditioned solve handles condition 1e8-1e12");
        }
    }

    // ------------------------------------------------ topic wrappers + checks
    {
        const char* topics[] = {
            "linalg_complex_hermitian", "linalg_schur_polar",
            "linalg_generalized_eigen", "linalg_jordan",
            "linalg_preconditioning", "linalg_krylov", "linalg_low_rank",
            "linalg_regularization", "linalg_matrix_equations",
            "linalg_matrix_functions"};
        for (const char* topic : topics) {
            const Result r = solve(topic, {});
            expect(r.ok && r.verified && allChecksOk(r),
                   std::string("ADV-005 topic passes its checks: ") + topic);
            expect(!r.steps.empty(),
                   std::string("ADV-005 topic emits steps: ") + topic);
            expect(!r.functions.empty(),
                   std::string("ADV-005 topic emits functions: ") + topic);
        }
        // Adversarial topic inputs: branch cuts and singular systems fail
        // cleanly without emitting a fake check.
        {
            Result r = solve("linalg_matrix_functions",
                             {{"matrix", "-1, 0; 0, 1"}, {"method", "log"}});
            expect(!r.ok && r.errorCode == "linalg_matrix_log_branch_cut" &&
                       r.checks.empty(),
                   "ADV-005 matrix-function topic rejects the log branch cut");
        }
        {
            Result r = solve("linalg_matrix_functions",
                             {{"matrix", "4, 1; 1, 3"}, {"method", "sqrt"}});
            expect(r.ok && r.verified && allChecksOk(r),
                   "ADV-005 matrix-function topic certifies the square root");
        }
        {
            Result r = solve("linalg_matrix_equations",
                             {{"matrix_a", "1, 0; 0, 1"},
                              {"matrix_b", "-1, 0; 0, -1"},
                              {"method", "sylvester"}});
            expect(!r.ok && r.errorCode == "linalg_sylvester_singular",
                   "ADV-005 matrix-equation topic rejects a singular pencil");
        }
        {
            Result r = solve("linalg_preconditioning",
                             {{"matrix", "1e8, 0; 0, 1"}, {"rhs", "1; 1"}});
            expect(r.ok && r.verified && allChecksOk(r),
                   "ADV-005 preconditioning topic handles cond 1e8");
        }
    }
}

static void testPhase5Regressions() {
    // Repeated complex eigenvalues: real Jordan chains and Phi(0) = I.
    {
        const std::string mat = "0, 1, 0, 0; -1, 0, 0, 0; 0, 0, 0, 1; 0, 0, -1, 0";
        for (const char* topic : {"system_repeated", "system_fundamental",
                                  "system_theory", "system_complex_eigen"}) {
            Result r = solve(topic, {{"matrix", mat}});
            expect(r.ok && allChecksOk(r),
                   std::string("diagonal repeated complex eigenvalues: ") + topic);
        }
    }
    {
        // [J, I; 0, J] with J the 2x2 rotation has a non-trivial Jordan chain.
        const std::string mat =
            "0, 1, 1, 0; -1, 0, 0, 1; 0, 0, 0, 1; 0, 0, -1, 0";
        for (const char* topic : {"system_repeated", "system_fundamental",
                                  "system_theory", "system_complex_eigen"}) {
            Result r = solve(topic, {{"matrix", mat}});
            expect(r.ok && allChecksOk(r),
                   std::string("Jordan repeated complex eigenvalues: ") + topic);
            if (r.ok) {
                const std::string txt = allFunctions(r) + allStepMath(r);
                expect(txt.find("t*") != std::string::npos ||
                           txt.find("t *") != std::string::npos,
                       std::string("the repeated complex Jordan block has a t factor: ") +
                           topic);
            }
        }
    }
}

static void testPhase3Regressions() {
    // 3.1 Block Schur complement.
    {
        Result r = solve("linalg_schur_polar",
                         {{"operation", "block_complement"},
                          {"matrix", "4, 1, 1, 0; 1, 3, 0, 1; 1, 0, 5, 1; 0, 1, 1, 4"},
                          {"split", "2"}});
        expectOk(r, "block Schur complement verifies det(M) = det(A) det(S)");
        expect(!r.closedForm, "the numerical block complement is not closed form");
        expectFail(solve("linalg_schur_polar",
                         {{"operation", "block_complement"},
                          {"matrix", "4, 1; 1, 3"},
                          {"split", "2"}}),
                   "linalg_bad_matrix",
                   "a split equal to the dimension is rejected");
    }

    // 3.1 Matrix sin and cos.
    {
        Result diag = solve("linalg_matrix_functions",
                            {{"method", "sin"}, {"matrix", "1, 0; 0, 2"}});
        expectOk(diag, "matrix sine of a diagonal matrix passes Pythagoras");
        Result full = solve("linalg_matrix_functions",
                            {{"method", "cos"}, {"matrix", "0.4, 0.2; 0.1, 0.3"}});
        expectOk(full, "matrix cosine of a full matrix passes Pythagoras");
        expect(!full.closedForm, "the numerical matrix cosine is not closed form");
    }

    // 3.2 Tensor operations.
    {
        Result kron = solve("linalg_tensor_ops",
                            {{"operation", "kronecker"},
                             {"matrix_a", "1, 2; 3, 4"},
                             {"matrix_b", "0, 5; 6, 7"}});
        expectOk(kron, "Kronecker product verifies trace and adjoint identities");
        Result had = solve("linalg_tensor_ops",
                           {{"operation", "hadamard"},
                            {"matrix_a", "1, 2; 3, 4"},
                            {"matrix_b", "5, 6; 7, 8"}});
        expectOk(had, "Hadamard product verifies commutativity and norm bound");
        Result vec = solve("linalg_tensor_ops",
                           {{"operation", "vec"}, {"matrix_a", "1, 2; 3, 4"}});
        expectOk(vec, "vectorization reports column-major order");
        Result vecId = solve("linalg_tensor_ops",
                             {{"operation", "vec"},
                              {"matrix_a", "1, 2; 3, 4"},
                              {"matrix_b", "1, 0; 0, 1"},
                              {"matrix_c", "2, 1; 0, 1"}});
        expectOk(vecId, "vec(A X B) = (B^T kron A) vec(X)");
    }

    // 3.2 Matrix calculus via dual numbers.
    {
        Result tr = solve("linalg_matrix_calculus",
                          {{"operation", "trace_power"},
                           {"matrix_a", "2, 1; 1, 3"},
                           {"matrix_b", "1, 0; 0, 2"},
                           {"x0", "1.5"},
                           {"power", "3"}});
        expectOk(tr, "trace power derivative matches closed form and central difference");
        expect(!tr.closedForm, "the numerical derivative is not closed form");
        Result det = solve("linalg_matrix_calculus",
                           {{"operation", "det_jacobi"},
                            {"matrix_a", "2, 1; 1, 3"},
                            {"matrix_b", "1, 0; 0, 2"},
                            {"x0", "0"}});
        expectOk(det, "determinant derivative matches Jacobi formula");
    }

    // 3.3 Spectral analysis, perturbations and structured matrices.
    {
        Result g = solve("linalg_gershgorin",
                         {{"matrix", "4, 1, 0; 1, 5, 1; 0, 1, 6"}});
        expectOk(g, "all eigenvalues lie inside Gershgorin disks");
        expect(!g.closedForm, "the numerical Gershgorin report is not closed form");
        Result t = solve("linalg_eigen_transforms",
                         {{"matrix", "2, 1; 1, 2"}, {"c", "1"}});
        expectOk(t, "spectra of A^2, A^-1, A+cI and A^T match");
        Result p = solve("linalg_perturbation",
                         {{"matrix", "2, 1; 1, 3"},
                          {"rhs", "5, 7"},
                          {"delta_b", "1e-6, 0"}});
        expectOk(p, "perturbation satisfies the forward error bound");
        Result v = solve("linalg_structured",
                         {{"kind", "vandermonde"}, {"nodes", "1, 2, 4"}});
        expectOk(v, "Vandermonde determinant equals pairwise product 6");
        expect(allFunctions(v).find("det(V) = 6") != std::string::npos,
               "the Vandermonde determinant is 6");
        Result circ = solve("linalg_structured",
                            {{"kind", "circulant"},
                             {"first_row", "1, 2, 3"}});
        expectOk(circ, "3x3 circulant is normal and diagonalized by DFT");
        Result mk = solve("linalg_markov",
                          {{"matrix", "0.5, 0.5; 0.25, 0.75"}});
        expectOk(mk, "Markov chain verifies entries, stationary vector and rho = 1");
        Result q2 = solve("linalg_orthogonal", {{"matrix", "0, -1; 1, 0"}});
        expectOk(q2, "2x2 rotation matrix is orthogonal with unit determinant");
        expect(allFunctions(q2).find("rotation_angle") != std::string::npos,
               "the 2D rotation angle is reported");
        Result q3 = solve("linalg_orthogonal",
                          {{"matrix", "1, 0, 0; 0, 0, -1; 0, 1, 0"}});
        expectOk(q3, "3x3 orthogonal matrix preserves norms");
    }

    // 3.3 Projection matrices and graph Laplacian.
    {
        Result p = solve("linalg_projection",
                         {{"mode", "matrix"},
                          {"basis", "1, 0; 1, 1"}});
        expectOk(p, "projection matrix is idempotent, symmetric and has trace = rank");
        expect(allFunctions(p).find("I - P =") != std::string::npos,
               "the complementary projection I - P is reported");
        Result l = solve("linalg_graph",
                         {{"nodes", "3"},
                          {"edges", "1-2, 2-3, 3-1"},
                          {"laplacian", "1"}});
        expectOk(l, "triangle graph has Laplacian L = B^T B and 3 spanning trees");
        expect(allFunctions(l).find("spanning_trees = 3") != std::string::npos,
               "Kirchhoff cofactor gives 3 spanning trees");
        Result l4 = solve("linalg_graph",
                          {{"nodes", "4"},
                           {"edges", "1-2, 2-3, 3-4, 4-1"},
                           {"laplacian", "1"}});
        expectOk(l4, "4-cycle graph Laplacian reports 4 spanning trees");
        expect(allFunctions(l4).find("spanning_trees = 4") != std::string::npos,
               "Kirchhoff cofactor gives 4 spanning trees");
    }
}

static void testOptimizationPhase52() {
    // 5.2 Optimization and inequality verification.
    {
        Result ray = solve("opt_rayleigh", {{"matrix", "2, 1; 1, 2"},
                                            {"v", "1, 0"}});
        expectOk(ray, "Rayleigh quotient is bounded by the extreme eigenvalues");
        expect(ray.numericOnly && !ray.closedForm,
               "Rayleigh quotient reports numeric spectral bounds");
        expect(allFunctions(ray).find("lambda_min = 1") != std::string::npos,
               "the minimum eigenvalue is 1");
        expect(allFunctions(ray).find("lambda_max = 3") != std::string::npos,
               "the maximum eigenvalue is 3");
        expect(allFunctions(ray).find("R(A, v) = 2") != std::string::npos,
               "R(A, (1,0)) = 2 for [[2,1],[1,2]]");

        Result kkt = solve("opt_kkt_qp",
                           {{"matrix_q", "2, 0; 0, 2"},
                            {"c", "-2, -4"},
                            {"matrix_a", "1, 1"},
                            {"rhs", "1"}});
        expectOk(kkt, "KKT saddle point is stationary and primal feasible");
        expect(kkt.closedForm && !kkt.numericOnly,
               "KKT solution stays exact and closed-form");
        expect(allFunctions(kkt).find("x* = [[0]; [1]]") != std::string::npos,
               "the KKT minimiser is x* = (0, 1)");
        expect(allFunctions(kkt).find("f* = -3") != std::string::npos,
               "the constrained minimum is -3");

        Result convex = solve("opt_convex_2d",
                              {{"matrix_q", "4, 1; 1, 3"},
                               {"c", "-3, -2"}});
        expectOk(convex, "2D convex quadratic is minimized with SPD Hessian");
        expect(convex.closedForm, "quadratic convex minimiser is exact");
        expect(allFunctions(convex).find("x* = ") != std::string::npos,
               "the convex minimiser is reported");
        expect(allFunctions(convex).find("f* = ") != std::string::npos,
               "the convex minimum value is reported");

        Result convexSym = solve("opt_convex_2d",
                                 {{"f", "x^2 + 2*y^2"},
                                  {"var", "x"},
                                  {"var2", "y"}},
                                 {{"x0", 0.5}, {"y0", -0.5}});
        expectOk(convexSym, "symbolic 2D objective is minimized by Newton iteration");
        expect(convexSym.numericOnly && !convexSym.closedForm,
               "the Newton minimiser is labelled numerical");

        Result amgm = solve("calc_inequality_verify",
                            {{"kind", "am_gm"}, {"values", "1, 2, 3"}});
        expectOk(amgm, "numeric AM-GM inequality holds");
        expect(allFunctions(amgm).find("AM =") != std::string::npos,
               "the arithmetic mean is reported");

        Result cs = solve("calc_inequality_verify",
                          {{"kind", "cauchy"},
                           {"u", "1, 2, 3"},
                           {"v", "3, 2, 1"}});
        expectOk(cs, "numeric Cauchy-Schwarz inequality holds");

        Result tri = solve("calc_inequality_verify",
                           {{"kind", "triangle"},
                            {"u", "1, 0"},
                            {"v", "0, 1"}});
        expectOk(tri, "numeric triangle inequality holds");

        Result sos = solve("calc_inequality_verify",
                           {{"kind", "sos"},
                            {"expr", "(a-b)^2>=0"}});
        expectOk(sos, "symbolic sum-of-squares certificate is nonnegative");
        expect(sos.closedForm, "the SOS proof is an exact closed form");
        expect(allFunctions(sos).find("SOS certificate") != std::string::npos,
               "the sum-of-squares certificate is reported");
    }
}

static void testCoreFixRegressions() {
    {
        Result r = solve("linalg_numeric_norm",
                         {{"matrix", "-2, -1.75, -2"}});
        expectOk(r, "a 1x3 row vector uses vector norms");
        expect(hasFn(r, "norm_1 = 5.75") && hasFn(r, "norm_inf = 2"),
               "the row-vector norms are the sum and maximum of magnitudes");
    }
    {
        Result r = solve("linalg_power",
                         {{"matrix", "-1, -3; 1, -2"}, {"power", "4"}});
        expectOk(r, "a matrix power with a complex spectrum passes its self-check");
        expect(allFunctions(r).find("A^4 = [[-23, -9]; [3, -26]]") !=
                   std::string::npos,
               "the matrix fourth power is reported");
    }
    {
        Result r = solve(
            "linalg_qr",
            {{"matrix", "-i, 0, i; i, 1+1*i, i; 2, -1, 1-2*i"}});
        expectOk(r, "a complex 3x3 QR decomposition verifies");
    }
    {
        Result r = solve(
            "linalg_qr",
            {{"matrix",
              "1, -1, 0, -1; -2, -2, 3, -3; -2, -1, 1, 1; 0, 0, 1, 0; "
              "2, 3, -3, 3; -2, 3, -3, 2; 2, 3, 3, -1"}});
        expectOk(r, "QR accepts a 7x4 matrix above the old 6x6 cap");
    }
    {
        Result r = solve(
            "linalg_least_squares",
            {{"matrix", "1, 3, 2; 3, -3, 2; 1, -1, -1; -3, -3, -2; "
                        "0, 0, 2; 2, 2, -1; 1, 1, 1"},
             {"rhs", "-2; 1; 2; -2; -3; -1; 0"}});
        expectOk(r, "least squares accepts a 7x3 matrix above the old 6x6 cap");
    }
    {
        Result r = solve(
            "linalg_svd",
            {{"matrix",
              "0.159751908896421, 0.0622945890464275, 0.0574361836268692; "
              "-0.785137435635206, -0.306161060833226, -0.282283311899024; "
              "-0.372132203859462, -0.145111397231548, -0.133794041911586"}});
        expectOk(r, "a rank-one decimal SVD certifies its reconstruction");
        expect(r.solution &&
                   toPlain(r.solution).find("rank = 1") != std::string::npos,
               "the numerical rank cutoff zeroes rounding-noise directions");
    }
    {
        Result r = solve(
            "linalg_jordan",
            {{"matrix",
              "0.5+0.25*i, 1, 0; 0, 0.5+0.25*i, 1; 0, 0, 0.5+0.25*i"}});
        expectOk(r, "a complex defective Jordan matrix verifies");
        expect(r.solution &&
                   toPlain(r.solution).find("0.5 + 0.25*i") != std::string::npos,
               "the Jordan block diagonal is 0.5 + 0.25i");
    }
    {
        Result r = solve(
            "linear_solve",
            {{"matrix", "0, 1, -1-1*i, -1+1*i, -2-1*i; "
                        "2+1*i, -1+1*i, -1+2*i, -1-1*i, 0; "
                        "-2*i, 2+1*i, -1+1*i, -2, 1+1*i; "
                        "-2*i, -2*i, -2*i, -2-2*i, -i; "
                        "-1-1*i, 1+1*i, -i, -1+1*i, i"},
             {"rhs", "-3+3*i, 10, 8-9*i, -6+5*i, 2-2*i"}});
        expectOk(r, "a 5x5 complex linear system solves numerically");
    }
    {
        Result r = solve(
            "linear_solve",
            {{"matrix",
              "2.6, -0.24, 0, 0, 0, 0, 0, 0; "
              "-0.4, 2.8, -0.32, 0, 0, 0, 0, 0; "
              "0, -0.2, 2.4, -0.16, 0, 0, 0, 0; "
              "0, 0, -0.3, 2.6, -0.24, 0, 0, 0; "
              "0, 0, 0, -0.4, 2.8, -0.32, 0, 0; "
              "0, 0, 0, 0, -0.2, 2.4, -0.16, 0; "
              "0, 0, 0, 0, 0, -0.3, 2.6, -0.24; "
              "0, 0, 0, 0, 0, 0, -0.4, 2.8"},
             {"rhs", "-0; -2; 3; 3; 2; 3; 2; -1"}});
        expectOk(r, "an 8x8 decimal tridiagonal system solves without overflow");
    }
}

int main() {
    testSystemTheory();
    testComplexEigen();
    testFundamental();
    testRepeated();
    testNonhomogeneous();
    testSystemRk4();
    testAlgebraicLinearSolve();
    testLinearAlgebraTopics();
    testVectorSpaceTopics();
    testApplicationTopics();
    testExtendedTopics();
    testPhase2Regressions();
    testPhase3Regressions();
    testPhase4Regressions();
    testAdvancedLinearAlgebra();
    testAdvancedLinearAlgebraRoadmap();
    testPhase5Regressions();
    testOptimizationPhase52();
    testCoreFixRegressions();
    if (failures == 0) {
        std::cout << "all linear tests passed\n";
        return 0;
    }
    std::cout << failures << " linear test(s) failed\n";
    return 1;
}
