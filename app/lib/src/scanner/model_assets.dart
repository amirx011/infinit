// Provisioning for the formula-recognition weights.
//
// ONNX Runtime loads models from real files, while Flutter assets live inside
// the APK.  This class copies the three files once per install into the app's
// private data directory and returns that path; the native side then owns them.
//
// A build without the model assets (INFINIT_RECOGNIZER=0) simply returns null;
// the scanner is then unavailable, because there is no classical fallback.
import 'dart:io';

import 'package:flutter/services.dart';

class ScannerModelAssets {
  static const files = ['encoder_model.onnx', 'decoder_model.onnx', 'vocab.txt'];

  static const String assetPrefix = 'assets/scanner/model_v2/';

  /// Copies the bundled model next to the app's data and returns its directory,
  /// or null when the assets are absent, partial or unreadable.  [root] lets a
  /// caller that provisions its own copy (desktop, tests) choose the directory;
  /// the app uses the private per-install one.
  static Future<String?> stage({AssetBundle? bundle, String? root}) async {
    final source = bundle ?? rootBundle;
    final base = root ?? await _dataRoot();
    if (base == null) return null;

    final payload = <String, Uint8List>{};
    try {
      for (final name in files) {
        final data = await source.load('$assetPrefix$name');
        payload[name] = data.buffer.asUint8List(
          data.offsetInBytes,
          data.lengthInBytes,
        );
      }
    } catch (_) {
      // A recognizer-free build ships no model assets; that is not an error.
      return null;
    }

    final dir = Directory('$base${Platform.pathSeparator}model_v2');
    try {
      var current = true;
      for (final name in files) {
        final file = File('${dir.path}${Platform.pathSeparator}$name');
        if (!await file.exists() ||
            await file.length() != payload[name]!.length) {
          current = false;
          break;
        }
      }
      if (!current) {
        await dir.create(recursive: true);
        for (final name in files) {
          await File(
            '${dir.path}${Platform.pathSeparator}$name',
          ).writeAsBytes(payload[name]!, flush: true);
        }
      }
      return dir.path;
    } catch (_) {
      return null;
    } finally {
      // rootBundle caches every byte it loads; without this the 31 MB pair
      // stays in the Dart heap for the life of the process even though the
      // native session owns the files now.
      for (final name in files) {
        source.evict('$assetPrefix$name');
      }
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
