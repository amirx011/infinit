// Serves the bundled study library to the in-app browser and, on platforms
// without a WebView, to the system browser.
//
// The library is one self-contained HTML file in the assets. It is staged once
// per app version so the multi-megabyte asset is not kept in the Dart heap, then either
// served over a loopback HTTP server to the WebView or written to a shareable
// cache file for the platform opener. Nothing is fetched from the network.
import 'dart:async';
import 'dart:io';

import 'package:flutter/foundation.dart';
import 'package:flutter/services.dart';
import 'package:webview_flutter/webview_flutter.dart';

import '../../app_version.dart';

/// One loopback server that serves the staged study library.
class StudySiteSession {
  StudySiteSession({
    required this.uri,
    required this.file,
    this.server,
    this.isPlaceholder = false,
  });

  final Uri uri;
  final File file;
  final HttpServer? server;

  /// True when the public build staged the small "not bundled" page instead of
  /// the full library. The browser page then simply shows that page.
  final bool isPlaceholder;

  Future<void> dispose() async {
    await server?.close(force: true);
  }
}

class StudySiteLauncher {
  const StudySiteLauncher._();

  static const String _asset = 'assets/study/study_site.html';
  static const String _placeholderAsset = 'assets/study/placeholder.html';
  static const String _fileName = 'study_site.html';
  static const String _stampName = '.study_site.stamp';
  static const MethodChannel _channel = MethodChannel('ir.infinit/settings');

  /// Anything smaller cannot be the generated library with 65 articles; the
  /// placeholder is a few kilobytes and the real file is well over a megabyte.
  static const int minimumStudyBytes = 900 * 1024;

  // A stable port keeps the WebView origin, and with it the reading progress in
  // localStorage, identical across launches. The range is only a fallback for
  // the rare case where the preferred port is already taken.
  static const int _preferredPort = 47615;
  static const int _portAttempts = 8;

  /// True when a WebView implementation is registered for this platform.
  ///
  /// The app ships the Android WebView package only, so Linux and Windows keep
  /// using the system browser fallback.
  static bool get supportsInAppWebView {
    if (kIsWeb) return false;
    return WebViewPlatform.instance != null;
  }

  static String get _expectedStamp => '$kAppVersion+$kAppBuildNumber';

  /// A writable cache root for the staged file.
  ///
  /// Android already hands the app a cache directory over the settings
  /// channel; the desktop branches use the platform cache convention and fall
  /// back to the system temporary directory when the environment is unusual.
  static Future<Directory> _defaultRootDir() async {
    if (Platform.isAndroid) {
      try {
        final cache = await _channel.invokeMethod<String>('study_cache_dir');
        if (cache != null && cache.isNotEmpty) return Directory(cache);
      } catch (_) {}
    }
    if (Platform.isLinux || Platform.isMacOS) {
      final env = Platform.environment;
      final home = env['HOME'];
      final xdg = env['XDG_CACHE_HOME'];
      String? base;
      if (xdg != null && xdg.isNotEmpty) {
        base = xdg;
      } else if (home != null && home.isNotEmpty) {
        base = '$home${Platform.pathSeparator}.cache';
      }
      if (base != null) {
        return Directory('$base${Platform.pathSeparator}infinit');
      }
    }
    if (Platform.isWindows) {
      final env = Platform.environment;
      final local = env['LOCALAPPDATA'];
      final base = (local != null && local.isNotEmpty) ? local : env['TEMP'];
      if (base != null && base.isNotEmpty) {
        return Directory('$base${Platform.pathSeparator}Infinit');
      }
    }
    return Directory.systemTemp;
  }

  /// Loads the full library when it is bundled, otherwise the placeholder.
  ///
  /// Public builds do not ship `study_site.html`, so the fallback keeps the
  /// study screen working with an honest message instead of an empty WebView.
  static Future<Uint8List> _loadSource(AssetBundle source) async {
    try {
      final data = await source.load(_asset);
      final bytes = data.buffer.asUint8List(
        data.offsetInBytes,
        data.lengthInBytes,
      );
      if (bytes.length >= minimumStudyBytes) {
        return bytes;
      }
    } catch (_) {
      // Asset absent: fall through to the placeholder.
    }
    final data = await source.load(_placeholderAsset);
    return data.buffer.asUint8List(data.offsetInBytes, data.lengthInBytes);
  }

  /// True when [file] is the small placeholder rather than the full library.
  static Future<bool> isPlaceholderFile(File file) async {
    try {
      return await file.length() < minimumStudyBytes;
    } catch (_) {
      return true;
    }
  }

