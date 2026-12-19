import 'dart:convert';
import 'dart:io';
import 'dart:ui' as ui;

import 'package:file_selector_platform_interface/file_selector_platform_interface.dart';
import 'package:flutter/material.dart';
import 'package:flutter/rendering.dart';
import 'package:flutter/services.dart';
import 'package:flutter_test/flutter_test.dart';

import '../../test/support/ux_harness.dart';

const journeyShotKey = ValueKey('journey-shot');

const String plainLinearExpectedExpression = '3x+5=2x-7';

const String _plainLinearPngBase64 =
    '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';

Uint8List plainLinearPngBytes() => base64Decode(_plainLinearPngBase64);

Future<void> loadJourneyFonts() async {
  await loadUxFonts();
}

Future<void> journeyPump(WidgetTester tester, [int milliseconds = 200]) async {
  await tester.runAsync(
    () => Future<void>.delayed(Duration(milliseconds: milliseconds)),
  );
  await tester.pump();
  await tester.pump();
}

Future<void> waitForFinder(
  WidgetTester tester,
  Finder finder, {
  Duration timeout = const Duration(seconds: 30),
  String? label,
}) async {
  final watch = Stopwatch()..start();
  while (true) {
    if (finder.evaluate().isNotEmpty) return;
    if (watch.elapsed >= timeout) {
      throw TestFailure('Timed out waiting for ${label ?? finder}');
    }
    await tester.runAsync(
      () => Future<void>.delayed(const Duration(milliseconds: 80)),
    );
    await tester.pump();
  }
}

Future<void> waitForFinderGone(
  WidgetTester tester,
  Finder finder, {
  Duration timeout = const Duration(seconds: 20),
  String? label,
}) async {
  final watch = Stopwatch()..start();
  while (true) {
    if (finder.evaluate().isEmpty) return;
    if (watch.elapsed >= timeout) {
      throw TestFailure(
        'Timed out waiting for ${label ?? finder} to disappear',
      );
    }
    await tester.runAsync(
      () => Future<void>.delayed(const Duration(milliseconds: 80)),
    );
    await tester.pump();
  }
}

Future<void> waitForTrue(
  WidgetTester tester,
  bool Function() predicate, {
  Duration timeout = const Duration(seconds: 30),
  String? label,
}) async {
  final watch = Stopwatch()..start();
  while (true) {
    if (predicate()) return;
    if (watch.elapsed >= timeout) {
      throw TestFailure('Timed out waiting for ${label ?? 'condition'}');
    }
    await tester.runAsync(
      () => Future<void>.delayed(const Duration(milliseconds: 80)),
    );
    await tester.pump();
  }
}

Future<Directory> _resolveJourneyShotDir() async {
  final envDir = Platform.environment['INFINIT_JOURNEY_SHOT_DIR'];
  if (envDir != null && envDir.isNotEmpty) {
    final dir = Directory(envDir);
    dir.createSync(recursive: true);
    return dir;
  }
  if (Platform.isAndroid) {
    try {
      final files = await const MethodChannel('ir.infinit/settings')
          .invokeMethod<String>('files_dir');
      if (files != null && files.isNotEmpty) {
        final dir = Directory('$files/journeys');
        dir.createSync(recursive: true);
        return dir;
      }
    } catch (_) {
      // Fall through to the temporary directory fallback.
    }
  }
  final dir = Directory('${Directory.systemTemp.path}/journeys');
  dir.createSync(recursive: true);
  return dir;
}

Future<String> captureJourneyShot(WidgetTester tester, String name) async {
  await tester.pump();
  await tester.runAsync(
    () => Future<void>.delayed(const Duration(milliseconds: 50)),
  );

  final boundary = tester.renderObject<RenderRepaintBoundary>(
    find.byKey(journeyShotKey),
  );
  final pixelRatio = tester.view.devicePixelRatio.clamp(1.0, 2.0).toDouble();
  final image = await boundary.toImage(pixelRatio: pixelRatio);
  final ByteData? data;
  try {
    data = await image.toByteData(format: ui.ImageByteFormat.png);
  } finally {
    image.dispose();
  }
  assert(data != null, 'Failed to encode journey screenshot $name');
  final bytes = data!.buffer.asUint8List(
    data.offsetInBytes,
    data.lengthInBytes,
  );

  final dir = await _resolveJourneyShotDir();
  final file = File('${dir.path}/$name.png');
  await file.writeAsBytes(bytes, flush: true);
  return file.absolute.path;
}

