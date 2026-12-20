#include "infinit_llm.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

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

class ByteWriter {
public:
    void u32(uint32_t value) {
        for (int i = 0; i < 4; ++i) data.push_back(static_cast<char>((value >> (8 * i)) & 0xFF));
    }
    void u64(uint64_t value) {
        for (int i = 0; i < 8; ++i) data.push_back(static_cast<char>((value >> (8 * i)) & 0xFF));
    }
    void str(const std::string& value) {
        u64(value.size());
        data += value;
    }
    void kv_string(const std::string& key, const std::string& value) {
        str(key);
        u32(8);  // GGUF_TYPE_STRING
        str(value);
    }
    void kv_u32(const std::string& key, uint32_t value) {
        str(key);
        u32(4);  // GGUF_TYPE_UINT32
        u32(value);
    }
    std::string data;
};

std::filesystem::path temp_dir() {
    const auto dir = std::filesystem::temp_directory_path() /
                     "infinit_llm_inspect_test";
    std::error_code ec;
    std::filesystem::remove_all(dir, ec);
    std::filesystem::create_directories(dir, ec);
    return dir;
}

void write_file(const std::filesystem::path& path, const std::string& bytes) {
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    out.close();
}

std::string minimal_gguf(uint32_t version = 3, bool with_meta = true) {
    ByteWriter w;
    w.data += "GGUF";
    w.u32(version);
    w.u64(0);  // n_tensors
    w.u64(with_meta ? 4 : 0);
    if (with_meta) {
        w.kv_string("general.architecture", "qwen3");
        w.kv_u32("general.file_type", 15);
        w.kv_u32("qwen3.context_length", 40960);
        w.kv_string("tokenizer.chat_template", "{{ \"hello\" }}\n");
    }
    return w.data;
}

std::string inspect(const std::filesystem::path& path) {
    char* raw = infinit_llm_inspect_gguf_json(path.string().c_str());
    CHECK(raw != nullptr);
    if (raw == nullptr) return {};
    const std::string json(raw);
    infinit_llm_free_string(raw);
    CHECK(json.front() == '{');
    CHECK(json.back() == '}');
    return json;
}

void test_inspect_valid_gguf() {
    const auto dir = temp_dir();
    const auto path = dir / "valid.gguf";
    write_file(path, minimal_gguf());
    const std::string json = inspect(path);
    CHECK(json.find("\"valid\":true") != std::string::npos);
    CHECK(json.find("\"architecture\":\"qwen3\"") != std::string::npos);
    CHECK(json.find("\"quantization\":\"Q4_K_M\"") != std::string::npos);
    CHECK(json.find("\"context_length\":40960") != std::string::npos);
    CHECK(json.find("\"has_chat_template\":true") != std::string::npos);
    CHECK(json.find("\"chat_template\":\"{{ \\\"hello\\\" }}\\n\"") != std::string::npos);
    CHECK(json.find("\"is_split\":false") != std::string::npos);
    CHECK(json.find("\"split_index\":0") != std::string::npos);
    CHECK(json.find("\"split_count\":1") != std::string::npos);
    CHECK(json.find("\"file_size_bytes\":") != std::string::npos);
    CHECK(json.find("\"error\":null") != std::string::npos);
}

void test_inspect_rejects_bad_files() {
    const auto dir = temp_dir();
    const auto random_path = dir / "random.bin";
    write_file(random_path, std::string("\x01\x02\x03\x04not a gguf model", 22));
    const std::string random_json = inspect(random_path);
    CHECK(random_json.find("\"valid\":false") != std::string::npos);
    CHECK(random_json.find("\"error\":\"invalid_magic\"") != std::string::npos);

    const auto v1_path = dir / "v1.gguf";
    write_file(v1_path, minimal_gguf(1, true));
    const std::string v1_json = inspect(v1_path);
    CHECK(v1_json.find("\"valid\":false") != std::string::npos);
    CHECK(v1_json.find("\"error\":\"unsupported_version\"") != std::string::npos);

    const std::string missing_json = inspect(dir / "absent.gguf");
    CHECK(missing_json.find("\"valid\":false") != std::string::npos);
    CHECK(missing_json.find("\"error\":\"file_not_found\"") != std::string::npos);

    char* null_json = infinit_llm_inspect_gguf_json(nullptr);
    CHECK(null_json != nullptr);
    if (null_json != nullptr) {
        CHECK(std::string(null_json).find("\"valid\":false") != std::string::npos);
        infinit_llm_free_string(null_json);
    }
}

