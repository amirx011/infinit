// Opt-in corpus of handwriting samples: the ink the user drew plus the
// expression they confirmed after reviewing it. It is the only training data
// this project may use for the handwriting model (the public corpora are
// non-commercial), and it never leaves the device unless the user exports it.
//
// Storage is a JSONL file: one sample per line, so a partial file is still
// readable and an export is a byte copy.
import 'dart:convert';
import 'dart:io';

import 'package:flutter/services.dart';

class CaptureStore {
  CaptureStore({MethodChannel? channel, bool? android, Directory? desktopDir})
    : _channel = channel ?? const MethodChannel('ir.infinit/settings'),
      _android = android ?? Platform.isAndroid,
      _overrideDir = desktopDir;

  final MethodChannel _channel;
  final bool _android;
  final Directory? _overrideDir;

  /// Hard cap so a long-running installation cannot fill the phone. 5k
  /// expressions is already far more than one fine-tuning round needs.
  static const int maxSamples = 5000;

  Future<bool> isEnabled() async {
    try {
      if (_android) {
        return await _channel.invokeMethod<bool>('capture_enabled') ?? false;
      }
      return await _flagFile().exists();
    } catch (_) {
      return false;
    }
  }

  Future<void> setEnabled(bool value) async {
    try {
      if (_android) {
        await _channel.invokeMethod<void>('set_capture_enabled', {
          'value': value,
        });
        return;
      }
      final flag = _flagFile();
      if (value) {
        await flag.parent.create(recursive: true);
        await flag.writeAsString('1', flush: true);
      } else if (await flag.exists()) {
        await flag.delete();
      }
    } catch (_) {
      // A failed preference write must not break drawing.
    }
  }

  Future<int> count() async {
    try {
      if (_android) {
        return await _channel.invokeMethod<int>('capture_count') ?? 0;
      }
      final file = _file();
      if (!await file.exists()) return 0;
      return (await file.readAsLines())
          .where((l) => l.trim().isNotEmpty)
          .length;
    } catch (_) {
      return 0;
    }
  }

  /// Appends one sample. Returns false when the corpus is full or the write
  /// failed; the caller shows the full-corpus hint instead of retrying.
  Future<bool> append(Map<String, dynamic> sample) async {
    try {
      if (_android) {
        return await _channel.invokeMethod<bool>('capture_append', {
              'data': jsonEncode(sample),
            }) ??
            false;
      }
      final file = _file();
      await file.parent.create(recursive: true);
      if (await count() >= maxSamples) return false;
      await file.writeAsString(
        '${jsonEncode(sample)}\n',
        mode: FileMode.append,
        flush: true,
      );
      return true;
    } catch (_) {
      return false;
    }
  }

  /// Copies the corpus to a shareable file and returns its path, or null when
  /// there is nothing to export. Android opens the system share sheet.
  Future<String?> export() async {
    try {
      if (_android) {
        return await _channel.invokeMethod<String>('capture_export');
      }
      final source = _file();
      if (!await source.exists()) return null;
      final stamp = DateTime.now()
          .toIso8601String()
          .replaceAll(RegExp(r'[:.]'), '-')
          .substring(0, 19);
      final dir = await _exportDir();
      final target = File('${dir.path}/infinit-handwriting-$stamp.jsonl');
      await target.parent.create(recursive: true);
      await target.writeAsBytes(await source.readAsBytes(), flush: true);
      return target.path;
    } catch (_) {
      return null;
    }
  }

  Future<void> clear() async {
    try {
      if (_android) {
        await _channel.invokeMethod<void>('capture_clear');
        return;
      }
      final file = _file();
      if (await file.exists()) await file.delete();
    } catch (_) {
      // Clearing is best effort; the next export simply still has the data.
    }
  }

  /// Builds the payload for one confirmed board sample. The board hands over
  /// the same geometry it autosaves (`[x, y]` points and typed-symbol anchors),
  /// so the training rasteriser can rebuild the exact image the model saw.
  /// Coordinates are rounded to a tenth of a logical pixel: below that the pen
  /// noise is larger than the quantisation, and the file stays small enough to
  /// keep thousands of rows.
  static Map<String, dynamic> boardSample({
    required String latex,
    required String expression,
    required List<dynamic> strokes,
    required List<dynamic> typed,
    required Size canvas,
    bool edited = false,
    String? originalLatex,
  }) {
    return {
      'v': 1,
      'at': DateTime.now().millisecondsSinceEpoch,
      'source': 'board',
      'latex': latex,
      'expression': expression,
      'edited': edited,
      if (originalLatex != null && originalLatex != latex)
        'original_latex': originalLatex,
      'canvas': [canvas.width.round(), canvas.height.round()],
      'strokes': [
        for (final stroke in strokes)
          [
            for (final point in (stroke as List)) ...[
              _round(point[0]),
              _round(point[1]),
            ],
          ],
      ],
      'typed': typed,
    };
  }

  static double _round(dynamic value) =>
      ((value as num).toDouble() * 10).round() / 10;

  File _file() => File('${_baseDir().path}/handwriting/samples.jsonl');

  File _flagFile() => File('${_baseDir().path}/handwriting/enabled');

  Directory _baseDir() {
    final override = _overrideDir;
    if (override != null) return override;
    if (Platform.isWindows) {
      final appData = Platform.environment['APPDATA'];
      final base = (appData != null && appData.isNotEmpty) ? appData : '.';
      return Directory('$base\\infinit');
    }
    final xdg = Platform.environment['XDG_CONFIG_HOME'];
    final home = Platform.environment['HOME'];
    final base = (xdg != null && xdg.isNotEmpty)
        ? xdg
        : (home != null && home.isNotEmpty ? '$home/.config' : '.config');
    return Directory('$base/infinit');
  }

  Future<Directory> _exportDir() async {
    final home = Platform.environment['HOME'];
    if (home != null && home.isNotEmpty) {
      final desktop = Directory('$home/Desktop');
      if (await desktop.exists()) return desktop;
      return Directory(home);
    }
    return _baseDir();
  }
}
