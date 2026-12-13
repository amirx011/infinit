// Infinit Lab — General Calculator C ABI.
// SPDX-License-Identifier: Apache-2.0
#ifndef INFINIT_CALC_KERNEL_C_API_H
#define INFINIT_CALC_KERNEL_C_API_H

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Input: UTF-8 JSON
 *   {"expression":"x^2-5x+6=0","action":"auto","mode":"strict_exact","x":"x"}
 * or {"ir":{...},"action":"simplify"}
 *
 * Output: heap-allocated UTF-8 JSON; release with calc_kernel_free_string.
 */
const char* calc_kernel_eval_json(const char* request_json);
void calc_kernel_free_string(const char* ptr);
const char* calc_kernel_version(void);

/* Parses human notation without solving.  Accepts the same optional `env`
 * object as calc_kernel_eval_json and returns canonical_expr, an ambiguity
 * list and an error field.  Release with calc_kernel_free_string. */
const char* calc_kernel_parse_human_json(const char* request_json);

/* JSON array of every action alias, its canonical name, owning plugin and
 * whether numeric-only output is inherent.  Release with
 * calc_kernel_free_string. */
const char* calc_kernel_actions_json(void);

#ifdef __cplusplus
}
#endif

#endif // INFINIT_CALC_KERNEL_C_API_H
