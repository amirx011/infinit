// Infinit Lab — General Calculator C ABI.
// SPDX-License-Identifier: Apache-2.0
#include "calc_kernel/c_api.h"

#include "plugins.hpp"

#include <cstdlib>
#include <cstring>
#include <string>

extern "C" {

const char* calc_kernel_eval_json(const char* request_json) {
    const std::string request = request_json ? request_json : "";
    const std::string out = calc_kernel::evalJson(request);
    char* heap = static_cast<char*>(std::malloc(out.size() + 1));
    if (!heap) return nullptr;
    std::memcpy(heap, out.c_str(), out.size() + 1);
    return heap;
}

void calc_kernel_free_string(const char* ptr) {
    std::free(const_cast<char*>(ptr));
}

const char* calc_kernel_version(void) { return "2.0.0"; }

} // extern "C"
