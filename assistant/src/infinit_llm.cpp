#include "infinit_llm.h"

#include "llama.h"

#include <algorithm>
#include <atomic>
#include <climits>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

struct infinit_llm_ctx {
    llama_model* model = nullptr;
    llama_context* lctx = nullptr;
    const llama_vocab* vocab = nullptr;

    infinit_llm_params_t params{};

    std::atomic<bool> cancelled{false};

    int32_t n_ctx = 0;
    int32_t n_past = 0;
    int32_t n_prefix = 0;
    bool prefix_logits_valid = false;
    bool logits_valid = false;

    llama_batch_ext* batch = nullptr;
    llama_sampler* sampler = nullptr;

    bool generating = false;
    bool finished = false;

    std::vector<llama_token> prefix_tokens;
#ifdef INFINIT_LLM_TESTING
    bool force_reset_fallback = false;
#endif
    std::vector<std::string> stops;
    std::string hold;
    std::string emit_queue;
};

namespace {

std::once_flag g_backend_once;

void init_backend_once() {
    std::call_once(g_backend_once, []() { llama_backend_init(); });
}

bool abort_callback(void* data) {
    auto* ctx = static_cast<infinit_llm_ctx_t*>(data);
    return ctx != nullptr && ctx->cancelled.load(std::memory_order_relaxed);
}

int32_t clamp_i32(int32_t value, int32_t fallback, int32_t low, int32_t high) {
    if (value <= 0) return fallback;
    return std::max(low, std::min(high, value));
}

float clamp_f32(float value, float fallback, float low, float high) {
    if (!(value > 0.0f)) return fallback;  // also rejects NaN
    return std::max(low, std::min(high, value));
}

int32_t status_from_process(int rc, const infinit_llm_ctx_t* ctx) {
    if (ctx->cancelled.load(std::memory_order_relaxed)) return INFINIT_LLM_ERR_CANCELLED;
    if (rc == 1) return INFINIT_LLM_ERR_CTX_FULL;
    if (rc == 2) return INFINIT_LLM_ERR_CANCELLED;
    if (rc < 0) return INFINIT_LLM_ERR_INTERNAL;
    return INFINIT_LLM_OK;
}

int32_t tokenize_text(
    const llama_vocab* vocab,
    const char* text,
    bool add_special,
    bool parse_special,
    std::vector<llama_token>& out
) {
    out.clear();
    if (text == nullptr) return INFINIT_LLM_ERR_INVALID_ARG;
    const size_t len = std::strlen(text);
    if (len > static_cast<size_t>(INT32_MAX)) return INFINIT_LLM_ERR_INVALID_ARG;

    // Probe first; llama_tokenize returns -needed when the buffer is too small.
    int32_t n = llama_tokenize(
        vocab, text, static_cast<int32_t>(len), nullptr, 0, add_special, parse_special);
    if (n == 0) return INFINIT_LLM_OK;
    if (n < 0) n = -n;
    if (n == INT32_MIN || n < 0) return INFINIT_LLM_ERR_INTERNAL;

    // Retry in a loop in case the real tokenization is longer than the probe.
    for (int attempt = 0; attempt < 4; ++attempt) {
        out.resize(static_cast<size_t>(n));
        const int32_t got = llama_tokenize(
            vocab, text, static_cast<int32_t>(len), out.data(), n, add_special, parse_special);
        if (got >= 0) {
            out.resize(static_cast<size_t>(got));
            return INFINIT_LLM_OK;
        }
        const int32_t needed = -got;
        if (needed <= n) return INFINIT_LLM_ERR_INTERNAL;
        n = needed;
    }
    return INFINIT_LLM_ERR_INTERNAL;
}

int32_t eval_tokens(
    infinit_llm_ctx_t* ctx,
    const std::vector<llama_token>& tokens,
    int32_t pos0,
    bool last_logits
) {
    if (tokens.empty()) return INFINIT_LLM_OK;
    if (ctx->batch == nullptr) {
        ctx->batch = llama_batch_ext_init(ctx->lctx);
        if (ctx->batch == nullptr) return INFINIT_LLM_ERR_OUT_OF_MEMORY;
    }
    const int32_t n_batch = ctx->params.n_batch > 0 ? ctx->params.n_batch : 512;
    const size_t total = tokens.size();
    for (size_t offset = 0; offset < total; offset += static_cast<size_t>(n_batch)) {
        const size_t chunk = std::min(
            static_cast<size_t>(n_batch), total - offset);
        llama_batch_ext_clear(ctx->batch);

        for (size_t i = 0; i < chunk; ++i) {
            const int32_t idx = llama_batch_ext_add_token(
                ctx->batch, 0, tokens[offset + i]);
            if (idx < 0) return INFINIT_LLM_ERR_INTERNAL;
            const llama_pos pos =
                pos0 + static_cast<int32_t>(offset + i);
            if (!llama_batch_ext_set_pos(ctx->batch, idx, &pos)) {
                return INFINIT_LLM_ERR_INTERNAL;
            }
            const bool is_last =
                offset + chunk == total && i + 1 == chunk;
            if (last_logits && is_last) {
                if (!llama_batch_ext_set_output_logits(ctx->batch, idx, true)) {
                    return INFINIT_LLM_ERR_INTERNAL;
                }
            }
        }

        const int32_t rc = llama_process(
            ctx->lctx, LLAMA_PROCESS_TYPE_DECODE, ctx->batch);
        const int32_t status = status_from_process(rc, ctx);
        if (status != INFINIT_LLM_OK) return status;
    }
    return INFINIT_LLM_OK;
}

void destroy_generation(infinit_llm_ctx_t* ctx) {
    if (ctx->sampler != nullptr) {
        llama_sampler_free(ctx->sampler);
        ctx->sampler = nullptr;
    }
    ctx->generating = false;
    ctx->finished = false;
    ctx->stops.clear();
    ctx->hold.clear();
    ctx->emit_queue.clear();
}

// Minimal JSON string-array parser for stop sequences.  It only accepts an
// array of strings, which is the documented contract of this entry point.
bool parse_json_string_array(const char* json, std::vector<std::string>& out) {
    out.clear();
    if (json == nullptr) return true;
    const char* p = json;

    auto skip_ws = [&p]() {
        while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') ++p;
    };
    auto hex_value = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    };
    auto append_codepoint = [](std::string& dst, uint32_t cp) {
        if (cp <= 0x7F) {
            dst.push_back(static_cast<char>(cp));
        } else if (cp <= 0x7FF) {
            dst.push_back(static_cast<char>(0xC0 | (cp >> 6)));
            dst.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        } else if (cp <= 0xFFFF) {
            dst.push_back(static_cast<char>(0xE0 | (cp >> 12)));
            dst.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
            dst.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        } else {
            dst.push_back(static_cast<char>(0xF0 | (cp >> 18)));
            dst.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
            dst.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
            dst.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        }
    };
    auto parse_string = [&](std::string& dst) -> bool {
        if (*p != '"') return false;
        ++p;
        dst.clear();
        while (*p != '\0') {
            const unsigned char c = static_cast<unsigned char>(*p++);
            if (c == '"') return true;
            if (c < 0x20) return false;
            if (c != '\\') {
                dst.push_back(static_cast<char>(c));
                continue;
            }
            const char esc = *p++;
            switch (esc) {
                case '"': dst.push_back('"'); break;
                case '\\': dst.push_back('\\'); break;
                case '/': dst.push_back('/'); break;
                case 'b': dst.push_back('\b'); break;
                case 'f': dst.push_back('\f'); break;
                case 'n': dst.push_back('\n'); break;
                case 'r': dst.push_back('\r'); break;
                case 't': dst.push_back('\t'); break;
                case 'u': {
                    uint32_t cp = 0;
                    for (int i = 0; i < 4; ++i) {
                        if (*p == '\0') return false;
                        const int h = hex_value(*p++);
                        if (h < 0) return false;
                        cp = (cp << 4) | static_cast<uint32_t>(h);
                    }
                    // Handle a UTF-16 surrogate pair when present.
                    if (cp >= 0xD800 && cp <= 0xDBFF && p[0] == '\\' && p[1] == 'u') {
                        const char* save = p;
                        p += 2;
                        uint32_t low = 0;
                        bool ok = true;
                        for (int i = 0; i < 4; ++i) {
                            // Never read past the terminating NUL on a
                            // truncated escape sequence.
                            if (*p == '\0') { ok = false; break; }
                            const int h = hex_value(*p++);
                            if (h < 0) { ok = false; break; }
                            low = (low << 4) | static_cast<uint32_t>(h);
                        }
                        if (ok && low >= 0xDC00 && low <= 0xDFFF) {
                            cp = 0x10000 + ((cp - 0xD800) << 10) + (low - 0xDC00);
                        } else {
                            p = save;
                        }
                    }
                    append_codepoint(dst, cp);
                    break;
                }
                default:
                    return false;
            }
        }
        return false;
    };

