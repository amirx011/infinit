// infinit — assistant core bridge: ODE validation orchestration.
// SPDX-License-Identifier: Apache-2.0

#include "api/assistant_internal.hpp"

#include "foundation/expression/expr.hpp"
#include "foundation/model/solver.hpp"
#include "foundation/numeric/numeric.hpp"

#include <string>
#include <vector>

using namespace api_detail;

namespace assistant_detail {

namespace {

std::size_t findTopLevel(const std::string& s, char needle) {
    int depth = 0;
    for (std::size_t i = 0; i < s.size(); ++i) {
        const char c = s[i];
        if (c == '(' || c == '[' || c == '{') ++depth;
        else if (c == ')' || c == ']' || c == '}') --depth;
        else if (c == needle && depth == 0) return i;
    }
    return std::string::npos;
}

} // namespace

std::string validateOdeCase(const JVal& request, const std::string& input,
                            const std::string& candidate, const std::string& x,
                            std::string y,
                            const infinit_cancel_token_t* token) {
    std::string dep;
    ode::Ex equation;
    bool equationParsed = false;
    try {
        equation = ode::parseODE(input, x, &dep);
        equationParsed = equation != nullptr;
    } catch (...) {
        equationParsed = false;
    }
    if (!equationParsed) {
        const std::size_t comma = findTopLevel(input, ',');
        if (comma != std::string::npos) {
            try {
                equation = ode::parseODE(trim(input.substr(0, comma)), x, &dep);
                equationParsed = equation != nullptr;
            } catch (...) {
                equationParsed = false;
            }
        }
    }
    if (!equationParsed) {
        return validationErrorJson("INVALID_INPUT", "invalid_input",
                                   "could not parse ODE input");
    }
    if (y.empty()) y = dep.empty() ? "y" : dep;

    std::string candidateBody = candidate;
    const std::size_t eq = findTopLevel(candidateBody, '=');
    if (eq != std::string::npos)
        candidateBody = trim(candidateBody.substr(eq + 1));
    ode::Ex solution;
    try {
        solution = ode::parseODEExpr(trim(candidateBody), x);
    } catch (...) {
        return validationErrorJson("INVALID_INPUT", "invalid_candidate",
                                   "could not parse ODE candidate solution");
    }
    if (!solution) {
        return validationErrorJson("INVALID_INPUT", "invalid_candidate",
                                   "could not parse ODE candidate solution");
    }

    std::vector<OdeCondition> initialConditions;
    std::vector<OdeCondition> boundaryConditions;
    std::string conditionError;
    if (!parseOdeConditionList(request, "initial_conditions", &initialConditions,
                            &conditionError)) {
        return validationErrorJson("INVALID_INPUT", "invalid_condition",
                                   conditionError);
    }
    if (!parseOdeConditionList(request, "boundary_conditions", &boundaryConditions,
                            &conditionError)) {
        return validationErrorJson("INVALID_INPUT", "invalid_condition",
                                   conditionError);
    }
    if (const JVal* single = request.get("initial_condition")) {
        JVal wrapper;
        wrapper.kind = JVal::Obj;
        wrapper.obj["initial_conditions"] = *single;
        std::string err;
        if (!parseOdeConditionList(wrapper, "initial_conditions",
                                &initialConditions, &err)) {
            return validationErrorJson("INVALID_INPUT", "invalid_condition", err);
        }
    }
    if (const JVal* single = request.get("boundary_condition")) {
        JVal wrapper;
        wrapper.kind = JVal::Obj;
        wrapper.obj["boundary_conditions"] = *single;
        std::string err;
        if (!parseOdeConditionList(wrapper, "boundary_conditions",
                                &boundaryConditions, &err)) {
            return validationErrorJson("INVALID_INPUT", "invalid_condition", err);
        }
    }

    const DomainRange domain = parseDomainRange(request);
    if (domain.present && !domain.valid) {
        return validationErrorJson("INVALID_INPUT", "invalid_domain",
                                   "invalid domain bounds");
    }

    ode::Ex expectedExpr;
    const JVal* expectedVal = request.get("expected");
    bool hasExpected = false;
    if (expectedVal && expectedVal->kind == JVal::Str &&
        !trim(expectedVal->s).empty()) {
        std::string expectedBody = trim(expectedVal->s);
        const std::size_t expectedEq = findTopLevel(expectedBody, '=');
        if (expectedEq != std::string::npos)
            expectedBody = trim(expectedBody.substr(expectedEq + 1));
        try {
            expectedExpr = ode::parseODEExpr(expectedBody, x);
        } catch (...) {
            expectedExpr = nullptr;
        }
        if (!expectedExpr) {
            return validationErrorJson("CORE_ERROR", "invalid_expected",
                                       "could not parse expected ODE solution");
        }
        hasExpected = true;
    }
    throwIfCancelled(token);

    OdeCheckOutcome substitution;
    try {
        ode::Result checkResult;
        checkResult.order = 0;
        ode::verifyExplicit(checkResult, equation, solution, x, y, true);
        if (!checkResult.checks.empty()) {
            const auto& check = checkResult.checks.front();
            substitution.checked = true;
            substitution.ok = check.ok;
            substitution.status = check.ok ? "passed" : "failed";
            if (check.nameKey == "ode.c_automatic_unavailable") {
                substitution.checked = false;
                substitution.indeterminate = true;
                substitution.status = "unavailable";
            }
            substitution.detail = check.nameKey.empty() ? check.detail
                                                       : check.nameKey;
        } else {
            substitution.checked = false;
            substitution.ok = false;
            substitution.indeterminate = true;
            substitution.status = "unavailable";
            substitution.detail = "no ODE verification check was produced";
        }
    } catch (const std::exception& e) {
        return validationErrorJson("CORE_ERROR", "core_error", e.what());
    }

    const OdeCheckOutcome initial =
        checkOdeConditions(solution, initialConditions, x, y);
    throwIfCancelled(token);
    const OdeCheckOutcome boundary =
        checkOdeConditions(solution, boundaryConditions, x, y);
    const OdeCheckOutcome domainCheck = checkOdeDomainRange(solution, x, y, domain);
    const OdeCheckOutcome constants =
        checkOdeConstants(solution, hasExpected ? &expectedExpr : nullptr, x, y);

    const bool anyFailed =
        (substitution.checked && !substitution.ok) ||
        (initial.checked && !initial.ok && !initial.indeterminate) ||
        (boundary.checked && !boundary.ok && !boundary.indeterminate) ||
        (domainCheck.checked && !domainCheck.ok && !domainCheck.indeterminate) ||
        (constants.checked && !constants.ok && !constants.indeterminate);
    const bool anyIndeterminate =
        substitution.indeterminate || initial.indeterminate ||
        boundary.indeterminate || domainCheck.indeterminate ||
        constants.indeterminate;
    std::string status;
    if (anyFailed) {
        status = "MISMATCH";
    } else if (substitution.ok && !anyIndeterminate) {
        status = "VERIFIED";
    } else {
        status = "UNVERIFIED";
    }
    const bool allOk = substitution.ok && !anyFailed && !anyIndeterminate;

    std::string odeLevel = "{";
    odeLevel += "\"applicable\":true,\"ok\":" +
                std::string(allOk ? "true" : "false");
    odeLevel += ",\"substitution\":" + odeCheckOutcomeJson(substitution.status, substitution);
    odeLevel += ",\"initial_conditions\":" +
                odeCheckOutcomeJson(initial.status, initial);
    odeLevel += ",\"boundary_conditions\":" +
                odeCheckOutcomeJson(boundary.status, boundary);
    odeLevel += ",\"domain\":" + odeCheckOutcomeJson(domainCheck.status, domainCheck);
    odeLevel += ",\"constants\":" + odeCheckOutcomeJson(constants.status, constants);
    odeLevel += ",\"detail\":" + q(substitution.detail) + "}";

    const std::string symbolicDetail =
        substitution.ok ? "explicit substitution into the ODE holds"
                        : "explicit substitution into the ODE did not hold";
    return validationResultJson(
        status, "ODE equation and candidate parsed", true, symbolicDetail,
        substitution.ok && constants.ok, allOk, 0, 0,
        allOk ? "core ODE verification passed"
              : (anyFailed ? "an ODE check failed"
                           : "an ODE check was indeterminate"),
        odeLevel);
}

} // namespace assistant_detail
