// One entry point for a read, backed by the classical template scanner.
//
// The scanner is the only reader in the build: OpenCV vision for photos, ink
// strokes for the board, and the same review screen for both.
import 'dart:typed_data';
import 'dart:ui';

import '../scanner_engine.dart';

class ScanRouter {
  ScanRouter._();

  static Future<ScanResult> readImage(
    Uint8List bytes, {
    required int width,
    required int height,
    ScannerEngine? scanner,
  }) async {
    final engine = scanner ?? await ScannerEngine.load();
    return engine.read(bytes);
  }

  static Future<ScanResult> readStrokes(
    List<List<Offset>> strokes, {
    required int width,
    required int height,
    ScannerEngine? scanner,
  }) async {
    final engine = scanner ?? await ScannerEngine.load();
    return engine.readInk(strokes, width: width, height: height);
  }
}