    skip_ws();
    if (*p != '[') return false;
    ++p;
    skip_ws();
    if (*p == ']') {
        ++p;
        skip_ws();
        return *p == '\0';
    }
    while (true) {
        skip_ws();
        std::string item;
        if (!parse_string(item)) return false;
        out.push_back(std::move(item));
        skip_ws();
        if (*p == ',') {
            ++p;
            continue;
        }
        if (*p == ']') {
            ++p;
            skip_ws();
            return *p == '\0';
        }
        return false;
    }
}

bool find_stop(
    const std::string& text,
    const std::vector<std::string>& stops,
    size_t& best_pos,
    size_t& best_len
) {
    bool found = false;
    for (const auto& stop : stops) {
        if (stop.empty()) continue;
        const size_t pos = text.find(stop);
        if (pos == std::string::npos) continue;
        if (!found || pos < best_pos ||
            (pos == best_pos && stop.size() > best_len)) {
            found = true;
            best_pos = pos;
            best_len = stop.size();
        }
    }
    return found;
}

size_t holdback_length(const std::string& text, const std::vector<std::string>& stops) {
    size_t hold = 0;
    for (const auto& stop : stops) {
        if (stop.size() < 2) continue;
        const size_t max_len = std::min(text.size(), stop.size() - 1);
        for (size_t len = max_len; len > hold; --len) {
            if (text.compare(text.size() - len, len, stop, 0, len) == 0) {
                hold = len;
                break;
            }
        }
    }
    return hold;
}

