// Time-boxed fuzz driver for the JSON C ABI.
//
// Build it against the sanitizer build (see scripts/audit/fuzz_api.sh).  The
// driver never inspects the maths: it only requires that ode_solve returns a
// JSON object for every input, so ASan/UBSan see parser and solver paths that
// the fixed corpora do not reach.
#include "odecore.h"

#include <chrono>
#include <csignal>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <random>
#include <string>
#include <unistd.h>
#include <vector>

namespace {

// A single request that never returns used to stall the whole session.  The
// payload is written just before the call, so the alarm handler can exit and
// the runner can classify iteration N as a hang.
void onCallTimeout(int) {
    const char message[] = "call timeout\n";
    (void)!write(STDERR_FILENO, message, sizeof message - 1);
    _exit(4);
}

const std::vector<std::string> kSeeds = {
    "y' = y",
    "y' = x/y",
    "y' + y/x = x^2",
    "y' = y^2",
    "y' = (x^2+y^2)/(x*y)",
    "(2x+y) + (x+2y)*y' = 0",
    "y = x*y' + (y')^2",
    "y'' - 3y' + 2y = 0",
    "y'' + y = 1/x",
    "x^2*y'' + x*y' + y = 0",
    "y'' = 6x",
    "y' = sin(x*y)",
    "y'' + y = gamma(x)",
    "y = c*x + c^2",
    "2*x*cos(x^2)",
    "x^3*sin(x)",
    "sin(x)/x",
    "(x+y)dx + (x+2y)dy = 0",
};

const std::string kAlphabet =
    "0123456789xyzabc()+-*/^'=,. []{}<>|&!?%_\\\"\n\t"
    "e\u03c0\u221e\u221a\u222b\u0661\u0662\u06f1\u06f2\u00b2\u00b3\u00d7\u00f7";

std::string escape(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 8);
    for (unsigned char c : s) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\t': out += "\\t"; break;
            case '\r': out += "\\r"; break;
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
    return out;
}

std::string mutate(std::string text, std::mt19937_64& rng) {
    std::uniform_int_distribution<int> action(0, 5);
    std::uniform_int_distribution<size_t> pick(0, kAlphabet.size() - 1);
    std::uniform_int_distribution<int> count(1, 6);
    const int edits = count(rng);
    for (int i = 0; i < edits; ++i) {
        const size_t at = text.empty() ? 0 : rng() % (text.size() + 1);
        switch (action(rng)) {
            case 0:
                text.insert(at, 1, kAlphabet[pick(rng)]);
                break;
            case 1:
                if (at < text.size()) text.erase(at, 1);
                break;
            case 2:
                if (at < text.size()) text[at] = kAlphabet[pick(rng)];
                break;
            case 3:
                text.insert(at, std::string(pick(rng) % 40, '('));
                break;
            case 4:
                text.insert(at, std::string(pick(rng) % 40, ')'));
                break;
            default:
                if (!text.empty()) text.resize(rng() % (text.size() + 1));
                break;
        }
    }
    return text;
}

std::string randomText(std::mt19937_64& rng) {
    std::uniform_int_distribution<size_t> length(0, 120);
    std::uniform_int_distribution<size_t> pick(0, kAlphabet.size() - 1);
    std::string text;
    text.reserve(length(rng));
    for (size_t i = 0, n = length(rng); i < n; ++i)
        text += kAlphabet[pick(rng)];
    return text;
}

std::string geomTopicRequest(std::mt19937_64& rng, const std::string& e) {
    static const char* const topics[] = {
        "geom_line_2d",          "geom_triangle_solver",  "geom_triangle_centers",
        "geom_circle_theorems",  "geom_polygon_metrics",  "geom_similarity_ratios",
        "geom_solids_3d",        "geom_vectors_3d",       "geom_line_plane_3d",
        "geom_sphere_3d",        "geom_coords_convert",   "geom_curve_2d_diff",
        "geom_osculating_evolute", "geom_frenet_3d",      "geom_arc_reparam",
        "geom_isoclines",        "geom_phase_geometry",   "geom_transform_2d",
        "geom_transform_3d",     "geom_conic_classify",   "geom_quadric_classify",
        "geom_quadratic_form",   "geom_least_squares_fit", "geom_surface_tangent",
        "geom_first_fundamental", "geom_second_fundamental", "geom_surface_curvature",
        "geom_surface_curves",   "geom_christoffel",      "geom_geodesics",
        "geom_projective_2d",    "geom_barycentric",      "geom_resultant_elim",
        "geom_bezier_spline",    "geom_voronoi_delaunay"};
    static const char* const keys[] = {
        "x",   "y",      "z",     "r",    "f",     "p",      "q",
        "m",   "a",      "b",     "c",    "d",     "at",     "t0",
        "t1",  "var",    "n",     "h",    "line",  "points", "weights",
        "case", "givens", "solid", "system", "form", "steps"};
    std::string out = "{\"mode\":\"topic\",\"topic\":\"";
    out += topics[rng() % (sizeof(topics) / sizeof(topics[0]))];
    out += "\",\"lang\":\"en\"";
    const int fields = 1 + static_cast<int>(rng() % 4);
    for (int i = 0; i < fields; ++i) {
        out += ",\"";
        out += keys[rng() % (sizeof(keys) / sizeof(keys[0]))];
        out += "\":\"";
        out += e;
        out += "\"";
    }
    out += "}";
    return out;
}

std::string geomSceneRequest(std::mt19937_64& rng, const std::string& e) {
    static const char* const scenes[] = {"curve", "evolute", "isoclines",
                                         "phase", "nope"};
    static const char* const forms[] = {"parametric", "explicit", "polar",
                                        "nope"};
    std::string out = "{\"mode\":\"geom_scene_2d\",\"scene\":\"";
    out += scenes[rng() % (sizeof(scenes) / sizeof(scenes[0]))];
    out += "\"";
    if (rng() % 2) {
        out += ",\"form\":\"";
        out += forms[rng() % (sizeof(forms) / sizeof(forms[0]))];
        out += "\"";
    }
    if (rng() % 2) out += ",\"x\":\"" + e + "\"";
    if (rng() % 2) out += ",\"y\":\"" + e + "\"";
    if (rng() % 3 == 0) out += ",\"r\":\"" + e + "\"";
    if (rng() % 3 == 0) out += ",\"f\":\"" + e + "\"";
    if (rng() % 3 == 0) out += ",\"p\":\"" + e + "\"";
    if (rng() % 3 == 0) out += ",\"q\":\"" + e + "\"";
    if (rng() % 3 == 0) out += ",\"m\":\"" + e + "\"";
    out += ",\"samples\":" + std::to_string(rng() % 400);
    out += "}";
    return out;
}

std::string implicitMeshRequest(std::mt19937_64& rng, const std::string& e) {
    std::string out = "{\"mode\":\"implicit_3d\",\"input\":\"" + e + "\"";
    if (rng() % 2) out += ",\"x\":\"x\"";
    if (rng() % 2) out += ",\"y\":\"y\"";
    if (rng() % 2) out += ",\"z\":\"z\"";
    out += ",\"xmin\":" + std::to_string((int)(rng() % 9) - 4);
    out += ",\"xmax\":" + std::to_string((int)(rng() % 9) + 1);
    out += ",\"ymin\":" + std::to_string((int)(rng() % 9) - 4);
    out += ",\"ymax\":" + std::to_string((int)(rng() % 9) + 1);
    out += ",\"zmin\":" + std::to_string((int)(rng() % 9) - 4);
    out += ",\"zmax\":" + std::to_string((int)(rng() % 9) + 1);
    out += ",\"n\":" + std::to_string(rng() % 64);
    out += ",\"max_triangles\":" + std::to_string(rng() % 30000);
    out += "}";
    return out;
}

std::string surfaceRequest(std::mt19937_64& rng, const std::string& e) {
    std::string out = "{\"mode\":\"surface\",\"input\":\"" + e + "\"";
    out += ",\"xmin\":" + std::to_string((int)(rng() % 9) - 4);
    out += ",\"xmax\":" + std::to_string((int)(rng() % 9) + 1);
    out += ",\"ymin\":" + std::to_string((int)(rng() % 9) - 4);
    out += ",\"ymax\":" + std::to_string((int)(rng() % 9) + 1);
    out += ",\"nx\":" + std::to_string(rng() % 200);
    out += ",\"ny\":" + std::to_string(rng() % 200);
    out += "}";
    return out;
}

std::string curve3DRequest(std::mt19937_64& rng, const std::string& e) {
    std::string out = "{\"mode\":\"curve_3d\",\"input\":\"" + e + "\"";
    if (rng() % 2) out += ",\"y_expr\":\"" + e + "\"";
    if (rng() % 2) out += ",\"z_expr\":\"" + e + "\"";
    if (rng() % 2) out += ",\"var\":\"t\"";
    out += ",\"t0\":" + std::to_string((int)(rng() % 9) - 4);
    out += ",\"t1\":" + std::to_string((int)(rng() % 9) + 1);
    out += ",\"samples\":" + std::to_string(rng() % 2500);
    out += "}";
    return out;
}

std::string paramSurfaceRequest(std::mt19937_64& rng, const std::string& e) {
    std::string out = "{\"mode\":\"param_surface_3d\",\"input\":\"" + e + "\"";
    if (rng() % 2) out += ",\"y_expr\":\"" + e + "\"";
    if (rng() % 2) out += ",\"z_expr\":\"" + e + "\"";
    if (rng() % 2) out += ",\"u\":\"u\"";
    if (rng() % 2) out += ",\"v\":\"v\"";
    out += ",\"u0\":" + std::to_string((int)(rng() % 9) - 4);
    out += ",\"u1\":" + std::to_string((int)(rng() % 9) + 1);
    out += ",\"v0\":" + std::to_string((int)(rng() % 9) - 4);
    out += ",\"v1\":" + std::to_string((int)(rng() % 9) + 1);
    out += ",\"nu\":" + std::to_string(rng() % 120);
    out += ",\"nv\":" + std::to_string(rng() % 120);
    out += "}";
    return out;
}

