// Infinit Lab — minimal JSON reader/writer for the kernel boundary.
// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <map>
#include <string>
#include <vector>

namespace calc_kernel::detail {

struct Json {
    enum class Kind { Null, Bool, Number, String, Array, Object } kind{Kind::Null};
    bool boolean{false};
    std::string text; // number literal or decoded string
    std::vector<Json> array;
    std::map<std::string, Json> object;

    bool isNull() const { return kind == Kind::Null; }
    bool isString() const { return kind == Kind::String; }
    bool isArray() const { return kind == Kind::Array; }
    bool isObject() const { return kind == Kind::Object; }
    const Json* get(const std::string& key) const {
        auto it = object.find(key);
        return it == object.end() ? nullptr : &it->second;
    }
    std::string str(const std::string& key, const std::string& fallback = {}) const {
        const Json* v = get(key);
        return v && v->isString() ? v->text : fallback;
    }
    bool flag(const std::string& key, bool fallback = false) const;
};

bool parseJson(const std::string& text, Json* out, std::string* error = nullptr);
std::string quoteJson(const std::string& text);
std::string stringifyJson(const Json& value);

} // namespace calc_kernel::detail
