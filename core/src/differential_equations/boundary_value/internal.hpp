// infinit — advanced boundary value problems: declarations shared inside the bvp domain.
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include "differential_equations/boundary_value/bvp.hpp"

#include "foundation/expression/expr.hpp"
#include "foundation/numeric/numeric.hpp"

#include <cmath>
#include <memory>
#include <string>

namespace ode {

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace bvp_detail {

std::string numStr(double v, int digits = 8);

bool hasAnyDerivative(const Ex& e, const std::string& x);

struct SecondOrderData {
    double a = 0.0, b = 1.0;
    double ya = 0.0;
    double alpha2 = 1.0, beta2 = 0.0, gamma2 = 0.0;
    Ex rhs;
    std::string dep = "y";
};

bool readSecondOrderData(const TopicRequest& req, Result& r, SecondOrderData& d);

std::string secondOrderBcText(const SecondOrderData& d);

struct CompiledRhs {
    Ex compiled;
    std::unique_ptr<PreparedReal> program;
    bool ok = false;

    bool build(const Ex& rhs, const std::string& dep, const std::string& x) {
        compiled = substitute(rhs, dep, Sym("__z0"));
        compiled = substituteSubexpr(compiled, Deriv(Sym(dep), x, 1), Sym("__z1"));
        if (hasAnyDerivative(compiled, x)) return false;
        program.reset(new PreparedReal(compiled));
        ok = program->ok();
        return ok;
    }

    bool eval(const std::string& x, double xv, double y, double p, double& out) const {
        if (!ok) return false;
        program->set(x, xv);
        program->set("__z0", y);
        program->set("__z1", p);
        bool good = false;
        out = program->eval(&good);
        return good && std::isfinite(out);
    }
};

}  // namespace bvp_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

}  // namespace ode
