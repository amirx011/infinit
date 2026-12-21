# Third-party notices

infinit itself is Apache-2.0 (see `LICENSE` and `NOTICE`). The components
below are bundled or linked into a release build. Full licence texts for the
Dart packages are registered with Flutter's `LicenseRegistry` and shown on the
in-app licence page; the native components' notices and licence texts live in
`app/assets/legal/NATIVE_NOTICES.txt` and are shown on the same page.

## Application runtime

| Component | Version / source | Licence |
|---|---|---|
| Flutter and the Dart SDK | pinned by `.github/workflows/release.yml` | BSD-3-Clause |
| `flutter_math_fork` | `app/pubspec.yaml` | MIT |
| `ffi` | `app/pubspec.yaml` | BSD-3-Clause |
| `file_selector` | `app/pubspec.yaml` | BSD-3-Clause |
| `image` | `app/pubspec.yaml` | MIT |
| `cupertino_icons` | `app/pubspec.yaml` | MIT |
| `crypto` | `app/pubspec.yaml` | BSD-3-Clause |
| `webview_flutter` | `app/pubspec.yaml` | BSD-3-Clause |
| Vazirmatn font | `app/assets/fonts/` | SIL Open Font License 1.1 |
| Space Grotesk font | `app/assets/fonts/SpaceGrotesk.ttf` | SIL Open Font License 1.1 |

## Native components

| Component | Source | Licence |
|---|---|---|
| stb_image / stb_image_write | `scanner/third_party/` | Public domain / MIT (dual) |
| ONNX Runtime | recognizer runtime bundled when the INT8 model is enabled (`scanner/third_party/onnxruntime/`) | MIT |
| OpenCV | optional desktop camera only (`ODE_SCANNER_VIDEO`, off by default on Linux; not the image decoder) | Apache-2.0 |
| llama.cpp / ggml | optional assistant runtime pinned at `v1.2.0` (`third_party/llama.cpp/`) | MIT |

## Tests and tools only

`pytest`, `sympy` and the Flutter test SDK are development dependencies; they
are not part of a release artifact. Transitive Dart packages are pinned in
`app/pubspec.lock` and carry their own licences, shown on the licence page.
