// Adapter: the recognizer's JSON response -> the reading model the scan screens
// already render.
//
// The screens were written for the old glyph-bank scanner, which produced
// per-symbol boxes. The model produces whole expressions, so the boxes are
// empty and the alternatives are whole readings. Keeping the same shape means
// the review screen, the editable field and the alternative chips work
// unchanged.
import '../recognizer_engine.dart';
import '../scanner_engine.dart';

/// Builds a [ScanResult] from one recognition. [width] and [height] are the
/// pixels the recognizer actually saw.
ScanResult scanResultFromRecognizer(
  RecognizerResult result, {
  required int width,
  required int height,
}) {
  final best = result.best;
  final alternatives = <ScanReading>[
    for (final candidate in result.candidates.skip(1))
      ScanReading(
        expression: candidate.text,
        latex: candidate.latex,
        cost: 1.0 - candidate.score,
        valid: candidate.parses,
      ),
  ];
  final timing = <String, double>{
    for (final entry in result.timing.entries) entry.key: entry.value,
  };

  if (best == null) {
    return ScanResult(
      expression: '',
      latex: '',
      kind: 'expression',
      parts: const {},
      confidence: 0,
      skewDegrees: 0,
      binarization: 'none',
      width: width,
      height: height,
      symbols: 0,
      lines: const [],
      glyphs: const [],
      repaired: false,
      session: 0,
      overrides: const {},
      status: 'failed',
      parseValid: false,
      timing: timing,
      warnings: const ['empty'],
    );
  }

  return ScanResult(
    expression: best.text,
    latex: best.latex,
    kind: 'expression',
    parts: const {},
    confidence: best.score,
    skewDegrees: 0,
    binarization: 'none',
    width: width,
    height: height,
    symbols: 0,
    lines: const [],
    glyphs: const [],
    repaired: false,
    session: 0,
    overrides: const {},
    status: best.parses ? 'ok' : 'partial',
    parseValid: best.parses,
    timing: timing,
    alternatives: alternatives,
    engine: 'neural',
  );
}
