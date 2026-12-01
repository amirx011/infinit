// FFI bridge to the on-device formula recognizer (libmathrecog).
//
// The recognizer is a separate library from the ODE core: it links ONNX Runtime
// and libodecore, so recognition runs in a background isolate and never blocks
// the UI thread. Nothing but JSON strings crosses the isolate boundary.
import 'dart:async';
import 'dart:convert';
import 'dart:ffi';
import 'dart:io';
import 'dart:isolate';

import 'package:ffi/ffi.dart';

import 'recognition/model_store.dart';

typedef _RecognizeNative = Pointer<Utf8> Function(Pointer<Utf8> request);
typedef _RecognizeDart = Pointer<Utf8> Function(Pointer<Utf8> request);
typedef _FreeNative = Void Function(Pointer<Utf8> text);
typedef _FreeDart = void Function(Pointer<Utf8> text);
typedef _VersionNative = Pointer<Utf8> Function();
typedef _VersionDart = Pointer<Utf8> Function();

class RecognizerUnavailable implements Exception {
  RecognizerUnavailable(this.message);
  final String message;
  @override
  String toString() => message;
}

/// One reading from the model, already converted to the project's syntax.
class RecognizerCandidate {
  const RecognizerCandidate({
    required this.latex,
    required this.expression,
    required this.score,
    required this.parses,
  });

  final String latex;

  /// The project's expression syntax, or empty when the LaTeX could not be
  /// converted. The editor falls back to [latex] in that case.
  final String expression;

  /// Geometric mean token probability, in (0, 1].
  final double score;

  /// Whether the core parser accepts [expression].
  final bool parses;

  factory RecognizerCandidate.fromJson(Map<String, dynamic> json) =>
      RecognizerCandidate(
        latex: json['latex'] as String? ?? '',
        expression: json['expr'] as String? ?? '',
        score: (json['score'] as num?)?.toDouble() ?? 0.0,
        parses: json['parses'] == true,
      );

  /// Text the user should see: the converted expression when it is usable,
  /// otherwise the raw LaTeX so nothing is silently dropped.
  String get text => expression.isNotEmpty ? expression : latex;
}

class RecognizerResult {
  const RecognizerResult({required this.candidates, required this.timing});

  final List<RecognizerCandidate> candidates;

  /// Per-stage milliseconds from the native side.
  final Map<String, double> timing;

  bool get isEmpty => candidates.isEmpty;
  RecognizerCandidate? get best => candidates.isEmpty ? null : candidates.first;

  factory RecognizerResult.fromJson(Map<String, dynamic> json) {
    final candidates = <RecognizerCandidate>[];
    final raw = json['candidates'];
    if (raw is List) {
      for (final item in raw) {
        if (item is Map) {
          candidates.add(
            RecognizerCandidate.fromJson(Map<String, dynamic>.from(item)),
          );
        }
      }
    }
    final timing = <String, double>{};
    final rawTiming = json['timing'];
    if (rawTiming is Map) {
      for (final entry in rawTiming.entries) {
        final value = entry.value;
        if (value is num) timing['${entry.key}'] = value.toDouble();
      }
    }
    return RecognizerResult(candidates: candidates, timing: timing);
  }
}

/// Runs in a background isolate: it opens the library independently and returns
/// the raw JSON, so no native pointer ever crosses an isolate boundary.
String _callInIsolate(Map<String, String> payload) {
  final library = DynamicLibrary.open(payload['library']!);
  final recognize = library.lookupFunction<_RecognizeNative, _RecognizeDart>(
    payload['symbol']!,
  );
  final free = library.lookupFunction<_FreeNative, _FreeDart>('recog_free');

  final requestPtr = (payload['request'] ?? '').toNativeUtf8();
  Pointer<Utf8> responsePtr = nullptr;
  try {
    responsePtr = recognize(requestPtr);
    if (responsePtr == nullptr) {
      throw RecognizerUnavailable('the recognizer returned no response');
    }
    return responsePtr.toDartString();
  } finally {
    if (responsePtr != nullptr) free(responsePtr);
    calloc.free(requestPtr);
  }
}

class RecognizerEngine {
  RecognizerEngine._(DynamicLibrary library, this.libraryPath)
    : _version = library.lookupFunction<_VersionNative, _VersionDart>(
        'recog_version',
      );

  final _VersionDart _version;

  /// Path that successfully loaded the native library. The background isolate
  /// re-opens this same path.
  final String libraryPath;

  /// Recognition is bounded: a stalled model must not leave a spinner forever.
  static const Duration timeout = Duration(seconds: 30);

  static RecognizerEngine? _instance;
  static String? _loadError;
  static Future<RecognizerEngine>? _loading;

  static RecognizerEngine get instance {
    final existing = _instance;
    if (existing != null) return existing;
    try {
      final opened = _open();
      _instance = RecognizerEngine._(opened.library, opened.path);
      return _instance!;
    } catch (e) {
      _loadError = e.toString();
      throw RecognizerUnavailable(
        'the on-device recognizer failed to load.\n$_loadError',
      );
    }
  }

