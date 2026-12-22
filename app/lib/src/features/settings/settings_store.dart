import 'dart:convert';
import 'dart:io';

import 'package:flutter/services.dart';

/// Storage for the user preferences.  Linux uses a small JSON file; Android
/// uses native SharedPreferences through a platform channel (no extra plugin).
abstract class SettingsPersistence {
  Future<Map<String, String>> load();
  Future<void> save(Map<String, String> values);
}

class PlatformSettingsPersistence implements SettingsPersistence {
  static const MethodChannel _channel = MethodChannel('ir.infinit/settings');
  static int _tmpCounter = 0;

  @override
  Future<Map<String, String>> load() async {
    if (Platform.isAndroid) {
      final values = await _channel.invokeMapMethod<String, String>('load');
      return values ?? <String, String>{};
    }
    try {
      final file = _file();
      if (!await file.exists()) return <String, String>{};
      final decoded = jsonDecode(await file.readAsString());
      if (decoded is! Map) return <String, String>{};
      return decoded.map((k, v) => MapEntry(k.toString(), v.toString()));
    } catch (_) {
      return <String, String>{};
    }
  }

  @override
  Future<void> save(Map<String, String> values) async {
    if (Platform.isAndroid) {
      await _channel.invokeMethod<void>('save', values);
      return;
    }
    try {
      final file = _file();
      await file.parent.create(recursive: true);
      final temporary = File(
        '${file.path}.${DateTime.now().microsecondsSinceEpoch}.${_tmpCounter++}.tmp',
      );
      try {
        await temporary.writeAsString(jsonEncode(values), flush: true);
        try {
          await temporary.rename(file.path);
        } catch (_) {
          try {
            if (await file.exists()) await file.delete();
          } catch (_) {}
          await temporary.rename(file.path);
        }
      } catch (_) {
        try {
          if (await temporary.exists()) await temporary.delete();
        } catch (_) {}
      }
    } catch (_) {
      // Preferences are non-critical; the app still works with defaults.
    }
  }

  File _file() {
    if (Platform.isWindows) {
      final appData = Platform.environment['APPDATA'];
      final base = (appData != null && appData.isNotEmpty) ? appData : '.';
      return File('$base\\infinit\\settings.json');
    }
    final xdg = Platform.environment['XDG_CONFIG_HOME'];
    final home = Platform.environment['HOME'];
    final base = (xdg != null && xdg.isNotEmpty)
        ? xdg
        : (home != null && home.isNotEmpty ? '$home/.config' : '.config');
    return File('$base/infinit/settings.json');
  }
}

class MemorySettingsPersistence implements SettingsPersistence {
  MemorySettingsPersistence([Map<String, String>? initial])
    : _values = {...?initial};

  final Map<String, String> _values;

  @override
  Future<Map<String, String>> load() async => Map<String, String>.from(_values);

  @override
  Future<void> save(Map<String, String> values) async {
    _values
      ..clear()
      ..addAll(values);
  }
}
