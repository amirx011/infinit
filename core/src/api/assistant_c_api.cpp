// infinit — assistant core bridge: C ABI entry points and cancel tokens.
// SPDX-License-Identifier: Apache-2.0

#include "api/assistant_internal.hpp"

#include <atomic>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <string>

#include "foundation/model/solver.hpp"
#include "odecore.h"

using namespace api_detail;

struct infinit_cancel_token {
    std::atomic<int> refs{1};
    std::atomic<bool> cancelled{false};
};

namespace assistant_detail {

bool tokenCancelled(const infinit_cancel_token_t* token) {
    return token && infinit_cancel_token_is_cancelled(token);
}

void throwIfCancelled(const infinit_cancel_token_t* token) {
    if (tokenCancelled(token)) throw CancelException{};
}

namespace {

char* copyResult(const std::string& text) {
    char* buffer = static_cast<char*>(std::malloc(text.size() + 1));
    if (!buffer) return nullptr;
    std::memcpy(buffer, text.data(), text.size());
    buffer[text.size()] = '\0';
    return buffer;
}

} // namespace
} // namespace assistant_detail

extern "C" {

INFINIT_CORE_API infinit_cancel_token_t* infinit_cancel_token_create(void) {
    try {
        return new infinit_cancel_token();
    } catch (...) {
        return nullptr;
    }
}

INFINIT_CORE_API void infinit_cancel_token_retain(infinit_cancel_token_t* token) {
    if (token) token->refs.fetch_add(1, std::memory_order_relaxed);
}

INFINIT_CORE_API void infinit_cancel_token_release(infinit_cancel_token_t* token) {
    if (!token) return;
    if (token->refs.fetch_sub(1, std::memory_order_acq_rel) == 1) delete token;
}

INFINIT_CORE_API void infinit_cancel_token_free(infinit_cancel_token_t* token) {
    infinit_cancel_token_release(token);
}

INFINIT_CORE_API void infinit_cancel_token_cancel(infinit_cancel_token_t* token) {
    if (token) token->cancelled.store(true, std::memory_order_release);
}

INFINIT_CORE_API int infinit_cancel_token_is_cancelled(
    const infinit_cancel_token_t* token) {
    return token && token->cancelled.load(std::memory_order_acquire) ? 1 : 0;
}

INFINIT_CORE_API void infinit_free_result(char* text) { std::free(text); }

INFINIT_CORE_API const char* infinit_core_bridge_version(void) {
    return "1.0.0";
}

INFINIT_CORE_API char* infinit_core_read_json(
    const char* request_json, infinit_cancel_token_t* cancel_token) {
    assistant_detail::TokenGuard guard(cancel_token);
    std::string out;
    try {
        if (assistant_detail::tokenCancelled(cancel_token)) {
            throw assistant_detail::CancelException{};
        }
        out = assistant_detail::readJson(request_json ? request_json : "",
                                         cancel_token);
    } catch (const assistant_detail::CancelException&) {
        out = "{\"version\":1,\"ok\":false,\"status\":\"CANCELLED\","
              "\"backend\":\"\",\"input\":\"\",\"parsed_expression\":\"\","
              "\"ast\":null,\"ast_truncated\":false,\"category\":\"\","
              "\"type_id\":\"\",\"method\":\"\",\"steps\":[],\"raw_result\":{},"
              "\"canonical_result\":null,\"simplified_result\":null,"
              "\"equivalent_forms\":[],\"numerical\":{\"has_numeric\":false,"
              "\"value\":null,\"values\":[]},\"domain\":{\"assumptions\":[],\"warnings\":[]},"
              "\"assumptions\":[],\"warnings\":[],\"checks\":[],"
              "\"verified\":false,\"error_code\":\"cancelled\","
              "\"error\":\"operation cancelled\","
              "\"diagnostics\":[{\"code\":\"cancelled\","
              "\"message\":\"operation cancelled\"}]}";
    } catch (const std::exception& e) {
        out = assistant_detail::readErrorJson("CORE_ERROR", "core_error",
                                              e.what());
    } catch (...) {
        out = assistant_detail::readErrorJson("CORE_ERROR", "core_error",
                                              "unexpected native error");
    }
    return assistant_detail::copyResult(out);
}

INFINIT_CORE_API char* infinit_core_validate_json(
    const char* request_json, infinit_cancel_token_t* cancel_token) {
    assistant_detail::TokenGuard guard(cancel_token);
    std::string out;
    try {
        if (assistant_detail::tokenCancelled(cancel_token)) {
            throw assistant_detail::CancelException{};
        }
        out = assistant_detail::validateJson(request_json ? request_json : "",
                                             cancel_token);
    } catch (const assistant_detail::CancelException&) {
        out = assistant_detail::validationErrorJson(
            "CORE_ERROR", "cancelled", "operation cancelled");
    } catch (const ode::OverflowError& e) {
        out = assistant_detail::validationErrorJson(
            "CORE_ERROR", "integer_overflow", e.what());
    } catch (const std::exception& e) {
        out = assistant_detail::validationErrorJson(
            "CORE_ERROR", "core_error", e.what());
    } catch (...) {
        out = assistant_detail::validationErrorJson(
            "CORE_ERROR", "core_error", "unexpected native error");
    }
    return assistant_detail::copyResult(out);
}

} // extern "C"
