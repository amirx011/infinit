// FFI bridge to the ONNX formula recognizer inside libodecore.
//
// Both photo bytes and handwriting strokes reach the same reader: the native
// side decodes (or renders) the page, runs the vision encoder and the greedy
// decoder, and converts the LaTeX to Infinit syntax.  Every reading runs in a
// background isolate, so a large photo never blocks the UI thread.
import 'dart:convert';
import 'dart:ffi';
import 'dart:isolate';
import 'dart:typed_data';

import 'package:ffi/ffi.dart';
// dart:ffi and dart:ui both define `Size`; the FFI one is the one we need.
import 'package:flutter/services.dart' hide Size;

import '../../../engine/native_engine.dart';
import '../model/model_assets.dart';

typedef _ModelLoadNative = Int32 Function(Pointer<Utf8> dir, Int32 threads);
typedef _ModelLoadDart = int Function(Pointer<Utf8> dir, int threads);
typedef _NeuralReadNative = Pointer<Utf8> Function(
  Pointer<Uint8> data,
  Size size,
  Int32 topN,
);
typedef _NeuralReadDart = Pointer<Utf8> Function(
  Pointer<Uint8> data,
  int size,
  int topN,
);
typedef _InkReadNative = Pointer<Utf8> Function(Pointer<Uint8> data, Size size);
typedef _InkReadDart = Pointer<Utf8> Function(Pointer<Uint8> data, int size);
typedef _FreeNative = Void Function(Pointer<Utf8> text);
typedef _FreeDart = void Function(Pointer<Utf8> text);
typedef _CancelNative = Void Function();
typedef _CancelDart = void Function();
typedef _StageNative = Int32 Function();
typedef _StageDart = int Function();

/// One alternative reading the recognizer considered.
class ScanReading {
  const ScanReading({
    required this.expression,
    required this.latex,
    required this.cost,
    required this.valid,
    this.kind = '',
    this.parts = const {},
  });

  final String expression;
  final String latex;
  final double cost;
  final bool valid;
  final String kind;
  final Map<String, String> parts;

  factory ScanReading.fromJson(Map<String, dynamic> json) {
    final parts = <String, String>{};
    final raw = json['parts'];
    if (raw is Map) {
      for (final entry in raw.entries) {
        parts['${entry.key}'] = '${entry.value}';
      }
    }
    return ScanReading(
      expression:
          json['infinit'] as String? ?? json['expression'] as String? ?? '',
      latex: json['latex'] as String? ?? '',
      cost: (json['cost'] as num?)?.toDouble() ?? 0.0,
      valid: json['valid'] == true,
      kind: json['kind'] as String? ?? '',
      parts: parts,
    );
  }
}

/// One structured line from the output contract, used by the per-line review
/// cards.
class ScanLineReading {
  const ScanLineReading({
    required this.expression,
    required this.latex,
    required this.parseValid,
    required this.confidence,
    required this.warnings,
  });

  final String expression;
  final String latex;
  final bool? parseValid;
  final double confidence;
  final List<String> warnings;

  factory ScanLineReading.fromJson(Map<String, dynamic> json) =>
      ScanLineReading(
        expression: json['infinit'] as String? ?? '',
        latex: json['latex'] as String? ?? '',
        parseValid: json['parse_valid'] as bool?,
        confidence: (json['confidence'] as num?)?.toDouble() ?? 0.0,
        warnings: [
          for (final warning
              in (json['warnings'] as List<dynamic>? ?? const []))
            '$warning',
        ],
      );
}

/// A scanner reading. [kind] is "expression", "sum", "integral", "limit",
/// "system" or "matrix"; [parts] carries the named fields the matching
/// workbench expects.
class ScanResult {
  const ScanResult({
    required this.expression,
    required this.latex,
    required this.kind,
    required this.parts,
    required this.confidence,
    required this.width,
    required this.height,
    required this.lines,
    this.status = 'ok',
    this.parseValid,
    this.timing = const {},
    this.warnings = const [],
    this.alternatives = const [],
    this.lineDetails = const [],
    this.engine = 'onnx',
  });

  final String expression;
  final String latex;
  final String kind;
  final Map<String, String> parts;
  final double confidence;
  final int width;
  final int height;
  final List<String> lines;

