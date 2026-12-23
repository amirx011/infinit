// infinit — shared JSON helpers for the assistant core bridge.
// SPDX-License-Identifier: Apache-2.0

#include "api/assistant_internal.hpp"

#include "foundation/expression/expr.hpp"
#include "foundation/numeric/numeric.hpp"

#include <cctype>
#include <cmath>
#include <string>
#include <vector>

using namespace api_detail;

namespace assistant_detail {

std::string trim(const std::string& s) {
    std::size_t a = 0;
    std::size_t b = s.size();
    while (a < b && std::isspace((unsigned char)s[a])) ++a;
    while (b > a && std::isspace((unsigned char)s[b - 1])) --b;
    return s.substr(a, b - a);
}

std::string lowerCopy(std::string s) {
    for (char& c : s) c = (char)std::tolower((unsigned char)c);
    return s;
}

std::string jsonStringOrNull(const std::string& s) {
    return s.empty() ? "null" : q(s);
}

std::string rawFieldJson(const JVal& raw, const char* key,
                         const std::string& fallback) {
    const JVal* v = raw.get(key);
    return v ? jvalToJson(*v) : fallback;
}

std::string rawString(const JVal& raw, const char* key) {
    const JVal* v = raw.get(key);
    return v && v->kind == JVal::Str ? v->s : "";
}

std::string nestedString(const JVal& raw, const char* key, const char* field) {
    const JVal* v = raw.get(key);
    if (!v || v->kind != JVal::Obj) return "";
    return rawString(*v, field);
}

std::string rawValueString(const JVal& raw, const char* key, const char* field) {
    const JVal* outer = raw.get(key);
    if (!outer) return "";
    if (outer->kind == JVal::Str) return outer->s;
    if (outer->kind == JVal::Obj) return rawString(*outer, field);
    return "";
}

std::string jsonArrayOrEmpty(const JVal& raw, const char* key) {
    const JVal* v = raw.get(key);
    return v && v->kind == JVal::Arr ? jvalToJson(*v) : "[]";
}

void appendUnique(std::vector<std::string>& out, const std::string& value) {
    if (value.empty()) return;
    for (const auto& existing : out)
        if (existing == value) return;
    out.push_back(value);
}

void collectPlainForms(const JVal& raw, const char* key,
                       std::vector<std::string>& out) {
    const JVal* v = raw.get(key);
    if (!v || v->kind != JVal::Arr) return;
    for (const auto& item : v->arr) {
        if (item.kind == JVal::Str) {
            appendUnique(out, item.s);
        } else if (item.kind == JVal::Obj) {
            appendUnique(out, rawValueString(item, "plain", "plain"));
        }
    }
}

std::string formsJson(const std::vector<std::string>& forms) {
    std::string out = "[";
    for (std::size_t i = 0; i < forms.size(); ++i) {
        if (i) out += ",";
        out += q(forms[i]);
    }
    out += "]";
    return out;
}

std::string readErrorJson(const std::string& status, const std::string& code,
                          const std::string& message) {
    std::string out = "{";
    out += "\"version\":1,\"ok\":false,\"status\":" + q(status);
    out += ",\"backend\":\"\",\"input\":\"\",\"parsed_expression\":\"\"";
    out += ",\"ast\":null,\"ast_truncated\":false";
    out += ",\"category\":\"\",\"type_id\":\"\",\"method\":\"\"";
    out += ",\"steps\":[],\"raw_result\":{},\"canonical_result\":null";
    out += ",\"simplified_result\":null,\"equivalent_forms\":[]";
    out += ",\"numerical\":{\"has_numeric\":false,\"value\":null,\"values\":[]}";
    out += ",\"domain\":{\"assumptions\":[],\"warnings\":[]}";
    out += ",\"assumptions\":[],\"warnings\":[],\"checks\":[]";
    out += ",\"verified\":false";
    out += ",\"error_code\":" + q(code) + ",\"error\":" + q(message);
    out += ",\"diagnostics\":[{\"code\":" + q(code) +
           ",\"message\":" + q(message) + "}]}";
    return out;
}

bool parseNumberOrExpr(const JVal* value, double* out) {
    if (!value || !out) return false;
    if (value->kind == JVal::Num) {
        if (!std::isfinite(value->n)) return false;
        *out = value->n;
        return true;
    }
    if (value->kind != JVal::Str) return false;
    const std::string text = trim(value->s);
    if (text.empty()) return false;
    try {
        const ode::Ex expr = ode::parseExpr(text);
        std::vector<std::string> syms;
        ode::collectSymbols(expr, syms);
        if (!syms.empty()) return false;
        ode::PreparedReal prepared(expr);
        if (!prepared.ok()) return false;
        bool finite = false;
        const double v = prepared.eval(&finite);
        if (!finite) return false;
        *out = v;
        return true;
    } catch (...) {
        return false;
    }
}

DomainRange parseDomainRange(const JVal& request) {
    DomainRange range;
    const JVal* domain = request.get("domain");
    if (!domain) return range;
    range.present = true;
    const JVal* lower = nullptr;
    const JVal* upper = nullptr;
    if (domain->kind == JVal::Arr && domain->arr.size() == 2) {
        lower = &domain->arr[0];
        upper = &domain->arr[1];
    } else if (domain->kind == JVal::Obj) {
        lower = domain->get("lower") ? domain->get("lower")
                                     : domain->get("min");
        upper = domain->get("upper") ? domain->get("upper")
                                     : domain->get("max");
    }
    if (!lower || !upper) return range;
    if (!parseNumberOrExpr(lower, &range.lo)) return range;
    if (!parseNumberOrExpr(upper, &range.hi)) return range;
    range.valid = range.lo < range.hi && std::isfinite(range.lo) &&
                  std::isfinite(range.hi);
    return range;
}

std::string validationLevelJson(bool ok, const std::string& detail) {
    return "{\"ok\":" + std::string(ok ? "true" : "false") +
           ",\"detail\":" + q(detail) + "}";
}

std::string validationErrorJson(const std::string& status,
                                const std::string& code,
                                const std::string& message,
                                const std::string& detail) {
    const std::string explanation = detail.empty() ? message : detail;
    std::string out = "{";
    out += "\"version\":1,\"status\":" + q(status) + ",\"ok\":false";
    out += ",\"levels\":{";
    out += "\"structural\":" + validationLevelJson(false, explanation);
    out += ",\"symbolic\":" + validationLevelJson(false, explanation);
    out += ",\"numerical\":{\"ok\":false,\"samples\":0,\"detail\":" +
           q(explanation) + "}";
    out += ",\"ode\":{\"applicable\":false,\"ok\":false,\"detail\":" +
           q(explanation) + "}";
    out += "}";
    out += ",\"diagnostics\":[{\"code\":" + q(code) + ",\"message\":" +
           q(explanation) + "}]";
    out += ",\"error_code\":" + q(code) + ",\"error\":" + q(message) + "}";
    return out;
}

} // namespace assistant_detail
