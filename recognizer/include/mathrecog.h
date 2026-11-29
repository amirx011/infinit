// Infinit Lab — C ABI for the on-device handwritten formula recognizer.
// SPDX-License-Identifier: Apache-2.0
#ifndef INFINIT_MATHRECOG_H
#define INFINIT_MATHRECOG_H

#ifdef __cplusplus
extern "C" {
#endif

#if defined(_WIN32)
#define RECOG_API __declspec(dllexport)
#else
#define RECOG_API __attribute__((visibility("default")))
#endif

/**
 * Recognize a handwritten expression from ink strokes and return a newly
 * allocated UTF-8 JSON string.  The caller owns the result and must release it
 * with recog_free().
 *
 * Request:
 *   {"strokes":[[[x,y,t],...],...], "top_n":3, "module":"integral",
 *    "max_tokens":96, "model_dir":"/optional/path"}
 *
 * Response on success:
 *   {"ok":true,
 *    "candidates":[{"latex":"\\frac{x}{2}","expr":"(x)/(2)",
 *                   "score":0.91,"parses":true}, ...],
 *    "timing_ms":412,
 *    "timing":{"render_ms":3.1,"preprocess_ms":9.4,
 *              "encode_ms":120.2,"decode_ms":279.3}}
 *
 * Response on failure:
 *   {"ok":false,"error":"empty_input","message":"..."}
 */
RECOG_API char* recog_recognize(const char* request_json);

/**
 * Recognize an expression from an image instead of strokes.  Either give a
 * file path or a raw pixel buffer:
 *
 *   {"image":"/tmp/crop.png","module":"ode"}
 *   {"pixels":{"width":640,"height":320,"channels":3,"base64":"..."}}
 *
 * The same response shape as recog_recognize().
 */
RECOG_API char* recog_recognize_image(const char* request_json);

/** Release a string returned by any recog_*() function. */
RECOG_API void recog_free(char* text);

/** Library version, e.g. "1.0.0". */
RECOG_API const char* recog_version(void);

/**
 * List the model families this build understands, as JSON.  Used by the
 * desktop model manager to decide which downloaded packages it can run.
 */
RECOG_API char* recog_list_families(void);

#ifdef __cplusplus
}
#endif

#endif  // INFINIT_MATHRECOG_H
