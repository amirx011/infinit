import 'dart:io';

import 'package:flutter/services.dart';

/// Opens an http(s) URL in the platform browser.
abstract final class ExternalUrl {
  const ExternalUrl._();

  static const MethodChannel _channel = MethodChannel('ir.infinit/settings');

  static bool isAllowed(String raw) {
    final uri = Uri.tryParse(raw.trim());
    return uri != null &&
        (uri.scheme == 'http' || uri.scheme == 'https') &&
        uri.host.isNotEmpty;
  }

  static Future<bool> open(String raw) async {
    final value = raw.trim();
    if (!isAllowed(value)) return false;
    try {
      if (Platform.isAndroid) {
        final ok = await _channel.invokeMethod<bool>('open_external_url', {
          'url': value,
        });
        return ok ?? false;
      }
      if (Platform.isLinux) {
        final result = await Process.run('xdg-open', [value]);
        return result.exitCode == 0;
      }
      if (Platform.isMacOS) {
        final result = await Process.run('open', [value]);
        return result.exitCode == 0;
      }
      if (Platform.isWindows) {
        final result = await Process.run('rundll32', [
          'url.dll,FileProtocolHandler',
          value,
        ]);
        return result.exitCode == 0;
      }
      return false;
    } catch (_) {
      return false;
    }
  }
}