class JourneyFileSelector extends FileSelectorPlatform {
  JourneyFileSelector(this.saveDir) {
    if (!saveDir.existsSync()) {
      saveDir.createSync(recursive: true);
    }
  }

  final Directory saveDir;
  XFile? nextOpenFile;
  final List<String> saveLocations = <String>[];

  String pathFor(String name) => '${saveDir.path}/$name';

  void setOpenFile(XFile file) {
    nextOpenFile = file;
  }

  void setOpenFileFromBytes(
    Uint8List bytes, {
    required String name,
    String? mimeType,
  }) {
    nextOpenFile = XFile.fromData(
      bytes,
      name: name,
      mimeType: mimeType ?? _mimeTypeFor(name),
    );
  }

  String _mimeTypeFor(String name) {
    final lower = name.toLowerCase();
    if (lower.endsWith('.png')) return 'image/png';
    if (lower.endsWith('.json')) return 'application/json';
    if (lower.endsWith('.txt')) return 'text/plain';
    if (lower.endsWith('.pdf')) return 'application/pdf';
    return 'application/octet-stream';
  }

  @override
  Future<XFile?> openFile({
    List<XTypeGroup>? acceptedTypeGroups,
    String? initialDirectory,
    String? confirmButtonText,
  }) async {
    return nextOpenFile;
  }

  @override
  Future<FileSaveLocation?> getSaveLocation({
    List<XTypeGroup>? acceptedTypeGroups,
    SaveDialogOptions options = const SaveDialogOptions(),
  }) async {
    final name = options.suggestedName ?? 'export';
    final path = '${saveDir.path}/$name';
    saveLocations.add(path);
    return FileSaveLocation(path);
  }
}

class JourneySettingsChannelMock {
  JourneySettingsChannelMock({
    required this.filesDir,
    required this.exportDir,
  }) {
    if (!filesDir.existsSync()) {
      filesDir.createSync(recursive: true);
    }
    if (!exportDir.existsSync()) {
      exportDir.createSync(recursive: true);
    }
  }

  final Directory filesDir;
  final Directory exportDir;
  final Map<String, Uint8List> exported = <String, Uint8List>{};
  String? lastExportPath;

  static const MethodChannel _channel = MethodChannel('ir.infinit/settings');

  Future<void> install() async {
    TestDefaultBinaryMessengerBinding.instance.defaultBinaryMessenger
        .setMockMethodCallHandler(_channel, (call) async {
          switch (call.method) {
            case 'files_dir':
              return filesDir.path;
            case 'save_export':
              final args = call.arguments as Map;
              final path = args['path'] as String;
              final name =
                  args['name'] as String? ?? File(path).uri.pathSegments.last;
              final bytes = await File(path).readAsBytes();
              exported[name] = bytes;
              final target = '${exportDir.path}/$name';
              await File(target).writeAsBytes(bytes, flush: true);
              lastExportPath = target;
              return target;
            case 'capture_enabled':
              return false;
            case 'capture_count':
              return 0;
            case 'capture_append':
              return false;
            case 'capture_export':
              return null;
            case 'load_legacy_notebook':
              return null;
            case 'clear_legacy_notebook':
              return null;
            default:
              return null;
          }
        });
  }

  Future<void> uninstall() async {
    TestDefaultBinaryMessengerBinding.instance.defaultBinaryMessenger
        .setMockMethodCallHandler(_channel, null);
  }
}

Future<Directory> resolveAppFilesDir({
  String tempPrefix = 'infinit-journey-files',
}) async {
  if (Platform.isAndroid) {
    try {
      final files = await const MethodChannel('ir.infinit/settings')
          .invokeMethod<String>('files_dir');
      if (files != null && files.isNotEmpty) {
        final dir = Directory(files);
        dir.createSync(recursive: true);
        return dir;
      }
    } catch (_) {
      // Ignore and fall back to a temporary directory.
    }
  }
  return Directory.systemTemp.createTempSync(tempPrefix);
}
