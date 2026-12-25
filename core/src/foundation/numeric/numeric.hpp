// infinit — numeric certificates (RPN compiled in C++, evaluated in C)
#pragma once
#include "foundation/expression/expr.hpp"
#include "foundation/numeric/numeric_c.h"
#include "foundation/model/solver.hpp"
#include <cmath>
#include <complex>
#include <map>
#include <string>
#include <vector>

namespace ode {

// A parsed expression compiled once into RPN.  Mesh and field sampling evaluate
// the same program at thousands of points, so they must not recompile the AST
// per point.  `vars` maps each free symbol to its slot in the values array.
struct RealProgram {
    std::vector<OdeInstr> code;
    std::map<std::string, int> vars;
    bool ok = false;

    double eval(const double* values) const;
};

RealProgram compileReal(const Ex& e);

// One compiled expression with its slot array reused across calls.
//
// RK4 and bisection loops evaluate the same expression thousands of times.
// evalReal() rebuilds the program and a std::map on every sample; this keeps
// both so a loop only writes the current point and evaluates.
class PreparedReal {
public:
    explicit PreparedReal(const Ex& e)
        : program_(compileReal(e)), values_(program_.vars.size(), 0.0) {}

    bool ok() const { return program_.ok; }

    void set(const std::string& name, double value) {
        const auto it = program_.vars.find(name);
        if (it != program_.vars.end()) values_[static_cast<std::size_t>(it->second)] = value;
    }

    double eval(bool* ok = nullptr) const {
        const double v = program_.ok ? program_.eval(values_.data()) : std::nan("");
        if (ok) *ok = std::isfinite(v);
        return v;
    }

private:
    RealProgram program_;
    std::vector<double> values_;
};

double evalReal(const Ex& e, const std::map<std::string, double>& vars, bool* ok = nullptr);
std::complex<double> evalComplex(
    const Ex& e, const std::map<std::string, std::complex<double>>& vars = {},
    bool* ok = nullptr);
bool numericallyZero(const Ex& e, const std::vector<std::string>& syms, int samples = 8, double tol = 1e-7);
bool numericallyEqual(const Ex& a, const Ex& b, const std::vector<std::string>& syms, int samples = 8,
                      double tol = 1e-7);
Ex numericSolutionCheck(const Ex& F, const Ex& yExpr, const std::string& x, const std::string& y,
                        const Check& placeholder = {});

// A structured domain failure: a division by zero, a pole of tan/sec/cot/csc,
// a non-finite sample or runaway growth on [lo, hi].
struct DomainIssue {
    bool found = false;
    std::string code;      // singular
    double point = 0.0;
    std::string detail;    // technical text for the log
};

// Sample f densely on [lo, hi], also locating denominator zeros exactly enough
// to name them.  Returns true and fills `issue` when f is not defined/finite.
bool checkDomain(const Ex& f, const std::string& var,
                 const std::map<std::string, double>& fixed, double lo, double hi,
                 DomainIssue* issue, int samples = 4001);

} // namespace ode
