#ifndef INFINIT_LLM_H
#define INFINIT_LLM_H

#include <stdint.h>

#ifdef _WIN32
  #ifdef INFINIT_LLM_EXPORTS
    #define INFINIT_LLM_API __declspec(dllexport)
  #else
    #define INFINIT_LLM_API __declspec(dllimport)
  #endif
#else
  #define INFINIT_LLM_API __attribute__((visibility("default")))
#endif

#ifdef __cplusplus
extern "C" {
#endif

/* Status codes */
typedef enum {
    INFINIT_LLM_OK                  = 0,
    INFINIT_LLM_ERR_INVALID_ARG     = 1,
    INFINIT_LLM_ERR_MODEL_LOAD      = 2,
    INFINIT_LLM_ERR_NOT_LOADED      = 3,
    INFINIT_LLM_ERR_OUT_OF_MEMORY   = 4,
    INFINIT_LLM_ERR_GRAMMAR_INVALID = 5,
    INFINIT_LLM_ERR_CTX_FULL        = 6,
    INFINIT_LLM_ERR_CANCELLED       = 7,
    INFINIT_LLM_ERR_INTERNAL        = 99
} infinit_llm_status_t;

/* Step result codes for token streaming */
typedef enum {
    INFINIT_LLM_STEP_TOKEN     = 0,  /* Token written to out_buf */
    INFINIT_LLM_STEP_EOS       = 1,  /* Generation finished (EOS or stop seq) */
    INFINIT_LLM_STEP_CANCELLED = 2,  /* Cancelled via infinit_llm_cancel() */
    INFINIT_LLM_STEP_ERROR     = 3   /* Fatal error during decode */
} infinit_llm_step_t;

typedef struct infinit_llm_ctx infinit_llm_ctx_t;

typedef struct {
    int32_t n_ctx;          /* e.g., 4096 */
    int32_t n_threads;      /* e.g., 4 (0 = auto) */
    int32_t n_gpu_layers;   /* 0 for CPU-only, >0 for Vulkan */
    int32_t n_batch;        /* e.g., 512 */
    float   temperature;    /* e.g., 0.2f for math reasoning */
    float   top_p;          /* e.g., 0.9f */
    int32_t seed;           /* -1 for random, fixed for deterministic tests */
} infinit_llm_params_t;

/* Returns JSON: {"total_ram_mb": ..., "avail_ram_mb": ..., "cpu_cores": ..., "vulkan": bool} */
INFINIT_LLM_API char* infinit_llm_device_caps_json(void);
INFINIT_LLM_API void  infinit_llm_free_string(char* ptr);

/* Inspects a GGUF file header without allocating tensor memory.
 * Returns JSON:
 * {
 *   "valid": true,
 *   "architecture": "qwen3",
 *   "quantization": "Q4_K_M",
 *   "context_length": 40960,
 *   "has_chat_template": true,
 *   "chat_template": "...",
 *   "is_split": false,
 *   "split_index": 0,
 *   "split_count": 1,
 *   "file_size_bytes": 1192345678,
 *   "error": null
 * }
 */
INFINIT_LLM_API char* infinit_llm_inspect_gguf_json(const char* file_path_utf8);

/* Lifecycle */
INFINIT_LLM_API int32_t infinit_llm_create(
    const char* model_path_utf8,
    const infinit_llm_params_t* params,
    infinit_llm_ctx_t** out_ctx
);
INFINIT_LLM_API void infinit_llm_destroy(infinit_llm_ctx_t* ctx);

/* KV-Cache Prefix Management (keeps system prompt + tool schema hot) */
INFINIT_LLM_API int32_t infinit_llm_set_system_prefix(
    infinit_llm_ctx_t* ctx,
    const char* system_prompt_utf8
);
INFINIT_LLM_API int32_t infinit_llm_session_reset(infinit_llm_ctx_t* ctx);

/* Streaming Generation (pull-based: safe across Dart FFI without C->Dart callbacks) */
INFINIT_LLM_API int32_t infinit_llm_generate_begin(
    infinit_llm_ctx_t* ctx,
    const char* prompt_delta_utf8,
    const char* grammar_gbnf_utf8,   /* Nullable: NULL = unconstrained text */
    const char* stop_sequences_json  /* Nullable: e.g. ["</tool_call>", "<|im_end|>"] */
);

INFINIT_LLM_API int32_t infinit_llm_generate_step(
    infinit_llm_ctx_t* ctx,
    char* out_token_utf8,
    int32_t out_cap_bytes,
    int32_t* out_written_bytes
);

/* Thread-safe cancellation flag (callable from any thread/isolate) */
INFINIT_LLM_API void infinit_llm_cancel(infinit_llm_ctx_t* ctx);

/* Test-only seams compiled into the native test executable, never into the
 * shipped shared library. */
#ifdef INFINIT_LLM_TESTING
INFINIT_LLM_API int32_t infinit_llm_test_eval_tokens(
    infinit_llm_ctx_t* ctx,
    int32_t count,
    int32_t last_logits
);
INFINIT_LLM_API int32_t infinit_llm_test_force_reset_fallback(
    infinit_llm_ctx_t* ctx,
    int32_t force
);
INFINIT_LLM_API int32_t infinit_llm_test_sampler_init(infinit_llm_ctx_t* ctx);
INFINIT_LLM_API int32_t infinit_llm_test_n_past(infinit_llm_ctx_t* ctx);
INFINIT_LLM_API int32_t infinit_llm_test_n_prefix(infinit_llm_ctx_t* ctx);
#endif

#ifdef __cplusplus
}
#endif

#endif /* INFINIT_LLM_H */
