#include "infinit_llm.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

namespace {

int g_failures = 0;

#define CHECK(cond)                                                            \
    do {                                                                       \
        if (!(cond)) {                                                         \
            std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__,       \
                         #cond);                                               \
            ++g_failures;                                                      \
        }                                                                      \
    } while (0)

void test_free_string_null() {
    infinit_llm_free_string(nullptr);
}

void test_device_caps_json() {
    char* raw = infinit_llm_device_caps_json();
    CHECK(raw != nullptr);
    if (raw == nullptr) return;
    const std::string json(raw);
    CHECK(json.find("\"total_ram_mb\":") != std::string::npos);
    CHECK(json.find("\"avail_ram_mb\":") != std::string::npos);
    CHECK(json.find("\"cpu_cores\":") != std::string::npos);
    CHECK(json.find("\"vulkan\":") != std::string::npos);
    CHECK(json.front() == '{');
    CHECK(json.back() == '}');
    infinit_llm_free_string(raw);
}

void test_create_invalid_args() {
    infinit_llm_ctx_t* ctx = reinterpret_cast<infinit_llm_ctx_t*>(0x1);
    CHECK(infinit_llm_create(nullptr, nullptr, &ctx) == INFINIT_LLM_ERR_INVALID_ARG);
    CHECK(ctx == nullptr);

    infinit_llm_params_t params{};
    params.n_ctx = 512;
    params.n_threads = 1;
    params.n_batch = 64;
    params.temperature = 0.2f;
    params.top_p = 0.9f;
    params.seed = 7;

    ctx = nullptr;
    CHECK(infinit_llm_create("", &params, &ctx) == INFINIT_LLM_ERR_INVALID_ARG);
    CHECK(ctx == nullptr);
    CHECK(infinit_llm_create("/path/that/does/not/exist.gguf", &params, &ctx) !=
          INFINIT_LLM_OK);
    CHECK(ctx == nullptr);
}

void test_null_context_safety() {
    CHECK(infinit_llm_set_system_prefix(nullptr, "system") ==
          INFINIT_LLM_ERR_INVALID_ARG);
    CHECK(infinit_llm_session_reset(nullptr) == INFINIT_LLM_ERR_INVALID_ARG);
    CHECK(infinit_llm_generate_begin(nullptr, "hi", nullptr, nullptr) ==
          INFINIT_LLM_ERR_INVALID_ARG);
    int32_t written = 99;
    CHECK(infinit_llm_generate_step(nullptr, nullptr, 0, &written) ==
          INFINIT_LLM_STEP_ERROR);
    CHECK(written == 0);
    infinit_llm_cancel(nullptr);
    infinit_llm_destroy(nullptr);
}

void test_params_validation() {
    infinit_llm_params_t params{};
    params.n_ctx = -5;
    params.n_threads = 0;
    params.n_batch = 0;
    params.temperature = -1.0f;
    params.top_p = 2.0f;
    params.seed = -1;

    infinit_llm_ctx_t* ctx = nullptr;
    // A missing file must fail cleanly after validation, never crash.
    const int32_t rc = infinit_llm_create("/nonexistent/model.gguf", &params, &ctx);
    CHECK(rc == INFINIT_LLM_ERR_MODEL_LOAD);
    CHECK(ctx == nullptr);
}

}  // namespace

int main() {
    test_free_string_null();
    test_device_caps_json();
    test_create_invalid_args();
    test_null_context_safety();
    test_params_validation();

    if (g_failures != 0) {
        std::fprintf(stderr, "test_infinit_llm: %d failure(s)\n", g_failures);
        return 1;
    }
    std::printf("test_infinit_llm: OK\n");
    return 0;
}