// Largest prefix of data that fits in max_bytes without cutting a UTF-8
// code point in half.  Falls back to max_bytes when even the first character
// is larger than the buffer.
size_t utf8_prefix_bytes(const std::string& data, size_t max_bytes) {
    if (max_bytes >= data.size()) return data.size();
    size_t n = max_bytes;
    while (n > 0 && (static_cast<unsigned char>(data[n]) & 0xC0) == 0x80) --n;
    if (n == 0) return max_bytes;
    return n;
}

int32_t write_chunk(
    const std::string& chunk,
    char* out,
    int32_t out_cap,
    int32_t* written
) {
    const size_t usable = out_cap > 1 ? static_cast<size_t>(out_cap - 1) : 0;
    if (usable == 0) return INFINIT_LLM_ERR_INVALID_ARG;
    const size_t n = utf8_prefix_bytes(chunk, usable);
    std::memcpy(out, chunk.data(), n);
    out[n] = '\0';
    *written = static_cast<int32_t>(n);
    return INFINIT_LLM_OK;
}

int32_t build_sampler(infinit_llm_ctx_t* ctx, const char* grammar_gbnf_utf8) {
    auto sparams = llama_sampler_chain_default_params();
    sparams.no_perf = true;
    ctx->sampler = llama_sampler_chain_init(sparams);
    if (ctx->sampler == nullptr) return INFINIT_LLM_ERR_OUT_OF_MEMORY;

    if (grammar_gbnf_utf8 != nullptr) {
        if (grammar_gbnf_utf8[0] == '\0') {
            llama_sampler_free(ctx->sampler);
            ctx->sampler = nullptr;
            return INFINIT_LLM_ERR_GRAMMAR_INVALID;
        }
        llama_sampler* grammar = llama_sampler_init_grammar(
            ctx->vocab, grammar_gbnf_utf8, "root");
        if (grammar == nullptr) {
            llama_sampler_free(ctx->sampler);
            ctx->sampler = nullptr;
            return INFINIT_LLM_ERR_GRAMMAR_INVALID;
        }
        llama_sampler_chain_add(ctx->sampler, grammar);
    }

    const int32_t n_vocab = llama_vocab_n_tokens(ctx->vocab);
    if (n_vocab > 0) {
        llama_sampler_chain_add(
            ctx->sampler,
            llama_sampler_init_penalties(
                n_vocab, 64, 1.08f, 0.0f, 0.0f));
    }
    llama_sampler_chain_add(ctx->sampler, llama_sampler_init_top_k(40));
    llama_sampler_chain_add(ctx->sampler, llama_sampler_init_min_p(0.05f, 1));
    if (ctx->params.top_p > 0.0f && ctx->params.top_p < 1.0f) {
        llama_sampler_chain_add(
            ctx->sampler, llama_sampler_init_top_p(ctx->params.top_p, 1));
    }
    if (ctx->params.temperature > 0.0f) {
        llama_sampler_chain_add(
            ctx->sampler, llama_sampler_init_temp(ctx->params.temperature));
    }
    const uint32_t seed = ctx->params.seed >= 0
        ? static_cast<uint32_t>(ctx->params.seed)
        : LLAMA_DEFAULT_SEED;
    llama_sampler_chain_add(ctx->sampler, llama_sampler_init_dist(seed));
    return INFINIT_LLM_OK;
}

}  // namespace