  /// Applies a review alternative without losing the image metadata.
  ScanResult copyWith({
    String? expression,
    String? latex,
    String? kind,
    Map<String, String>? parts,
    List<String>? lines,
    double? confidence,
    List<ScanReading>? alternatives,
  }) {
    return ScanResult(
      expression: expression ?? this.expression,
      latex: latex ?? this.latex,
      kind: kind ?? this.kind,
      parts: parts ?? this.parts,
      confidence: confidence ?? this.confidence,
      width: width,
      height: height,
      lines: lines ?? this.lines,
      status: status,
      parseValid: parseValid,
      timing: timing,
      warnings: warnings,
      alternatives: alternatives ?? this.alternatives,
      lineDetails: lineDetails,
      engine: engine,
    );
  }

  /// "ok", "partial", "failed" or "cancelled". `partial` means the reader
  /// produced text but the Core parser rejected it.
  final String status;

  /// Null when no parser was injected, so the app does not claim a verdict.
  final bool? parseValid;

  /// Per-stage milliseconds, keyed preprocess/encode/decode.
  final Map<String, double> timing;

  final List<String> warnings;
  final List<ScanReading> alternatives;
  final List<ScanLineReading> lineDetails;

  /// Which reader produced this result; always "onnx" now.
  final String engine;

  factory ScanResult.fromJson(Map<String, dynamic> json) {
    final parts = <String, String>{};
    final rawParts = json['parts'];
    if (rawParts is Map) {
      for (final entry in rawParts.entries) {
        parts['${entry.key}'] = '${entry.value}';
      }
    }
    final timing = <String, double>{};
    final rawTiming = json['timing_ms'];
    if (rawTiming is Map) {
      for (final entry in rawTiming.entries) {
        final value = entry.value;
        if (value is num) timing['${entry.key}'] = value.toDouble();
      }
    }
    return ScanResult(
      expression: json['expression'] as String? ?? '',
      latex: json['latex'] as String? ?? '',
      kind: json['kind'] as String? ?? 'expression',
      parts: parts,
      confidence: (json['confidence'] as num?)?.toDouble() ?? 0.0,
      width: (json['width'] as num?)?.toInt() ?? 0,
      height: (json['height'] as num?)?.toInt() ?? 0,
      lines: [
        for (final line in (json['lines'] as List<dynamic>? ?? const []))
          '$line',
      ],
      status: json['status'] as String? ?? 'ok',
      parseValid: json['parse_valid'] as bool?,
      engine: json['engine'] as String? ?? 'onnx',
      timing: timing,
      warnings: [
        for (final warning in (json['warnings'] as List<dynamic>? ?? const []))
          '$warning',
      ],
      alternatives: [
        for (final entry
            in (json['alternatives'] as List<dynamic>? ?? const []))
          if (entry is Map<String, dynamic>) ScanReading.fromJson(entry),
      ],
      lineDetails: [
        for (final entry in (json['lineDetails'] as List<dynamic>? ?? const []))
          if (entry is Map<String, dynamic>) ScanLineReading.fromJson(entry),
      ],
    );
  }

  /// Builds the matrix grid string the core's matrix fields take: rows are
  /// separated by ';' and cells by ','.
  String get matrix => parts['matrix'] ?? '';

  int get rows => int.tryParse(parts['rows'] ?? '') ?? 0;

  int get columns => int.tryParse(parts['columns'] ?? '') ?? 0;
}

class ScannerUnavailable implements Exception {
  ScannerUnavailable(this.message);
  final String message;
  @override
  String toString() => message;
}

/// Runs in a background isolate: opens the library and sends one encoded image
/// through `scanner_read_neural`. The model itself is loaded on the main
/// isolate, so this is just the FFI call.
String _readNeuralInIsolate((String, Uint8List, int) request) {
  final (libraryPath, image, topN) = request;
  final library = DynamicLibrary.open(libraryPath);
  final read = library.lookupFunction<_NeuralReadNative, _NeuralReadDart>(
    'scanner_read_neural',
  );
  final free = library.lookupFunction<_FreeNative, _FreeDart>('scanner_free');
  final dataPtr = malloc<Uint8>(image.length);
  try {
    dataPtr.asTypedList(image.length).setAll(0, image);
    final out = read(dataPtr, image.length, topN);
    if (out == nullptr) {
      return '{"ok":false,"error":"the recognizer returned no reading"}';
    }
    try {
      return out.toDartString();
    } finally {
      free(out);
    }
  } finally {
    malloc.free(dataPtr);
  }
}

