// Infinit Lab — General Calculator C ABI.
// SPDX-License-Identifier: Apache-2.0
#include "calc_kernel/c_api.h"

#include "action_registry.hpp"
#include "json.hpp"
#include "plugins.hpp"

#include <cstdlib>
#include <cstring>
#include <exception>
#include <string>

namespace {

char* allocJson(const std::string& text) {
    char* heap = static_cast<char*>(std::malloc(text.size() + 1));
    if (!heap) return nullptr;
    std::memcpy(heap, text.data(), text.size());
    heap[text.size()] = '\0';
    return heap;
}

// The C ABI must never let a C++ exception cross into Dart FFI.  Every error
// path still returns a heap string that calc_kernel_free_string can release.
char* errorJson(const char* code, const std::string& message) {
    const std::string out =
        "{\"ok\":false,\"closed_form\":false,\"numeric_only\":false,"
        "\"diagnostic_code\":" +
        calc_kernel::detail::quoteJson(code) +
        ",\"error\":" + calc_kernel::detail::quoteJson(message) +
        ",\"next_actions\":[]}";
    return allocJson(out);
}

} // namespace

extern "C" {

const char* calc_kernel_eval_json(const char* request_json) {
    try {
        if (!request_json || !*request_json)
            return errorJson("calc.bad_request", "empty request");
        return allocJson(calc_kernel::evalJson(std::string(request_json)));
    } catch (const std::exception& ex) {
        return errorJson("kernel.internal_exception", ex.what());
    } catch (...) {
        return errorJson("kernel.unknown_exception", "unexpected native error");
    }
}

void calc_kernel_free_string(const char* ptr) {
    std::free(const_cast<char*>(ptr));
}

const char* calc_kernel_version(void) { return "2.0.0"; }

// The action list is data, not code: the Dart layer can read it instead of
// duplicating eighty names.  The returned string is released with
// calc_kernel_free_string.
const char* calc_kernel_actions_json(void) {
    try {
        return allocJson(calc_kernel::ActionRegistry::instance().exportJsonList());
    } catch (const std::exception& ex) {
        return errorJson("calc.action_list_failed", ex.what());
    } catch (...) {
        return errorJson("calc.action_list_failed", "unexpected native error");
    }
}

} // extern "C"