extern "C" int32_t infinit_llm_create(
    const char* model_path_utf8,
    const infinit_llm_params_t* params,
    infinit_llm_ctx_t** out_ctx
) {
    if (out_ctx != nullptr) *out_ctx = nullptr;
    if (model_path_utf8 == nullptr || model_path_utf8[0] == '\0' ||
        params == nullptr || out_ctx == nullptr) {
        return INFINIT_LLM_ERR_INVALID_ARG;
    }
    try {
        init_backend_once();

        std::unique_ptr<infinit_llm_ctx_t> ctx(new (std::nothrow) infinit_llm_ctx_t());
        if (!ctx) return INFINIT_LLM_ERR_OUT_OF_MEMORY;

        ctx->params = *params;
        ctx->params.n_ctx = clamp_i32(params->n_ctx, 4096, 256, 1 << 20);
        ctx->params.n_batch = clamp_i32(params->n_batch, 512, 1, ctx->params.n_ctx);
        ctx->params.n_threads = clamp_i32(
            params->n_threads,
            std::max(1, static_cast<int32_t>(std::thread::hardware_concurrency())),
            1,
            256);
        ctx->params.n_gpu_layers = std::max(0, params->n_gpu_layers);
        ctx->params.temperature = clamp_f32(params->temperature, 0.2f, 0.0f, 4.0f);
        ctx->params.top_p = clamp_f32(params->top_p, 0.9f, 0.01f, 1.0f);
        ctx->params.seed = params->seed;

        llama_model_params model_params = llama_model_default_params();
        model_params.n_gpu_layers = ctx->params.n_gpu_layers;

        ctx->model = llama_model_load_from_file(model_path_utf8, model_params);
        if (ctx->model == nullptr) return INFINIT_LLM_ERR_MODEL_LOAD;

        ctx->vocab = llama_model_get_vocab(ctx->model);
        if (ctx->vocab == nullptr) {
            llama_model_free(ctx->model);
            ctx->model = nullptr;
            return INFINIT_LLM_ERR_MODEL_LOAD;
        }

        llama_context_params cparams = llama_context_default_params();
        cparams.n_ctx = static_cast<uint32_t>(ctx->params.n_ctx);
        cparams.n_batch = static_cast<uint32_t>(ctx->params.n_batch);
        cparams.n_ubatch = static_cast<uint32_t>(ctx->params.n_batch);
        cparams.n_threads = ctx->params.n_threads;
        cparams.n_threads_batch = ctx->params.n_threads;
        cparams.n_seq_max = 1;
        cparams.abort_callback = abort_callback;
        cparams.abort_callback_data = ctx.get();

        ctx->lctx = llama_init_from_model(ctx->model, cparams);
        if (ctx->lctx == nullptr) {
            llama_model_free(ctx->model);
            ctx->model = nullptr;
            return INFINIT_LLM_ERR_MODEL_LOAD;
        }
        llama_set_abort_callback(ctx->lctx, abort_callback, ctx.get());

        ctx->n_ctx = static_cast<int32_t>(llama_n_ctx(ctx->lctx));
        if (ctx->n_ctx <= 0) ctx->n_ctx = ctx->params.n_ctx;

        ctx->batch = llama_batch_ext_init(ctx->lctx);
        if (ctx->batch == nullptr) {
            llama_free(ctx->lctx);
            llama_model_free(ctx->model);
            return INFINIT_LLM_ERR_OUT_OF_MEMORY;
        }

        *out_ctx = ctx.release();
        return INFINIT_LLM_OK;
    } catch (...) {
        return INFINIT_LLM_ERR_INTERNAL;
    }
}