  /// Loads once; concurrent callers share the same attempt.
  static Future<RecognizerEngine> load() {
    final existing = _instance;
    if (existing != null) return Future.value(existing);
    final pending = _loading;
    if (pending != null) return pending;

    // The failure is reported to every caller through the returned future, so
    // the bookkeeping listener must swallow it. A plain whenComplete would
    // create a second, unawaited future that reports the error to the zone.
    final future = Future<RecognizerEngine>.sync(() => instance);
    _loading = future;
    future.then<void>(
      (_) => _loading = null,
      onError: (Object _) => _loading = null,
    );
    return future;
  }

  static bool get isLoaded => _instance != null;
  static String? get loadError => _loadError;

  static _OpenedLibrary _open() {
    final candidates = <String>[];

    final override = Platform.environment['INFINIT_RECOG_LIB'];
    if (override != null && override.isNotEmpty) candidates.add(override);

    if (Platform.isAndroid) {
      candidates.addAll([
        'libmathrecog.so',
        'lib/libmathrecog.so',
      ]);
    } else if (Platform.isLinux) {
      final exeDir = File(Platform.resolvedExecutable).parent.path;
      candidates.addAll([
        '$exeDir/lib/libmathrecog.so',
        '$exeDir/libmathrecog.so',
      ]);
    } else if (Platform.isWindows) {
      final exeDir = File(Platform.resolvedExecutable).parent.path;
      candidates.addAll([
        '$exeDir\\mathrecog.dll',
        '$exeDir\\lib\\mathrecog.dll',
      ]);
    }
    candidates.addAll([
      'libmathrecog.so',
      'lib/libmathrecog.so',
      'mathrecog.dll',
      'recognizer/build/libmathrecog.so',
      'recognizer/build/lib/libmathrecog.so',
      '../recognizer/build/libmathrecog.so',
      '../../recognizer/build/libmathrecog.so',
    ]);

    final failures = <String>[];
    for (final path in candidates) {
      try {
        return _OpenedLibrary(path, DynamicLibrary.open(path));
      } catch (e) {
        failures.add('$path → $e');
      }
    }
    throw RecognizerUnavailable(
      '${Platform.isWindows ? 'mathrecog.dll' : 'libmathrecog.so'} was not found. '
      'Paths tried:\n${failures.join('\n')}',
    );
  }

  String get version {
    try {
      return _version().toDartString();
    } catch (_) {
      return '?';
    }
  }

  /// The active package, or the bundled copy when none was chosen.
  static Future<String?> activeModelDirectory() async =>
      (await ModelStore.instance.activeDirectory())?.path;

  /// The native library needs a real directory; the model travels as an asset
  /// (or as an installed package), so every request names the resolved folder.
  /// [modelDir] lets the model manager benchmark a package that is not active.
  Future<Map<String, dynamic>> _withModel(
    Map<String, dynamic> request, {
    String? modelDir,
  }) async {
    final dir = modelDir ?? await activeModelDirectory();
    if (dir != null) request['model_dir'] = dir;
    return request;
  }

  /// Recognizes ink strokes. Points are `[x, y, t]` in board pixels.
  Future<RecognizerResult> recognizeStrokes(
    List<List<List<double>>> strokes, {
    int topN = 3,
    String? modelDir,
  }) async => _run(
    'recog_recognize',
    await _withModel({'strokes': strokes, 'top_n': topN}, modelDir: modelDir),
  );

  /// Recognizes an image file (PNG/JPEG/BMP). The caller crops first.
  Future<RecognizerResult> recognizeImage(
    String path, {
    int topN = 3,
    String? modelDir,
  }) async => _run(
    'recog_recognize_image',
    await _withModel({'image': path, 'top_n': topN}, modelDir: modelDir),
  );

  /// Convenience for callers that hold encoded bytes: writes a temporary file
  /// and removes it again, so the native side uses the same code path as a
  /// gallery photo.
  Future<RecognizerResult> recognizeBytes(
    List<int> bytes, {
    int topN = 3,
    String extension = 'png',
    String? modelDir,
  }) async {
    final dir = await Directory.systemTemp.createTemp('infinit-recog-');
    final file = File('${dir.path}/crop.$extension');
    try {
      await file.writeAsBytes(bytes, flush: true);
      return await recognizeImage(file.path, topN: topN, modelDir: modelDir);
    } finally {
      try {
        await dir.delete(recursive: true);
      } catch (_) {
        // A leftover temp folder is harmless; failing here would hide the
        // recognition result the caller is waiting for.
      }
    }
  }

  Future<RecognizerResult> _run(String symbol, Map<String, dynamic> request) async {
    final payload = <String, String>{
      'library': libraryPath,
      'symbol': symbol,
      'request': jsonEncode(request),
    };
    final String raw;
    try {
      raw = await Isolate.run(() => _callInIsolate(payload)).timeout(timeout);
    } on TimeoutException {
      throw RecognizerUnavailable(
        'Recognition took longer than ${timeout.inSeconds}s and was stopped.',
      );
    }
    final decoded = jsonDecode(raw);
    if (decoded is! Map) {
      throw RecognizerUnavailable('the recognizer returned malformed output');
    }
    final json = Map<String, dynamic>.from(decoded);
    if (json['ok'] != true) {
      throw RecognizerUnavailable(
        '${json['error'] ?? 'recognition_failed'}: ${json['message'] ?? ''}'.trim(),
      );
    }
    return RecognizerResult.fromJson(json);
  }
}

class _OpenedLibrary {
  const _OpenedLibrary(this.path, this.library);

  final String path;
  final DynamicLibrary library;
}
