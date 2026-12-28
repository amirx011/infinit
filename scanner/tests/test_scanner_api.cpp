// Public C ABI boundary tests: null/empty inputs, small buffers, cancellation,
// removed-session stubs and camera error ownership.  The recognizer model is
// not loaded, so these run on every build configuration.
#include <cstdint>
#include <cstring>
#include <iostream>
#include <string>
#include <vector>

#include "image.hpp"

extern "C" {
void* scanner_create(void);
void scanner_destroy(void* handle);
void scanner_set_validator(int (*validate)(const char*, const char**));
void scanner_cancel(void);
int scanner_stage(void);
int scanner_bank_loaded(void);
int scanner_load_templates(const uint8_t* data, std::size_t size);
int scanner_load_prototypes(const uint8_t* data, std::size_t size);
int scanner_add_prototype(const char* label, const uint8_t* png,
                          std::size_t size);
std::size_t scanner_prototype_count(void);
int scanner_set_handwriting_mode(int enabled);
uint8_t* scanner_export_prototypes(std::size_t* out_size);
void scanner_free_bytes(uint8_t* data);
char* scanner_read(const uint8_t* data, std::size_t size);
char* scanner_read_with_overrides(const uint8_t* data, std::size_t size,
                                  const char* overrides_json);
char* scanner_read_ink(const uint8_t* data, std::size_t size);
char* scanner_read_ink_with_overrides(const uint8_t* data, std::size_t size,
                                      const char* overrides_json);
char* scanner_read_handwriting(const uint8_t* data, std::size_t size);
std::uint64_t scanner_open_ink_session(const uint8_t* data, std::size_t size);
std::uint64_t scanner_open_session(const uint8_t* data, std::size_t size);
char* scanner_session_read(std::uint64_t id);
char* scanner_session_relabel(std::uint64_t id, const char* overrides_json);
char* scanner_session_relation(std::uint64_t id, int symbol, const char* kind,
                               const char* target);
char* scanner_session_merge(std::uint64_t id, int first, int second);
char* scanner_session_split(std::uint64_t id, int symbol);
void scanner_close_session(std::uint64_t id);
void scanner_release_session(std::uint64_t id);
void scanner_finalize_session(void* token);
void scanner_free(char* text);
uint8_t* scanner_debug_stage(const uint8_t* data, std::size_t size,
                             const char* stage, std::size_t* out_length);
int scanner_add_ink_prototype(const char* label, const uint8_t* data,
                              std::size_t size);
int scanner_load_ink_prototypes(const uint8_t* data, std::size_t size);
std::size_t scanner_ink_prototype_count(void);
void scanner_clear_ink_prototypes(void);
uint8_t* scanner_export_ink_prototypes(std::size_t* out_length);
int scanner_camera_available(void);
int scanner_camera_start(int max_long_side);
void scanner_camera_stop(void);
int scanner_camera_running(void);
int scanner_camera_width(void);
int scanner_camera_height(void);
int32_t scanner_camera_frame(uint8_t* out, int32_t capacity);
int32_t scanner_camera_frame_capacity(void);
char* scanner_camera_error(void);
int scanner_model_load(const char* dir, int threads);
char* scanner_model_info(void);
char* scanner_read_neural(const uint8_t* data, std::size_t size, int top_n);
const char* scanner_version(void);
}

