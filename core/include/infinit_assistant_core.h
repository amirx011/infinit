// infinit — C ABI for the Infinit Assistant core bridge.
// SPDX-License-Identifier: Apache-2.0
#ifndef INFINIT_ASSISTANT_CORE_H
#define INFINIT_ASSISTANT_CORE_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#if defined(_WIN32)
#define INFINIT_CORE_API __declspec(dllexport)
#else
#define INFINIT_CORE_API __attribute__((visibility("default")))
#endif

/*
 * Opaque cooperative cancellation token.
 *
 * The token is reference counted with atomics.  Every C ABI entry point that
 * accepts a token retains it for the duration of the call and releases it on
 * return.  Dart owns one reference per CoreCancelToken wrapper and releases it
 * from NativeFinalizer (or explicit dispose).  This keeps a token alive even
 * when the Dart wrapper is collected while a worker isolate is still executing
 * the native function after a timeout.
 */
typedef struct infinit_cancel_token infinit_cancel_token_t;

/*
 * Read a mathematical request through the exact core.
 *
 * Input is UTF-8 JSON (version 1).  Supported request fields:
 *   backend          "ode" | "calc" | "auto" (default "auto")
 *   input            expression / equation (shared by both backends)
 *   expression       calculator expression shorthand
 *   action, mode, x, y, lang, env, ...  forwarded to the selected backend
 *   ode_request      optional object forwarded verbatim to ode_solve()
 *   calc_request     optional object forwarded verbatim to calc_kernel_eval_json()
 *   max_ast_depth    positive integer limit for the AST (default 64)
 *   max_ast_nodes    positive integer limit for the AST (default 4096)
 *
 * Both engine paths are covered: "ode" calls ode_solve(), "calc" calls
 * calc_kernel_eval_json().  The result always contains the raw backend result
 * alongside the parsed expression and bounded AST.
 *
 * Output is a heap-allocated UTF-8 JSON object released with
 * infinit_free_result().  cancel_token may be NULL.
 */
INFINIT_CORE_API char* infinit_core_read_json(
    const char* request_json, infinit_cancel_token_t* cancel_token);

/*
 * Validate a candidate against an expression or an ODE using the exact core.
 *
 * Input is UTF-8 JSON (version 1):
 *   kind         "expression" (default) | "ode"
 *   input        original expression / ODE equation
 *   candidate    candidate expression or explicit ODE solution
 *   expected     optional canonical expression (expression kind)
 *   x, y         variable names (defaults "x", "y")
 *   samples      optional numerical sample count (default 8)
 *
 * Output status is one of VERIFIED, MISMATCH, UNVERIFIED, INVALID_INPUT,
 * CORE_ERROR.  A cancelled call returns CORE_ERROR with error_code
 * "cancelled".  The caller releases the result with infinit_free_result().
 * cancel_token may be NULL.
 */
INFINIT_CORE_API char* infinit_core_validate_json(
    const char* request_json, infinit_cancel_token_t* cancel_token);

/** Release any heap string returned by the assistant core bridge. */
INFINIT_CORE_API void infinit_free_result(char* text);

/** C ABI contract version, e.g. "1.0.0". */
INFINIT_CORE_API const char* infinit_core_bridge_version(void);

/* Cancellation token lifecycle.  All functions accept NULL safely. */
INFINIT_CORE_API infinit_cancel_token_t* infinit_cancel_token_create(void);
INFINIT_CORE_API void infinit_cancel_token_retain(infinit_cancel_token_t* token);
INFINIT_CORE_API void infinit_cancel_token_release(infinit_cancel_token_t* token);
INFINIT_CORE_API void infinit_cancel_token_free(infinit_cancel_token_t* token);
INFINIT_CORE_API void infinit_cancel_token_cancel(infinit_cancel_token_t* token);
INFINIT_CORE_API int infinit_cancel_token_is_cancelled(
    const infinit_cancel_token_t* token);

#ifdef __cplusplus
}
#endif

#endif // INFINIT_ASSISTANT_CORE_H