std::string request(std::mt19937_64& rng, const std::string& input) {
    std::uniform_int_distribution<int> modePick(0, 17);
    const int mode = modePick(rng);
    const std::string e = escape(input);
    switch (mode) {
        case 0:
            return "{\"mode\":\"ode\",\"input\":\"" + e + "\",\"lang\":\"fa\"}";
        case 1:
            return "{\"mode\":\"ode\",\"input\":\"" + e +
                   "\",\"x\":\"t\",\"y\":\"u\"}";
        case 2:
            return "{\"mode\":\"integral\",\"input\":\"" + e + "\"}";
        case 3:
            return "{\"mode\":\"derivative\",\"input\":\"" + e +
                   "\",\"order\":" + std::to_string(rng() % 12) + "}";
        case 4:
            return "{\"mode\":\"envelope\",\"input\":\"" + e + "\",\"c\":\"c\"}";
        case 5:
            return "{\"mode\":\"tangent\",\"input\":\"" + e +
                   "\",\"at\":\"" + std::to_string((int)(rng() % 9) - 4) + "\"}";
        case 6:
            return "{\"mode\":\"wronskian\",\"functions\":[\"" + e + "\"]}";
        case 7:
            return "{\"mode\":\"parse\",\"input\":\"" + e + "\"}";
        case 8:
            return "{\"mode\":\"latex\",\"input\":\"" + e + "\"}";
        case 9:
            return "{\"mode\":\"field\",\"input\":\"" + e +
                   "\",\"cols\":" + std::to_string(rng() % 80) +
                   ",\"rows\":" + std::to_string(rng() % 80) + "}";
        case 10:
            return "{\"mode\":\"behaviour\",\"input\":\"" + e +
                   "\",\"xmin\":-3,\"xmax\":3}";
        case 12:
            return geomTopicRequest(rng, e);
        case 13:
            return geomSceneRequest(rng, e);
        case 14:
            return implicitMeshRequest(rng, e);
        case 15:
            return surfaceRequest(rng, e);
        case 16:
            return curve3DRequest(rng, e);
        case 17:
            return paramSurfaceRequest(rng, e);
        default: {
            // Deliberately broken JSON: missing quote, trailing comma, depth.
            std::string broken = "{\"mode\":\"ode\",\"input\":\"" + e;
            if (rng() % 2) broken += "\"";
            broken += rng() % 2 ? "}" : ",}";
            return broken;
        }
    }
}

}  // namespace

int main(int argc, char** argv) {
    long seconds = 60;
    long callTimeout = 30;
    uint64_t seed = 0x9e3779b97f4a7c15ULL;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--seconds" && i + 1 < argc) seconds = std::atol(argv[++i]);
        else if (arg == "--seed" && i + 1 < argc)
            seed = std::strtoull(argv[++i], nullptr, 0);
        else if (arg == "--call-timeout" && i + 1 < argc)
            callTimeout = std::atol(argv[++i]);
    }
    std::signal(SIGALRM, onCallTimeout);

    std::mt19937_64 rng(seed);
    const auto start = std::chrono::steady_clock::now();
    long long iterations = 0;
    std::ofstream last("/tmp/infinit-fuzz-last.txt", std::ios::trunc);

    while (true) {
        const double elapsed =
            std::chrono::duration<double>(std::chrono::steady_clock::now() - start)
                .count();
        if (elapsed >= static_cast<double>(seconds)) break;

        std::string input;
        if (rng() % 3 == 0) input = randomText(rng);
        else input = mutate(kSeeds[rng() % kSeeds.size()], rng);
        const std::string payload = request(rng, input);

        // Leave the exact input on disk before the call, so a sanitizer abort
        // is reproducible from the log plus this file.
        last.seekp(0);
        last << "iter " << iterations << "\n" << payload << "\n";
        last.flush();

        alarm(static_cast<unsigned>(callTimeout));
        char* response = ode_solve(payload.c_str());
        alarm(0);
        if (!response) {
            std::fprintf(stderr, "null response at iteration %lld\n", iterations);
            return 2;
        }
        if (response[0] != '{') {
            std::fprintf(stderr, "non-object response at iteration %lld: %.80s\n",
                         iterations, response);
            ode_free(response);
            return 3;
        }
        ode_free(response);
        ++iterations;
    }

    std::printf("fuzz: %lld iterations, seed %llu, %.1fs\n", iterations,
                static_cast<unsigned long long>(seed),
                std::chrono::duration<double>(std::chrono::steady_clock::now() -
                                              start)
                    .count());
    return 0;
}
