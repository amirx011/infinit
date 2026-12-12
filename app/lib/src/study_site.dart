// Opens the standalone study library that ships with the app.
//
// The library is one self-contained HTML file in the assets. It is written to
// a temporary file and handed to the system browser, so it keeps working
// without a network connection. Desktop platforms use their own opener;
// Android asks the existing settings channel to serve the file through the
// FileProvider that already shares the handwriting export.
import 'dart:io';

import 'package:flutter/services.dart';

class StudySiteLauncher {
  const StudySiteLauncher._();

  static const _asset = 'assets/study/study_site.html';
  static const _channel = MethodChannel('ir.infinit/settings');
  static const _fileStem = 'infinit-study';

  /// Opens the library, optionally at one article's anchor.
  static Future<bool> open({String? articleId}) async {
    try {
      final data = await rootBundle.load(_asset);
      final bytes = data.buffer.asUint8List(
        data.offsetInBytes,
        data.lengthInBytes,
      );
      if (Platform.isAndroid) return await _openAndroid(bytes, articleId);
      return await _openDesktop(bytes, articleId);
    } catch (_) {
      return false;
    }
  }

  static Future<bool> _openAndroid(Uint8List bytes, String? articleId) async {
    final cache = await _channel.invokeMethod<String>('study_cache_dir');
    if (cache == null || cache.isEmpty) return false;
    final dir = Directory('$cache${Platform.pathSeparator}study');
    await dir.create(recursive: true);
    final file = File('${dir.path}${Platform.pathSeparator}study_site.html');
    await file.writeAsBytes(bytes, flush: true);
    return await _channel.invokeMethod<bool>('open_study_site', {
          'path': file.path,
          'article': articleId,
        }) ??
        false;
  }

  static Future<bool> _openDesktop(Uint8List bytes, String? articleId) async {
    final dir = Directory(
      '${Directory.systemTemp.path}${Platform.pathSeparator}$_fileStem',
    );
    await dir.create(recursive: true);
    final file = File('${dir.path}${Platform.pathSeparator}study_site.html');
    await file.writeAsBytes(bytes, flush: true);
    final uri = Uri.file(file.path);
    final target = articleId == null || articleId.isEmpty
        ? uri
        : uri.replace(fragment: '/article/$articleId');
    if (Platform.isMacOS) return _run('open', [target.toString()]);
    if (Platform.isWindows) {
      return _run('cmd', ['/c', 'start', '', target.toString()]);
    }
    if (Platform.isLinux) return _run('xdg-open', [target.toString()]);
    return false;
  }

  static Future<bool> _run(String executable, List<String> arguments) async {
    try {
      final result = await Process.run(executable, arguments);
      return result.exitCode == 0;
    } catch (_) {
      return false;
    }
  }
}
