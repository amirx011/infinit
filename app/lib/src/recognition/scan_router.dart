// Chooses between the template scanner and the neural model for one reading.
//
// The template scanner is the shipping path for handwriting: it is fast, it
// exposes per-symbol corrections, and it keeps improving from the user's own
// fixes. The neural model is better on typeset formulas but measures only
// 15-18% exact on handwriting, so it is used when the template scanner cannot
// produce a trustworthy reading, or when the reader explicitly activated it.
import 'dart:typed_data';
import 'dart:ui';

import '../recognizer/adapt.dart';
import '../recognizer_engine.dart';
import '../scanner_engine.dart';
import 'model_store.dart';

class ScanRouter {
  ScanRouter._();

  /// Below this the template reading is not trustworthy enough to hide the
  /// model: the review screen would show a confident-looking wrong answer.
  static const double _templateTrust = 0.55;

  static Future<ScanResult> readImage(
    Uint8List bytes, {
    required int width,
    required int height,
    ScannerEngine? scanner,
  }) async {
    ScannerEngine? classical = scanner;
    if (classical == null) {
      try {
        classical = await ScannerEngine.load();
      } catch (_) {
        classical = null;
      }
    }
    final active = await ModelStore.instance.activeId();
    if (classical != null && active == kBuiltinModelId) {
      return classical.read(bytes);
    }

    ScanResult? template;
    if (classical != null) {
      try {
        template = await classical.read(bytes);
      } catch (_) {
        template = null;
      }
    }
    if (template != null && _trusted(template)) return template;

    Object? neuralError;
    try {
      final engine = await RecognizerEngine.load();
      final reading = await engine.recognizeBytes(bytes);
      final neural = scanResultFromRecognizer(
        reading,
        width: width,
        height: height,
      );
      final best = _pick(template, neural);
      if (best != null) return best;
      neuralError = ScannerUnavailable('the model returned no expression');
    } catch (error) {
      neuralError = error;
    }

    if (template != null) return template;
    Error.throwWithStackTrace(neuralError, StackTrace.current);
  }

  static Future<ScanResult> readStrokes(
    List<List<Offset>> strokes, {
    required int width,
    required int height,
    ScannerEngine? scanner,
  }) async {
    ScannerEngine? classical = scanner;
    try {
      classical ??= await ScannerEngine.load();
    } catch (_) {
      classical = null;
    }
    final active = await ModelStore.instance.activeId();
    if (classical != null && active == kBuiltinModelId) {
      return classical.readInk(strokes, width: width, height: height);
    }

    ScanResult? template;
    if (classical != null) {
      try {
        template = await classical.readInk(
          strokes,
          width: width,
          height: height,
        );
      } catch (_) {
        template = null;
      }
    }
    if (template != null && _trusted(template)) return template;

    try {
      final engine = await RecognizerEngine.load();
      final reading = await engine.recognizeStrokes([
        for (final stroke in strokes)
          [
            for (final point in stroke) [point.dx, point.dy, 0.0],
          ],
      ]);
      final neural = scanResultFromRecognizer(
        reading,
        width: width,
        height: height,
      );
      final best = _pick(template, neural);
      if (best != null) return best;
    } catch (_) {
      // Fall through to the template reading.
    }
    if (template != null) return template;
    throw ScannerUnavailable('neither reader produced an expression');
  }

  /// A parsed, reasonably confident template reading wins. Otherwise the
  /// neural reading is preferred only when it parses and is at least as
  /// confident; a bare string with no parse never replaces a working one.
  static ScanResult? _pick(ScanResult? template, ScanResult neural) {
    final neuralText = neural.expression.trim();
    final templateText = template?.expression.trim() ?? '';
    if (neuralText.isEmpty) return templateText.isEmpty ? null : template;
    if (templateText.isEmpty) {
      return neural.parseValid == false ? null : neural;
    }
    if (neural.parseValid == false) return template;
    final floor = template!.confidence;
    return neural.confidence >= floor ? neural : template;
  }

  static bool _trusted(ScanResult result) =>
      result.expression.trim().isNotEmpty &&
      result.parseValid == true &&
      result.confidence >= _templateTrust;
}
