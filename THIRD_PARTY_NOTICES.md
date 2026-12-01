# Third-party notices

Infinit Lab itself is Apache-2.0 (see `LICENSE` and `NOTICE`). The components
below are bundled or linked into a release build. Full licence texts for the
Dart packages are also registered with Flutter's `LicenseRegistry` and shown on
the in-app licence page; the texts for the native components live next to their
sources or in the package metadata.

## Application runtime

| Component | Version / source | Licence |
|---|---|---|
| Flutter and the Dart SDK | pinned by `.github/workflows/release.yml` | BSD-3-Clause |
| `flutter_math_fork` | `app/pubspec.yaml` | MIT |
| `ffi` | `app/pubspec.yaml` | BSD-3-Clause |
| `file_selector` | `app/pubspec.yaml` | BSD-3-Clause |
| `image` | `app/pubspec.yaml` | MIT |
| `cupertino_icons` | `app/pubspec.yaml` | MIT |
| Vazirmatn font | `app/assets/fonts/` | SIL Open Font License 1.1 |
| Space Grotesk font | `app/assets/fonts/SpaceGrotesk.ttf` | SIL Open Font License 1.1 |

## Native components

| Component | Source | Licence |
|---|---|---|
| ONNX Runtime | fetched by `scripts/fetch_onnxruntime.sh` into `recognizer/third_party/onnxruntime/`; `onnxruntime.dll`/`libonnxruntime.so` ship next to the recognizer | MIT |
| pix2text-mfr model (int8) | bundled at `app/assets/models/pix2text-mfr-int8/`; the MIT text from the upstream project ships beside it as `LICENSE` | MIT, Copyright (c) 2022 BreezeDeus |
| stb_image / stb_image_write | `scanner/third_party/` | Public domain / MIT (dual) |
| OpenCV | optional build-time dependency of the scanner tests; not shipped | Apache-2.0 |

## Tests and tools only

`pytest`, `sympy` and the Flutter test SDK are development dependencies; they
are not part of a release artifact. Transitive Dart packages are pinned in
`app/pubspec.lock` and carry their own licences, shown on the licence page.
