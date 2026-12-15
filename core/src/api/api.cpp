// Infinit Lab — JSON API on top of the native solver.
// SPDX-License-Identifier: Apache-2.0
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

#include "api/internal.hpp"

using namespace api_detail;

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
