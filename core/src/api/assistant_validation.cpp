// infinit — assistant core bridge: deterministic validation entry point.
// SPDX-License-Identifier: Apache-2.0

#include "api/assistant_internal.hpp"

#include "foundation/expression/expr.hpp"
#include "foundation/model/solver.hpp"
#include "foundation/numeric/numeric.hpp"

#include <algorithm>
#include <cmath>
#include <exception>
#include <stdexcept>
#include <string>
#include <vector>

using namespace api_detail;

namespace assistant_detail {

namespace {

struct NumericCheck {
    bool ok = false;
    bool mismatch = false;
    int finiteSamples = 0;
    int skippedSamples = 0;
    double maxAbs = 0.0;
    std::string detail;
};

NumericCheck sampleDifference(const ode::Ex& target, const ode::Ex& candidate,
                              const std::string& variable, int requestedSamples,
                              double tol, const DomainRange& domain) {
    NumericCheck out;
    const int samples = std::max(1, std::min(requestedSamples, 32));
    ode::PreparedReal targetPrep(target);
    ode::PreparedReal candidatePrep(candidate);
    if (!targetPrep.ok() || !candidatePrep.ok()) {
        out.detail = "expression cannot be evaluated numerically";
        return out;
    }
    std::vector<std::string> symbols;
    ode::collectSymbols(target, symbols);
    ode::collectSymbols(candidate, symbols);
    std::sort(symbols.begin(), symbols.end());
    symbols.erase(std::unique(symbols.begin(), symbols.end()), symbols.end());
    static const double kCoords[] = {0.37, 1.71, 2.53, 0.91,
                                     3.17, 4.29, 1.13, 2.77};
    for (int i = 0; i < samples; ++i) {
        for (std::size_t k = 0; k < symbols.size(); ++k) {
            double value = kCoords[(i + (int)k) % 8];
            if (symbols[k] == variable) {
                if (domain.valid) {
                    const double t = (i + 0.5) / (double)samples;
                    value = domain.lo + (domain.hi - domain.lo) * t;
                } else if (i % 2) {
                    value = -value;
                }
            } else if ((i + (int)k) % 2) {
                value = -value;
            }
            targetPrep.set(symbols[k], value);
            candidatePrep.set(symbols[k], value);
        }
        bool targetFinite = false, candidateFinite = false;
        const double tv = targetPrep.eval(&targetFinite);
        const double cv = candidatePrep.eval(&candidateFinite);
        if (!targetFinite && !candidateFinite) {
            ++out.skippedSamples;
            continue;
        }
        if (targetFinite != candidateFinite) {
            out.mismatch = true;
            out.detail = candidateFinite
                             ? "candidate is defined where the target is undefined"
                             : "candidate is undefined where the target is defined";
            return out;
        }
        ++out.finiteSamples;
        const double diff = cv - tv;
        out.maxAbs = std::max(out.maxAbs, std::fabs(diff));
        constexpr double kRelTol = 1e-7;
        const double scale =
            std::max(1.0, std::max(std::fabs(cv), std::fabs(tv)));
        if (!std::isfinite(diff) || std::fabs(diff) > tol + kRelTol * scale) {
            out.mismatch = true;
            out.detail = "difference exceeds tolerance at a finite sample";
            return out;
        }
    }
    if (out.finiteSamples == 0) {
        out.detail = "no finite numerical samples";
        return out;
    }
    out.ok = true;
    out.detail = "all " + std::to_string(out.finiteSamples) +
                 " finite samples agree";
    if (out.skippedSamples > 0) {
        out.detail += " (" + std::to_string(out.skippedSamples) +
                      " singular/undefined samples skipped)";
    }
    return out;
}

bool parseCandidate(const std::string& raw, const std::string& variable,
                    ode::Ex* out) {
    const std::string text = trim(raw);
    if (text.empty()) return false;
    try {
        *out = ode::parseODEExpr(text, variable);
        return *out != nullptr;
    } catch (...) {
        return false;
    }
}

bool sameNumber(const ode::Rational& a, const ode::Rational& b) {
    return a.n == b.n && a.d == b.d;
}

bool structurallyEqual(const ode::Ex& a, const ode::Ex& b) {
    if (!a || !b) return a == b;
    if (a->kind != b->kind) return false;
    switch (a->kind) {
        case ode::Kind::Num:
            return sameNumber(a->num, b->num);
        case ode::Kind::Sym:
            return a->name == b->name;
        case ode::Kind::Add:
        case ode::Kind::Mul:
            if (a->args.size() != b->args.size()) return false;
            for (std::size_t i = 0; i < a->args.size(); ++i)
                if (!structurallyEqual(a->args[i], b->args[i])) return false;
            return true;
        case ode::Kind::Pow:
        case ode::Kind::Func:
            if (a->kind == ode::Kind::Func && a->name != b->name) return false;
            if (a->args.size() != b->args.size()) return false;
            for (std::size_t i = 0; i < a->args.size(); ++i)
                if (!structurallyEqual(a->args[i], b->args[i])) return false;
            return true;
    }
    return false;
}

} // namespace

std::string validationResultJson(
    const std::string& status, const std::string& structuralDetail,
    bool structuralOk, const std::string& symbolicDetail, bool symbolicOk,
    bool numericalOk, int finiteSamples, int skippedSamples,
    const std::string& numericalDetail, const std::string& odeLevelJson,
    const std::string& errorCode, const std::string& error) {
    std::string out = "{";
    out += "\"version\":1,\"status\":" + q(status);
    out += ",\"ok\":" + std::string(status == "VERIFIED" ? "true" : "false");
    out += ",\"levels\":{";
    out += "\"structural\":" + validationLevelJson(structuralOk, structuralDetail);
    out += ",\"symbolic\":" + validationLevelJson(symbolicOk, symbolicDetail);
    out += ",\"numerical\":{\"ok\":" +
           std::string(numericalOk ? "true" : "false") +
           ",\"samples\":" + std::to_string(finiteSamples) +
           ",\"skipped\":" + std::to_string(skippedSamples) +
           ",\"detail\":" + q(numericalDetail) + "}";
    out += ",\"ode\":" + odeLevelJson;
    out += "}";
    out += ",\"diagnostics\":[]";
    out += ",\"error_code\":" + q(errorCode) + ",\"error\":" + q(error) + "}";
    return out;
}

std::string validateJson(const std::string& requestJson,
                         const infinit_cancel_token_t* token) {
    throwIfCancelled(token);
    if (requestJson.empty()) {
        return validationErrorJson("INVALID_INPUT", "invalid_input",
                                   "empty request");
    }

    JVal req;
    try {
        JsonParser parser(requestJson);
        req = parser.value();
        parser.ws();
        if (parser.i != requestJson.size())
            return validationErrorJson("INVALID_INPUT", "invalid_input",
                                       "trailing characters after JSON request");
    } catch (const std::exception& e) {
        return validationErrorJson("INVALID_INPUT", "invalid_input", e.what());
    }
    if (req.kind != JVal::Obj) {
        return validationErrorJson("INVALID_INPUT", "invalid_input",
                                   "request must be a JSON object");
    }

    const std::string kindRaw = lowerCopy(trim(req.str("kind", "expression")));
    const std::string kind = kindRaw.empty() ? "expression" : kindRaw;
    if (kind != "expression" && kind != "ode") {
        return validationErrorJson("INVALID_INPUT", "invalid_input",
                                   "unknown kind: " + kind);
    }

    std::string input = trim(req.str("input", req.str("equation",
                                                      req.str("expression", ""))));
    std::string candidate = trim(req.str("candidate", ""));
    if (candidate.empty()) {
        return validationErrorJson("INVALID_INPUT", "invalid_input",
                                   "missing candidate");
    }
    if (input.empty() && kind == "expression") {
        input = trim(req.str("expected", ""));
    }
    if (input.empty()) {
        return validationErrorJson("INVALID_INPUT", "invalid_input",
                                   "missing input");
    }

    std::string x = trim(req.str("x", req.str("variable", "x")));
    if (x.empty()) x = "x";
    if (kind == "ode") {
        return validateOdeCase(req, input, candidate, x, "", token);
    }

    const DomainRange domain = parseDomainRange(req);
    if (domain.present && !domain.valid) {
        return validationErrorJson("INVALID_INPUT", "invalid_domain",
                                   "invalid domain bounds");
    }
    const int samples = intArg(req, "samples", 8, 1, 32);

    ode::Ex inputExpr;
    if (!parseCandidate(input, x, &inputExpr)) {
        return validationErrorJson("INVALID_INPUT", "invalid_input",
                                   "could not parse input expression");
    }
    ode::Ex target = inputExpr;
    const std::string expectedText = trim(req.str("expected", ""));
    if (!expectedText.empty()) {
        if (!parseCandidate(expectedText, x, &target)) {
            return validationErrorJson("CORE_ERROR", "invalid_expected",
                                       "could not parse expected expression");
        }
    }
    ode::Ex candidateExpr;
    if (!parseCandidate(candidate, x, &candidateExpr)) {
        return validationErrorJson("INVALID_INPUT", "invalid_candidate",
                                   "could not parse candidate expression");
    }
    throwIfCancelled(token);

    const bool structuralOk = structurallyEqual(target, candidateExpr);
    ode::Ex diff;
    try {
        diff = ode::simplifyStrong(
            ode::Add(candidateExpr, ode::Mul(ode::Num(-1), target)));
    } catch (const std::exception& e) {
        return validationErrorJson("CORE_ERROR", "core_error", e.what());
    }
    const bool symbolicZero = diff && diff->isZero();
    const bool symbolicOk = symbolicZero || structuralOk;
    NumericCheck numeric;
    if (!symbolicOk) {
        numeric = sampleDifference(target, candidateExpr, x, samples, 1e-7, domain);
    } else {
        numeric.ok = true;
        numeric.detail = structuralOk && !symbolicZero
                             ? "structurally identical; numerical sampling unnecessary"
                             : "proven symbolically; numerical sampling unnecessary";
    }

    std::string status;
    if (symbolicOk) {
        status = "VERIFIED";
    } else if (numeric.mismatch) {
        status = "MISMATCH";
    } else if (numeric.ok) {
        status = "VERIFIED";
    } else {
        status = "UNVERIFIED";
    }
    const std::string structuralDetail =
        structuralOk ? "candidate AST matches the target AST"
                     : "candidate AST differs from the target AST";
    std::string symbolicDetail;
    if (symbolicZero) {
        symbolicDetail = "candidate is equivalent after simplification";
    } else if (structuralOk) {
        symbolicDetail = "structurally identical expressions";
    } else {
        symbolicDetail = "simplification did not reduce the difference to zero";
    }
    const std::string odeLevel =
        "{\"applicable\":false,\"ok\":true,\"detail\":\"not applicable\"}";
    return validationResultJson(
        status, structuralDetail, structuralOk, symbolicDetail, symbolicOk,
        numeric.ok, numeric.finiteSamples, numeric.skippedSamples,
        numeric.detail, odeLevel);
}

} // namespace assistant_detail
