// Copies the bundled recognition model out of the asset bundle and into a
// writable directory the native library can open.
//
// The model is about 31 MB of ONNX files plus its vocabulary. They travel as
// Flutter assets, which are plain files in a desktop bundle but live inside the
// APK on Android, so recognition always reads the same extracted copy. The copy
// happens once: a revision stamp makes later starts a single stat.
import 'dart:io';

import 'package:flutter/services.dart';

/// Installs the recognizer model next to the user's data and returns the
/// directory the native side expects, or null when the assets are absent.
class ModelProvisioner {
  ModelProvisioner._();

  static const String assetDir = 'assets/models/pix2text-mfr-int8';
  static const String folderName = 'pix2text-mfr-int8';

  /// Bump this when the files in [assetDir] change; the extracted copy is
  /// replaced on the next start.
  static const String revision = 'pix2text-mfr-int8-r1';

  static const List<String> files = <String>[
    'encoder_model.onnx',
    'decoder_model.onnx',
    'vocab.txt',
  ];

  static const String _stampName = '.revision';

  static Future<Directory?>? _pending;

  /// The writable root the model store also uses. Android has no equivalent
  /// of XDG data home, so this is the cache directory there.
  static Directory defaultBase() => _defaultBase();

  /// Cached form of [provision]. A failed attempt is not cached, so a missing
  /// asset that appears later is picked up without a restart.
  static Future<Directory?> ensure() {
    final existing = _pending;
    if (existing != null) return existing;
    final future = provision()
        .then<Directory?>((dir) => dir)
        .catchError((Object _) => null)
        .whenComplete(() => _pending = null);
    _pending = future;
    return future;
  }

  /// Copies the assets when the extracted copy is missing or stale. Exposed for
  /// tests, which pass a small fake bundle and a temporary directory.
  static Future<Directory?> provision({AssetBundle? bundle, Directory? base}) async {
    final root = base ?? _defaultBase();
    final target = Directory('${root.path}/models/$folderName');
    if (await _isCurrent(target)) return target;

    await root.create(recursive: true);
    await Directory('${root.path}/models').create(recursive: true);
    final stamp = DateTime.now().microsecondsSinceEpoch;
    final temp = Directory('${root.path}/.model-$stamp');
    await temp.create(recursive: true);
    try {
      final assets = bundle ?? rootBundle;
      for (final name in files) {
        final data = await assets.load('$assetDir/$name');
        final bytes = data.buffer.asUint8List(
          data.offsetInBytes,
          data.lengthInBytes,
        );
        await File('${temp.path}/$name').writeAsBytes(bytes, flush: true);
      }
      await File('${temp.path}/$_stampName').writeAsString(revision, flush: true);
      if (await target.exists()) await target.delete(recursive: true);
      await temp.rename(target.path);
    } catch (_) {
      if (await temp.exists()) await temp.delete(recursive: true);
      rethrow;
    }
    return target;
  }

  static Future<bool> _isCurrent(Directory target) async {
    final stamp = File('${target.path}/$_stampName');
    if (!await stamp.exists()) return false;
    if ((await stamp.readAsString()).trim() != revision) return false;
    for (final name in files) {
      final file = File('${target.path}/$name');
      if (!await file.exists() || await file.length() == 0) return false;
    }
    return true;
  }

  /// A per-user location. Android has no bundled writable path, so the cache
  /// directory is the one place the app can always write without a plugin.
  static Directory _defaultBase() {
    final env = Platform.environment;
    if (Platform.isAndroid) {
      return Directory('${Directory.systemTemp.path}/infinit-lab');
    }
    if (Platform.isWindows) {
      final local = env['LOCALAPPDATA'];
      if (local != null && local.isNotEmpty) {
        return Directory('$local\\Infinit Lab');
      }
    } else if (Platform.isLinux || Platform.isMacOS) {
      final xdg = env['XDG_DATA_HOME'];
      if (xdg != null && xdg.isNotEmpty) {
        return Directory('$xdg/infinit-lab');
      }
      final home = env['HOME'];
      if (home != null && home.isNotEmpty) {
        return Directory('$home/.local/share/infinit-lab');
      }
    }
    return Directory('${Directory.systemTemp.path}/infinit-lab');
  }
}
