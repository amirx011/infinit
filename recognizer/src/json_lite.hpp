// A small JSON reader/writer for the recognizer ABI.
//
// The ODE core has its own parser inside api.cpp; the recognizer is a separate
// shared library with a separate dependency set (ONNX Runtime), so it carries
// its own minimal implementation instead of reaching into the core's internals.
#ifndef INFINIT_RECOG_JSON_LITE_HPP
#define INFINIT_RECOG_JSON_LITE_HPP

#include <cmath>
#include <cstddef>
#include <cstdio>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

namespace recog {

struct Json {
    enum Kind { Null, Bool, Number, String, Array, Object } kind = Null;
    bool boolean = false;
    double number = 0.0;
    std::string text;
    std::vector<Json> items;
    std::map<std::string, Json> fields;

    const Json* get(const std::string& key) const {
        auto it = fields.find(key);
        return it == fields.end() ? nullptr : &it->second;
    }
    double num(const std::string& key, double fallback) const {
        const Json* v = get(key);
        return v && v->kind == Number ? v->number : fallback;
    }
    std::string str(const std::string& key, const std::string& fallback = "") const {
        const Json* v = get(key);
        return v && v->kind == String ? v->text : fallback;
    }
};

class JsonReader {
public:
    explicit JsonReader(const std::string& src) : s_(src) {}

    Json parse() {
        Json v = value(0);
        ws();
        if (i_ != s_.size()) throw std::runtime_error("trailing characters after JSON");
        return v;
    }

private:
    const std::string& s_;
    size_t i_ = 0;

    void ws() {
        while (i_ < s_.size() &&
               (s_[i_] == ' ' || s_[i_] == '\t' || s_[i_] == '\n' || s_[i_] == '\r')) {
            ++i_;
        }
    }
    bool eat(char c) {
        ws();
        if (i_ < s_.size() && s_[i_] == c) {
            ++i_;
            return true;
        }
        return false;
    }
    [[noreturn]] void fail(const char* what) const {
        throw std::runtime_error(std::string("invalid JSON: ") + what);
    }

    std::string string() {
        if (!eat('"')) fail("expected a string");
        std::string out;
        while (i_ < s_.size()) {
            char c = s_[i_++];
            if (c == '"') return out;
            if (c != '\\') {
                out += c;
                continue;
            }
            if (i_ >= s_.size()) fail("truncated escape");
            char e = s_[i_++];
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
                    unsigned cp = 0;
                    if (i_ + 4 > s_.size()) fail("truncated \\u escape");
                    for (int k = 0; k < 4; ++k) {
                        char h = s_[i_++];
                        cp <<= 4;
                        if (h >= '0' && h <= '9') cp |= static_cast<unsigned>(h - '0');
                        else if (h >= 'a' && h <= 'f') cp |= static_cast<unsigned>(h - 'a' + 10);
                        else if (h >= 'A' && h <= 'F') cp |= static_cast<unsigned>(h - 'A' + 10);
                        else fail("bad \\u escape");
                    }
                    appendUtf8(out, cp);
                    break;
                }
                default: fail("bad escape");
            }
        }
        fail("unterminated string");
    }

    static void appendUtf8(std::string& out, unsigned cp) {
        if (cp < 0x80) {
            out += static_cast<char>(cp);
        } else if (cp < 0x800) {
            out += static_cast<char>(0xC0 | (cp >> 6));
            out += static_cast<char>(0x80 | (cp & 0x3F));
        } else {
            out += static_cast<char>(0xE0 | (cp >> 12));
            out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (cp & 0x3F));
        }
    }

    Json value(int depth) {
        if (depth > 64) fail("too deeply nested");
        ws();
        if (i_ >= s_.size()) fail("unexpected end");
        Json v;
        char c = s_[i_];
        if (c == '{') {
            ++i_;
            v.kind = Json::Object;
            ws();
            if (eat('}')) return v;
            for (;;) {
                ws();
                std::string key = string();
                if (!eat(':')) fail("expected ':'");
                v.fields[key] = value(depth + 1);
                ws();
                if (eat('}')) return v;
                if (!eat(',')) fail("expected ',' or '}'");
            }
        }
        if (c == '[') {
            ++i_;
            v.kind = Json::Array;
            ws();
            if (eat(']')) return v;
            for (;;) {
                v.items.push_back(value(depth + 1));
                ws();
                if (eat(']')) return v;
                if (!eat(',')) fail("expected ',' or ']'");
            }
        }
        if (c == '"') {
            v.kind = Json::String;
            v.text = string();
            return v;
        }
        if (s_.compare(i_, 4, "true") == 0) {
            i_ += 4;
            v.kind = Json::Bool;
            v.boolean = true;
            return v;
        }
        if (s_.compare(i_, 5, "false") == 0) {
            i_ += 5;
            v.kind = Json::Bool;
            v.boolean = false;
            return v;
        }
        if (s_.compare(i_, 4, "null") == 0) {
            i_ += 4;
            return v;
        }
        // Number.  strtod is locale-sensitive; the C locale is set by the API
        // entry point, and the accepted grammar here is plain JSON.
        const char* begin = s_.c_str() + i_;
        char* end = nullptr;
        double d = std::strtod(begin, &end);
        if (end == begin) fail("expected a value");
        i_ += static_cast<size_t>(end - begin);
        v.kind = Json::Number;
        v.number = d;
        return v;
    }
};

// ---------------------------------------------------------------- writing ---
inline std::string quote(const std::string& in) {
    std::string out = "\"";
    for (unsigned char c : in) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) {
                    char buf[8];
                    std::snprintf(buf, sizeof buf, "\\u%04x", c);
                    out += buf;
                } else {
                    out += static_cast<char>(c);
                }
        }
    }
    return out + "\"";
}

inline std::string number(double v, int digits = 4) {
    if (!std::isfinite(v)) return "0";
    char buf[64];
    std::snprintf(buf, sizeof buf, "%.*f", digits, v);
    std::string s(buf);
    if (s.find('.') != std::string::npos) {
        while (!s.empty() && s.back() == '0') s.pop_back();
        if (!s.empty() && s.back() == '.') s.pop_back();
    }
    if (s == "-0") s = "0";
    return s;
}

}  // namespace recog

#endif  // INFINIT_RECOG_JSON_LITE_HPP
