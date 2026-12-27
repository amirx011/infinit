// infinit — JSON API request handling: declarations shared inside the api domain.
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include "visualization/plotting/graph.hpp"
#include "analysis/calculus/calculus_apps.hpp"
#include "foundation/presentation/latex_conv.hpp"
#include "algebra/linear_algebra/linalg.hpp"
#include "foundation/presentation/localize.hpp"
#include "odecore.h"
#include "foundation/expression/poly.hpp"
#include "foundation/model/solver.hpp"
#include "foundation/presentation/step_hints.hpp"
#include "workbenches/topics.hpp"

#include "calc_kernel/c_api.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iomanip>
#include <limits>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace api_detail {

// ---------------------------------------------------------------- tiny JSON
struct JVal {
    enum Kind { Null, Bool, Num, Str, Arr, Obj } kind = Null;
    bool b = false;
    double n = 0;
    std::string s;
    std::vector<JVal> arr;
    std::map<std::string, JVal> obj;

    const JVal* get(const std::string& key) const {
        auto it = obj.find(key);
        return it == obj.end() ? nullptr : &it->second;
    }
    std::string str(const std::string& key, const std::string& def = "") const {
        const JVal* v = get(key);
        return v && v->kind == Str ? v->s : def;
    }
    bool boolean(const std::string& key, bool def = false) const {
        const JVal* v = get(key);
        return v && v->kind == Bool ? v->b : def;
    }
};

struct DepthGuard {
    int& d;
    explicit DepthGuard(int& depth) : d(depth) {
        if (++d > 64) throw std::runtime_error("JSON too deeply nested");
    }
    ~DepthGuard() { --d; }
};

struct JsonParser {
    const std::string& s;
    size_t i = 0;
    int depth = 0;
    explicit JsonParser(const std::string& src) : s(src) {}

    void ws() { while (i < s.size() && std::isspace((unsigned char)s[i])) ++i; }
    bool eat(char c) { ws(); if (i < s.size() && s[i] == c) { ++i; return true; } return false; }

    std::string string() {
        std::string out;
        if (!eat('"')) throw std::runtime_error("invalid JSON string");
        while (i < s.size()) {
            char c = s[i++];
            if (c == '"') return out;
            if (c == '\\') {
                if (i >= s.size()) break;
                char e = s[i++];
                switch (e) {
                    case '"': out += '"'; break;
                    case '\\': out += '\\'; break;
                    case '/': out += '/'; break;
                    case 'b': out += '\b'; break;
                    case 'f': out += '\f'; break;
                    case 'n': out += '\n'; break;
                    case 'r': out += '\r'; break;
                    case 't': out += '\t'; break;
                    case 'u': {
                        // Exactly four hex digits: a short or non-hex escape is a
                        // malformed request, not a zero-filled code point.
                        if (s.size() - i < 4)
                            throw std::runtime_error("truncated \\u escape in JSON");
                        unsigned code = 0;
                        for (int k = 0; k < 4; ++k) {
                            const char h = s[i++];
                            int digit = 0;
                            if (h >= '0' && h <= '9') digit = h - '0';
                            else if (h >= 'a' && h <= 'f') digit = h - 'a' + 10;
                            else if (h >= 'A' && h <= 'F') digit = h - 'A' + 10;
                            else throw std::runtime_error("invalid \\u escape in JSON");
                            code = (code << 4) | (unsigned)digit;
                        }
                        // encode as UTF-8 (surrogate pairs are passed through as-is;
                        // the UI sends complete code points).
                        if (code < 0x80) out += (char)code;
                        else if (code < 0x800) {
                            out += (char)(0xC0 | (code >> 6));
                            out += (char)(0x80 | (code & 0x3F));
                        } else {
                            out += (char)(0xE0 | (code >> 12));
                            out += (char)(0x80 | ((code >> 6) & 0x3F));
                            out += (char)(0x80 | (code & 0x3F));
                        }
                        break;
                    }
                    default: out += e; break;
                }
            } else {
                out += c;
            }
        }
        throw std::runtime_error("unterminated JSON string");
    }

    JVal value() {
        DepthGuard guard(depth);
        ws();
        if (i >= s.size()) throw std::runtime_error("unexpected end of JSON");
        JVal v;
        char c = s[i];
        if (c == '"') { v.kind = JVal::Str; v.s = string(); return v; }
        if (c == '{') {
            ++i;
            v.kind = JVal::Obj;
            ws();
            if (eat('}')) return v;
            while (true) {
                ws();
                std::string key = string();
                if (!eat(':')) throw std::runtime_error("expected ':' in JSON");
                v.obj[key] = value();
                ws();
                if (eat('}')) return v;
                if (!eat(',')) throw std::runtime_error("expected ',' in JSON");
            }
        }
        if (c == '[') {
            ++i;
            v.kind = JVal::Arr;
            ws();
            if (eat(']')) return v;
            while (true) {
                v.arr.push_back(value());
                ws();
                if (eat(']')) return v;
                if (!eat(',')) throw std::runtime_error("expected ',' in JSON array");
            }
        }
        if (s.compare(i, 4, "true") == 0) { i += 4; v.kind = JVal::Bool; v.b = true; return v; }
        if (s.compare(i, 5, "false") == 0) { i += 5; v.kind = JVal::Bool; v.b = false; return v; }
        if (s.compare(i, 4, "null") == 0) { i += 4; return v; }
        size_t start = i;
        if (s[i] == '-' || s[i] == '+') ++i;
        while (i < s.size() && (std::isdigit((unsigned char)s[i]) || s[i] == '.' || s[i] == 'e' || s[i] == 'E' || s[i] == '+' || s[i] == '-')) ++i;
        if (i == start) throw std::runtime_error("invalid JSON value");
        const std::string token = s.substr(start, i - start);
        // strtod accepts a valid prefix, so "1--2" and "---" must be rejected
        // by requiring the whole token to be consumed.
        char* end = nullptr;
        const double parsed = std::strtod(token.c_str(), &end);
        if (end == token.c_str() || (end && *end != '\0'))
            throw std::runtime_error("invalid JSON number");
        if (!std::isfinite(parsed))
            throw std::runtime_error("invalid or non-finite JSON number");
        v.kind = JVal::Num;
        v.n = parsed;
        return v;
    }
};

bool isJsonObjectText(const std::string& text);

std::string esc(const std::string& s);

std::string q(const std::string& s);

std::string jvalToJson(const JVal& v);

std::string sanitizeUtf8(const std::string& in);

std::string numJson(double v);

std::string numArrayJson(const std::vector<double>& v);

std::string intervalArrayJson(const std::vector<ode::Interval>& v);

std::map<std::string, double> constantsFrom(const JVal& req);

double numberArg(const JVal& req, const char* key, double fallback);

int intArg(const JVal& req, const char* key, int fallback, int lo, int hi);

std::string graphError(const std::string& mode, const std::string& error);

std::string graphResultJson(const JVal& req, const std::string& mode);

std::string exJson(const ode::Ex& e);

std::string exArrayJson(const std::vector<ode::Ex>& v);

std::string strArrayJson(const std::vector<std::string>& v);

std::string mathArrayLatexJson(const std::vector<std::string>& v);

std::string resultJson(const ode::Result& r);

bool sameIgnoringWhitespace(std::string a, std::string b);

std::string trimCopy(const std::string& s);

ode::Result handleRaw(const JVal& req);

void polish(ode::Result& r);

ode::Result handle(const JVal& req);

std::string errorJson(const std::string& code, const std::string& detail = "");

} // namespace api_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif
