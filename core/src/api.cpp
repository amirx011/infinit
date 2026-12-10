// Infinit Lab — JSON API on top of the native solver.
// SPDX-License-Identifier: Apache-2.0
#include "graph.hpp"
#include "calculus_apps.hpp"
#include "latex_conv.hpp"
#include "linalg.hpp"
#include "localize.hpp"
#include "odecore.h"
#include "poly.hpp"
#include "solver.hpp"
#include "step_hints.hpp"
#include "topics.hpp"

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

namespace {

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
        v.kind = JVal::Num;
        v.n = parsed;
        return v;
    }
};

// Spliced *Params strings are inserted verbatim, so they must be complete
// JSON objects.  Anything else is dropped instead of corrupting the response.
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

std::string graphError(const std::string& mode, const std::string& error) {
    return "{\"ok\":false,\"mode\":" + q(mode) + ",\"error\":" + q(error) + "}";
}

std::string graphResultJson(const JVal& req, const std::string& mode) {
    if (mode == "sample") {
        const auto sample = ode::sampleFunction(
            req.str("input"), req.str("x", "x"), numberArg(req, "xmin", -10.0),
            numberArg(req, "xmax", 10.0), intArg(req, "samples", 600, 2, 20000),
            constantsFrom(req));
        if (!sample.ok) return graphError(mode, sample.error);
        return "{\"ok\":true,\"mode\":\"sample\",\"xs\":" + numArrayJson(sample.xs) +
               ",\"ys\":" + numArrayJson(sample.ys) + "}";
    }
    if (mode == "domain") {
        const auto report = ode::analyseDomain(
            req.str("input"), req.str("x", "x"), numberArg(req, "xmin", -10.0),
            numberArg(req, "xmax", 10.0), intArg(req, "samples", 2401, 2, 20000));
        if (!report.ok) return graphError(mode, report.error);
        std::ostringstream o;
        o << "{\"ok\":true,\"mode\":\"domain\",\"kind\":" << q(report.kind)
          << ",\"domain\":" << intervalArrayJson(report.domain)
          << ",\"range\":" << intervalArrayJson(report.range)
          << ",\"holes\":" << numArrayJson(report.holes)
          << ",\"asymptotes\":" << numArrayJson(report.asymptotes)
          << ",\"range_holes\":" << numArrayJson(report.rangeHoles)
          << ",\"range_unbounded_below\":"
          << (report.rangeUnboundedBelow ? "true" : "false")
          << ",\"range_unbounded_above\":"
          << (report.rangeUnboundedAbove ? "true" : "false")
          << ",\"split_at_zero\":" << (report.splitAtZero ? "true" : "false")
          << ",\"xs\":" << numArrayJson(report.xs)
          << ",\"ys\":" << numArrayJson(report.ys) << "}";
        return o.str();
    }
    if (mode == "field") {
        std::vector<std::pair<double, double>> ics;
        if (const JVal* arr = req.get("ics")) {
            if (arr->kind == JVal::Arr) {
                for (const auto& v : arr->arr) {
                    if (v.kind == JVal::Arr && v.arr.size() >= 2 &&
                        v.arr[0].kind == JVal::Num && v.arr[1].kind == JVal::Num) {
                        ics.emplace_back(v.arr[0].n, v.arr[1].n);
                    }
                }
            }
        }
        const auto field = ode::analyseField(
            req.str("input"), req.str("x", "x"), req.str("y", "y"),
            numberArg(req, "xmin", -6.0), numberArg(req, "xmax", 6.0),
            numberArg(req, "ymin", -6.0), numberArg(req, "ymax", 6.0),
            intArg(req, "cols", 21, 1, 200), intArg(req, "rows", 21, 1, 200),
            intArg(req, "curves", 6, 0, 50), ics);
        if (!field.ok) return graphError(mode, field.error);
        std::ostringstream o;
        o << "{\"ok\":true,\"mode\":\"field\",\"rhs\":" << q(field.rhs)
          << ",\"rhs_latex\":" << q(ode::toLatexText(field.rhs))
          << ",\"xmin\":" << numJson(field.xmin) << ",\"xmax\":" << numJson(field.xmax)
          << ",\"ymin\":" << numJson(field.ymin) << ",\"ymax\":" << numJson(field.ymax)
          << ",\"cols\":" << field.cols << ",\"rows\":" << field.rows << ",\"slopes\":[";
        for (int r = 0; r < field.rows; ++r) {
            if (r) o << ",";
            o << "[";
            for (int c = 0; c < field.cols; ++c) {
                if (c) o << ",";
                o << numJson(field.slopes[(size_t)r * field.cols + c]);
            }
            o << "]";
        }
        o << "],\"curves\":[";
        for (size_t i = 0; i < field.curves.size(); ++i) {
            if (i) o << ",";
            const auto& curve = field.curves[i];
            o << "{\"ic_x\":" << numJson(curve.icX) << ",\"ic_y\":" << numJson(curve.icY)
              << ",\"xs\":" << numArrayJson(curve.xs)
              << ",\"ys\":" << numArrayJson(curve.ys) << "}";
        }
        o << "]}";
        return o.str();
    }
    if (mode == "ode_trajectory") {
        std::vector<ode::TrajectorySeed> seeds;
        if (const JVal* arr = req.get("ics")) {
            if (arr->kind == JVal::Arr) {
                for (const auto& v : arr->arr) {
                    if (v.kind == JVal::Arr && v.arr.size() >= 3 &&
                        v.arr[0].kind == JVal::Num && v.arr[1].kind == JVal::Num &&
                        v.arr[2].kind == JVal::Num) {
                        seeds.push_back({v.arr[0].n, v.arr[1].n, v.arr[2].n});
                    }
                }
            }
        }
        const auto traj = ode::analyseTrajectory(
            req.str("input"), req.str("x", "x"), req.str("y", "y"),
            numberArg(req, "xmin", -6.0), numberArg(req, "xmax", 6.0),
            intArg(req, "curves", 6, 0, 50), seeds);
        if (!traj.ok) return graphError(mode, traj.error);
        std::ostringstream o;
        o << "{\"ok\":true,\"mode\":\"ode_trajectory\",\"rhs\":" << q(traj.rhs)
          << ",\"rhs_latex\":" << q(ode::toLatexText(traj.rhs))
          << ",\"order\":" << traj.order
          << ",\"xmin\":" << numJson(traj.xmin) << ",\"xmax\":" << numJson(traj.xmax)
          << ",\"curves\":[";
        for (size_t i = 0; i < traj.curves.size(); ++i) {
            if (i) o << ",";
            const auto& curve = traj.curves[i];
            o << "{\"x0\":" << numJson(curve.icX) << ",\"y0\":" << numJson(curve.icY)
              << ",\"xs\":" << numArrayJson(curve.xs)
              << ",\"ys\":" << numArrayJson(curve.ys) << "}";
        }
        o << "]}";
        return o.str();
    }
    if (mode == "surface") {
        const auto surf = ode::sampleSurface(
            req.str("input"), req.str("x", "x"), req.str("y", "y"),
            numberArg(req, "xmin", -4.0), numberArg(req, "xmax", 4.0),
            numberArg(req, "ymin", -4.0), numberArg(req, "ymax", 4.0),
            intArg(req, "nx", 48, 1, 200), intArg(req, "ny", 48, 1, 200));
        if (!surf.ok) return graphError(mode, surf.error);
        std::ostringstream o;
        o << "{\"ok\":true,\"mode\":\"surface\",\"xmin\":" << numJson(surf.xmin)
          << ",\"xmax\":" << numJson(surf.xmax) << ",\"ymin\":" << numJson(surf.ymin)
          << ",\"ymax\":" << numJson(surf.ymax) << ",\"nx\":" << surf.nx
          << ",\"ny\":" << surf.ny << ",\"zs\":[";
        for (int r = 0; r < surf.ny; ++r) {
            if (r) o << ",";
            o << "[";
            for (int c = 0; c < surf.nx; ++c) {
                if (c) o << ",";
                o << numJson(surf.zs[(size_t)r * surf.nx + c]);
            }
            o << "]";
        }
        o << "]}";
        return o.str();
    }
    if (mode == "implicit_3d") {
        const auto mesh = ode::buildImplicit3DMesh(
            req.str("input"), req.str("x", "x"), req.str("y", "y"), req.str("z", "z"),
            numberArg(req, "xmin", -4.0), numberArg(req, "xmax", 4.0),
            numberArg(req, "ymin", -4.0), numberArg(req, "ymax", 4.0),
            numberArg(req, "zmin", -4.0), numberArg(req, "zmax", 4.0),
            intArg(req, "n", 32, 1, 200), intArg(req, "max_triangles", 16000, 1, 200000));
        if (!mesh.ok) return graphError(mode, mesh.error);
        std::ostringstream o;
        o << "{\"ok\":true,\"mode\":\"implicit_3d\""
          << ",\"xmin\":" << numJson(mesh.xmin) << ",\"xmax\":" << numJson(mesh.xmax)
          << ",\"ymin\":" << numJson(mesh.ymin) << ",\"ymax\":" << numJson(mesh.ymax)
          << ",\"zmin\":" << numJson(mesh.zmin) << ",\"zmax\":" << numJson(mesh.zmax)
          << ",\"nx\":" << mesh.nx << ",\"ny\":" << mesh.ny << ",\"nz\":" << mesh.nz
          << ",\"capped\":" << (mesh.capped ? "true" : "false")
          << ",\"vertices\":" << numArrayJson(mesh.vertices)
          << ",\"normals\":" << numArrayJson(mesh.normals)
          << ",\"indices\":[";
        for (size_t i = 0; i < mesh.indices.size(); ++i) {
            if (i) o << ",";
            o << mesh.indices[i];
        }
        o << "],\"vertex_count\":" << (mesh.vertices.size() / 3)
          << ",\"triangle_count\":" << (mesh.indices.size() / 3) << "}";
        return o.str();
    }
    if (mode == "curve_3d") {
        const auto curve = ode::buildCurve3D(
            req.str("input"), req.str("y_expr"), req.str("z_expr"),
            req.str("var", "t"), numberArg(req, "t0", 0.0),
            numberArg(req, "t1", 2.0 * 3.14159265358979323846),
            intArg(req, "samples", 240, 2, 20000));
        if (!curve.ok) return graphError(mode, curve.error);
        std::ostringstream o;
        o << "{\"ok\":true,\"mode\":\"curve_3d\""
          << ",\"xmin\":" << numJson(curve.xmin) << ",\"xmax\":" << numJson(curve.xmax)
          << ",\"ymin\":" << numJson(curve.ymin) << ",\"ymax\":" << numJson(curve.ymax)
          << ",\"zmin\":" << numJson(curve.zmin) << ",\"zmax\":" << numJson(curve.zmax)
          << ",\"curves\":[";
        for (size_t i = 0; i < curve.curves.size(); ++i) {
            if (i) o << ",";
            const auto& series = curve.curves[i];
            o << "{\"role\":" << q(series.role)
              << ",\"numeric_only\":" << (series.numericOnly ? "true" : "false")
              << ",\"ts\":" << numArrayJson(series.ts)
              << ",\"xs\":" << numArrayJson(series.xs)
              << ",\"ys\":" << numArrayJson(series.ys)
              << ",\"zs\":" << numArrayJson(series.zs) << "}";
        }
        const size_t points = curve.curves.empty() ? 0 : curve.curves[0].xs.size();
        o << "],\"point_count\":" << points << "}";
        return o.str();
    }
    if (mode == "param_surface_3d") {
        const auto mesh = ode::buildParamSurface3D(
            req.str("input"), req.str("y_expr"), req.str("z_expr"),
            req.str("u", "u"), req.str("v", "v"),
            numberArg(req, "u0", 0.0),
            numberArg(req, "u1", 2.0 * 3.14159265358979323846),
            numberArg(req, "v0", 0.0),
            numberArg(req, "v1", 2.0 * 3.14159265358979323846),
            intArg(req, "nu", 32, 1, 200), intArg(req, "nv", 32, 1, 200),
            req.boolean("curvature", false));
        if (!mesh.ok) return graphError(mode, mesh.error);
        std::ostringstream o;
        o << "{\"ok\":true,\"mode\":\"param_surface_3d\""
          << ",\"xmin\":" << numJson(mesh.xmin) << ",\"xmax\":" << numJson(mesh.xmax)
          << ",\"ymin\":" << numJson(mesh.ymin) << ",\"ymax\":" << numJson(mesh.ymax)
          << ",\"zmin\":" << numJson(mesh.zmin) << ",\"zmax\":" << numJson(mesh.zmax)
          << ",\"nu\":" << mesh.nu << ",\"nv\":" << mesh.nv
          << ",\"u_closed\":" << (mesh.uClosed ? "true" : "false")
          << ",\"v_closed\":" << (mesh.vClosed ? "true" : "false")
          << ",\"vertices\":" << numArrayJson(mesh.vertices)
          << ",\"normals\":" << numArrayJson(mesh.normals)
          << ",\"indices\":[";
        for (size_t i = 0; i < mesh.indices.size(); ++i) {
            if (i) o << ",";
            o << mesh.indices[i];
        }
        o << "],\"vertex_count\":" << (mesh.vertices.size() / 3)
          << ",\"triangle_count\":" << (mesh.indices.size() / 3);
        if (mesh.curvatureNumeric) {
            o << ",\"curvature_numeric\":true"
              << ",\"gaussian_curvature\":"
              << numArrayJson(mesh.gaussianCurvature)
              << ",\"mean_curvature\":"
              << numArrayJson(mesh.meanCurvature);
        }
        o << "}";
        return o.str();
    }
    if (mode == "geom_scene_2d") {
        std::map<std::string, std::string> values;
        static const char* const kSceneKeys[] = {
            "scene", "form", "x", "y", "z", "r", "var", "at", "t0", "t1",
            "samples", "p", "q", "f", "g", "a", "b", "c", "d",
            "xmin", "xmax", "ymin", "ymax", "grid",
            "field_f", "field_p", "field_q",
            "a1", "b1", "c1", "a2", "b2", "c2", "x0", "y0",
            "x1", "y1", "x2", "y2", "x3", "y3",
            "x4", "y4", "x5", "y5", "x6", "y6", "x7", "y7",
            "x8", "y8", "x9", "y9", "x10", "y10", "x11", "y11",
            "x12", "y12", "n", "px", "py", "m",
            "h1", "k1", "r1", "h2", "k2", "r2", "h3", "k3", "r3"};
        for (const char* key : kSceneKeys) {
            const JVal* v = req.get(key);
            if (!v) continue;
            if (v->kind == JVal::Str) {
                values[key] = v->s;
            } else if (v->kind == JVal::Num) {
                std::ostringstream num;
                num << v->n;
                values[key] = num.str();
            }
        }
        const auto scene = ode::buildGeomScene2D(values);
        if (!scene.ok) return graphError(mode, scene.error);
        std::ostringstream o;
        o << "{\"ok\":true,\"mode\":\"geom_scene_2d\""
          << ",\"xmin\":" << numJson(scene.xmin)
          << ",\"xmax\":" << numJson(scene.xmax)
          << ",\"ymin\":" << numJson(scene.ymin)
          << ",\"ymax\":" << numJson(scene.ymax)
          << ",\"prims\":[";
        for (size_t i = 0; i < scene.prims.size(); ++i) {
            if (i) o << ",";
            const auto& p = scene.prims[i];
            const char* kind = p.kind == ode::GeomPrim2D::Kind::Line
                                   ? "line"
                                   : (p.kind == ode::GeomPrim2D::Kind::Segment
                                          ? "segment"
                                          : (p.kind ==
                                                     ode::GeomPrim2D::Kind::Circle
                                                 ? "circle"
                                                 : "point"));
            o << "{\"kind\":\"" << kind << "\",\"role\":" << q(p.role)
              << ",\"dashed\":" << (p.dashed ? "true" : "false");
            if (p.kind == ode::GeomPrim2D::Kind::Line) {
                o << ",\"a\":" << numJson(p.a) << ",\"b\":" << numJson(p.b)
                  << ",\"c\":" << numJson(p.c);
            } else if (p.kind == ode::GeomPrim2D::Kind::Segment) {
                o << ",\"x\":" << numJson(p.x) << ",\"y\":" << numJson(p.y)
                  << ",\"x2\":" << numJson(p.x2) << ",\"y2\":" << numJson(p.y2);
            } else if (p.kind == ode::GeomPrim2D::Kind::Circle) {
                o << ",\"x\":" << numJson(p.x) << ",\"y\":" << numJson(p.y)
                  << ",\"r\":" << numJson(p.r);
            } else {
                o << ",\"x\":" << numJson(p.x) << ",\"y\":" << numJson(p.y);
            }
            o << "}";
        }
        o << "]}";
        return o.str();
    }
    return graphError(mode, "Unknown graph mode");
}


std::string exJson(const ode::Ex& e) {
    if (!e) return "null";
    return "{\"plain\":" + q(ode::toPlain(e)) + ",\"pretty\":" + q(ode::toPretty(e)) +
           ",\"latex\":" + q(ode::toLatex(e)) + "}";
}

std::string exArrayJson(const std::vector<ode::Ex>& v) {
    std::string out = "[";
    for (size_t i = 0; i < v.size(); ++i) {
        if (i) out += ",";
        out += exJson(v[i]);
    }
    out += "]";
    return out;
}

std::string strArrayJson(const std::vector<std::string>& v) {
    std::string out = "[";
    for (size_t i = 0; i < v.size(); ++i) {
        if (i) out += ",";
        out += q(v[i]);
    }
    out += "]";
    return out;
}

// Parallel array to `functions`: a LaTeX rendering for entries that are
// formulas.  Prose and fixed-width tables get an empty string and are still
// rendered as text by the client.
std::string mathArrayLatexJson(const std::vector<std::string>& v) {
    std::string out = "[";
    for (size_t i = 0; i < v.size(); ++i) {
        if (i) out += ",";
        out += ode::isMathLine(v[i]) ? q(ode::toLatexLine(v[i])) : q("");
    }
    out += "]";
    return out;
}

// The result of one workbench run, as JSON.
//
// Every top-level key is always present, even when the run left it empty or
// null.  The app and the SymPy oracle address these keys directly, and the
// public contract in reports/ documents them: dropping `solution`,
// `error_code` or `has_numeric` to save a few bytes changes how a caller reads
// an answer.  Only nested step/check extras that were already conditional stay
// conditional.
std::string resultJson(const ode::Result& r) {
    std::ostringstream o;
    o << "{";
    bool first = true;
    auto put = [&](const char* key, const std::string& json) {
        if (!first) o << ",";
        first = false;
        o << q(key) << ":" << json;
    };
    auto text = [&](const char* key, const std::string& value) {
        put(key, q(value));
    };
    auto expr = [&](const char* key, const ode::Ex& value) {
        put(key, value ? exJson(value) : "null");
    };
    auto exprs = [&](const char* key, const std::vector<ode::Ex>& values) {
        put(key, exArrayJson(values));
    };
    auto texts = [&](const char* key, const std::vector<std::string>& values) {
        put(key, strArrayJson(values));
    };
    auto flag = [&](const char* key, bool value) {
        put(key, value ? "true" : "false");
    };

    flag("ok", r.ok);
    text("mode", r.mode);
    text("type_id", r.typeId);
    text("type_fa", r.typeFa.empty() && !r.typeId.empty() ? ode::typeNameFa(r.typeId)
                                                         : r.typeFa);
    text("type_en", ode::typeNameEn(r.typeId));
    texts("also_forms", r.alsoForms);
    text("method", r.method);
    put("variable", q(r.variable));
    put("order", std::to_string(r.order));
    put("engine", q(r.engine));
    text("error", r.error);
    text("error_code", r.errorCode);
    if (isJsonObjectText(r.errorParams)) put("error_params", r.errorParams);
    text("error_detail", r.errorDetail);
    if (r.hasErrorPoint) put("error_point", numJson(r.errorPoint));
    else put("error_point", "null");
    text("interpreted_as", r.interpretedAs);
    text("interpreted_as_latex", r.interpretedAs.empty()
                                     ? std::string()
                                     : ode::toLatexText(r.interpretedAs));
    text("expr", r.expr);
    text("note", r.note);
    // Only `format` fills this; every other mode leaves it empty so clients
    // can use it without checking the mode.
    text("latex", r.latex);
    flag("closed_form", r.closedForm);
    put("time_ms", std::to_string(r.timeMs));
    expr("normalized", r.normalized);
    // `solution` is part of the wire contract even when a run has none: the
    // app and the Python oracle read it directly and expect null, not a
    // missing key.
    put("solution", r.solution ? exJson(r.solution) : "null");
    exprs("roots", r.roots);
    flag("is_explicit", r.isExplicit);
    expr("explicit_y", r.explicitY);
    expr("param_x", r.paramX);
    expr("param_y", r.paramY);
    put("param_name", q(r.paramName));
    flag("param_singular", r.paramSingular);
    exprs("singular", r.singular);
    expr("wronskian", r.wronskian);
    flag("independent", r.independent);
    exprs("envelope", r.envelope);
    expr("orthogonal", r.orthogonal);
    flag("orthogonal_explicit", r.orthogonalExplicit);
    expr("orthogonal_slope", r.orthogonalSlope);
    expr("trajectory", r.trajectory);
    flag("trajectory_explicit", r.trajectoryExplicit);
    expr("trajectory_slope", r.trajectorySlope);
    put("trajectory_angle", numJson(r.trajectoryAngle));
    text("trajectory_mode", r.trajectoryMode);
    exprs("family_branches", r.familyBranches);
    // The two arrays are parallel, and clients index them together, so they
    // are always present; an empty family is an empty pair, not a missing key.
    put("functions", strArrayJson(r.functions));
    put("functions_latex", mathArrayLatexJson(r.functions));
    text("family", r.family);

    // limits and continuity
    text("point", r.point);
    if (!r.point.empty()) text("point_latex", ode::toLatexText(r.point));
    else text("point_latex", std::string());
    put("side", q(r.side));
    flag("limit_exists", r.limitExists);
    flag("limit_infinite", r.limitInfinite);
    put("limit_sign", std::to_string(r.limitSign));
    flag("left_exists", r.leftExists);
    flag("right_exists", r.rightExists);
    flag("left_infinite", r.leftInfinite);
    flag("right_infinite", r.rightInfinite);
    put("left_sign", std::to_string(r.leftSign));
    put("right_sign", std::to_string(r.rightSign));
    expr("left_value", r.leftValue);
    expr("right_value", r.rightValue);
    flag("value_defined", r.valueDefined);
    expr("value_at", r.valueAt);
    flag("continuous", r.continuous);
    text("discontinuity", r.discontinuity);
    texts("laws", r.laws);

    // calculus extras
    put("dimension", std::to_string(r.dimension));
    flag("definite", r.definite);
    flag("implicit", r.implicit);
    flag("improper", r.improper);
    flag("divergent", r.divergent);
    texts("singularities", r.singularities);
    bool verified = r.ok && r.verified;
    for (const auto& c : r.checks)
        if (!c.ok) verified = false;
    flag("verified", verified);
    // A non-finite numeric value would serialise as a bare inf/nan token and
    // break every consumer's JSON parser, so it is advertised as absent.
    const bool finiteNumeric = r.hasNumeric && std::isfinite(r.numericValue);
    // `has_numeric: false` is meaningful (the answer has no numeric value);
    // omitting the key would make a reader fall back to a different default.
    put("has_numeric", finiteNumeric ? "true" : "false");
    put("numeric_value", finiteNumeric ? numJson(r.numericValue) : "null");
    texts("vars", r.vars);
    texts("lower", r.lower);
    texts("upper", r.upper);

    std::string stepsJson = "[";
    for (size_t i = 0; i < r.steps.size(); ++i) {
        if (i) stepsJson += ",";
        const auto& s = r.steps[i];
        std::ostringstream so;
        so << "{\"title\":" << q(s.title) << ",\"note\":" << q(s.note)
           << ",\"math\":" << exJson(s.math);
        std::string noteMath = s.noteMath;
        if (noteMath.empty() && !s.note.empty() && ode::isMathLine(s.note))
            noteMath = ode::toLatexLine(s.note);
        // A step with no note at all still gets the generic teaching sentence
        // for its title, so every step explains itself.
        std::string noteKey = s.noteKey;
        if (noteKey.empty() && s.note.empty() && noteMath.empty()) {
            if (const char* hint = ode::stepHintKey(s.titleKey)) noteKey = hint;
        }
        if (!s.titleKey.empty()) so << ",\"title_key\":" << q(s.titleKey);
        if (!noteKey.empty()) so << ",\"note_key\":" << q(noteKey);
        if (isJsonObjectText(s.params)) so << ",\"params\":" << s.params;
        if (!noteMath.empty()) so << ",\"note_math\":" << q(noteMath);
        if (noteMath.empty() && s.note.find('\n') != std::string::npos) {
            // A mixed note (prose next to formulas) cannot live in one LaTeX
            // block, so the UI gets every line with its own formula when the
            // line has one.
            so << ",\"note_lines\":[";
            size_t start = 0;
            bool firstLine = true;
            while (start <= s.note.size()) {
                size_t end = s.note.find('\n', start);
                if (end == std::string::npos) end = s.note.size();
                std::string line = s.note.substr(start, end - start);
                if (!line.empty() && line.back() == '\r') line.pop_back();
                if (!firstLine) so << ",";
                firstLine = false;
                std::string latex =
                    ode::isMathLine(line) ? ode::toLatexLine(line) : std::string();
                so << "{\"text\":" << q(line) << ",\"latex\":" << q(latex) << "}";
                if (end == s.note.size()) break;
                start = end + 1;
            }
            so << "]";
        }
        so << "}";
        stepsJson += so.str();
    }
    stepsJson += "]";
    put("steps", stepsJson);

    std::string checksJson = "[";
    for (size_t i = 0; i < r.checks.size(); ++i) {
        if (i) checksJson += ",";
        const auto& c = r.checks[i];
        std::ostringstream co;
        co << "{\"name\":" << q(c.name) << ",\"ok\":" << (c.ok ? "true" : "false")
           << ",\"detail\":" << q(c.detail);
        std::string detailMath = c.detailMath;
        if (detailMath.empty() && !c.detail.empty() && ode::isMathLine(c.detail))
            detailMath = ode::toLatexLine(c.detail);
        if (!c.nameKey.empty()) co << ",\"name_key\":" << q(c.nameKey);
        if (!c.detailKey.empty()) co << ",\"detail_key\":" << q(c.detailKey);
        if (isJsonObjectText(c.params)) co << ",\"params\":" << c.params;
        if (!detailMath.empty()) co << ",\"detail_math\":" << q(detailMath);
        co << "}";
        checksJson += co.str();
    }
    checksJson += "]";
    put("checks", checksJson);

    // Warnings are part of the contract (callers assert on an empty list), so
    // the key stays even when there is nothing to report.
    put("warnings", strArrayJson(r.warnings));
    texts("assumptions", r.assumptions);

    // applications of the derivative
    expr("derivative", r.derivative);
    expr("second_derivative", r.secondDerivative);
    expr("value", r.value);
    expr("slope", r.slope);
    expr("tangent", r.tangent);
    expr("normal", r.normal);
    expr("tangent_slope", r.tangentSlope);
    expr("normal_slope", r.normalSlope);
    expr("value_a", r.valueA);
    expr("value_b", r.valueB);
    expr("maximum", r.maximum);
    expr("minimum", r.minimum);
    expr("maximum_at", r.maximumAt);
    expr("minimum_at", r.minimumAt);
    expr("function_f", r.functionF);
    expr("function_g", r.functionG);
    flag("hypotheses_continuous", r.hypothesesContinuous);
    flag("hypotheses_differentiable", r.hypothesesDifferentiable);
    flag("rolle_applies", r.rolleApplies);
    exprs("points", r.points);
    exprs("point_values", r.pointValues);
    expr("function_value_a", r.functionValueA);
    expr("function_value_b", r.functionValueB);

    auto pointsJson = [](const std::vector<ode::CriticalPointView>& pts) {
        std::string out = "[";
        for (size_t i = 0; i < pts.size(); ++i) {
            if (i) out += ",";
            out += "{\"x\":" + exJson(pts[i].x) + ",\"value\":" + exJson(pts[i].value) +
                   ",\"kind\":" + q(pts[i].kind) + "}";
        }
        out += "]";
        return out;
    };
    put("critical", pointsJson(r.critical));
    put("candidates", pointsJson(r.candidates));
    put("inflections", pointsJson(r.inflections));

    {
        std::string piecesJson = "[";
        for (size_t i = 0; i < r.pieces.size(); ++i) {
            if (i) piecesJson += ",";
            const auto& p = r.pieces[i];
            std::ostringstream po;
            po << "{\"lo\":" << numJson(p.lo) << ",\"hi\":" << numJson(p.hi)
               << ",\"lo_inf\":" << (p.loInfinite ? "true" : "false")
               << ",\"hi_inf\":" << (p.hiInfinite ? "true" : "false")
               << ",\"sign\":" << p.sign << ",\"trend\":" << q(p.trend) << "}";
            piecesJson += po.str();
        }
        piecesJson += "]";
        put("pieces", piecesJson);
    }

    // asymptotes and curve sketching
    texts("asymptotes", r.asymptotes);
    exprs("x_intercepts", r.xIntercepts);
    expr("y_intercept", r.yIntercept);
    flag("has_y_intercept", r.hasYIntercept);
    texts("sketch", r.sketch);

    // Taylor / Maclaurin
    expr("polynomial", r.polynomial);
    expr("remainder", r.remainder);
    exprs("coefficients", r.coefficients);

    // definite-integral applications
    expr("integrand", r.integrand);
    text("application", r.application);

    // partial derivatives
    {
        std::string partialsJson = "[";
        for (size_t i = 0; i < r.partials.size(); ++i) {
            if (i) partialsJson += ",";
            partialsJson += "{\"label\":" + q(r.partials[i].label) +
                            ",\"value\":" + exJson(r.partials[i].value) + "}";
        }
        partialsJson += "]";
        put("partials", partialsJson);
    }
    exprs("gradient", r.gradient);
    expr("laplacian", r.laplacian);
    expr("directional", r.directional);
    expr("function_value", r.functionValue);
    text("point_label", r.pointLabel);

    // series convergence
    text("series_verdict", r.seriesVerdict);
    text("series_test", r.seriesTest);
    flag("converges", r.converges);
    expr("series_sum", r.seriesSum);
    put("partial_sum", numJson(r.partialSum));
    put("partial_sums", numArrayJson(r.partialSums));

    flag("numeric_only", r.numericOnly);
    text("numeric_rhs", r.numericRhs);
    text("numeric_rhs_latex", r.numericRhs.empty()
                                  ? std::string()
                                  : ode::toLatexText(r.numericRhs));
    text("numeric_note", r.numericNote);
    if (isJsonObjectText(r.numericNoteParams)) put("numeric_note_params", r.numericNoteParams);

    o << "}";
    return o.str();
}

// True when two spellings differ only by whitespace.  The interpretation
// notice is only useful when the parser actually changed something.
bool sameIgnoringWhitespace(std::string a, std::string b) {
    auto strip = [](std::string& s) {
        s.erase(std::remove_if(s.begin(), s.end(),
                               [](unsigned char c) { return std::isspace(c); }),
                s.end());
    };
    strip(a);
    strip(b);
    return a == b;
}

std::string trimCopy(const std::string& s) {
    size_t b = 0;
    size_t e = s.size();
    while (b < e && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
    while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
    return s.substr(b, e - b);
}

// A whole word followed by one balanced argument list, e.g. `lim(f, x->0)`.
// The name must be plain letters so `x*(y)` is not mistaken for a call.
bool splitCall(const std::string& text, std::string* name,
               std::vector<std::string>* args) {
    const std::string s = trimCopy(text);
    size_t open = s.find('(');
    if (open == std::string::npos || s.back() != ')') return false;
    std::string head = trimCopy(s.substr(0, open));
    if (head.empty()) return false;
    for (char c : head) {
        if (!std::isalpha(static_cast<unsigned char>(c))) return false;
    }
    int depth = 0;
    size_t close = std::string::npos;
    for (size_t i = open; i < s.size(); ++i) {
        const char c = s[i];
        if (c == '(') {
            ++depth;
        } else if (c == ')') {
            if (--depth == 0) {
                close = i;
                break;
            }
        }
    }
    if (close != s.size() - 1) return false;
    *name = head;
    for (char& c : *name) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    args->clear();
    std::string current;
    depth = 0;
    for (size_t i = open + 1; i < close; ++i) {
        const char c = s[i];
        if (c == '(' || c == '[' || c == '{') ++depth;
        if (c == ')' || c == ']' || c == '}') --depth;
        if (c == ',' && depth == 0) {
            args->push_back(trimCopy(current));
            current.clear();
            continue;
        }
        current += c;
    }
    if (!trimCopy(current).empty() || !args->empty())
        args->push_back(trimCopy(current));
    if (args->size() == 1 && args->front().empty()) args->clear();
    return true;
}

// `[[1,2],[3,4]]`, `[1,2;3,4]`, `matrix(1,2;3,4)` and `1,2;3,4` all describe
// the same rows.  The scanner emits the first form; the workbench emits the
// last.  An empty cell is a zero, matching the matrix workbench.
bool parseMatrixLiteral(const std::string& raw,
                        std::vector<std::vector<std::string>>* cells,
                        std::string* compact) {
    std::string s = trimCopy(raw);
    if (s.empty()) return false;
    if (s.size() > 7 && s.compare(0, 7, "matrix(") == 0 && s.back() == ')') {
        s = trimCopy(s.substr(7, s.size() - 8));
    }
    auto outerEncloses = [](const std::string& text, char open, char close) {
        if (text.size() < 2 || text.front() != open || text.back() != close)
            return false;
        int depth = 0;
        for (size_t i = 0; i < text.size(); ++i) {
            if (text[i] == open) {
                ++depth;
            } else if (text[i] == close) {
                if (--depth == 0) return i == text.size() - 1;
            }
        }
        return false;
    };
    if (outerEncloses(s, '[', ']')) s = trimCopy(s.substr(1, s.size() - 2));

    std::vector<std::string> rows;
    if (!s.empty() && s.front() == '[') {
        size_t i = 0;
        while (i < s.size()) {
            while (i < s.size() &&
                   (std::isspace(static_cast<unsigned char>(s[i])) || s[i] == ','))
                ++i;
            if (i >= s.size()) break;
            if (s[i] != '[') {
                rows.push_back(trimCopy(s.substr(i)));
                break;
            }
            int depth = 0;
            std::string row;
            size_t j = i;
            for (; j < s.size(); ++j) {
                if (s[j] == '[') {
                    ++depth;
                    if (depth == 1) continue;
                } else if (s[j] == ']') {
                    --depth;
                    if (depth == 0) break;
                }
                row += s[j];
            }
            rows.push_back(trimCopy(row));
            i = j + 1;
        }
    } else {
        std::string row;
        int depth = 0;
        for (char c : s) {
            if (c == '(' || c == '[' || c == '{') ++depth;
            if (c == ')' || c == ']' || c == '}') --depth;
            if (c == ';' && depth == 0) {
                rows.push_back(trimCopy(row));
                row.clear();
                continue;
            }
            row += c;
        }
        rows.push_back(trimCopy(row));
    }
    rows.erase(std::remove_if(rows.begin(), rows.end(),
                              [](const std::string& r) { return r.empty(); }),
               rows.end());
    if (rows.empty()) return false;

    cells->clear();
    for (const std::string& row : rows) {
        std::vector<std::string> rowCells;
        std::string cell;
        int depth = 0;
        for (char c : row) {
            if (c == '(' || c == '[' || c == '{') ++depth;
            if (c == ')' || c == ']' || c == '}') --depth;
            if (c == ',' && depth == 0) {
                rowCells.push_back(trimCopy(cell));
                cell.clear();
                continue;
            }
            cell += c;
        }
        rowCells.push_back(trimCopy(cell));
        cells->push_back(rowCells);
    }
    const size_t columns = cells->front().size();
    if (columns == 0) return false;
    for (auto& row : *cells) {
        if (row.size() > columns) row.resize(columns);
        row.resize(columns, "0");
        for (auto& cell : row)
            if (cell.empty()) cell = "0";
    }
    compact->clear();
    for (size_t r = 0; r < cells->size(); ++r) {
        if (r) *compact += "; ";
        for (size_t c = 0; c < columns; ++c) {
            if (c) *compact += ", ";
            *compact += (*cells)[r][c];
        }
    }
    return true;
}

std::string matrixLiteralText(const std::vector<std::vector<ode::Ex>>& cells) {
    std::string out = "[";
    for (size_t r = 0; r < cells.size(); ++r) {
        if (r) out += ",";
        out += "[";
        for (size_t c = 0; c < cells[r].size(); ++c) {
            if (c) out += ",";
            out += ode::toPlain(cells[r][c]);
        }
        out += "]";
    }
    out += "]";
    return out;
}

ode::Result matrixOperation(const std::string& op, const std::vector<std::string>& args,
                            const std::string& lang) {
    ode::Result r;
    r.mode = "solve";
    if (op == "det" || op == "inverse" || op == "rank") {
        ode::TopicRequest topic;
        topic.topic = op == "det" ? "linalg_det"
                      : op == "inverse" ? "linalg_inverse"
                                        : "linalg_rank";
        topic.lang = lang;
        std::vector<std::vector<std::string>> cells;
        std::string compact;
        if (args.size() != 1 || !parseMatrixLiteral(args[0], &cells, &compact)) {
            r.errorCode = "bad_matrix";
            return r;
        }
        topic.strs["matrix"] = compact;
        return op == "det" ? ode::linalgDetTopic(topic)
               : op == "inverse" ? ode::linalgInverseTopic(topic)
                                 : ode::linalgRankTopic(topic);
    }
    std::vector<std::vector<std::string>> leftCells;
    std::string leftCompact;
    if (args.empty() || !parseMatrixLiteral(args[0], &leftCells, &leftCompact)) {
        r.errorCode = "bad_matrix";
        return r;
    }
    std::vector<std::vector<ode::Ex>> A;
    for (auto& row : leftCells) {
        std::vector<ode::Ex> out;
        for (auto& cell : row)
            out.push_back(ode::parseODEExpr(cell, "x", nullptr, {"x", "e", "pi"}));
        A.push_back(out);
    }
    if (op == "transpose") {
        std::vector<std::vector<ode::Ex>> T(A.front().size(),
                                            std::vector<ode::Ex>(A.size()));
        for (size_t i = 0; i < A.size(); ++i)
            for (size_t j = 0; j < A[i].size(); ++j) T[j][i] = A[i][j];
        r.solution = ode::Sym(matrixLiteralText(T));
        r.typeId = "matrix";
        r.ok = true;
        return r;
    }
    if (op == "multiply" || op == "product") {
        std::vector<std::vector<std::string>> rightCells;
        std::string rightCompact;
        if (args.size() != 2 || !parseMatrixLiteral(args[1], &rightCells, &rightCompact)) {
            r.errorCode = "bad_matrix";
            return r;
        }
        std::vector<std::vector<ode::Ex>> B;
        for (auto& row : rightCells) {
            std::vector<ode::Ex> out;
            for (auto& cell : row)
                out.push_back(ode::parseODEExpr(cell, "x", nullptr, {"x", "e", "pi"}));
            B.push_back(out);
        }
        if (A.front().size() != B.size()) {
            r.errorCode = "dimension_mismatch";
            return r;
        }
        std::vector<std::vector<ode::Ex>> C(A.size(),
                                            std::vector<ode::Ex>(B.front().size()));
        for (size_t i = 0; i < A.size(); ++i) {
            for (size_t j = 0; j < B.front().size(); ++j) {
                std::vector<ode::Ex> terms;
                for (size_t k = 0; k < B.size(); ++k)
                    terms.push_back(ode::Mul(A[i][k], B[k][j]));
                C[i][j] = ode::simplifyStrong(ode::Add(terms));
            }
        }
        r.solution = ode::Sym(matrixLiteralText(C));
        r.typeId = "matrix";
        r.ok = true;
        return r;
    }
    r.errorCode = "unknown_operation";
    return r;
}

// Exact factoring for `factor(expr)`.  Univariate polynomials over Q are
// split into linear and irreducible quadratic factors; anything else falls
// back to the strong simplifier, which still collects common factors.
ode::Ex factorExpression(const std::string& text, const std::string& var) {
    using namespace ode;
    Ex parsed = parseODEExpr(text, var, nullptr, {var, "e", "pi"});
    Poly poly;
    if (!toPoly(parsed, var, poly) || poly.deg() <= 0) return simplifyStrong(parsed);
    std::vector<Factor> factors;
    if (!factorPolynomial(poly, factors) || factors.empty()) return simplifyStrong(parsed);
    std::vector<Ex> built;
    // The factors are monic; the original leading coefficient is what makes
    // 2x² − 2 factor as 2(x − 1)(x + 1) rather than just (x − 1)(x + 1).
    if (!poly.lead().isOne()) built.push_back(Num(poly.lead()));
    for (const Factor& f : factors) {
        Ex piece = polyToExpr(f.p, var);
        if (f.mult != 1) piece = Pow(piece, Num(f.mult));
        built.push_back(piece);
    }
    // `simplifyStrong` would expand the product back out; the whole point of
    // factor() is the factored shape.
    return Mul(built);
}

// Solve one algebraic or elementary equation for `var`.  Polynomials go
// through the exact root finder; logarithms and exponentials are isolated and
// handed back to the same routine; the handful of elementary trigonometric
// equations with a closed-form family return that family.
std::vector<ode::Ex> solveAlgebraic(const ode::Ex& expr,
                                    const std::string& var, int depth = 0) {
    using namespace ode;
    if (!expr || depth > 6) return {};
    Ex linear = solveLinear(expr, var);
    if (linear) return {simplifyStrong(linear)};
    std::vector<Ex> poly = solvePoly(expr, var, 4);
    if (!poly.empty()) {
        for (auto& root : poly) root = simplifyStrong(root);
        return poly;
    }

    // expr = term + rest = 0, with rest independent of var.
    std::vector<Ex> terms;
    if (expr->isAdd()) {
        terms = expr->args;
    } else {
        terms = {expr};
    }
    for (size_t i = 0; i < terms.size(); ++i) {
        const Ex& term = terms[i];
        const bool unary = term->isFunc() && term->args.size() == 1;
        const bool power = term->isPow() && term->args.size() == 2;
        if ((!unary && !power) || !dependsOn(term, var)) continue;
        std::vector<Ex> restTerms;
        for (size_t j = 0; j < terms.size(); ++j)
            if (j != i) restTerms.push_back(terms[j]);
        Ex rest = restTerms.empty() ? Num(0) : Add(restTerms);
        if (dependsOn(rest, var)) continue;
        Ex rhs = simplify(Mul(Num(-1), rest));

        if (power) {
            // A constant positive base raised to a variable exponent is
            // isolated with logarithms: 2^(x+1) = 8 gives x + 1 = ln8/ln2.
            // A variable base or a non-positive right-hand side is left for
            // the polynomial and numeric paths.
            const Ex& base = term->args[0];
            const Ex& exponent = term->args[1];
            if (!dependsOn(base, var) && dependsOn(exponent, var) &&
                base->isNum() && !base->num.isNeg() && !base->num.isZero() &&
                !base->num.isOne() &&
                (!rhs->isNum() || !rhs->num.isNeg())) {
                Ex ratio = Mul(Fn("ln", {rhs}),
                               Pow(Fn("ln", {base}), Num(-1)));
                Ex equation = Add(exponent, Mul(Num(-1), ratio));
                auto roots = solveAlgebraic(equation, var, depth + 1);
                if (!roots.empty()) return roots;
            }
            continue;
        }
        const Ex& inner = term->args[0];

        if (term->name == "ln" || term->name == "log") {
            Ex equation = Add(inner, Mul(Num(-1), Fn("exp", {rhs})));
            auto roots = solveAlgebraic(equation, var, depth + 1);
            if (!roots.empty()) return roots;
        } else if (term->name == "exp") {
            // exp(u) = rhs has no solution for rhs <= 0.  Checking only the
            // negative case returned x = ln(0) for exp(x) = 0.
            if (!rhs->isNum() ||
                (!rhs->num.isNeg() && !rhs->num.isZero())) {
                Ex equation = Add(inner, Mul(Num(-1), Fn("ln", {rhs})));
                auto roots = solveAlgebraic(equation, var, depth + 1);
                if (!roots.empty()) return roots;
            }
        } else if (term->name == "sin" || term->name == "cos" ||
                   term->name == "tan") {
            // Only the constant right-hand sides with a one-line family are
            // claimed here; everything else falls through as unsupported.
            const Ex n = Sym("n");
            const Ex pi = Sym("pi");
            const Ex twoPiN = Mul(Num(2), pi, n);
            Ex root;
            if (term->name == "tan" && rhs->isZero()) {
                root = Mul(pi, n);
            } else if (term->name == "sin" && rhs->isZero()) {
                root = Mul(pi, n);
            } else if (term->name == "sin" && rhs->isNum(1)) {
                root = Add(Mul(Num(Rational(1, 2)), pi), twoPiN);
            } else if (term->name == "sin" && rhs->isMinusOne()) {
                root = Add(Mul(Num(Rational(-1, 2)), pi), twoPiN);
            } else if (term->name == "cos" && rhs->isZero()) {
                root = Add(Mul(Num(Rational(1, 2)), pi), Mul(pi, n));
            } else if (term->name == "cos" && rhs->isNum(1)) {
                root = twoPiN;
            } else if (term->name == "cos" && rhs->isMinusOne()) {
                root = Add(pi, twoPiN);
            }
            // The root above is a value for the *whole* argument, not for var.
            // Solving `inner = root` keeps sin(2x) = 1 from answering x = pi/2.
            if (root) {
                Ex equation = Add(inner, Mul(Num(-1), root));
                auto roots = solveAlgebraic(equation, var, depth + 1);
                if (!roots.empty()) return roots;
            }
        }
    }
    return {};
}

ode::Result handleRaw(const JVal& req) {
    std::string mode = req.str("mode", "ode");
    if (mode == "format") {
        // Project-syntax text -> display LaTeX, without parsing or
        // simplifying it.  The handwriting corpus labels an edited reading
        // with this: `parse` would turn "2+3" into "5", which is a different
        // expression from the one the user confirmed.
        ode::Result r;
        r.mode = "format";
        r.typeId = "format";
        const std::string input = req.str("input");
        r.latex = ode::toLatexText(input);
        r.ok = !r.latex.empty();
        if (!r.ok) r.errorCode = "invalid_expression";
        return r;
    }
    if (mode == "latex") {
        // Scanner LaTeX -> project syntax. The app uses this mode for the
        // editable expression field and for reviewed readings.
        ode::Result r;
        r.mode = "latex";
        r.typeId = "latex";
        ode::LatexConv conv = ode::latexToExpr(req.str("input"));
        r.ok = conv.ok;
        r.expr = conv.expr;
        r.note = conv.note;
        r.variable = conv.variable.empty() ? req.str("x", "x") : conv.variable;
        if (!conv.ok) {
            r.error = conv.error;
            r.errorCode = conv.error.rfind("unsupported", 0) == 0 ? "unsupported"
                                                                  : "bad_latex";
        }
        return r;
    }
    if (mode == "solve") {
        // Universal solver: an equation is moved to lhs - rhs and solved for
        // the requested variable; a bare expression is simplified.  Both
        // paths are exact and share the same Result contract as the rest of
        // the engine, so the app can render them with one widget.
        ode::Result r;
        r.mode = "solve";
        r.variable = req.str("x", "x");
        if (r.variable.empty()) r.variable = "x";
        const std::string input = req.str("input");
        if (input.empty()) {
            r.errorCode = "bad_expression";
            return r;
        }
        const bool hasEquation = input.find('=') != std::string::npos;
        // Document-style calls come straight from the scanner and the
        // universal input: `integral(x^2, x, 0, 1)`, `lim(sin(x)/x, x->0)`,
        // `sum(1/n^2, n=1, inf)`, `det([[1,2],[3,4]])`, `factor(x^2-1)`.
        // They carry their own structure, so the intent is dispatched before
        // the equation parser sees them.
        std::string callName;
        std::vector<std::string> callArgs;
        if (splitCall(input, &callName, &callArgs)) {
            const std::string lang = req.str("lang", "en");
            try {
                if (callName == "det" || callName == "inverse" ||
                    callName == "rank" || callName == "transpose" ||
                    callName == "multiply" || callName == "product") {
                    return matrixOperation(callName, callArgs, lang);
                }
                if (callName == "integral" || callName == "integrate" ||
                    callName == "int") {
                    if (callArgs.empty()) {
                        r.errorCode = "bad_expression";
                        return r;
                    }
                    const std::string var =
                        callArgs.size() >= 2 && !callArgs[1].empty()
                            ? callArgs[1]
                            : r.variable;
                    std::vector<std::string> lower;
                    std::vector<std::string> upper;
                    const bool definite = callArgs.size() >= 4;
                    if (definite) {
                        lower = {callArgs[2]};
                        upper = {callArgs[3]};
                    }
                    return ode::integrateMulti(callArgs[0], {var}, definite, lower,
                                               upper, lang);
                }
                if (callName == "lim" || callName == "limit") {
                    if (callArgs.size() < 2) {
                        r.errorCode = "bad_expression";
                        return r;
                    }
                    std::string target = callArgs[1];
                    size_t arrow = target.find("->");
                    size_t arrowLen = 2;
                    const size_t unicode = target.find("\xE2\x86\x92");
                    if (unicode != std::string::npos &&
                        (arrow == std::string::npos || unicode < arrow)) {
                        arrow = unicode;
                        arrowLen = 3;
                    }
                    if (arrow != std::string::npos) {
                        const std::string var = trimCopy(target.substr(0, arrow));
                        const std::string point =
                            trimCopy(target.substr(arrow + arrowLen));
                        return ode::limitExpression(callArgs[0], var, point, "both",
                                                    lang);
                    }
                    return ode::limitExpression(callArgs[0], r.variable,
                                                callArgs[1], "both", lang);
                }
                if (callName == "sum") {
                    if (callArgs.size() < 3) {
                        r.errorCode = "bad_expression";
                        return r;
                    }
                    std::string index = callArgs[1];
                    int start = 1;
                    const size_t equals = index.find('=');
                    if (equals != std::string::npos) {
                        start = std::atoi(trimCopy(index.substr(equals + 1)).c_str());
                        index = trimCopy(index.substr(0, equals));
                    } else if (callArgs.size() >= 4) {
                        index = callArgs[1];
                        start = std::atoi(trimCopy(callArgs[2]).c_str());
                    }
                    return ode::seriesAnalysis(callArgs[0], index, start, lang);
                }
                if (callName == "diff" || callName == "derivative" ||
                    callName == "differentiate") {
                    if (callArgs.empty()) {
                        r.errorCode = "bad_expression";
                        return r;
                    }
                    const std::string var =
                        callArgs.size() >= 2 && !callArgs[1].empty()
                            ? callArgs[1]
                            : r.variable;
                    int order = 1;
                    if (callArgs.size() >= 3) {
                        const int parsed = std::atoi(callArgs[2].c_str());
                        if (parsed > 0) order = parsed;
                    }
                    return ode::derivativeExpression(callArgs[0], var, order, lang);
                }
                if (callName == "factor") {
                    if (callArgs.empty()) {
                        r.errorCode = "bad_expression";
                        return r;
                    }
                    r.variable = r.variable.empty() ? "x" : r.variable;
                    r.solution = factorExpression(callArgs[0], r.variable);
                    // The factored shape is the answer: the polish pass would
                    // multiply it back out, so the type marks the result for
                    // it to stay as written.
                    r.typeId = "factored";
                    r.ok = true;
                    return r;
                }
                if (callName == "expand" || callName == "simplify") {
                    if (callArgs.empty()) {
                        r.errorCode = "bad_expression";
                        return r;
                    }
                    ode::Ex parsed = ode::parseODEExpr(callArgs[0], r.variable,
                                                       nullptr, {r.variable, "e", "pi"});
                    r.solution = callName == "expand"
                                     ? ode::simplifyStrong(ode::expand(parsed))
                                     : ode::simplifyStrong(parsed);
                    r.typeId = "expression";
                    r.ok = true;
                    return r;
                }
            } catch (const std::exception& e) {
                ode::setFailure(r, lang != "fa", e);
                return r;
            }
        }
        try {
            ode::Ex expr = ode::parseODEExpr(
                input, r.variable, nullptr, {r.variable, "e", "pi"});
            r.normalized = expr;
            if (hasEquation && ode::dependsOn(expr, r.variable))
                r.roots = solveAlgebraic(expr, r.variable);
            if (!r.roots.empty()) {
                r.solution = r.roots.front();
                r.typeId = "equation";
                r.ok = true;
            } else if (hasEquation && ode::dependsOn(expr, r.variable)) {
                r.errorCode = "no_real_roots";
                r.verified = false;
            } else {
                r.solution = ode::simplifyStrong(expr);
                r.typeId = "expression";
                r.ok = true;
            }
        } catch (const std::exception& e) {
            ode::setFailure(r, req.str("lang", "en") != "fa", e);
        }
        return r;
    }
    if (mode == "parse") {
        ode::Result r;
        r.mode = "parse";
        r.typeId = "parse";
        r.variable = req.str("x", "x");
        try {
            ode::Ex parsed = ode::parseODEExpr(req.str("input"), r.variable, nullptr,
                                               {r.variable, "e", "pi"});
            r.normalized = parsed;
            r.solution = parsed;
            const std::string canonical = ode::toPlain(parsed);
            if (!sameIgnoringWhitespace(canonical, req.str("input")))
                r.interpretedAs = canonical;
            r.ok = true;
        } catch (const std::exception& e) {
            ode::setFailure(r, req.str("lang", "en") != "fa", e);
        }
        return r;
    }
    if (mode == "wronskian") {
        std::vector<std::string> fns;
        if (const JVal* arr = req.get("functions")) {
            if (arr->kind == JVal::Arr) {
                for (auto& v : arr->arr)
                    if (v.kind == JVal::Str) fns.push_back(v.s);
            } else if (arr->kind == JVal::Str) {
                fns.push_back(arr->s);
            }
        }
        return ode::solveWronskian(fns, req.str("x", "x"), req.str("lang", "en"));
    }
    if (mode == "integral") {
        auto strList = [&](const char* key) {
            std::vector<std::string> out;
            if (const JVal* a = req.get(key)) {
                if (a->kind == JVal::Arr)
                    for (auto& v : a->arr)
                        if (v.kind == JVal::Str) out.push_back(v.s);
                if (a->kind == JVal::Str) out.push_back(a->s);
            }
            return out;
        };
        std::vector<std::string> vars = strList("vars");
        if (vars.empty()) {
            const int dim = intArg(req, "dimension", 1, 1, 3);
            static const char* defaults[] = {"x", "y", "z"};
            for (int i = 0; i < dim; ++i) vars.push_back(defaults[i]);
        }
        std::vector<std::string> lower = strList("lower");
        std::vector<std::string> upper = strList("upper");
        if (lower.size() < vars.size()) lower.resize(vars.size(), "0");
        if (upper.size() < vars.size()) upper.resize(vars.size(), "1");
        return ode::integrateMulti(req.str("input"), vars, req.boolean("definite", false), lower,
                                   upper, req.str("lang", "en"));
    }
    if (mode == "limit") {
        return ode::limitExpression(req.str("input"), req.str("x", "x"), req.str("point", "0"),
                                    req.str("side", "both"), req.str("lang", "en"));
    }
    if (mode == "continuity") {
        return ode::continuityExpression(req.str("input"), req.str("x", "x"),
                                         req.str("point", "0"), req.str("lang", "en"));
    }
    if (mode == "derivative") {
        // Bounds are enforced by the engine, which answers with the
        // `derivative_order` code.  Clamping here would silently turn
        // order 11 into order 10 and report a success.
        const int order = intArg(req, "order", 1,
                                 std::numeric_limits<int>::min(),
                                 std::numeric_limits<int>::max());
        return ode::derivativeExpression(req.str("input"), req.str("x", "x"), order,
                                         req.str("lang", "en"));
    }
    if (mode == "orthogonal") {
        return ode::solveOrthogonal(req.str("input"), req.str("c", "c"),
                                    req.str("x", "x"), req.str("y", "y"),
                                    req.str("lang", "en"));
    }
    if (mode == "oblique") {
        return ode::solveOblique(req.str("input"), req.str("c", "c"),
                                 numberArg(req, "angle", 45.0), req.str("x", "x"),
                                 req.str("y", "y"), req.str("lang", "en"));
    }
    if (mode == "envelope") {
        return ode::solveEnvelope(req.str("input"), req.str("c", "c"),
                                  req.boolean("orthogonal", false),
                                  req.str("x", "x"), req.str("y", "y"),
                                  req.str("lang", "en"));
    }
    // ------------------------------------------- calculus extensions
    if (mode == "taylor") {
        const int order = intArg(req, "order", 4, 0, 30);
        return ode::taylorSeries(req.str("input"), req.str("x", "x"), numberArg(req, "a", 0.0),
                                 order, req.str("lang", "en"));
    }
    if (mode == "integral_apps") {
        return ode::integralApplication(req.str("kind", "area"), req.str("input"),
                                        req.str("g", ""), req.str("x", "x"),
                                        numberArg(req, "a", 0.0), numberArg(req, "b", 1.0),
                                        req.str("axis", "x"), req.str("lang", "en"));
    }
    if (mode == "partial") {
        auto textList = [&](const char* key) {
            std::vector<std::string> out;
            if (const JVal* v = req.get(key)) {
                if (v->kind == JVal::Str) {
                    std::string s = v->s;
                    for (char& ch : s) if (ch == ',') ch = ' ';
                    std::istringstream in(s);
                    std::string token;
                    while (in >> token) out.push_back(token);
                } else if (v->kind == JVal::Arr) {
                    for (auto& item : v->arr)
                        if (item.kind == JVal::Str) out.push_back(item.s);
                }
            }
            return out;
        };
        auto numberList = [&](const char* key) {
            std::vector<double> out;
            if (const JVal* v = req.get(key)) {
                if (v->kind == JVal::Str) {
                    std::string s = v->s;
                    for (char& ch : s) if (ch == ',') ch = ' ';
                    std::istringstream in(s);
                    double value = 0;
                    while (in >> value) out.push_back(value);
                } else if (v->kind == JVal::Arr) {
                    for (auto& item : v->arr)
                        if (item.kind == JVal::Num) out.push_back(item.n);
                }
            }
            return out;
        };
        return ode::partialDerivatives(req.str("input"), textList("vars"), numberList("point"),
                                       numberList("direction"), req.str("lang", "en"));
    }
    if (mode == "series") {
        const int start = intArg(req, "start", 1, 0, 100000);
        return ode::seriesAnalysis(req.str("input"), req.str("n", "n"), start,
                                   req.str("lang", "en"));
    }
    if (mode == "topic") {
        ode::TopicRequest topic;
        topic.topic = req.str("topic");
        topic.lang = req.str("lang", "en");
        for (const auto& item : req.obj) {
            if (item.second.kind == JVal::Num) {
                topic.nums[item.first] = item.second.n;
            } else if (item.second.kind == JVal::Str) {
                topic.strs[item.first] = item.second.s;
                // A number sent as text ("0.1" instead of 0.1) must not be
                // silently replaced by the topic default.
                try {
                    size_t used = 0;
                    const std::string& raw = item.second.s;
                    const double value = std::stod(raw, &used);
                    if (used == raw.size() && std::isfinite(value))
                        topic.nums[item.first] = value;
                } catch (...) {
                }
            }
        }
        return ode::solveTopic(topic);
    }

    // ------------------------------------------- applications of the derivative
    if (mode == "behaviour" || mode == "optimize") {
        const double lo = numberArg(req, "xmin", mode == "optimize" ? -5.0 : -10.0);
        const double hi = numberArg(req, "xmax", mode == "optimize" ? 5.0 : 10.0);
        if (mode == "optimize") {
            return ode::optimiseFunction(req.str("input"), req.str("x", "x"), lo, hi,
                                         req.str("lang", "en"));
        }
        return ode::analyseFunction(req.str("input"), req.str("x", "x"), lo, hi,
                                    req.str("lang", "en"));
    }
    if (mode == "tangent") {
        return ode::tangentAndNormal(req.str("input"), req.str("x", "x"), req.str("at", "1"),
                                     req.str("lang", "en"));
    }
    if (mode == "related_rates") {
        // A missing numeric field stays NaN, which keeps the answer symbolic.
        auto optionalNumber = [&](const char* key) -> double {
            if (const JVal* v = req.get(key)) {
                if (v->kind == JVal::Num && std::isfinite(v->n)) return v->n;
            }
            return std::numeric_limits<double>::quiet_NaN();
        };
        return ode::relatedRates(req.str("input"), req.str("var", "x"), req.str("rate_var", "y"),
                                 req.str("t", "t"), optionalNumber("q_value"),
                                 optionalNumber("w_value"), optionalNumber("given_rate"),
                                 req.str("lang", "en"));
    }
    if (mode == "mvt") {
        return ode::meanValueTheorems(req.str("input"), req.str("x", "x"),
                                      numberArg(req, "a", 0.0), numberArg(req, "b", 1.0),
                                      req.str("lang", "en"));
    }
    if (mode == "cauchy") {
        return ode::cauchyMeanValue(req.str("input"), req.str("g", "x^2"), req.str("x", "x"),
                                    numberArg(req, "a", 0.0), numberArg(req, "b", 1.0),
                                    req.str("lang", "en"));
    }
    if (mode == "lhopital") {
        return ode::lhopitalLimit(req.str("input"), req.str("g", "x"), req.str("x", "x"),
                                  req.str("point", "0"), req.str("lang", "en"));
    }
    ode::OdeOptions opt;
    opt.x = req.str("x", "x");
    opt.y = req.str("y", "y");
    opt.particular = req.str("particular");
    opt.lang = req.str("lang", "en");
    ode::Result r = ode::solveODE(req.str("input"), opt);
    // docs/api.md promises the independent variable on every ODE answer; the
    // solver works on opt.x but does not copy it back.
    if (r.variable.empty()) r.variable = opt.x;
    return r;
}

// Answers leave the engine in their shortest readable form, so the UI never
// shows (x^2-1)/(x-1) where x+1 is meant.
void polish(ode::Result& r) {
    auto fix = [](ode::Ex& e) {
        if (!e) return;
        try {
            ode::Ex s = ode::simplifyStrong(e);
            if (s) e = s;
        } catch (...) {
        }
    };
    // A value that came out of a double reaches the result as a raw rational
    // such as 8443681/11034640.  That is numerical noise, not information, so
    // show the decimal the computation actually meant.
    auto tidyValue = [](ode::Ex& e) {
        if (!e || !e->isNum()) return;
        if (std::llabs(e->num.d) <= 1000) return;
        e = ode::Fn("decimal", {e, ode::Num(12)});
    };
    fix(r.solution);
    fix(r.explicitY);
    fix(r.paramX);
    fix(r.paramY);
    fix(r.orthogonal);
    fix(r.trajectory);
    for (auto& e : r.singular) fix(e);
    for (auto& e : r.familyBranches) fix(e);
    tidyValue(r.value);
    tidyValue(r.valueA);
    tidyValue(r.valueB);
    tidyValue(r.valueAt);
}

ode::Result handle(const JVal& req) {
    ode::Result r = handleRaw(req);
    const std::string mode = req.str("mode", "ode");
    if (mode != "parse") {
        const ode::Ex before = r.solution;
        if (r.typeId != "factored") polish(r);
        // The final displayed step is the answer; keep them in step when the
        // polish improved it.
        if (before && r.solution && !r.steps.empty() && r.steps.back().math &&
            ode::toPlain(r.steps.back().math) == ode::toPlain(before))
            r.steps.back().math = r.solution;
    }
    if (mode == "parse") return r;
    std::string text;
    std::string indep = req.str("x", "x");
    if (mode == "taylor" || mode == "optimize" || mode == "behaviour" ||
        mode == "envelope" || mode == "orthogonal" || mode == "oblique" ||
        mode == "derivative" || mode == "integral" || mode == "integral_apps" ||
        mode == "limit" || mode == "continuity" || mode == "tangent" ||
        mode == "mvt" || mode == "cauchy" || mode == "lhopital" ||
        mode == "partial" || mode == "series" || mode == "solve") {
        text = req.str("input");
    } else if (mode == "topic") {
        text = req.str("f");
        if (text.empty()) text = req.str("F");
        indep = "x";
    } else {
        return r;
    }
    if (text.empty()) return r;
    try {
        ode::Ex parsed = (mode == "topic")
                             ? ode::parseExpr(text)
                             : ode::parseODEExpr(text, indep, nullptr, {indep, "e", "pi"});
        const std::string canonical = ode::toPlain(parsed);
        if (!sameIgnoringWhitespace(canonical, text)) r.interpretedAs = canonical;
    } catch (...) {
        // The solver already reported the parse failure; no notice to add.
    }
    return r;
}

std::string errorJson(const std::string& code, const std::string& detail = "") {
    std::string out = "{\"ok\":false,\"mode\":\"ode\"";
    if (!code.empty()) out += ",\"error_code\":" + q(code);
    if (!detail.empty()) out += ",\"error_detail\":" + q(detail);
    out += "}";
    return out;
}

} // namespace