extern "C" void infinit_llm_destroy(infinit_llm_ctx_t* ctx) {
    if (ctx == nullptr) return;
    try {
        destroy_generation(ctx);
        if (ctx->batch != nullptr) llama_batch_ext_free(ctx->batch);
        if (ctx->lctx != nullptr) llama_free(ctx->lctx);
        if (ctx->model != nullptr) llama_model_free(ctx->model);
        delete ctx;
    } catch (...) {
        // Extern "C" entry points must not throw across the ABI boundary.
    }
}

extern "C" int32_t infinit_llm_set_system_prefix(
    infinit_llm_ctx_t* ctx,
    const char* system_prompt_utf8
) {
    if (ctx == nullptr || system_prompt_utf8 == nullptr) {
        return INFINIT_LLM_ERR_INVALID_ARG;
    }
    if (ctx->lctx == nullptr) return INFINIT_LLM_ERR_NOT_LOADED;
    if (ctx->generating) return INFINIT_LLM_ERR_INVALID_ARG;
    try {
        std::vector<llama_token> tokens;
        const int32_t tok_rc = tokenize_text(
            ctx->vocab, system_prompt_utf8, true, true, tokens);
        if (tok_rc != INFINIT_LLM_OK) return tok_rc;
        if (static_cast<int64_t>(tokens.size()) >= ctx->n_ctx) {
            return INFINIT_LLM_ERR_CTX_FULL;
        }

        llama_memory_clear(llama_get_memory(ctx->lctx), true);
        const int32_t rc = eval_tokens(ctx, tokens, 0, !tokens.empty());
        if (rc != INFINIT_LLM_OK) {
            // A failed prefix eval leaves no reliable cache behind.
            llama_memory_clear(llama_get_memory(ctx->lctx), true);
            ctx->prefix_tokens.clear();
            ctx->n_past = 0;
            ctx->n_prefix = 0;
            ctx->prefix_logits_valid = false;
            ctx->logits_valid = false;
            return rc;
        }
        ctx->n_prefix = static_cast<int32_t>(tokens.size());
        ctx->n_past = ctx->n_prefix;
        ctx->prefix_tokens = std::move(tokens);
        ctx->prefix_logits_valid = ctx->n_prefix > 0;
        ctx->logits_valid = ctx->prefix_logits_valid;
        destroy_generation(ctx);
        return INFINIT_LLM_OK;
    } catch (...) {
        return INFINIT_LLM_ERR_INTERNAL;
    }
}

