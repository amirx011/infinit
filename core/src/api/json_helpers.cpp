// infinit — JSON API request handling: json_helpers implementation.
// SPDX-License-Identifier: Apache-2.0

#include "api/internal.hpp"

using namespace api_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace api_detail {

bool isJsonObjectText(const std::string& text) {
    if (text.size() < 2 || text.front() != '{' || text.back() != '}') return false;
    try {
        JsonParser p(text);
        const JVal v = p.value();
        p.ws();
        return p.i == text.size() && v.kind == JVal::Obj;
    } catch (...) {
        return false;
    }
}

std::string esc(const std::string& s) {
    std::string o;
    o.reserve(s.size() + 8);
    for (unsigned char c : s) {
        switch (c) {
            case '"': o += "\\\""; break;
            case '\\': o += "\\\\"; break;
            case '\b': o += "\\b"; break;
            case '\f': o += "\\f"; break;
            case '\n': o += "\\n"; break;
            case '\r': o += "\\r"; break;
            case '\t': o += "\\t"; break;
            default:
                if (c < 0x20) {
                    char buf[8];
                    std::snprintf(buf, sizeof buf, "\\u%04x", c);
                    o += buf;
                } else {
                    o += (char)c;
                }
        }
    }
    return o;
}

std::string q(const std::string& s) { return "\"" + esc(s) + "\""; }

std::string jvalToJson(const JVal& v) {
    switch (v.kind) {
    case JVal::Null: return "null";
    case JVal::Bool: return v.b ? "true" : "false";
    case JVal::Num: {
        if (!std::isfinite(v.n)) return "null";
        std::ostringstream out;
        out << std::setprecision(17) << v.n;
        return out.str();
    }
    case JVal::Str: return q(v.s);
    case JVal::Arr: {
        std::string out = "[";
        for (size_t i = 0; i < v.arr.size(); ++i) {
            if (i) out += ",";
            out += jvalToJson(v.arr[i]);
        }
        out += "]";
        return out;
    }
    case JVal::Obj: {
        std::string out = "{";
        bool first = true;
        for (const auto& [key, value] : v.obj) {
            if (!first) out += ",";
            first = false;
            out += q(key) + ":" + jvalToJson(value);
        }
        out += "}";
        return out;
    }
    }
    return "null";
}

// The C ABI promises a valid UTF-8 document.  Parsing is byte-oriented, so a
// malformed sequence in the request can be echoed back (the interpreted input,
// for example); replacing each invalid byte with U+FFFD keeps the response
// decodable instead of handing the client bytes jsonDecode rejects.
std::string sanitizeUtf8(const std::string& in) {
    std::string out;
    out.reserve(in.size());
    static const unsigned int minFor[5] = {0, 0, 0x80, 0x800, 0x10000};
    size_t i = 0;
    while (i < in.size()) {
        const unsigned char c = static_cast<unsigned char>(in[i]);
        if (c < 0x80) {
            out += static_cast<char>(c);
            ++i;
            continue;
        }
        int len = 0;
        unsigned int cp = 0;
        if ((c & 0xE0) == 0xC0) { len = 2; cp = c & 0x1F; }
        else if ((c & 0xF0) == 0xE0) { len = 3; cp = c & 0x0F; }
        else if ((c & 0xF8) == 0xF0) { len = 4; cp = c & 0x07; }
        bool valid = len != 0 && i + static_cast<size_t>(len) <= in.size();
        if (valid) {
            for (int k = 1; k < len; ++k) {
                const unsigned char cc = static_cast<unsigned char>(in[i + k]);
                if ((cc & 0xC0) != 0x80) { valid = false; break; }
                cp = (cp << 6) | (cc & 0x3F);
            }
        }
        if (valid && (cp < minFor[len] || cp > 0x10FFFF ||
                      (cp >= 0xD800 && cp <= 0xDFFF)))
            valid = false;
        if (valid) {
            out.append(in, i, static_cast<size_t>(len));
            i += static_cast<size_t>(len);
        } else {
            out += "\xEF\xBF\xBD";
            ++i;
        }
    }
    return out;
}

std::string numJson(double v) {
    if (!std::isfinite(v)) return "null";
    std::ostringstream o;
    o << std::setprecision(10) << v;
    return o.str();
}

std::string numArrayJson(const std::vector<double>& v) {
    std::string out = "[";
    for (size_t i = 0; i < v.size(); ++i) {
        if (i) out += ",";
        out += numJson(v[i]);
    }
    out += "]";
    return out;
}

std::string intervalArrayJson(const std::vector<ode::Interval>& v) {
    std::string out = "[";
    for (size_t i = 0; i < v.size(); ++i) {
        if (i) out += ",";
        const auto& in = v[i];
        out += "{\"lo\":";
        out += in.loInfinite ? "null" : numJson(in.lo);
        out += ",\"hi\":";
        out += in.hiInfinite ? "null" : numJson(in.hi);
        out += ",\"lo_inf\":";
        out += in.loInfinite ? "true" : "false";
        out += ",\"hi_inf\":";
        out += in.hiInfinite ? "true" : "false";
        out += ",\"lo_open\":";
        out += in.loOpen ? "true" : "false";
        out += ",\"hi_open\":";
        out += in.hiOpen ? "true" : "false";
        out += "}";
    }
    out += "]";
    return out;
}

std::map<std::string, double> constantsFrom(const JVal& req) {
    std::map<std::string, double> out;
    if (const JVal* c = req.get("constants")) {
        if (c->kind == JVal::Obj) {
            for (const auto& kv : c->obj) {
                if (kv.second.kind == JVal::Num && std::isfinite(kv.second.n)) {
                    out[kv.first] = kv.second.n;
                }
            }
        }
    }
    return out;
}

double numberArg(const JVal& req, const char* key, double fallback) {
    if (const JVal* v = req.get(key)) {
        if (v->kind == JVal::Num) return v->n;
    }
    return fallback;
}

// JSON numbers are doubles and may be NaN, infinite or far outside int range;
// a raw (int) cast on those is undefined behaviour (UBSan flags it).
int intArg(const JVal& req, const char* key, int fallback, int lo, int hi) {
    if (const JVal* v = req.get(key)) {
        if (v->kind == JVal::Num && std::isfinite(v->n)) {
            const double clamped = std::clamp(
                v->n, static_cast<double>(lo), static_cast<double>(hi));
            return static_cast<int>(clamped);
        }
    }
    return fallback;
}

} // namespace api_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif
