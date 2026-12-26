// Google Benchmark targets for hot native kernels.
//
// Benchmarks measure runtime only; they are not a correctness oracle and are
// never registered with CTest.  Build with -DODE_BUILD_BENCHMARKS=ON after
// pointing INFINIT_BENCHMARK_DIR at a local Google Benchmark checkout (or the
// SHA-256-verified source tree in CI).
// SPDX-License-Identifier: Apache-2.0
#include <benchmark/benchmark.h>

#include "calc_kernel/c_api.h"
#include "infinit_assistant_core.h"
#include "odecore.h"

#include <string>

namespace {

void solveRequest(benchmark::State& state, const char* request) {
    for (auto _ : state) {
        char* raw = ode_solve(request);
        benchmark::DoNotOptimize(raw);
        if (raw) ode_free(raw);
        benchmark::ClobberMemory();
    }
}

} // namespace

static void BM_OdeFirstOrder(benchmark::State& state) {
    solveRequest(state, "{\"mode\":\"ode\",\"input\":\"y' + y/x = x^2\",\"lang\":\"en\"}");
}
BENCHMARK(BM_OdeFirstOrder);

static void BM_OdeSecondOrder(benchmark::State& state) {
    solveRequest(state, "{\"mode\":\"ode\",\"input\":\"y'' + 3*y' + 2*y = ln(x)\",\"lang\":\"en\"}");
}
BENCHMARK(BM_OdeSecondOrder);

static void BM_CalculusIntegral(benchmark::State& state) {
    solveRequest(state, "{\"mode\":\"integral\",\"input\":\"x^2*sin(x)\",\"lang\":\"en\"}");
}
BENCHMARK(BM_CalculusIntegral);

static void BM_CalculusLimit(benchmark::State& state) {
    solveRequest(state, "{\"mode\":\"limit\",\"input\":\"(1+1/x)^x\",\"x\":\"x\",\"point\":\"inf\",\"lang\":\"en\"}");
}
BENCHMARK(BM_CalculusLimit);

static void BM_LinalgExactLU(benchmark::State& state) {
    solveRequest(state, "{\"mode\":\"topic\",\"topic\":\"linalg_lu\",\"matrix\":\"4, -2, 1; -2, 4, -2; 1, -2, 4\",\"lang\":\"en\"}");
}
BENCHMARK(BM_LinalgExactLU);

static void BM_LinalgNumericLU(benchmark::State& state) {
    solveRequest(state, "{\"mode\":\"topic\",\"topic\":\"linalg_numeric_lu\",\"matrix\":\"4, -2, 1; -2, 4, -2; 1, -2, 4\",\"lang\":\"en\"}");
}
BENCHMARK(BM_LinalgNumericLU);

static void BM_LinalgNumericSVD(benchmark::State& state) {
    solveRequest(state, "{\"mode\":\"topic\",\"topic\":\"linalg_numeric_svd\",\"matrix\":\"4, -2, 1, 0; -2, 4, -2, 1; 1, -2, 4, -2; 0, 1, -2, 4\",\"lang\":\"en\"}");
}
BENCHMARK(BM_LinalgNumericSVD);

static void BM_CalcKernelAuto(benchmark::State& state) {
    const char* request = "{\"expression\":\"x^2-5x+6=0\",\"action\":\"auto\",\"mode\":\"strict_exact\",\"x\":\"x\"}";
    for (auto _ : state) {
        const char* raw = calc_kernel_eval_json(request);
        benchmark::DoNotOptimize(raw);
        if (raw) calc_kernel_free_string(raw);
        benchmark::ClobberMemory();
    }
}
BENCHMARK(BM_CalcKernelAuto);

static void BM_HumanParser(benchmark::State& state) {
    const char* request = "{\"expression\":\"(x+1)^2/(x-2)\"}";
    for (auto _ : state) {
        const char* raw = calc_kernel_parse_human_json(request);
        benchmark::DoNotOptimize(raw);
        if (raw) calc_kernel_free_string(raw);
        benchmark::ClobberMemory();
    }
}
BENCHMARK(BM_HumanParser);

static void BM_AssistantBridgeRead(benchmark::State& state) {
    const char* request = "{\"version\":1,\"backend\":\"ode\",\"input\":\"y' = y\"}";
    for (auto _ : state) {
        char* raw = infinit_core_read_json(request, nullptr);
        benchmark::DoNotOptimize(raw);
        if (raw) infinit_free_result(raw);
        benchmark::ClobberMemory();
    }
}
BENCHMARK(BM_AssistantBridgeRead);

BENCHMARK_MAIN();
