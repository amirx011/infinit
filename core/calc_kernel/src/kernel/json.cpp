// Infinit Lab — minimal JSON reader/writer for the kernel boundary.
// SPDX-License-Identifier: Apache-2.0
#include "kernel/json.hpp"

#include <cctype>
#include <cstdlib>

namespace calc_kernel::detail {
namespace {

struct Reader {
    const std::string& s;
    size_t i = 0;
    std::string err;
    int depth = 0;
    static constexpr int kMaxDepth = 128;

    explicit Reader(const std::string& text) : s(text) {}

    void ws() {
        while (i < s.size() && std::isspace(static_cast<unsigned char>(s[i]))) ++i;
    }
    bool fail(const std::string& why) {
        if (err.empty()) err = why + " at byte " + std::to_string(i);
        return false;
    }
    bool parse(Json* out) {
        // A hostile or corrupted request must not recurse until the native
        // stack overflows; nesting deeper than this is malformed for the ABI.
        if (depth >= kMaxDepth) return fail("JSON nesting too deep");
        struct Guard {
            int& d;
            explicit Guard(int& x) : d(x) { ++d; }
            ~Guard() { --d; }
        } guard{depth};
        ws();
        if (i >= s.size()) return fail("empty JSON");
        const char c = s[i];
        if (c == '{') return object(out);
        if (c == '[') return array(out);
        if (c == '"') {
            out->kind = Json::Kind::String;
            return string(&out->text);
        }
        if (c == 't' || c == 'f') {
            out->kind = Json::Kind::Bool;
            if (s.compare(i, 4, "true") == 0) { out->boolean = true; i += 4; return true; }
            if (s.compare(i, 5, "false") == 0) { out->boolean = false; i += 5; return true; }
            return fail("bad literal");
        }
        if (c == 'n') {
            if (s.compare(i, 4, "null") != 0) return fail("bad literal");
            out->kind = Json::Kind::Null;
            i += 4;
            return true;
        }
        return number(out);
    }
    bool hex4(unsigned* out) {
        if (i + 4 > s.size()) return fail("short unicode escape");
        unsigned code = 0;
        for (int k = 0; k < 4; ++k) {
            const char h = s[i++];
            code <<= 4;
            if (h >= '0' && h <= '9') code |= unsigned(h - '0');
            else if (h >= 'a' && h <= 'f') code |= unsigned(h - 'a' + 10);
            else if (h >= 'A' && h <= 'F') code |= unsigned(h - 'A' + 10);
            else return fail("bad unicode escape");
        }
        *out = code;
        return true;
    }
    static void appendUtf8(std::string* out, unsigned code) {
        if (code < 0x80) out->push_back(char(code));
        else if (code < 0x800) {
            out->push_back(char(0xC0 | (code >> 6)));
            out->push_back(char(0x80 | (code & 0x3F)));
        } else if (code < 0x10000) {
            out->push_back(char(0xE0 | (code >> 12)));
            out->push_back(char(0x80 | ((code >> 6) & 0x3F)));
            out->push_back(char(0x80 | (code & 0x3F)));
        } else {
            out->push_back(char(0xF0 | (code >> 18)));
            out->push_back(char(0x80 | ((code >> 12) & 0x3F)));
            out->push_back(char(0x80 | ((code >> 6) & 0x3F)));
            out->push_back(char(0x80 | (code & 0x3F)));
        }
    }
    bool string(std::string* out) {
        if (i >= s.size() || s[i] != '"') return fail("expected string");
        ++i;
        out->clear();
        while (i < s.size()) {
            unsigned char c = static_cast<unsigned char>(s[i++]);
            if (c == '"') return true;
            if (c == '\\') {
                if (i >= s.size()) return fail("unterminated escape");
                const char e = s[i++];
                switch (e) {
                    case '"': out->push_back('"'); break;
                    case '\\': out->push_back('\\'); break;
                    case '/': out->push_back('/'); break;
                    case 'b': out->push_back('\b'); break;
                    case 'f': out->push_back('\f'); break;
                    case 'n': out->push_back('\n'); break;
                    case 'r': out->push_back('\r'); break;
                    case 't': out->push_back('\t'); break;
                    case 'u': {
                        unsigned code = 0;
                        if (!hex4(&code)) return false;
                        if (code >= 0xD800 && code <= 0xDBFF) {
                            if (i + 2 > s.size() || s[i] != '\\' ||
                                s[i + 1] != 'u')
                                return fail("unpaired unicode surrogate");
                            i += 2;
                            unsigned low = 0;
                            if (!hex4(&low)) return false;
                            if (low < 0xDC00 || low > 0xDFFF)
                                return fail("unpaired unicode surrogate");
                            code = 0x10000 + ((code - 0xD800) << 10) +
                                   (low - 0xDC00);
                        } else if (code >= 0xDC00 && code <= 0xDFFF) {
                            return fail("unpaired unicode surrogate");
                        }
                        appendUtf8(out, code);
                        break;
                    }
                    default: return fail("bad escape");
                }
            } else {
                out->push_back(char(c));
            }
        }
        return fail("unterminated string");
    }
    bool number(Json* out) {
        const size_t start = i;
        if (i < s.size() && s[i] == '-') ++i;
        if (i >= s.size()) return fail("expected value");
        if (s[i] == '0') {
            ++i;
            if (i < s.size() &&
                std::isdigit(static_cast<unsigned char>(s[i])))
                return fail("bad number");
        } else if (s[i] >= '1' && s[i] <= '9') {
            while (i < s.size() &&
                   std::isdigit(static_cast<unsigned char>(s[i])))
                ++i;
        } else {
            return fail("expected value");
        }
        if (i < s.size() && s[i] == '.') {
            ++i;
            if (i >= s.size() ||
                !std::isdigit(static_cast<unsigned char>(s[i])))
                return fail("bad number");
            while (i < s.size() &&
                   std::isdigit(static_cast<unsigned char>(s[i])))
                ++i;
        }
        if (i < s.size() && (s[i] == 'e' || s[i] == 'E')) {
            ++i;
            if (i < s.size() && (s[i] == '+' || s[i] == '-')) ++i;
            if (i >= s.size() ||
                !std::isdigit(static_cast<unsigned char>(s[i])))
                return fail("bad number");
            while (i < s.size() &&
                   std::isdigit(static_cast<unsigned char>(s[i])))
                ++i;
        }
        out->kind = Json::Kind::Number;
        out->text = s.substr(start, i - start);
        return true;
    }
    bool array(Json* out) {
        out->kind = Json::Kind::Array;
        ++i; // [
        ws();
        if (i < s.size() && s[i] == ']') { ++i; return true; }
        for (;;) {
            Json v;
            if (!parse(&v)) return false;
            out->array.push_back(std::move(v));
            ws();
            if (i < s.size() && s[i] == ',') { ++i; continue; }
            if (i < s.size() && s[i] == ']') { ++i; return true; }
            return fail("expected , or ]");
        }
    }
    bool object(Json* out) {
        out->kind = Json::Kind::Object;
        ++i; // {
        ws();
        if (i < s.size() && s[i] == '}') { ++i; return true; }
        for (;;) {
            ws();
            std::string key;
            if (!string(&key)) return false;
            ws();
            if (i >= s.size() || s[i] != ':') return fail("expected :");
            ++i;
            Json v;
            if (!parse(&v)) return false;
            out->object[std::move(key)] = std::move(v);
            ws();
            if (i < s.size() && s[i] == ',') { ++i; continue; }
            if (i < s.size() && s[i] == '}') { ++i; return true; }
            return fail("expected , or }");
        }
    }
};

} // namespace

bool Json::flag(const std::string& key, bool fallback) const {
    const Json* v = get(key);
    if (!v || v->kind != Kind::Bool) return fallback;
    return v->boolean;
}

bool parseJson(const std::string& text, Json* out, std::string* error) {
    Reader r(text);
    if (!r.parse(out)) {
        if (error) *error = r.err;
        return false;
    }
    r.ws();
    if (r.i != text.size()) {
        if (error) *error = "trailing data at byte " + std::to_string(r.i);
        return false;
    }
    return true;
}

std::string stringifyJson(const Json& value) {
    switch (value.kind) {
        case Json::Kind::Null: return "null";
        case Json::Kind::Bool: return value.boolean ? "true" : "false";
        case Json::Kind::Number: return value.text;
        case Json::Kind::String: return quoteJson(value.text);
        case Json::Kind::Array: {
            std::string out = "[";
            for (size_t i = 0; i < value.array.size(); ++i) {
                if (i) out += ",";
                out += stringifyJson(value.array[i]);
            }
            return out + "]";
        }
        case Json::Kind::Object: {
            std::string out = "{";
            bool first = true;
            for (const auto& kv : value.object) {
                if (!first) out += ",";
                first = false;
                out += quoteJson(kv.first) + ":" + stringifyJson(kv.second);
            }
            return out + "}";
        }
    }
    return "null";
}

std::string quoteJson(const std::string& text) {
    std::string out = "\"";
    for (unsigned char c : text) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) {
                    static const char* hex = "0123456789abcdef";
                    out += "\\u00";
                    out.push_back(hex[c >> 4]);
                    out.push_back(hex[c & 15]);
                } else {
                    out.push_back(char(c));
                }
        }
    }
    out += "\"";
    return out;
}

} // namespace calc_kernel::detail