/// Runs in a background isolate: decodes the stroke buffer, renders it and
/// sends that page through the same recognizer.
String _readInkInIsolate((String, Uint8List) request) {
  final (libraryPath, ink) = request;
  final library = DynamicLibrary.open(libraryPath);
  final read = library.lookupFunction<_InkReadNative, _InkReadDart>(
    'scanner_read_ink',
  );
  final free = library.lookupFunction<_FreeNative, _FreeDart>('scanner_free');
  final dataPtr = malloc<Uint8>(ink.length);
  try {
    dataPtr.asTypedList(ink.length).setAll(0, ink);
    final out = read(dataPtr, ink.length);
    if (out == nullptr) {
      return '{"ok":false,"error":"the recognizer returned no reading"}';
    }
    try {
      return out.toDartString();
    } finally {
      free(out);
    }
  } finally {
    malloc.free(dataPtr);
  }
}

/// Packs strokes for the native ink front end: u32 width, height, stroke count,
/// then per stroke u32 point count and float32 x/y pairs.
Uint8List _encodeInk(List<List<Offset>> strokes, int width, int height) {
  final clean = [
    for (final stroke in strokes)
      if (stroke.isNotEmpty) stroke,
  ];
  var points = 0;
  for (final stroke in clean) {
    points += stroke.length;
  }
  final data = ByteData(12 + 4 * clean.length + 8 * points);
  var offset = 0;
  void putU32(int value) {
    data.setUint32(offset, value, Endian.little);
    offset += 4;
  }

  void putF32(double value) {
    data.setFloat32(offset, value, Endian.little);
    offset += 4;
  }

  putU32(width);
  putU32(height);
  putU32(clean.length);
  for (final stroke in clean) {
    putU32(stroke.length);
    for (final point in stroke) {
      putF32(point.dx.clamp(0, width).toDouble());
      putF32(point.dy.clamp(0, height).toDouble());
    }
  }
  return data.buffer.asUint8List();
}

class ScannerEngine {
  ScannerEngine._(this.libraryPath);

  final String libraryPath;

  static ScannerEngine? _instance;
  static Future<ScannerEngine>? _loading;

  /// Fills the "other readings" strip with beam alternatives.  Greedy is
  /// already the reading; this second request costs 3.8x the decode time and
  /// runs after the result is on screen.
  static const bool neuralReview = bool.fromEnvironment(
    'INFINIT_NEURAL_REVIEW',
  );

  bool _neural = false;

  /// True once the recognizer has been loaded successfully.
  bool get neuralReady => _neural;

  // The native scanner keeps one engine.  Two isolates reading at once would
  // race on the model's session and the stage flag, so isolate work is queued.
  static Future<void> _isolateQueue = Future<void>.value();

  static Future<T> _serialized<T>(Future<T> Function() work) {
    final result = _isolateQueue.then((_) => work());
    _isolateQueue = result.then<void>(
      (_) {},
      onError: (Object _, StackTrace _) {},
    );
    return result;
  }

  /// Opens the native library and loads the bundled weights once. Throws
  /// [ScannerUnavailable] when the library or the model is missing.
  ///
  /// [stageRoot] overrides the data root used to provision the weights; tests
  /// pass a private temporary directory so parallel test files cannot race on
  /// the per-user model directory.
  static Future<ScannerEngine> load({AssetBundle? bundle, String? stageRoot}) {
    final existing = _instance;
    if (existing != null) return Future.value(existing);
    final pending = _loading;
    if (pending != null) return pending;

    final future = _loadOnce(
      bundle,
      stageRoot,
    ).whenComplete(() => _loading = null);
    _loading = future;
    return future;
  }

  static Future<ScannerEngine> _loadOnce(
    AssetBundle? bundle,
    String? stageRoot,
  ) async {
    final native = NativeEngine.instance;
    DynamicLibrary.open(native.libraryPath);
    final engine = ScannerEngine._(native.libraryPath);
    final loaded = await engine.loadNeural(
      bundle: bundle,
      stageRoot: stageRoot,
    );
    // Publish the instance only after the weights are in place.  Assigning it
    // before the await let a second caller take an unloaded engine and fail
    // with "the recognizer model is not loaded".
    if (!loaded) {
      throw ScannerUnavailable('the recognizer model could not be loaded');
    }
    _instance = engine;
    return engine;
  }

