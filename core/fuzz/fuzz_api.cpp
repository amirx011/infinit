// Time-boxed fuzz driver for the JSON C ABI.
//
// Build it against the sanitizer build (see scripts/audit/fuzz_api.sh).  The
// driver never inspects the maths: it only requires that ode_solve returns a
// JSON object for every input, so ASan/UBSan see parser and solver paths that
// the fixed corpora do not reach.
#include "odecore.h"

#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <memory>
#include <random>
#include <string>
#include <thread>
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

std::string topicRequest(std::mt19937_64& rng, const std::string& e) {
    // Every topic family: ODE application, linear algebra, geometry, series and
    // the curriculum workbenches.  Topic requests are the widest ABI surface,
    // so the fuzzer spends a whole mode on them.
    static const char* const topics[] = {
        "growth_decay",   "cooling",          "logistic",
        "mixing",         "spring_mass",      "damped_oscillation",
        "circuit",        "falling_body",     "pde_first_order",
        "pde_classify",   "pde_characteristics", "pde_separation",
        "heat",           "wave",             "laplace_pde",
        "series_power",   "series_frobenius", "special_legendre",
        "special_bessel", "special_series",   "laplace",
        "inverse_laplace", "convolution",     "fourier_series",
        "fourier_transform", "euler",         "rk4",
        "multistep",      "heun",             "phase_portrait",
        "critical_points", "predator_prey",   "linear_system",
        "matrix_eigen",   "system_theory",    "bvp_two_point",
        "sturm_liouville", "geom_line_2d",    "geom_triangle_solver",
        "geom_solids_3d", "geom_conic_classify", "geom_surface_curvature",
        "linalg_rank",    "linalg_eigen",     "linalg_svd",
        "linalg_lp",      "special_series",   "nope"};
    static const char* const fields[] = {
        "x", "y", "t", "t0", "t1", "k", "room", "r", "n", "a", "b", "c",
        "var", "point", "points", "matrix", "matrix_b", "m", "g", "input"};
    std::string out = "{\"mode\":\"topic\",\"topic\":\"";
    out += topics[rng() % (sizeof(topics) / sizeof(topics[0]))];
    out += "\",\"lang\":\"";
    out += (rng() % 2) ? "en" : "fa";
    out += "\"";
    if (rng() % 2) out += ",\"x\":\"x\",\"y\":\"y\"";
    const int fieldsCount = 1 + static_cast<int>(rng() % 5);
    for (int i = 0; i < fieldsCount; ++i) {
        out += ",\"";
        out += fields[rng() % (sizeof(fields) / sizeof(fields[0]))];
        out += "\":\"";
        out += e;
        out += "\"";
    }
    out += "}";
    return out;
}

// Modes that the fuzzer reaches through case 11: the symbolic and calculus
// entry points that the ODE corpus never touches.  Each one gets only its
// required keys, so the parser's own defaults are exercised too.
std::string calculusRequest(std::mt19937_64& rng, const std::string& e) {
    static const int kinds = 12;
    const int order = static_cast<int>(rng() % 31);
    switch (rng() % kinds) {
        case 0:
            return "{\"mode\":\"solve\",\"input\":\"" + e + "\",\"x\":\"x\"}";
        case 1:
            return "{\"mode\":\"limit\",\"input\":\"" + e +
                   "\",\"point\":\"" + std::to_string((int)(rng() % 9) - 4) +
                   "\",\"side\":\"" + ((rng() % 2) ? "both" : "left") + "\"}";
        case 2:
            return "{\"mode\":\"continuity\",\"input\":\"" + e +
                   "\",\"point\":\"0\"}";
        case 3:
            return "{\"mode\":\"series\",\"input\":\"" + e + "\",\"n\":\"n\"}";
        case 4:
            return "{\"mode\":\"partial\",\"input\":\"" + e +
                   "\",\"vars\":[\"x\",\"y\"],\"point\":[1,2]}";
        case 5:
            return "{\"mode\":\"taylor\",\"input\":\"" + e +
                   "\",\"order\":" + std::to_string(order) + "}";
        case 6:
            return "{\"mode\":\"mvt\",\"input\":\"" + e + "\",\"a\":0,\"b\":1}";
        case 7:
            return "{\"mode\":\"cauchy\",\"input\":\"" + e +
                   "\",\"g\":\"x^2\",\"a\":0,\"b\":1}";
        case 8:
            return "{\"mode\":\"lhopital\",\"input\":\"" + e + "\",\"g\":\"x\"}";
        case 9:
            return "{\"mode\":\"orthogonal\",\"input\":\"" + e +
                   "\",\"c\":\"c\"}";
        case 10:
            return "{\"mode\":\"oblique\",\"input\":\"" + e +
                   "\",\"angle\":" + std::to_string(rng() % 180) + "}";
        default:
            return "{\"mode\":\"ode_trajectory\",\"input\":\"" + e +
                   "\",\"curves\":" + std::to_string(rng() % 50) + "}";
    }
}

std::string request(std::mt19937_64& rng, const std::string& input) {
    std::uniform_int_distribution<int> modePick(0, 18);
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
        case 11:
            return calculusRequest(rng, e);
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

using ActivityClock = std::atomic<long long>;

long long steady_now_ns() {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(
               std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

// One worker's loop. Each thread owns its RNG, its output file and its
// iteration count, so the only shared state is the engine itself, which is
// exactly what the threaded run is meant to stress.
int worker(long seconds, long callTimeout, bool useAlarm, uint64_t seed,
           const std::string& lastPath, long long* iterations,
           ActivityClock* lastActivity) {
    std::mt19937_64 rng(seed);
    const auto start = std::chrono::steady_clock::now();
    std::ofstream last(lastPath, std::ios::trunc);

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
        last << "iter " << *iterations << "\n" << payload << "\n";
        last.flush();

        if (lastActivity != nullptr) {
            lastActivity->store(steady_now_ns(), std::memory_order_relaxed);
        }
        if (useAlarm) alarm(static_cast<unsigned>(callTimeout));
        char* response = ode_solve(payload.c_str());
        if (useAlarm) alarm(0);
        if (lastActivity != nullptr) {
            lastActivity->store(steady_now_ns(), std::memory_order_relaxed);
        }
        if (!response) {
            std::fprintf(stderr, "null response at iteration %lld\n", *iterations);
            return 2;
        }
        if (response[0] != '{') {
            std::fprintf(stderr, "non-object response at iteration %lld: %.80s\n",
                         *iterations, response);
            ode_free(response);
            return 3;
        }
        ode_free(response);
        ++*iterations;
    }
    return 0;
}

int run(long seconds, long callTimeout, long threads, uint64_t seed,
        const std::string& lastFile) {
    const auto start = std::chrono::steady_clock::now();
    std::vector<long long> counts(static_cast<size_t>(threads), 0);
    std::vector<int> codes(static_cast<size_t>(threads), 0);
    std::unique_ptr<ActivityClock[]> lastActivity;
    if (threads > 1) {
        lastActivity =
            std::make_unique<ActivityClock[]>(static_cast<size_t>(threads));
        const long long now = steady_now_ns();
        for (long i = 0; i < threads; ++i) {
            lastActivity[static_cast<size_t>(i)].store(now,
                                                       std::memory_order_relaxed);
        }
    }
    std::atomic<bool> done{false};
    std::thread watchdog;
    if (threads > 1) {
        // SIGALRM is process-wide, so a threaded hang needs a watchdog. Each
        // worker touches its own lastActivity slot before and after every
        // call; if any one thread never returns, or the whole run overruns
        // its budget, the process exits promptly with a non-zero status
        // instead of waiting for CI's job timeout.
        const long long callBudgetNs =
            (static_cast<long long>(callTimeout > 0 ? callTimeout : 1) + 2LL) *
            1000000000LL;
        const long long totalBudgetNs =
            (static_cast<long long>(seconds > 0 ? seconds : 1) +
             (callTimeout > 0 ? callTimeout : 1) + 2LL) *
            1000000000LL;
        watchdog = std::thread([&, callBudgetNs, totalBudgetNs, threads] {
            const long long watchdogStart = steady_now_ns();
            while (!done.load(std::memory_order_relaxed)) {
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
                if (done.load(std::memory_order_relaxed)) break;
                const long long now = steady_now_ns();
                long stalledWorker = -1;
                for (long i = 0; i < threads; ++i) {
                    const long long idle =
                        now - lastActivity[static_cast<size_t>(i)].load(
                                  std::memory_order_relaxed);
                    if (idle > callBudgetNs) {
                        stalledWorker = i;
                        break;
                    }
                }
                const bool stalled = stalledWorker >= 0;
                const bool overrun = now - watchdogStart > totalBudgetNs;
                if (stalled || overrun) {
                    char message[128];
                    if (stalled) {
                        std::snprintf(
                            message, sizeof message,
                            "fuzz: call timeout in multi-thread mode "
                            "(worker %ld)\n",
                            stalledWorker);
                    } else {
                        std::snprintf(
                            message, sizeof message,
                            "fuzz: run timeout in multi-thread mode\n");
                    }
                    (void)!write(STDERR_FILENO, message, std::strlen(message));
                    _exit(5);
                }
            }
        });
    }
    std::vector<std::thread> pool;
    pool.reserve(static_cast<size_t>(threads));
    for (long i = 0; i < threads; ++i) {
        const std::string path =
            threads == 1 ? lastFile : lastFile + "." + std::to_string(i);
        // A distinct seed per worker keeps the streams independent while the
        // run stays reproducible from one --seed value.
        const uint64_t workerSeed = seed + static_cast<uint64_t>(i) * 0x9e3779b9ULL;
        pool.emplace_back([&, i, path, workerSeed] {
            codes[static_cast<size_t>(i)] =
                worker(seconds, callTimeout, threads == 1, workerSeed, path,
                       &counts[static_cast<size_t>(i)],
                       threads > 1
                           ? &lastActivity[static_cast<size_t>(i)]
                           : nullptr);
        });
    }
    for (auto& t : pool) t.join();
    done.store(true, std::memory_order_relaxed);
    if (watchdog.joinable()) watchdog.join();

    long long iterations = 0;
    int code = 0;
    for (long i = 0; i < threads; ++i) {
        iterations += counts[static_cast<size_t>(i)];
        if (codes[static_cast<size_t>(i)] != 0 && code == 0)
            code = codes[static_cast<size_t>(i)];
    }
    std::printf("fuzz: %lld iterations, seed %llu, %ld thread(s), %.1fs\n",
                iterations, static_cast<unsigned long long>(seed), threads,
                std::chrono::duration<double>(std::chrono::steady_clock::now() -
                                              start)
                    .count());
    return code;
}

}  // namespace

int main(int argc, char** argv) {
    long seconds = 60;
    long callTimeout = 30;
    long threads = 1;
    uint64_t seed = 0x9e3779b97f4a7c15ULL;
    std::string lastFile;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--seconds" && i + 1 < argc) seconds = std::atol(argv[++i]);
        else if (arg == "--seed" && i + 1 < argc)
            seed = std::strtoull(argv[++i], nullptr, 0);
        else if (arg == "--call-timeout" && i + 1 < argc)
            callTimeout = std::atol(argv[++i]);
        else if (arg == "--threads" && i + 1 < argc) {
            threads = std::atol(argv[++i]);
            if (threads < 1) threads = 1;
        } else if (arg == "--last-file" && i + 1 < argc)
            lastFile = argv[++i];
    }
    if (lastFile.empty()) {
        // A pid-scoped default lets two fuzz runs share /tmp without one
        // truncating the other's reproduction file.
        lastFile = "/tmp/infinit-fuzz-last." + std::to_string(getpid()) + ".txt";
    }
    if (threads == 1) {
        // SIGALRM is process-wide, so it can only time a single worker.
        std::signal(SIGALRM, onCallTimeout);
    }

    return run(seconds, callTimeout, threads, seed, lastFile);
}