  /// Stages `study_site.html` once per app version and frees the asset buffer.
  ///
  /// When the full library is not part of the build, the placeholder page is
  /// staged under the same name so the loopback URL stays stable.
  ///
  /// Passing [bundle] or [rootDir] is intended for tests; the production call
  /// uses the root bundle and the platform cache directory.
  static Future<File> ensureStaged({
    AssetBundle? bundle,
    Directory? rootDir,
    bool force = false,
  }) async {
    final baseDir = rootDir ?? await _defaultRootDir();
    final dir = Directory('${baseDir.path}${Platform.pathSeparator}study');
    if (!await dir.exists()) {
      await dir.create(recursive: true);
    }
    final file = File('${dir.path}${Platform.pathSeparator}$_fileName');
    final stamp = File('${dir.path}${Platform.pathSeparator}$_stampName');

    if (!force && await file.exists() && await stamp.exists()) {
      final currentStamp = (await stamp.readAsString()).trim();
      if (currentStamp == _expectedStamp && await file.length() > 0) {
        return file;
      }
    }

    final source = bundle ?? rootBundle;
    final bytes = await _loadSource(source);
    final staging = File('${file.path}.tmp');
    try {
      await staging.writeAsBytes(bytes, flush: true);
      if (await file.exists()) {
        await file.delete();
      }
      await staging.rename(file.path);
      await stamp.writeAsString(_expectedStamp, flush: true);
    } finally {
      if (await staging.exists()) {
        try {
          await staging.delete();
        } catch (_) {}
      }
      try {
        source.evict(_asset);
      } catch (_) {}
      try {
        source.evict(_placeholderAsset);
      } catch (_) {}
    }
    return file;
  }

  static Future<HttpServer> _bindLoopback() async {
    for (var offset = 0; offset < _portAttempts; offset++) {
      try {
        return await HttpServer.bind(
          InternetAddress.loopbackIPv4,
          _preferredPort + offset,
        );
      } on SocketException {
        continue;
      }
    }
    return HttpServer.bind(InternetAddress.loopbackIPv4, 0);
  }

  /// Starts a loopback HTTP session serving the staged offline HTML file.
  static Future<StudySiteSession> startSession({
    String? articleId,
    bool darkMode = false,
    AssetBundle? bundle,
    Directory? rootDir,
  }) async {
    final file = await ensureStaged(bundle: bundle, rootDir: rootDir);
    final isPlaceholder = await isPlaceholderFile(file);
    final server = await _bindLoopback();
    server.listen((HttpRequest request) async {
      try {
        if (request.method != 'GET' && request.method != 'HEAD') {
          request.response.statusCode = HttpStatus.methodNotAllowed;
          return;
        }
        final path = request.uri.path;
        if (path == '/' || path == '/$_fileName') {
          request.response.statusCode = HttpStatus.ok;
          request.response.headers.contentType = ContentType(
            'text',
            'html',
            charset: 'utf-8',
          );
          request.response.headers.set('Cache-Control', 'no-store');
          if (request.method == 'GET') {
            await request.response.addStream(file.openRead());
          }
        } else {
          request.response.statusCode = HttpStatus.notFound;
        }
      } catch (_) {
        try {
          request.response.statusCode = HttpStatus.internalServerError;
        } catch (_) {}
      } finally {
        try {
          await request.response.close();
        } catch (_) {}
      }
    });

    final query = <String, String>{
      'theme': darkMode ? 'dark' : 'light',
      'embed': '1',
      if (articleId != null && articleId.isNotEmpty) 'article': articleId,
    };
    final fragment = (articleId != null && articleId.isNotEmpty)
        ? '/article/$articleId'
        : null;
    final uri = Uri(
      scheme: 'http',
      host: InternetAddress.loopbackIPv4.address,
      port: server.port,
      path: '/$_fileName',
      queryParameters: query,
      fragment: fragment,
    );
    return StudySiteSession(
      uri: uri,
      file: file,
      server: server,
      isPlaceholder: isPlaceholder,
    );
  }

  /// External browser fallback when the in-app WebView is unavailable.
  static Future<bool> openExternal({
    String? articleId,
    bool darkMode = false,
  }) async {
    try {
      if (Platform.isAndroid) {
        final file = await ensureStaged();
        final ok = await _channel.invokeMethod<bool>('open_study_site', {
          'path': file.path,
          'article': articleId,
          'theme': darkMode ? 'dark' : 'light',
        });
        return ok ?? false;
      }
      final file = await ensureStaged();
      final uri = Uri.file(file.path).replace(
        queryParameters: {
          'theme': darkMode ? 'dark' : 'light',
          if (articleId != null && articleId.isNotEmpty) 'article': articleId,
        },
        fragment: (articleId != null && articleId.isNotEmpty)
            ? '/article/$articleId'
            : null,
      );
      if (Platform.isLinux) {
        final res = await Process.run('xdg-open', [uri.toString()]);
        return res.exitCode == 0;
      }
      if (Platform.isMacOS) {
        final res = await Process.run('open', [uri.toString()]);
        return res.exitCode == 0;
      }
      if (Platform.isWindows) {
        final res = await Process.run('rundll32', [
          'url.dll,FileProtocolHandler',
          uri.toString(),
        ]);
        return res.exitCode == 0;
      }
      return false;
    } catch (_) {
      return false;
    }
  }
}