void test_inspect_split_gguf() {
    const auto dir = temp_dir();
    const auto first = dir / "model-00001-of-00002.gguf";
    write_file(first, minimal_gguf());
    const std::string missing = inspect(first);
    CHECK(missing.find("\"valid\":false") != std::string::npos);
    CHECK(missing.find("\"is_split\":true") != std::string::npos);
    CHECK(missing.find("\"split_index\":0") != std::string::npos);
    CHECK(missing.find("\"split_count\":2") != std::string::npos);
    CHECK(missing.find("\"error\":\"missing_split_shards\"") != std::string::npos);

    write_file(dir / "model-00002-of-00002.gguf", minimal_gguf());
    const std::string complete = inspect(first);
    CHECK(complete.find("\"valid\":true") != std::string::npos);
    CHECK(complete.find("\"is_split\":true") != std::string::npos);
    CHECK(complete.find("\"split_index\":0") != std::string::npos);
    CHECK(complete.find("\"split_count\":2") != std::string::npos);

    // A staged `.part` file keeps split detection while the downloader
    // validates it before the atomic rename.
    const auto staged = dir / "model-00001-of-00002.gguf.part";
    write_file(staged, minimal_gguf());
    const std::string staged_json = inspect(staged);
    CHECK(staged_json.find("\"valid\":true") != std::string::npos);
    CHECK(staged_json.find("\"is_split\":true") != std::string::npos);
    CHECK(staged_json.find("\"split_count\":2") != std::string::npos);
    CHECK(complete.find("\"error\":null") != std::string::npos);
}

void test_real_model_chunking_and_reset() {
    const char* model = std::getenv("INFINIT_LLM_TEST_MODEL");
    if (model == nullptr || model[0] == '\0') {
        std::printf(
            "test_infinit_llm: real-model gate skipped "
            "(set INFINIT_LLM_TEST_MODEL)\n");
        return;
    }

    infinit_llm_params_t params{};
    params.n_ctx = 2048;
    params.n_threads = 2;
    params.n_batch = 64;
    params.temperature = 0.0f;
    params.top_p = 0.9f;
    params.seed = 7;

    infinit_llm_ctx_t* ctx = nullptr;
    const int32_t create_rc = infinit_llm_create(model, &params, &ctx);
    CHECK(create_rc == INFINIT_LLM_OK);
    if (create_rc != INFINIT_LLM_OK || ctx == nullptr) return;

    CHECK(infinit_llm_set_system_prefix(ctx, "System: answer briefly.") ==
          INFINIT_LLM_OK);
    const int32_t prefix = infinit_llm_test_n_prefix(ctx);
    CHECK(prefix > 0);

    // 700 tokens with n_batch=64 exercises multi-chunk eval_tokens().
    CHECK(infinit_llm_test_eval_tokens(ctx, 700, 1) == INFINIT_LLM_OK);
    CHECK(infinit_llm_test_n_past(ctx) == prefix + 700);

    // A successful partial trim keeps the prefix without re-evaluating it.
    CHECK(infinit_llm_session_reset(ctx) == INFINIT_LLM_OK);
    CHECK(infinit_llm_test_n_past(ctx) == prefix);

    // Force the hybrid/recurrent fallback: clear the cache and replay the
    // stored prefix tokens.
    CHECK(infinit_llm_test_eval_tokens(ctx, 96, 1) == INFINIT_LLM_OK);
    CHECK(infinit_llm_test_force_reset_fallback(ctx, 1) == INFINIT_LLM_OK);
    CHECK(infinit_llm_session_reset(ctx) == INFINIT_LLM_OK);
    CHECK(infinit_llm_test_n_past(ctx) == prefix);
    CHECK(infinit_llm_test_n_prefix(ctx) == prefix);
    CHECK(infinit_llm_test_force_reset_fallback(ctx, 0) == INFINIT_LLM_OK);

    CHECK(infinit_llm_test_sampler_init(ctx) == INFINIT_LLM_OK);

    // End-to-end smoke: one short generation after the reset fallback.
    // Stop sequences keep the open-ended math model to a few tokens so the
    // completion path is reached deterministically.
    CHECK(infinit_llm_generate_begin(ctx, "hi", nullptr, "[\"\\n\", \",\", \".\"]") ==
          INFINIT_LLM_OK);
    char out[512];
    int32_t written = 0;
    int32_t step = INFINIT_LLM_STEP_ERROR;
    for (int i = 0; i < 512; ++i) {
        step = infinit_llm_generate_step(ctx, out, sizeof(out), &written);
        CHECK(step == INFINIT_LLM_STEP_TOKEN ||
              step == INFINIT_LLM_STEP_EOS ||
              step == INFINIT_LLM_STEP_CANCELLED);
        if (step != INFINIT_LLM_STEP_TOKEN) break;
    }
    CHECK(step == INFINIT_LLM_STEP_EOS);

    // Once generation ends the session must be released: switching routes
    // installs a new prefix before the next generate_begin().
    CHECK(infinit_llm_set_system_prefix(ctx, "System: tools enabled.") ==
          INFINIT_LLM_OK);
    CHECK(infinit_llm_set_system_prefix(ctx, "System: answer briefly.") ==
          INFINIT_LLM_OK);
    infinit_llm_destroy(ctx);
}

}  // namespace

int main() {
    test_free_string_null();
    test_device_caps_json();
    test_create_invalid_args();
    test_null_context_safety();
    test_params_validation();
    test_inspect_valid_gguf();
    test_inspect_rejects_bad_files();
    test_inspect_split_gguf();
    test_real_model_chunking_and_reset();

    if (g_failures != 0) {
        std::fprintf(stderr, "test_infinit_llm: %d failure(s)\n", g_failures);
        return 1;
    }
    std::printf("test_infinit_llm: OK\n");
    return 0;
}