extern "C" {

ODE_API const char* ode_core_version(void) { return "1.0.0"; }

ODE_API char* ode_solve(const char* request_json) {
    std::string out;
    try {
        if (!request_json) throw ode::EngineError("empty_request", "empty request");
        const std::string body(request_json);
        JsonParser parser(body);
        JVal req = parser.value();
        // A request must be exactly one JSON value; trailing bytes are a
        // malformed request, not silently ignored.
        parser.ws();
        if (parser.i != body.size())
            throw ode::EngineError("bad_request", "trailing characters after JSON request");
        const std::string mode = req.str("mode", "ode");
        if (mode == "sample" || mode == "domain" || mode == "field" ||
            mode == "ode_trajectory" || mode == "surface" ||
            mode == "implicit_3d" || mode == "curve_3d" ||
            mode == "param_surface_3d" || mode == "geom_scene_2d") {
            out = graphResultJson(req, mode);
        } else {
            out = resultJson(handle(req));
        }
    } catch (const ode::EngineError& e) {
        out = errorJson(e.code.empty() ? "unavailable" : e.code, e.detail);
    } catch (const ode::OverflowError& e) {
        out = errorJson("integer_overflow", e.what());
    } catch (const std::exception& e) {
        out = errorJson("bad_request", e.what());
    } catch (...) {
        out = errorJson("unavailable");
    }
    out = sanitizeUtf8(out);
    char* buf = (char*)std::malloc(out.size() + 1);
    if (!buf) return nullptr;
    std::memcpy(buf, out.c_str(), out.size() + 1);
    return buf;
}

ODE_API void ode_free(char* text) { std::free(text); }

} // extern "C"
