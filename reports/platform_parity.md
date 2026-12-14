# Platform and packaging parity (phase 6)

Measured on the host, 2026-11-30. Only what was actually available is claimed.

## Available

| Platform | Evidence | Result |
|---|---|---|
| Linux x64 | `app/build/linux/x64/release/bundle/` (built 14:52) | `infinit`, `lib/libodecore.so`, `libapp.so` and the file-selector plugin are present |
| Linux x64 core | `core/build/lib/libodecore.so` | 269 `ctest` cases pass, contract and doc-tests pass |

The Linux bundle does **not** contain `libmathrecog.so` or a model directory,
matching AN-014. Scanning on a release bundle therefore reports the recogniser
as unavailable and keeps the keyboard.

## Not available

| Platform | Why | Consequence |
|---|---|---|
| Android | `adb devices` lists none; no emulator is installed | The APK path is unverified on a device. A stale local `release/infinit-lab-1.0.6-android-fa.apk` exists but is 1.0.6 and git-ignored (AN-016) |
| Windows | no MinGW/MSVC toolchain on this Linux host | installer, portable zip and DLL search path are unverified |
| Web | the core is a native library and Flutter web cannot load it | not a supported target in the README |

`flutter devices` sees Linux desktop and Chrome only; Chrome is not a shipping
target for this app.

## Packaging install/uninstall

The plan asks for a clean-directory install, launch and uninstall. Release is
deferred (B-001/B-002), and the Linux packaging scripts expect a versioned
artifact from the release workflow. Running them now would create a new local
artifact whose version and signing state are not the released ones, so the
install/uninstall pass is deferred with the release work. What was checked:

- `scripts/audit/check_versions.sh` passes: file-name examples, generated app
  version and engine version all agree with `pubspec.yaml` 1.0.7.
- `scripts/android/verify_apk_signature.sh` is unchanged and still targets the
  release keystore path; it was not run because no fresh APK was produced.

## Verdict

Linux desktop parity is measured. Android, Windows, clean install/uninstall and
a signed release artifact remain unverified and must not be claimed as passing.
