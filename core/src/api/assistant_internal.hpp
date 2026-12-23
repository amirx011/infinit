// infinit — declarations shared inside the assistant core bridge.
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include "api/internal.hpp"
#include "infinit_assistant_core.h"
#include "foundation/expression/expr.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace assistant_detail {

struct DomainRange {
    bool present = false;
    bool valid = false;
    double lo = 0.0;
    double hi = 0.0;
};

struct OdeCondition {
    std::string x;
    std::string y;
};

struct OdeCheckOutcome {
    bool checked = false;
    bool ok = true;
    bool indeterminate = false;
    std::string status = "not_checked";
    std::string detail;
};

bool isOdeArbitraryConstantName(const std::string& s);
bool parseOdeConditionList(const api_detail::JVal& request, const char* key,
                           std::vector<OdeCondition>* out, std::string* error);
std::string odeCheckOutcomeJson(const std::string& status,
                                const OdeCheckOutcome& outcome);
OdeCheckOutcome checkOdeConditions(const ode::Ex& solution,
                                   const std::vector<OdeCondition>& conditions,
                                   const std::string& x, const std::string& y);
OdeCheckOutcome checkOdeDomainRange(const ode::Ex& solution,
                                    const std::string& x, const std::string& y,
                                    const DomainRange& range);
OdeCheckOutcome checkOdeConstants(const ode::Ex& solution,
                                  const ode::Ex* expected, const std::string& x,
                                  const std::string& y);

struct CancelException {};

struct AstLimits {
    int maxDepth = 64;
    int maxNodes = 4096;
};

struct AstResult {
    std::string json;
    int nodeCount = 0;
    int depth = 0;
    bool truncated = false;
};

/// Retains the cancel token for the duration of a C ABI entry point; the
/// caller's Dart finalizer may fire while native code is still running.
class TokenGuard {
public:
    explicit TokenGuard(infinit_cancel_token_t* token) : token_(token) {
        if (token_) infinit_cancel_token_retain(token_);
    }
    ~TokenGuard() {
        if (token_) infinit_cancel_token_release(token_);
    }
    TokenGuard(const TokenGuard&) = delete;
    TokenGuard& operator=(const TokenGuard&) = delete;

private:
    infinit_cancel_token_t* token_;
};

bool tokenCancelled(const infinit_cancel_token_t* token);
void throwIfCancelled(const infinit_cancel_token_t* token);

// Shared read/validation helpers.
std::string trim(const std::string& s);
std::string lowerCopy(std::string s);
std::string jsonStringOrNull(const std::string& s);
std::string rawFieldJson(const api_detail::JVal& raw, const char* key,
                         const std::string& fallback);
std::string rawString(const api_detail::JVal& raw, const char* key);
std::string nestedString(const api_detail::JVal& raw, const char* key,
                         const char* field);
std::string rawValueString(const api_detail::JVal& raw, const char* key,
                           const char* field);
std::string jsonArrayOrEmpty(const api_detail::JVal& raw, const char* key);
void appendUnique(std::vector<std::string>& out, const std::string& value);
void collectPlainForms(const api_detail::JVal& raw, const char* key,
                       std::vector<std::string>& out);
std::string formsJson(const std::vector<std::string>& forms);
std::string readErrorJson(const std::string& status, const std::string& code,
                          const std::string& message);
std::string validationErrorJson(const std::string& status,
                                const std::string& code,
                                const std::string& message,
                                const std::string& detail = "");
std::string validationLevelJson(bool ok, const std::string& detail);
DomainRange parseDomainRange(const api_detail::JVal& request);
bool parseNumberOrExpr(const api_detail::JVal* value, double* out);
std::string validationResultJson(
    const std::string& status, const std::string& structuralDetail,
    bool structuralOk, const std::string& symbolicDetail, bool symbolicOk,
    bool numericalOk, int finiteSamples, int skippedSamples,
    const std::string& numericalDetail, const std::string& odeLevelJson,
    const std::string& errorCode = "", const std::string& error = "");

AstLimits readAstLimits(const api_detail::JVal& request);
AstResult astJson(const ode::Ex& expr, const AstLimits& limits,
                  const infinit_cancel_token_t* token);

std::string readJson(const std::string& requestJson,
                     const infinit_cancel_token_t* token);
std::string validateJson(const std::string& requestJson,
                         const infinit_cancel_token_t* token);
std::string validateOdeCase(const api_detail::JVal& request,
                            const std::string& input,
                            const std::string& candidate,
                            const std::string& x, std::string y,
                            const infinit_cancel_token_t* token);

} // namespace assistant_detail
