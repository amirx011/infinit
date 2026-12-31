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

  /// Multiple pages (the scan flow and the model hub) listen on the same
  /// native channel, so listeners are kept in a small per-channel registry
  /// and one method-call handler dispatches to all of them.
  static final Map<String, Set<Future<void> Function(String)>> _listeners =
      <String, Set<Future<void> Function(String)>>{};
  static final Set<String> _boundChannels = <String>{};
  Future<void> Function(String)? _listener;

  /// Native -> Dart: the window received a dragged file.
  void start(Future<void> Function(String path) onDrop) {
    if (!supported) return;
    if (_listener != null) stop();
    _listener = onDrop;
    final listeners = _listeners.putIfAbsent(_channel.name, () => {});
    listeners.add(onDrop);
    if (!_boundChannels.add(_channel.name)) return;
    _channel.setMethodCallHandler((call) async {
      if (call.method != 'drop') return null;
      final path = call.arguments;
      if (path is! String || path.isEmpty) return null;
      final current = _listeners[_channel.name];
      if (current == null) return null;
      for (final listener in List.of(current)) {
        await listener(path);
      }
      return null;
    });
  }

  void stop() {
    if (!supported) return;
    final listener = _listener;
    _listener = null;
    if (listener == null) return;
    final listeners = _listeners[_channel.name];
    listeners?.remove(listener);
    if (listeners == null || listeners.isEmpty) {
      _listeners.remove(_channel.name);
      _boundChannels.remove(_channel.name);
      _channel.setMethodCallHandler(null);
    }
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

  /// Reads a dropped or pasted file. When [temporary] is true and the path is
  /// a file the desktop runner generated for a clipboard paste, it is removed
  /// once its bytes are in memory; a path the user dropped or copied from a
  /// file manager is never touched.
  Future<DesktopImage?> readPath(
    String path, {
    bool temporary = false,
  }) async {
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
      if (temporary && _isRunnerPastePath(path)) {
        try {
          await file.delete();
        } on FileSystemException {
          // The OS reclaims the temp folder eventually.
        }
      }
    }
  }

  static bool _isRunnerPastePath(String path) {
    final file = File(path).absolute;
    final name = file.path.split(Platform.pathSeparator).last;
    final parent = file.parent.path;
    final temp = Directory.systemTemp.absolute.path;
    final separator = Platform.pathSeparator;
    bool samePath(String a, String b) =>
        Platform.isWindows ? a.toLowerCase() == b.toLowerCase() : a == b;
    // Linux runner: <tmp>/infinit-paste/paste-<microseconds>.png
    if (samePath(parent, '$temp${separator}infinit-paste') &&
        RegExp(r'^paste-\d+\.png$').hasMatch(name)) {
      return true;
    }
    // Windows runner: <tmp>\infinit-paste-<ticks>.bmp
    return samePath(parent, temp) &&
        RegExp(r'^infinit-paste-\d+\.bmp$').hasMatch(name);
  }
}