namespace {

int failures = 0;

void check(const std::string& label, bool ok, const std::string& detail = "") {
  std::cout << (ok ? "PASS " : "FAIL ") << label;
  if (!ok) {
    ++failures;
    if (!detail.empty()) std::cout << "   (" << detail << ")";
  }
  std::cout << "\n";
}

std::string take(char* raw) {
  if (raw == nullptr) return {};
  const std::string text(raw);
  scanner_free(raw);
  return text;
}

bool contains(const std::string& text, const std::string& needle) {
  return text.find(needle) != std::string::npos;
}

void testNullAndEmptyInputs() {
  const uint8_t dummy = 0;
  const uint8_t tiny[] = {0x89};
  check("scanner_read rejects null bytes",
        contains(take(scanner_read(nullptr, 0)), "\"error\":\"no image bytes"));
  check("scanner_read rejects zero length",
        contains(take(scanner_read(&dummy, 0)), "\"error\":\"no image bytes"));
  check("scanner_read rejects one-byte image",
        contains(take(scanner_read(tiny, sizeof tiny)), "\"ok\":false"));
  check("scanner_read_with_overrides tolerates null overrides",
        contains(take(scanner_read_with_overrides(nullptr, 0, nullptr)),
                 "\"ok\":false"));
  check("scanner_read_neural rejects null bytes",
        contains(take(scanner_read_neural(nullptr, 0, 3)), "\"ok\":false"));
  check("scanner_read_ink rejects null bytes",
        contains(take(scanner_read_ink(nullptr, 0)),
                 "\"error\":\"empty writing area"));
  check("scanner_read_ink_with_overrides rejects empty input",
        contains(take(scanner_read_ink_with_overrides(&dummy, 0, "")),
                 "\"error\":\"empty writing area"));
  check("scanner_read_handwriting rejects empty input",
        contains(take(scanner_read_handwriting(nullptr, 0)),
                 "\"ok\":false"));
  const uint8_t junk[] = {1, 2, 3};
  check("scanner_read_ink rejects truncated stroke buffer",
        contains(take(scanner_read_ink(junk, sizeof junk)), "\"ok\":false"));

  const infinit::scan::GrayImage png_image(1, 1, 128);
  const std::vector<uint8_t> png = infinit::scan::encodePng(png_image);
  const std::string read_png = take(scanner_read(png.data(), png.size()));
  check("valid image without loaded model fails cleanly",
        contains(read_png, "\"ok\":false") &&
            !contains(read_png, "\"status\":\"cancelled\""));
  check("failed read resets stage", scanner_stage() == 0);
  scanner_free(nullptr);
  scanner_free_bytes(nullptr);
}

void testSessionStubs() {
  check("scanner_open_session returns zero sentinel",
        scanner_open_session(nullptr, 0) == 0);
  check("scanner_open_ink_session returns zero sentinel",
        scanner_open_ink_session(nullptr, 0) == 0);
  auto requires_unavailable = [](const char* raw, const std::string& label) {
    const std::string json = take(const_cast<char*>(raw));
    check(label, contains(json, "\"ok\":false") &&
                     contains(json, "correction session API was removed"));
  };
  requires_unavailable(scanner_session_read(0), "session_read stub");
  requires_unavailable(scanner_session_read(999), "session_read unknown id");
  requires_unavailable(scanner_session_relabel(1, nullptr),
                       "session_relabel stub");
  requires_unavailable(
      scanner_session_relation(1, 0, nullptr, nullptr),
      "session_relation stub");
  requires_unavailable(scanner_session_merge(1, 0, 1), "session_merge stub");
  requires_unavailable(scanner_session_split(1, 0), "session_split stub");
  scanner_close_session(0);
  scanner_release_session(0);
  scanner_finalize_session(nullptr);
}

void testCancelAndStage() {
  scanner_cancel();
  scanner_cancel();
  check("cancel does not leave a busy stage", scanner_stage() == 0);
  const uint8_t bad = 0;
  const std::string after_cancel = take(scanner_read(&bad, 1));
  check("next read clears cancellation and keeps stage reset",
        contains(after_cancel, "\"ok\":false") &&
            !contains(after_cancel, "\"status\":\"cancelled\"") &&
            scanner_stage() == 0);
  scanner_cancel();
  const std::string ink_after_cancel =
      take(scanner_read_ink(nullptr, 0));
  check("ink read clears cancellation without stale state",
        contains(ink_after_cancel, "\"ok\":false") &&
            !contains(ink_after_cancel, "\"status\":\"cancelled\"") &&
            scanner_stage() == 0);
}

void testMiscStubsAndHandles() {
  void* handle = scanner_create();
  check("scanner_create returns a handle", handle != nullptr);
  scanner_destroy(handle);
  scanner_destroy(nullptr);
  scanner_set_validator(nullptr);

  check("load_templates accepts empty compatibility input",
        scanner_load_templates(nullptr, 0) == 1);
  check("load_prototypes accepts empty compatibility input",
        scanner_load_prototypes(nullptr, 0) == 1);
  check("add_prototype is disabled", scanner_add_prototype(nullptr, nullptr, 0) == 0);
  check("prototype count stays zero", scanner_prototype_count() == 0);
  check("handwriting mode is always accepted",
        scanner_set_handwriting_mode(1) == 1 &&
            scanner_set_handwriting_mode(0) == 1);
  std::size_t exported = 99;
  check("export_prototypes returns null and clears length",
        scanner_export_prototypes(&exported) == nullptr && exported == 0);
  check("export_prototypes tolerates null length",
        scanner_export_prototypes(nullptr) == nullptr);

  std::size_t debug_len = 99;
  check("debug_stage returns null and clears length",
        scanner_debug_stage(nullptr, 0, nullptr, &debug_len) == nullptr &&
            debug_len == 0);
  check("debug_stage tolerates null length",
        scanner_debug_stage(nullptr, 0, nullptr, nullptr) == nullptr);

  check("add_ink_prototype is disabled",
        scanner_add_ink_prototype(nullptr, nullptr, 0) == 0);
  check("load_ink_prototypes accepts empty input",
        scanner_load_ink_prototypes(nullptr, 0) == 1);
  check("ink prototype count stays zero", scanner_ink_prototype_count() == 0);
  scanner_clear_ink_prototypes();
  std::size_t ink_len = 99;
  check("export_ink_prototypes returns null and clears length",
        scanner_export_ink_prototypes(&ink_len) == nullptr && ink_len == 0);
  check("export_ink_prototypes tolerates null length",
        scanner_export_ink_prototypes(nullptr) == nullptr);

  check("missing model load fails cleanly",
        scanner_model_load("/nonexistent/infinit-model-dir", 0) == 0);
  const std::string info = take(scanner_model_info());
  check("model_info reports valid JSON", info.front() == '{' &&
                                             info.back() == '}' &&
                                             contains(info, "\"loaded\":"));
  check("version string is present",
        scanner_version() != nullptr &&
            contains(scanner_version(), "infinit-scanner"));
}

void testCameraAbiAndErrorOwnership() {
  scanner_camera_stop();
  scanner_camera_stop();
  check("closed camera is not running", scanner_camera_running() == 0);
  check("closed camera reports zero size",
        scanner_camera_width() == 0 && scanner_camera_height() == 0);
  uint8_t buffer[8] = {0};
  check("camera_frame rejects null buffer", scanner_camera_frame(nullptr, 0) == -1);
  check("camera_frame rejects zero capacity",
        scanner_camera_frame(buffer, 0) == -1);
  check("camera_frame rejects negative capacity",
        scanner_camera_frame(buffer, -4) == -1);
  check("camera_frame with tiny closed buffer reports no frame",
        scanner_camera_frame(buffer, 1) == -2);
  check("camera_frame_capacity is non-negative",
        scanner_camera_frame_capacity() >= 0);
  const int available = scanner_camera_available();
  check("camera_available returns a boolean", available == 0 || available == 1);

  // scanner_camera_error hands out malloc-owned memory; scanner_free must
  // release every copy without leaking under ASan/LSan.
  for (int i = 0; i < 3; ++i) {
    char* message = scanner_camera_error();
    check("camera_error returns an owned copy", message != nullptr);
    if (message != nullptr) {
      const std::string copy(message);
      scanner_free(message);
      check("camera_error copy is NUL terminated",
            copy.size() == std::strlen(copy.c_str()));
    }
  }
}

}  // namespace

int main() {
  testNullAndEmptyInputs();
  testSessionStubs();
  testCancelAndStage();
  testMiscStubsAndHandles();
  testCameraAbiAndErrorOwnership();
  std::cout << (failures == 0 ? "ok\n"
                              : "failures: " + std::to_string(failures) + "\n");
  return failures == 0 ? 0 : 1;
}
