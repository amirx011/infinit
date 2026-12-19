#ifndef INFINIT_LLM_DEVICE_CAPS_HPP
#define INFINIT_LLM_DEVICE_CAPS_HPP

// Device capability probing is fused into the extern "C" entry points in
// device_caps.cpp; this header exists so other assistant translation units can
// include the module boundary without duplicating declarations.
namespace infinit_llm_detail {
inline constexpr int kDeviceCapsVersion = 1;
}  // namespace infinit_llm_detail

#endif  // INFINIT_LLM_DEVICE_CAPS_HPP