extern "C" int32_t infinit_llm_session_reset(infinit_llm_ctx_t* ctx) {
    if (ctx == nullptr) return INFINIT_LLM_ERR_INVALID_ARG;
    if (ctx->lctx == nullptr) return INFINIT_LLM_ERR_NOT_LOADED;
    try {
        if (ctx->n_past > ctx->n_prefix) {
            llama_memory_t mem = llama_get_memory(ctx->lctx);
#ifdef INFINIT_LLM_TESTING
            const bool removed =
                !ctx->force_reset_fallback &&
                llama_memory_seq_rm(mem, 0, ctx->n_prefix, -1);
#else
            const bool removed =
                llama_memory_seq_rm(mem, 0, ctx->n_prefix, -1);
#endif
            if (removed) {
                ctx->n_past = ctx->n_prefix;
                ctx->logits_valid = false;
            } else {
                // Hybrid/recurrent models cannot partially trim the cache:
                // clear it and re-evaluate the stored system prefix.
                llama_memory_clear(mem, true);
                ctx->n_past = 0;
                ctx->logits_valid = false;
                if (!ctx->prefix_tokens.empty()) {
                    const int32_t rc = eval_tokens(
                        ctx, ctx->prefix_tokens, 0, true);
                    if (rc != INFINIT_LLM_OK) {
                        llama_memory_clear(mem, true);
                        ctx->n_past = 0;
                        ctx->n_prefix = 0;
                        ctx->prefix_tokens.clear();
                        ctx->prefix_logits_valid = false;
                        ctx->logits_valid = false;
                        ctx->cancelled.store(false, std::memory_order_relaxed);
                        destroy_generation(ctx);
                        return rc;
                    }
                    ctx->n_past = static_cast<int32_t>(ctx->prefix_tokens.size());
                    ctx->prefix_logits_valid = true;
                }
            }
        } else {
            ctx->n_past = ctx->n_prefix;
            ctx->logits_valid = ctx->prefix_logits_valid;
        }
        ctx->cancelled.store(false, std::memory_order_relaxed);
        destroy_generation(ctx);
        return INFINIT_LLM_OK;
    } catch (...) {
        return INFINIT_LLM_ERR_INTERNAL;
    }
}

extern "C" int32_t infinit_llm_generate_begin(
    infinit_llm_ctx_t* ctx,
    const char* prompt_delta_utf8,
    const char* grammar_gbnf_utf8,
    const char* stop_sequences_json
) {
    if (ctx == nullptr || prompt_delta_utf8 == nullptr) {
        return INFINIT_LLM_ERR_INVALID_ARG;
    }
    if (ctx->lctx == nullptr) return INFINIT_LLM_ERR_NOT_LOADED;
    try {
        destroy_generation(ctx);
        ctx->cancelled.store(false, std::memory_order_relaxed);

        std::vector<std::string> stops;
        if (!parse_json_string_array(stop_sequences_json, stops)) {
            return INFINIT_LLM_ERR_INVALID_ARG;
        }

        const int32_t sampler_rc = build_sampler(ctx, grammar_gbnf_utf8);
        if (sampler_rc != INFINIT_LLM_OK) return sampler_rc;

        std::vector<llama_token> tokens;
        const int32_t tok_rc =
            tokenize_text(ctx->vocab, prompt_delta_utf8, false, true, tokens);
        if (tok_rc != INFINIT_LLM_OK) {
            destroy_generation(ctx);
            return tok_rc;
        }
        const int64_t next_total =
            static_cast<int64_t>(ctx->n_past) + static_cast<int64_t>(tokens.size());
        if (next_total >= static_cast<int64_t>(ctx->n_ctx)) {
            destroy_generation(ctx);
            return INFINIT_LLM_ERR_CTX_FULL;
        }
        if (tokens.empty() && !ctx->logits_valid) {
            destroy_generation(ctx);
            return INFINIT_LLM_ERR_INVALID_ARG;
        }

        if (!tokens.empty()) {
            const int32_t rc = eval_tokens(ctx, tokens, ctx->n_past, true);
            if (rc != INFINIT_LLM_OK) {
                destroy_generation(ctx);
                return rc;
            }
            ctx->n_past += static_cast<int32_t>(tokens.size());
            ctx->logits_valid = true;
        }

        ctx->stops = std::move(stops);
        ctx->hold.clear();
        ctx->emit_queue.clear();
        ctx->finished = false;
        ctx->generating = true;
        return INFINIT_LLM_OK;
    } catch (...) {
        destroy_generation(ctx);
        return INFINIT_LLM_ERR_INTERNAL;
    }
}

