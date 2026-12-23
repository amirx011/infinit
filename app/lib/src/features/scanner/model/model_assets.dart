// Provisioning for the formula-recognition weights.
//
// ONNX Runtime loads models from real files, while Flutter assets live inside
// the APK.  This class copies the three files once per install into the app's
// private data directory and returns that path; the native side then owns them.
//
// A build without the model assets (INFINIT_RECOGNIZER=0) simply returns null;
// the scanner is then unavailable, because there is no classical fallback.
import 'dart:io';
import 'dart:math' as math;

import 'package:flutter/services.dart';

import '../../../app_version.dart';

class ScannerModelAssets {
  static const files = ['encoder_model.onnx', 'decoder_model.onnx', 'vocab.txt'];

  static const String assetPrefix = 'assets/scanner/model_v2/';

  static const String _stampName = '.stamp';

  /// Copies the bundled model next to the app's data and returns its directory,
  /// or null when the assets are absent, partial or unreadable.  [root] lets a
  /// caller that provisions its own copy (desktop, tests) choose the directory;
  /// the app uses the private per-install one.
  ///
  /// In production (`bundle == null`) a version stamp lets a warm start return
  /// the existing copy without loading 31 MB of assets into the Dart heap.
  /// Otherwise the files are streamed one at a time into a staging directory
  /// and swapped in whole, so an interrupted copy never leaves a partial model.
  static Future<String?> stage({AssetBundle? bundle, String? root}) async {
    final production = bundle == null;
    final source = bundle ?? rootBundle;
    final base = root ?? await _dataRoot();
    if (base == null) return null;

    final sep = Platform.pathSeparator;
    final dir = Directory('$base${sep}model_v2');
    // Unique per call: parallel test files (or two app instances) stage into
    // the same data root, and a shared `.staging` directory let one delete or
    // truncate the files the other was loading.
    final token = math.Random().nextInt(1 << 32);
    final staging = Directory('${dir.path}.staging-$pid-$token');

    if (production) {
      try {
        final stamp = File('${dir.path}$sep$_stampName');
        if (await stamp.exists() &&
            (await stamp.readAsString()).trim() ==
                '$kAppVersion+$kAppBuildNumber') {
          var complete = true;
          for (final name in files) {
            final file = File('${dir.path}$sep$name');
            if (!await file.exists() || await file.length() == 0) {
              complete = false;
              break;
            }
          }
          if (complete) return dir.path;
        }
      } catch (_) {
        // An unreadable stamp only means the copy must be rebuilt.
      }
    }

    try {
      if (await staging.exists()) await staging.delete(recursive: true);
      await staging.create(recursive: true);
      for (final name in files) {
        final key = '$assetPrefix$name';
        try {
          final data = await source.load(key);
          final bytes = data.buffer.asUint8List(
            data.offsetInBytes,
            data.lengthInBytes,
          );
          await File(
            '${staging.path}$sep$name',
          ).writeAsBytes(bytes, flush: true);
        } finally {
          // rootBundle caches every byte it loads; release each file as soon
          // as it is on disk so a cold start never holds all 31 MB at once.
          source.evict(key);
        }
      }

      // Reuse an identical existing copy; otherwise swap the complete staging
      // directory in, so model_v2 is either old-and-whole or new-and-whole.
      var current = await dir.exists();
      if (current) {
        for (final name in files) {
          final existing = File('${dir.path}$sep$name');
          final staged = File('${staging.path}$sep$name');
          if (!await existing.exists() ||
              await existing.length() != await staged.length()) {
            current = false;
            break;
          }
        }
      }
      if (current) {
        await staging.delete(recursive: true);
      } else {
        if (await dir.exists()) await dir.delete(recursive: true);
        await staging.rename(dir.path);
      }

      if (production) {
        try {
          await File(
            '${dir.path}$sep$_stampName',
          ).writeAsString('$kAppVersion+$kAppBuildNumber', flush: true);
        } catch (_) {
          // A missing stamp only forces the copy to be checked next launch.
        }
      }
      return dir.path;
    } catch (_) {
      // A recognizer-free build ships no model assets; that is not an error.
      try {
        if (await staging.exists()) await staging.delete(recursive: true);
      } catch (_) {
        // Best effort cleanup.
      }
      return null;
    }
  }

  static Future<String?> _dataRoot() async {
    if (Platform.isAndroid) {
      try {
        return await const MethodChannel(
          'ir.infinit/settings',
        ).invokeMethod<String>('files_dir');
      } catch (_) {
        return null;
      }
    }
    final environment = Platform.environment;
    if (Platform.isWindows) {
      final appData = environment['APPDATA'];
      if (appData == null || appData.isEmpty) return null;
      return '$appData\\infinit';
    }
    final xdg = environment['XDG_DATA_HOME'];
    if (xdg != null && xdg.isNotEmpty) return '$xdg/infinit';
    final home = environment['HOME'];
    if (home == null || home.isEmpty) return null;
    return '$home/.local/share/infinit';
  }
}
