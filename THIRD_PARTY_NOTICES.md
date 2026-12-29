# Third-party notices

infinit itself is Apache-2.0 (see `LICENSE` and `NOTICE`). The components
below are bundled or linked into a release build. Full licence texts for the
Dart packages are registered with Flutter's `LicenseRegistry` and shown on the
in-app licence page; the native components' notices and licence texts live in
`app/assets/legal/NATIVE_NOTICES.txt` and are shown on the same page. The
canonical licence texts live in `docs/compliance/licenses/` and are shipped as
`licenses/` with Linux and Windows packages.

Compliance follows the four-tier policy in `docs/license_compliance.md` and
the declarative manifest in `docs/compliance/third_party_manifest.json`.

## Application runtime

| Component | Version / source | Licence |
|---|---|---|
| Flutter and the Dart SDK | pinned by `.github/workflows/release.yml` | BSD-3-Clause |
| `flutter_math_fork` | `app/pubspec.yaml` | Apache-2.0 |
| `ffi` | `app/pubspec.yaml` | BSD-3-Clause |
| `file_selector` | `app/pubspec.yaml` | BSD-3-Clause |
| `image` | `app/pubspec.yaml` | MIT |
| `cupertino_icons` | `app/pubspec.yaml` | MIT |
| `crypto` | `app/pubspec.yaml` | BSD-3-Clause |
| `webview_flutter` | `app/pubspec.yaml` | BSD-3-Clause |
| `sqlite3` | `app/pubspec.yaml` | MIT |
| `sqlite3_flutter_libs` | `app/pubspec.yaml` | MIT (the bundled SQLite library is public domain / SPDX `blessing`) |
| Vazirmatn font | `app/assets/fonts/` | SIL Open Font License 1.1 (`OFL-1.1`) |
| Space Grotesk font | `app/assets/fonts/SpaceGrotesk.ttf` | SIL Open Font License 1.1 (`OFL-1.1`) |

## Native components

| Component | Source | Licence |
|---|---|---|
| stb_image v2.34 / stb_image_write v1.19 | `scanner/third_party/` | MIT (selected from MIT OR Unlicense) |
| ONNX Runtime 1.32.0 | recognizer runtime bundled when the INT8 model is enabled (`scanner/third_party/onnxruntime/`) | MIT |
| OpenCV | optional desktop camera only (`ODE_SCANNER_VIDEO`, off by default on Linux; not the image decoder) | Apache-2.0 |
| llama.cpp / ggml | optional assistant runtime pinned at `v1.2.0` (`third_party/llama.cpp/`) | MIT |

The dual-licensed `stb_image` and `stb_image_write` headers are used under the
`MIT` branch of their `MIT OR Unlicense` upstream licence. The explicit
selection is recorded in `docs/compliance/third_party_manifest.json` and in
`app/assets/legal/NATIVE_NOTICES.txt`.

## Hosted study library

The English study library is hosted separately at
<https://amirx011.github.io/infinit-study/> from the `amirx011/infinit-study`
repository. It is not bundled into the app, so its browser runtime components
(React, ReactDOM, htm and three.js) are not redistributed by this package.
Their notices are maintained in the `infinit-study` repository.

## On-demand model catalog (Tier 4)

`app/assets/assistant/model_catalog.json` and its Dart mirror `kModelCatalog`
are metadata only. infinit does not bundle or redistribute model weights in its
installers, archives or APKs. Every model is downloaded only when the user
explicitly chooses it, from the immutable Hugging Face revision recorded in the
catalog. Individual model IDs and model-specific licences are intentionally not
listed here; the catalog policy, schema guard and pre-download licence notice
live in `docs/license_compliance.md`, `scripts/audit/verify_model_catalog.py`
and the Model Manager UI. If a model weight is ever embedded in a release, it
leaves Tier 4 and must be added to this file and the Tier 1 manifest.

## Tests and tools only

`pytest`, `sympy`, `scipy`, `networkx`, `statsmodels` and the Flutter test SDK
are development/test dependencies; they are not part of a release artifact.
All 78 Dart packages pinned in `app/pubspec.lock` are recorded with their
licences in `docs/compliance/third_party_manifest.json` (`BSD-3-Clause`,
`Apache-2.0`, `MIT` or `BSD-2-Clause`) and shown on the licence page.
Compliance tooling (Syft, audit scripts) is Apache-2.0/OSI-permissive and never
ships in an artifact.