extern "C" int32_t infinit_llm_generate_step(
    infinit_llm_ctx_t* ctx,
    char* out_token_utf8,
    int32_t out_cap_bytes,
    int32_t* out_written_bytes
) {
    if (out_written_bytes != nullptr) *out_written_bytes = 0;
    if (ctx == nullptr || out_token_utf8 == nullptr || out_written_bytes == nullptr ||
        out_cap_bytes <= 1) {
        return INFINIT_LLM_STEP_ERROR;
    }
    if (ctx->lctx == nullptr || !ctx->generating) return INFINIT_LLM_STEP_ERROR;

    try {
        auto flush_queue = [&]() -> bool {
            if (ctx->emit_queue.empty()) return false;
            int32_t written = 0;
            const int32_t rc = write_chunk(
                ctx->emit_queue, out_token_utf8, out_cap_bytes, &written);
            if (rc != INFINIT_LLM_OK) return false;
            // write_chunk may have cut the queue at a UTF-8 boundary; remove
            // the exact number of bytes it copied.
            ctx->emit_queue.erase(0, static_cast<size_t>(written));
            *out_written_bytes = written;
            return true;
        };

        while (true) {
            if (flush_queue()) return INFINIT_LLM_STEP_TOKEN;
            if (ctx->finished) {
                // A completed generation must release the session so a later
                // route change can install a new system prefix before the
                // next generate_begin() call.
                ctx->generating = false;
                return INFINIT_LLM_STEP_EOS;
            }
            if (ctx->cancelled.load(std::memory_order_relaxed)) {
                ctx->generating = false;
                return INFINIT_LLM_STEP_CANCELLED;
            }

            const llama_token token = llama_sampler_sample(ctx->sampler, ctx->lctx, -1);
            if (ctx->cancelled.load(std::memory_order_relaxed)) {
                ctx->generating = false;
                return INFINIT_LLM_STEP_CANCELLED;
            }
            if (llama_vocab_is_eog(ctx->vocab, token)) {
                ctx->finished = true;
                continue;
            }

            char stack_buf[256];
            int32_t n = llama_token_to_piece(
                ctx->vocab, token, stack_buf, static_cast<int32_t>(sizeof(stack_buf)), 0, true);
            std::string piece;
            if (n >= 0) {
                piece.assign(stack_buf, static_cast<size_t>(n));
            } else if (n < 0 && -n > static_cast<int32_t>(sizeof(stack_buf))) {
                const int32_t needed = -n;
                std::vector<char> dyn(static_cast<size_t>(needed) + 1, 0);
                const int32_t got = llama_token_to_piece(
                    ctx->vocab, token, dyn.data(), needed, 0, true);
                if (got >= 0) piece.assign(dyn.data(), static_cast<size_t>(got));
            }

            if (!piece.empty()) {
                ctx->hold += piece;
                size_t stop_pos = 0;
                size_t stop_len = 0;
                if (find_stop(ctx->hold, ctx->stops, stop_pos, stop_len)) {
                    if (stop_pos > 0) {
                        ctx->emit_queue.append(ctx->hold, 0, stop_pos);
                    }
                    ctx->hold.clear();
                    ctx->finished = true;
                } else {
                    const size_t back = holdback_length(ctx->hold, ctx->stops);
                    if (back == 0) {
                        ctx->emit_queue += ctx->hold;
                        ctx->hold.clear();
                    } else if (ctx->hold.size() > back) {
                        const size_t emit_len = ctx->hold.size() - back;
                        ctx->emit_queue.append(ctx->hold, 0, emit_len);
                        ctx->hold.erase(0, emit_len);
                    }
                }
            }

            // Feed the sampled token back even when a stop sequence ends
            // this generation: the next phase (for example the explanation
            // after `<answer>`) continues from these logits, so the stop
            // marker has to be part of the KV context rather than replayed.
            if (ctx->n_past >= ctx->n_ctx) {
                // Context filled exactly at the boundary: flush any held text
                // that is not a partial stop sequence and end honestly.
                if (!ctx->hold.empty()) {
                    ctx->emit_queue += ctx->hold;
                    ctx->hold.clear();
                }
                ctx->finished = true;
                continue;
            }
            std::vector<llama_token> single(1, token);
            const int32_t rc = eval_tokens(ctx, single, ctx->n_past, true);
            if (rc == INFINIT_LLM_ERR_CANCELLED) {
                ctx->generating = false;
                return INFINIT_LLM_STEP_CANCELLED;
            }
            if (rc != INFINIT_LLM_OK) {
                ctx->generating = false;
                return INFINIT_LLM_STEP_ERROR;
            }
            ctx->n_past += 1;
            ctx->logits_valid = true;
        }
    } catch (...) {
        if (ctx != nullptr) ctx->generating = false;
        return INFINIT_LLM_STEP_ERROR;
    }
}

