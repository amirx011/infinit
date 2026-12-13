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

namespace {

#include "api/tiny_json.inc"
#include "api/json_helpers.inc"
#include "api/graph_json.inc"
#include "api/result_json.inc"
#include "api/request_handling.inc"
#include "api/response_polish.inc"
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
