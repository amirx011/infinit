// Desktop import channel: OS drag-and-drop (native -> Dart "drop") and a
// clipboard image paste (Dart -> native "paste"). The Linux and Windows
// runners register the native half; no other platform does.
import 'dart:io';

import 'package:flutter/foundation.dart';
import 'package:flutter/services.dart';

/// A file the desktop runner handed to the app.
class DesktopImage {
  const DesktopImage({required this.bytes, required this.name});

  final Uint8List bytes;
  final String name;
}

/// The Dart side of the desktop import channel used by the scan flow.
class DesktopImageImport {
  DesktopImageImport({MethodChannel? channel, bool? supported})
    : _channel = channel ?? const MethodChannel(channelName),
      supported = supported ?? isDesktop;

  static const String channelName = 'infinit/import';

  /// Only the Linux and Windows runners own the native half today.
  static bool get isDesktop =>
      !kIsWeb &&
      (defaultTargetPlatform == TargetPlatform.linux ||
          defaultTargetPlatform == TargetPlatform.windows);

  final MethodChannel _channel;
  final bool supported;

  /// Native -> Dart: the window received a dragged file.
  void start(Future<void> Function(String path) onDrop) {
    if (!supported) return;
    _channel.setMethodCallHandler((call) async {
      if (call.method == 'drop') {
        final path = call.arguments;
        if (path is String && path.isNotEmpty) await onDrop(path);
      }
      return null;
    });
  }

  void stop() {
    if (supported) _channel.setMethodCallHandler(null);
  }

  /// Dart -> native: asks the runner to save the clipboard image and return
  /// its temporary path. A runner without the channel is not an error.
  Future<String?> clipboardPath() async {
    if (!supported) return null;
    try {
      final path = await _channel.invokeMethod<String>('paste');
      return path != null && path.isNotEmpty ? path : null;
    } on MissingPluginException {
      return null;
    } on PlatformException {
      return null;
    }
  }

  /// Reads a dropped or pasted file. The runner's temporary paste image is
  /// removed once its bytes are in memory; a path the user dropped is never
  /// touched.
  Future<DesktopImage?> readPath(String path) async {
    final file = File(path);
    try {
      if (!await file.exists()) return null;
      final bytes = await file.readAsBytes();
      if (bytes.isEmpty) return null;
      return DesktopImage(
        bytes: bytes,
        name: path.split(Platform.pathSeparator).last,
      );
    } on FileSystemException {
      return null;
    } finally {
      if (path.contains('infinit-paste')) {
        try {
          await file.delete();
        } on FileSystemException {
          // The OS reclaims the temp folder eventually.
        }
      }
    }
  }
}