extern "C" void infinit_llm_cancel(infinit_llm_ctx_t* ctx) {
    if (ctx == nullptr) return;
    ctx->cancelled.store(true, std::memory_order_relaxed);
}

#ifdef INFINIT_LLM_TESTING
extern "C" int32_t infinit_llm_test_eval_tokens(
    infinit_llm_ctx_t* ctx,
    int32_t count,
    int32_t last_logits
) {
    if (ctx == nullptr || ctx->lctx == nullptr || count <= 0) {
        return INFINIT_LLM_ERR_INVALID_ARG;
    }
    try {
        const llama_token token = llama_vocab_bos(ctx->vocab);
        if (token < 0) return INFINIT_LLM_ERR_INTERNAL;
        std::vector<llama_token> tokens(
            static_cast<size_t>(count), token);
        const int32_t rc = eval_tokens(
            ctx, tokens, ctx->n_past, last_logits != 0);
        if (rc != INFINIT_LLM_OK) return rc;
        ctx->n_past += count;
        ctx->logits_valid = last_logits != 0;
        return INFINIT_LLM_OK;
    } catch (...) {
        return INFINIT_LLM_ERR_INTERNAL;
    }
}

extern "C" int32_t infinit_llm_test_force_reset_fallback(
    infinit_llm_ctx_t* ctx,
    int32_t force
) {
    if (ctx == nullptr) return INFINIT_LLM_ERR_INVALID_ARG;
    ctx->force_reset_fallback = force != 0;
    return INFINIT_LLM_OK;
}

extern "C" int32_t infinit_llm_test_sampler_init(infinit_llm_ctx_t* ctx) {
    if (ctx == nullptr || ctx->lctx == nullptr) {
        return INFINIT_LLM_ERR_INVALID_ARG;
    }
    destroy_generation(ctx);
    return build_sampler(ctx, nullptr);
}

extern "C" int32_t infinit_llm_test_n_past(infinit_llm_ctx_t* ctx) {
    return ctx == nullptr ? -1 : ctx->n_past;
}

extern "C" int32_t infinit_llm_test_n_prefix(infinit_llm_ctx_t* ctx) {
    return ctx == nullptr ? -1 : ctx->n_prefix;
}
#endif
