// Infinit Lab — batching query tool for the general-calculator kernel.
// SPDX-License-Identifier: Apache-2.0
//
// Usage: calc_kernel_query '<request expression>' [...]
// Prints one JSON response per argument.
#include "calc_kernel/c_api.h"

#include "kernel/json.hpp"

#include <cstdio>
#include <string>

int main(int argc, char** argv) {
    for (int i = 1; i < argc; ++i) {
        std::string request = "{\"expression\":" +
                              calc_kernel::detail::quoteJson(argv[i]) +
                              ",\"action\":\"auto\"}";
        const char* out = calc_kernel_eval_json(request.c_str());
        std::printf("%s\n", out ? out : "(null)");
        calc_kernel_free_string(out);
    }
    return 0;
}
