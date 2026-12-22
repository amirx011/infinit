#ifndef RUNNER_FLUTTER_WINDOW_H_
#define RUNNER_FLUTTER_WINDOW_H_

#include <flutter/dart_project.h>
#include <flutter/encodable_value.h>
#include <flutter/flutter_view_controller.h>
#include <flutter/method_channel.h>

#include <memory>

#include "win32_window.h"

// A window that does nothing but host a Flutter view.
class FlutterWindow : public Win32Window {
 public:
  // Creates a new FlutterWindow hosting a Flutter view running |project|.
  explicit FlutterWindow(const flutter::DartProject& project);
  virtual ~FlutterWindow();

 protected:
  // Win32Window:
  bool OnCreate() override;
  void OnDestroy() override;
  LRESULT MessageHandler(HWND window, UINT const message, WPARAM const wparam,
                         LPARAM const lparam) noexcept override;

 private:
  // The project to run.
  flutter::DartProject project_;

  // The Flutter instance hosted by this window.
  std::unique_ptr<flutter::FlutterViewController> flutter_controller_;

  // Drag-and-drop and Ctrl+V: the runner turns a dropped file or a clipboard
  // image into a path the Dart scanner can read.
  std::unique_ptr<flutter::MethodChannel<flutter::EncodableValue>>
      import_channel_;

  // App palette -> native window caption, so the title bar matches the app
  // instead of the Windows personalisation colour.
  std::unique_ptr<flutter::MethodChannel<flutter::EncodableValue>>
      system_ui_channel_;
};

#endif  // RUNNER_FLUTTER_WINDOW_H_
