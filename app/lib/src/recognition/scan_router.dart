// One entry point for a read, backed by the template scanner or, when the
// build carries it, the ONNX reader.
//
// Photos go through ScannerEngine.read (template, or neural when loaded); ink
// strokes use the template pipeline, since they need the stroke geometry.
// Both land on the same review screen.
import 'dart:typed_data';
import 'dart:ui';

import '../scanner_engine.dart';

class ScanRouter {
  ScanRouter._();

  /// One reading. Greedy is the default because it matched the beam's accuracy
  /// at a quarter of the latency; alternatives are a separate, later request.
  static Future<ScanResult> readImage(
    Uint8List bytes, {
    required int width,
    required int height,
    ScannerEngine? scanner,
  }) async {
    final engine = scanner ?? await ScannerEngine.load();
    return engine.read(bytes);
  }

  /// Beam alternatives for the review strip, after the reading is on screen.
  /// Returns an empty list for a build without the recognizer and never
  /// replaces the greedy expression.
  static Future<List<ScanReading>> readAlternatives(
    Uint8List bytes, {
    ScannerEngine? scanner,
  }) async {
    final engine = scanner ?? await ScannerEngine.load();
    if (!engine.neuralReady) return const [];
    try {
      final beam = await engine.readNeural(bytes, topN: 4);
      return beam.status == 'failed' ? const [] : beam.alternatives;
    } on ScannerUnavailable {
      return const [];
    }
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