  /// Provisions the bundled weights and loads them into the native scanner.
  /// Returns false when the build carries no model.
  Future<bool> loadNeural({
    int threads = 0,
    AssetBundle? bundle,
    String? stageRoot,
  }) async {
    if (_neural) return true;
    try {
      final dir = await ScannerModelAssets.stage(
        bundle: bundle,
        root: stageRoot,
      );
      if (dir == null) return false;
      // Creating the inference session costs hundreds of milliseconds; doing
      // it on the platform thread drops frames on the first scan. The session
      // lives in the native library's process-wide state, so a worker isolate
      // can publish it for every later read.
      final loaded = await Isolate.run(() {
        final library = DynamicLibrary.open(libraryPath);
        final load = library.lookupFunction<_ModelLoadNative, _ModelLoadDart>(
          'scanner_model_load',
        );
        final dirPtr = dir.toNativeUtf8();
        try {
          return load(dirPtr, threads) == 1;
        } finally {
          malloc.free(dirPtr);
        }
      });
      _neural = loaded;
      return _neural;
    } catch (_) {
      // A build without the native recognizer has no `scanner_model_load`
      // symbol, and an unreadable directory is equally fatal here.
      return false;
    }
  }

  /// Reads one encoded image (PNG, JPEG, BMP, WebP, TIFF, GIF).
  Future<ScanResult> read(Uint8List image) => readNeural(image);

  /// Reads one image with the recognizer. [topN] above 1 returns beam
  /// alternatives for the review sheet; greedy remains the default.
  Future<ScanResult> readNeural(Uint8List image, {int topN = 1}) async {
    if (image.isEmpty) {
      throw ScannerUnavailable('the selected image is empty');
    }
    if (!_neural) {
      throw ScannerUnavailable('the recognizer model is not loaded');
    }
    final raw = await _serialized(
      () => Isolate.run(() => _readNeuralInIsolate((libraryPath, image, topN))),
    );
    return _decode(raw);
  }

  /// Reads stroke input from the handwriting board. The native side renders
  /// the strokes onto a clean page and reads it with the same model.
  Future<ScanResult> readInk(
    List<List<Offset>> strokes, {
    required int width,
    required int height,
  }) async {
    final hasInk = strokes.any((stroke) => stroke.isNotEmpty);
    if (!hasInk || width <= 0 || height <= 0) {
      throw ScannerUnavailable('the writing area is empty');
    }
    if (!_neural) {
      throw ScannerUnavailable('the recognizer model is not loaded');
    }
    final ink = _encodeInk(strokes, width, height);
    final raw = await _serialized(
      () => Isolate.run(() => _readInkInIsolate((libraryPath, ink))),
    );
    return _decode(raw);
  }

  /// A photo of handwriting is just a photo: the recognizer reads the page
  /// directly, with no stroke tracing in between.
  Future<ScanResult> readHandwriting(Uint8List image) => read(image);

  /// Cancels the recognition that is currently running. The native flag is
  /// atomic and checked between stages, so this returns immediately and the
  /// in-flight read resolves with status "cancelled". The next read clears it.
  void cancel() {
    final library = DynamicLibrary.open(libraryPath);
    final cancel = library.lookupFunction<_CancelNative, _CancelDart>(
      'scanner_cancel',
    );
    cancel();
  }

  /// Stage of the read that is running in the worker isolate right now.
  ///
  /// The native library keeps the stage in an atomic, so the UI isolate can
  /// read it while the recognition isolate is busy: no message passing, no
  /// guessing, and the stepper names the stage that is actually running.
  /// 0 idle, 1 preparing, 3 recognizing, 6 done.
  static _StageDart? _stageFn;

  static int currentStage() {
    try {
      final fn = _stageFn ??= DynamicLibrary.open(
        NativeEngine.instance.libraryPath,
      ).lookupFunction<_StageNative, _StageDart>('scanner_stage');
      return fn();
    } catch (_) {
      return 0;
    }
  }

  ScanResult _decode(String raw) {
    final decoded = jsonDecode(raw);
    if (decoded is! Map<String, dynamic>) {
      throw ScannerUnavailable('the scanner returned malformed JSON');
    }
    if (decoded['ok'] != true) {
      throw ScannerUnavailable(
        decoded['error'] as String? ?? 'the scanner could not read the image',
      );
    }
    return ScanResult.fromJson(decoded);
  }
}
