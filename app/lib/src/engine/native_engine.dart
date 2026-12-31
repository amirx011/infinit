// FFI bridge to the exact ODE engine (libodecore).
import 'dart:async';
import 'dart:convert';
import 'dart:ffi';
import 'dart:io';
import 'dart:isolate';

import 'package:ffi/ffi.dart';
import 'package:flutter/foundation.dart';
import 'package:flutter/scheduler.dart';

import '../shared/i18n/l10n.dart';
import '../shared/models/models.dart';
import 'package:infinit/src/shared/i18n/i18n_keys.g.dart';

typedef _SolveNative = Pointer<Utf8> Function(Pointer<Utf8> request);
typedef _SolveDart = Pointer<Utf8> Function(Pointer<Utf8> request);
typedef _FreeNative = Void Function(Pointer<Utf8> text);
typedef _FreeDart = void Function(Pointer<Utf8> text);
typedef _VersionNative = Pointer<Utf8> Function();
typedef _VersionDart = Pointer<Utf8> Function();
typedef _NoArgStringNative = Pointer<Utf8> Function();
typedef _NoArgStringDart = Pointer<Utf8> Function();

class EngineUnavailable implements Exception {
  EngineUnavailable(this.message);
  final String message;
  @override
  String toString() => message;
}

/// Encodes a request for the native engine, refusing non-finite numbers before
/// `jsonEncode` can throw a raw [JsonUnsupportedObjectError] across the page.
String _encodeRequest(Map<String, dynamic> request) {
  if (!_hasOnlyFiniteNumbers(request)) {
    throw EngineUnavailable('the request contains a non-finite number');
  }
  try {
    return jsonEncode(request);
  } on JsonUnsupportedObjectError {
    throw EngineUnavailable('the request could not be encoded');
  }
}

bool _hasOnlyFiniteNumbers(Object? value) {
  if (value is num) return value.isFinite;
  if (value is Map) return value.values.every(_hasOnlyFiniteNumbers);
  if (value is Iterable) return value.every(_hasOnlyFiniteNumbers);
  return true;
}

/// The computation ran past [NativeEngine.timeout] and was abandoned.
class EngineTimeout extends EngineUnavailable {
  EngineTimeout(super.message);
}

/// The reader asked to stop waiting. The background isolate is abandoned, not
/// killed (Dart cannot interrupt native code), so the UI stops waiting even
/// though the CPU work may finish later and be discarded.
class EngineCancelled extends EngineUnavailable {
  EngineCancelled() : super('cancelled');
}

/// The localized sentence to show for a failed background computation.
///
/// Cancel is not an error: the caller clears its busy flag without showing a
/// banner. A timeout names its own cause so the reader can act on it.
String? engineFailureMessage(Object error, L10n l10n) {
  if (error is EngineCancelled) return null;
  if (error is EngineTimeout) {
    return l10n.t(I18nKeys.ui_engine_timed_out, {
      'seconds': '${NativeEngine.timeout.inSeconds}',
    });
  }
  return l10n.t(I18nKeys.ui_engine_error);
}

class _OpenedLibrary {
  const _OpenedLibrary(this.path, this.library);

  final String path;
  final DynamicLibrary library;
}

// Runs in a background isolate: it opens the library independently and returns
// the raw JSON response, so no native pointer ever crosses an isolate boundary.

// Runs the general-calculator kernel in a background isolate.  The kernel has
// its own C ABI and JSON contract; `ode_solve` workbenches stay untouched.
String _kernelInIsolate(Map<String, String> payload) {
  final library = DynamicLibrary.open(payload['library']!);
  final evaluate = library.lookupFunction<_SolveNative, _SolveDart>(
    'calc_kernel_eval_json',
  );
  final free = library.lookupFunction<_FreeNative, _FreeDart>(
    'calc_kernel_free_string',
  );

  final requestPtr = (payload['request'] ?? '').toNativeUtf8();
  Pointer<Utf8> responsePtr = nullptr;
  try {
    responsePtr = evaluate(requestPtr);
    if (responsePtr == nullptr) {
      throw EngineUnavailable('the general calculator returned no response');
    }
    return responsePtr.toDartString();
  } finally {
    if (responsePtr != nullptr) free(responsePtr);
    calloc.free(requestPtr);
  }
}

/// Projects the kernel JSON onto the renderer's stable result contract.
SolveResult _kernelResult(String raw) {
  final dynamic decoded = jsonDecode(raw);
  if (decoded is! Map<String, dynamic>) {
    throw const FormatException('invalid kernel response');
  }
  final k = decoded;
  final finite = (k['finite_solutions'] is List)
      ? (k['finite_solutions'] as List).whereType<String>().toList()
      : const <String>[];
  final finiteLatex = (k['finite_solutions_latex'] is List)
      ? (k['finite_solutions_latex'] as List).whereType<String>().toList()
      : const <String>[];
  final result = (k['result_expr'] ?? '').toString();
  final latex = (k['result_latex'] ?? '').toString();
  final kind = (k['kind'] ?? '').toString();
  final closed = k['closed_form'] != false;
  // A numeric-only answer (a CDF, a quantile, a test statistic) is a real
  // answer even though it has no closed form. The strict policy blocks those
  // requests, so solveAnythingAsync retries them in explicit-numeric mode and
  // they arrive here with a value and `numeric_only: true`.
  // A numeric-only answer is accepted on its own `numeric_only` flag: test
  // summaries such as "statistic=...; p=..." are real answers even though the
  // whole string is not a single parsable double.
  final numericOnly = k['numeric_only'] == true;
  final numericValue = numericOnly && result.isNotEmpty
      ? double.tryParse(result)
      : null;
  var ok = k['ok'] == true && (closed || numericOnly);
  var code = (k['diagnostic_code'] ?? '').toString();
  final rawError = (k['error'] ?? '').toString();
  var error = rawError.isNotEmpty ? rawError : code;
  if (result == r'\varnothing') {
    ok = false;
    code = 'no_real_roots';
    error = 'no real solution';
  }
  Map<String, dynamic> math(String plain, String tex) => {
    'plain': plain,
    'pretty': plain,
    'latex': tex.isEmpty ? plain : tex,
  };
  final roots = [
    for (var i = 0; i < finite.length; ++i)
      math(
        finite[i],
        i < finiteLatex.length && finiteLatex[i].isNotEmpty
            ? finiteLatex[i]
            : finite[i],
      ),
  ];
  final solution = roots.isNotEmpty
      ? roots.first
      : numericValue != null
      ? {
          // Show the approximation as such, but keep the number itself
          // copyable without the "≈" glyph.
          'plain': result,
          'pretty': result,
          'latex': '\\approx $result',
        }
      : math(result, latex);
  final steps = (k['steps'] is List)
      ? (k['steps'] as List).whereType<Map>().map((s) {
          final stepLatex = (s['latex'] ?? '').toString();
          final stepMath =
              s['math'] ??
              (stepLatex.isNotEmpty ? math(stepLatex, stepLatex) : null);
          return {
            'title': (s['title'] ?? '').toString(),
            'note': (s['note'] ?? '').toString(),
            'math': stepMath,
          };
        }).toList()
      : const <Map<String, dynamic>>[];
  return SolveResult.fromJson({
    'ok': ok,
    'mode': 'solve',
    'type_id': roots.isNotEmpty || kind == 'solve'
        ? 'equation'
        : (kind.isEmpty ? 'expression' : kind),
    'engine': 'calc_kernel/2',
    'variable': (k['variable'] ?? 'x').toString(),
    'closed_form': numericValue != null ? false : closed,
    'has_numeric': numericValue != null,
    'numeric_value': numericValue ?? 0,
    'solution': solution,
    'roots': roots,
    'steps': steps,
    'error_code': code,
    'error': error,
  });
}

String _solveInIsolate(Map<String, String> payload) {
  final library = DynamicLibrary.open(payload['library']!);
  final solve = library.lookupFunction<_SolveNative, _SolveDart>('ode_solve');
  final free = library.lookupFunction<_FreeNative, _FreeDart>('ode_free');

  final requestPtr = (payload['request'] ?? '').toNativeUtf8();
  Pointer<Utf8> responsePtr = nullptr;
  try {
    responsePtr = solve(requestPtr);
    if (responsePtr == nullptr) {
      throw EngineUnavailable('the computation engine returned no response');
    }
    return responsePtr.toDartString();
  } finally {
    if (responsePtr != nullptr) free(responsePtr);
    calloc.free(requestPtr);
  }
}

class NativeEngine {
  static _SolveDart? _lookupSolve(DynamicLibrary library, String symbol) {
    try {
      return library.lookupFunction<_SolveNative, _SolveDart>(symbol);
    } catch (_) {
      return null;
    }
  }

  static _NoArgStringDart? _lookupNoArgString(
    DynamicLibrary library,
    String symbol,
  ) {
    try {
      return library.lookupFunction<_NoArgStringNative, _NoArgStringDart>(
        symbol,
      );
    } catch (_) {
      return null;
    }
  }

  static _FreeDart? _lookupFree(DynamicLibrary library, String symbol) {
    try {
      return library.lookupFunction<_FreeNative, _FreeDart>(symbol);
    } catch (_) {
      return null;
    }
  }

  NativeEngine._(DynamicLibrary library, this.libraryPath)
    : _solve = library.lookupFunction<_SolveNative, _SolveDart>('ode_solve'),
      _free = library.lookupFunction<_FreeNative, _FreeDart>('ode_free'),
      _version = library.lookupFunction<_VersionNative, _VersionDart>(
        'ode_core_version',
      ),
      _kernelParseHuman = _lookupSolve(library, 'calc_kernel_parse_human_json'),
      _kernelActions = _lookupNoArgString(library, 'calc_kernel_actions_json'),
      _kernelFree = _lookupFree(library, 'calc_kernel_free_string');

  final _SolveDart _solve;
  final _FreeDart _free;
  final _VersionDart _version;
  final _SolveDart? _kernelParseHuman;
  final _NoArgStringDart? _kernelActions;
  final _FreeDart? _kernelFree;

  /// Path that successfully loaded the native library. The background isolate
  /// re-opens this same path.
  final String libraryPath;
  String? _cachedVersion;
  Set<String>? _cachedKernelActions;

  /// Symbolic work runs off the UI thread. Long ODE analyses are bounded so a
  /// pathological input cannot leave the page spinning forever.
  static const Duration timeout = Duration(seconds: 60);

  static NativeEngine? _instance;
  static String? _loadError;

  static NativeEngine get instance {
    final existing = _instance;
    if (existing != null) return existing;
    try {
      final opened = _open();
      _instance = NativeEngine._(opened.library, opened.path);
      return _instance!;
    } catch (e) {
      _loadError = e.toString();
      throw EngineUnavailable(
        'the native computation engine failed to load.\n$_loadError',
      );
    }
  }

  static String? get loadError => _loadError;

  static _OpenedLibrary _open() {
    final candidates = <String>[];

    final override = Platform.environment['INFINIT_LIB'];
    if (override != null && override.isNotEmpty) candidates.add(override);

    if (Platform.isAndroid) {
      // The APK carries the library once per ABI (android/app/src/main/jniLibs);
      // the platform loader resolves the bare name inside the app's lib folder.
      candidates.addAll([
        'libodecore.so',
        'lib/libodecore.so',
        '/data/local/tmp/libodecore.so',
      ]);
    } else if (Platform.isLinux) {
      // Bundled layout: <app>/lib/libodecore.so
      final exeDir = File(Platform.resolvedExecutable).parent.path;
      candidates.addAll(['$exeDir/lib/libodecore.so', '$exeDir/libodecore.so']);
    } else if (Platform.isWindows) {
      // Bundled layout: odecore.dll next to infinit.exe.
      final exeDir = File(Platform.resolvedExecutable).parent.path;
      candidates.addAll(['$exeDir\\odecore.dll', '$exeDir\\lib\\odecore.dll']);
    }
    candidates.addAll([
      'libodecore.so',
      'lib/libodecore.so',
      'odecore.dll',
      'core/build/lib/libodecore.so',
      'core/build-windows/lib/Release/odecore.dll',
      '../core/build/lib/libodecore.so',
      '../../core/build/lib/libodecore.so',
    ]);

    final failures = <String>[];
    for (final path in candidates) {
      try {
        return _OpenedLibrary(path, DynamicLibrary.open(path));
      } catch (e) {
        failures.add('$path → $e');
      }
    }
    final hint = Platform.isAndroid
        ? '\n\nHint: the APK must contain libodecore.so for the device ABI '
              '(build with scripts/android/build_android.sh or through Gradle).'
        : '';
    throw EngineUnavailable(
      '${Platform.isWindows ? 'odecore.dll' : 'libodecore.so'} was not found. '
      'Paths tried:\n${failures.join('\n')}$hint',
    );
  }

  String get version {
    if (_cachedVersion != null) return _cachedVersion!;
    try {
      final ptr = _version();
      _cachedVersion = ptr.toDartString();
    } catch (_) {
      _cachedVersion = '?';
    }
    return _cachedVersion!;
  }

  /// Every action name and alias the kernel knows, read from the single
  /// registry instead of a second list in Dart.
  Set<String> kernelActionNames() {
    final cached = _cachedKernelActions;
    if (cached != null) return cached;
    final fn = _kernelActions;
    final free = _kernelFree;
    if (fn == null || free == null) return const {};
    try {
      final ptr = fn();
      if (ptr == nullptr) return const {};
      try {
        final decoded = jsonDecode(ptr.toDartString());
        if (decoded is List) {
          _cachedKernelActions = {
            for (final item in decoded)
              if (item is Map && item['name'] is String)
                (item['name'] as String).toLowerCase(),
          };
          return _cachedKernelActions!;
        }
      } finally {
        free(ptr);
      }
    } catch (_) {
      // An older library without calc_kernel_actions_json falls back to the
      // caller's built-in list.
    }
    return const {};
  }

  /// Light human-notation parse for the live preview and the ambiguity chips
  /// such as `1/2x`.  Synchronous and best effort: a parse failure returns
  /// null so typing is never blocked.
  Map<String, dynamic>? parseHumanSync(
    String input, {
    Map<String, dynamic>? env,
  }) {
    final fn = _kernelParseHuman;
    final free = _kernelFree;
    if (fn == null || free == null) return null;
    try {
      final requestPtr = jsonEncode({
        'expression': input,
        if (env != null && env.isNotEmpty) 'env': env,
      }).toNativeUtf8();
      Pointer<Utf8> responsePtr = nullptr;
      try {
        responsePtr = fn(requestPtr);
        if (responsePtr == nullptr) return null;
        final decoded = jsonDecode(responsePtr.toDartString());
        return decoded is Map<String, dynamic> ? decoded : null;
      } finally {
        if (responsePtr != nullptr) free(responsePtr);
        calloc.free(requestPtr);
      }
    } catch (_) {
      return null;
    }
  }

  /// Synchronous call kept for CLI/tests and for callers that already run on a
  /// worker isolate. UI code should prefer [solveAsync].
  SolveResult solve(Map<String, dynamic> request) {
    final requestPtr = _encodeRequest(request).toNativeUtf8();
    Pointer<Utf8> responsePtr = nullptr;
    try {
      responsePtr = _solve(requestPtr);
      if (responsePtr == nullptr) {
        throw EngineUnavailable('the computation engine returned no response');
      }
      final raw = responsePtr.toDartString();
      return SolveResult.fromRaw(raw);
    } finally {
      if (responsePtr != nullptr) _free(responsePtr);
      calloc.free(requestPtr);
    }
  }

  /// Number of computations the UI is currently waiting for.
  ///
  /// The shell watches this to show one identical progress-and-cancel bar for
  /// every workbench, instead of each page growing its own.
  static final ValueNotifier<int> running = ValueNotifier<int>(0);
  static final Set<Completer<void>> _cancellations = {};

  static int _running = 0;

  /// Stops waiting for every computation in flight.
  ///
  /// The isolates finish on their own and their results are dropped; this
  /// clears the UI immediately, which is what the reader asked for.
  static void cancelAll() {
    final pending = _cancellations.toList();
    _cancellations.clear();
    for (final completer in pending) {
      if (!completer.isCompleted) completer.complete();
    }
  }

  /// Races [work] against the cancel bar and the timeout, keeping the running
  /// count balanced whatever wins.
  Future<T> _guard<T>(
    Future<T> work,
    Completer<void> cancel, {
    Duration limit = timeout,
  }) async {
    _setRunning(_running + 1);
    // A cancelled or timed-out call must not surface the abandoned isolate's
    // error later as an unhandled exception.
    work.ignore();
    try {
      return await Future.any<T>([
        work,
        cancel.future.then<T>((_) => throw EngineCancelled()),
      ]).timeout(limit);
    } on TimeoutException {
      throw EngineTimeout(
        'The computation took longer than ${limit.inSeconds}s and was stopped.',
      );
    } finally {
      _cancellations.remove(cancel);
      _setRunning(_running - 1);
    }
  }

  /// Publishes the running count one microtask later.
  ///
  /// A chart starts sampling in `initState`, so the count changes while the
  /// framework is building. Marking the shell's progress bar dirty inside a
  /// build throws; a microtask runs right after the build pass instead.
  /// Publishes the running count, staying out of the build phase.
  ///
  /// A chart starts sampling in `initState`, so the count changes while the
  /// framework is building. Marking the shell's progress bar dirty inside a
  /// build throws; that one notification waits for the build pass to end.
  static void _setRunning(int value) {
    _running = value;
    if (_inBuildPhase()) {
      scheduleMicrotask(() {
        if (running.value != _running) running.value = _running;
      });
    } else {
      running.value = value;
    }
  }

  /// True while the framework is building, laying out or painting.
  ///
  /// Headless callers (CLI tests, the isolate probe) run without a binding;
  /// there is no build phase to stay out of, so they take the direct path.
  static bool _inBuildPhase() {
    try {
      return SchedulerBinding.instance.schedulerPhase ==
          SchedulerPhase.persistentCallbacks;
    } catch (_) {
      return false;
    }
  }

  /// The same guard the real calls use, exposed so cancellation and the
  /// timeout can be tested without waiting a minute for a pathological input.
  @visibleForTesting
  Future<T> guardForTesting<T>(
    Future<T> work, {
    Duration limit = timeout,
    Completer<void>? cancel,
  }) {
    final signal = cancel ?? Completer<void>();
    _cancellations.add(signal);
    return _guard(work, signal, limit: limit);
  }

  /// Solves on a background isolate so the Flutter UI thread stays responsive.
  Future<SolveResult> solveAsync(Map<String, dynamic> request) async {
    final payload = <String, String>{
      'library': libraryPath,
      'request': _encodeRequest(request),
    };
    final cancel = Completer<void>();
    _cancellations.add(cancel);
    try {
      final raw = await _guard(
        Isolate.run(() => _solveInIsolate(payload)),
        cancel,
      );
      return SolveResult.fromRaw(raw);
    } finally {
      _cancellations.remove(cancel);
    }
  }

  /// Runs a curriculum topic through the shared topic workbench.
  Future<SolveResult> topicAsync(
    String topic, {
    Map<String, dynamic> params = const {},
    String lang = 'en',
  }) => solveAsync({'mode': 'topic', 'topic': topic, ...params, 'lang': lang});

  /// Universal entry point: the general-calculator kernel answers equations,
  /// expressions, limits, integrals and matrix operations through its own C
  /// ABI.  Exact-only policy and diagnostics belong to the kernel.
  ///
  /// The strict policy refuses numeric-only work such as a CDF or a quantile
  /// and returns no expression at all. Those requests are retried in
  /// explicit-numeric mode so the reader gets the number instead of a policy
  /// failure.
  Future<SolveResult> solveAnythingAsync(
    String input, {
    String x = 'x',
    String lang = 'en',
    Map<String, dynamic>? env,
  }) async {
    final strict = await _kernelRaw(
      input,
      x: x,
      mode: 'strict_exact',
      env: env,
    );
    if (_blockedByStrictPolicy(strict)) {
      final numeric = await _kernelRaw(
        input,
        x: x,
        mode: 'explicit_numeric',
        env: env,
      );
      return _kernelResult(numeric);
    }
    return _kernelResult(strict);
  }

  /// Runs one general-calculator request and returns the untouched kernel
  /// JSON.  The notebook parses the full contract instead of projecting it onto
  /// [SolveResult]; the guided workbenches keep using [solveAnythingAsync].
  Future<String> kernelEvalJson(
    String input, {
    String x = 'x',
    String mode = 'strict_exact',
    Map<String, dynamic>? env,
  }) => _kernelRaw(input, x: x, mode: mode, env: env);

  /// True when the strict policy withheld a numeric-only answer, which is the
  /// one diagnostic the kernel entry point retries in explicit-numeric mode.
  static bool blockedByStrictPolicy(String raw) => _blockedByStrictPolicy(raw);

  /// Runs the general-calculator kernel in a background isolate and returns
  /// its raw JSON.
  Future<String> _kernelRaw(
    String input, {
    required String x,
    required String mode,
    Map<String, dynamic>? env,
  }) async {
    final request = _encodeRequest({
      'expression': input,
      'action': 'auto',
      'mode': mode,
      'x': x,
      if (env != null && env.isNotEmpty) 'env': env,
    });
    final payload = <String, String>{
      'library': libraryPath,
      'request': request,
    };
    final cancel = Completer<void>();
    _cancellations.add(cancel);
    try {
      return await _guard(Isolate.run(() => _kernelInIsolate(payload)), cancel);
    } finally {
      _cancellations.remove(cancel);
    }
  }

  /// True when the strict policy withheld a numeric answer instead of failing
  /// the request. Only that specific diagnostic is retried; a genuine parse
  /// error must still surface as an error.
  static bool _blockedByStrictPolicy(String raw) {
    try {
      final decoded = jsonDecode(raw);
      if (decoded is! Map<String, dynamic>) return false;
      final result = (decoded['result_expr'] ?? '').toString();
      final finite = decoded['finite_solutions'];
      final hasRoots = finite is List && finite.isNotEmpty;
      final code = (decoded['diagnostic_code'] ?? '').toString();
      return !hasRoots &&
          result.isEmpty &&
          (code == 'policy_violation.numeric_blocked_in_general_calc' ||
              (decoded['closed_form'] == false && decoded['ok'] == true));
    } catch (_) {
      return false;
    }
  }

  // --------------------------------------------------------------- requests
  Map<String, dynamic> _odeRequest(
    String input, {
    required String x,
    required String y,
    required String particular,
    required String lang,
    Map<String, dynamic>? env,
  }) => {
    'mode': 'ode',
    'input': input,
    'x': x,
    'y': y,
    'particular': particular,
    'lang': lang,
    if (env != null && env.isNotEmpty) 'env': env,
  };

  Map<String, dynamic> _integralRequest(
    String input, {
    required String x,
    required List<String> vars,
    required bool definite,
    required List<String> lower,
    required List<String> upper,
    required String lang,
  }) => {
    'mode': 'integral',
    'input': input,
    'x': x,
    'dimension': vars.length,
    'vars': vars,
    'definite': definite,
    'lower': lower,
    'upper': upper,
    'lang': lang,
  };

  Map<String, dynamic> _derivativeRequest(
    String input, {
    required String x,
    required int order,
    required String lang,
  }) => {
    'mode': 'derivative',
    'input': input,
    'x': x,
    'order': order,
    'lang': lang,
  };

  Map<String, dynamic> _limitRequest(
    String input, {
    required String x,
    required String point,
    required String side,
    required String lang,
  }) => {
    'mode': 'limit',
    'input': input,
    'x': x,
    'point': point,
    'side': side,
    'lang': lang,
  };

  Map<String, dynamic> _continuityRequest(
    String input, {
    required String x,
    required String point,
    required String lang,
  }) => {
    'mode': 'continuity',
    'input': input,
    'x': x,
    'point': point,
    'lang': lang,
  };

  Map<String, dynamic> _wronskianRequest(
    List<String> functions, {
    required String x,
    required String lang,
  }) => {'mode': 'wronskian', 'functions': functions, 'x': x, 'lang': lang};

  Map<String, dynamic> _envelopeRequest(
    String input, {
    required String c,
    required bool orthogonal,
    required String x,
    required String y,
    required String lang,
  }) => {
    'mode': orthogonal ? 'orthogonal' : 'envelope',
    'input': input,
    'c': c,
    'orthogonal': orthogonal,
    'x': x,
    'y': y,
    'lang': lang,
  };

  Map<String, dynamic> _obliqueRequest(
    String input, {
    required String c,
    required double angle,
    required String x,
    required String y,
    required String lang,
  }) => {
    'mode': 'oblique',
    'input': input,
    'c': c,
    'angle': angle,
    'x': x,
    'y': y,
    'lang': lang,
  };

  // ------------------------------------------- applications of the derivative
  Map<String, dynamic> _behaviourRequest(
    String input, {
    required String x,
    required double xmin,
    required double xmax,
    required String lang,
  }) => {
    'mode': 'behaviour',
    'input': input,
    'x': x,
    'xmin': xmin,
    'xmax': xmax,
    'lang': lang,
  };

  Map<String, dynamic> _tangentRequest(
    String input, {
    required String x,
    required String at,
    required String lang,
  }) => {'mode': 'tangent', 'input': input, 'x': x, 'at': at, 'lang': lang};

  Map<String, dynamic> _optimizeRequest(
    String input, {
    required String x,
    required double xmin,
    required double xmax,
    required String lang,
  }) => {
    'mode': 'optimize',
    'input': input,
    'x': x,
    'xmin': xmin,
    'xmax': xmax,
    'lang': lang,
  };

  Map<String, dynamic> _relatedRatesRequest(
    String input, {
    required String variable,
    required String rateVariable,
    required String time,
    required String lang,
    double? qValue,
    double? wValue,
    double? givenRate,
  }) => {
    'mode': 'related_rates',
    'input': input,
    'var': variable,
    'rate_var': rateVariable,
    't': time,
    'lang': lang,
    // Omitted numbers let the engine keep the answer symbolic.
    'q_value': ?qValue,
    'w_value': ?wValue,
    'given_rate': ?givenRate,
  };

  Map<String, dynamic> _mvtRequest(
    String input, {
    required String x,
    required double a,
    required double b,
    required String lang,
  }) => {'mode': 'mvt', 'input': input, 'x': x, 'a': a, 'b': b, 'lang': lang};

  Map<String, dynamic> _cauchyRequest(
    String f,
    String g, {
    required String x,
    required double a,
    required double b,
    required String lang,
  }) => {
    'mode': 'cauchy',
    'input': f,
    'g': g,
    'x': x,
    'a': a,
    'b': b,
    'lang': lang,
  };

  Map<String, dynamic> _lhopitalRequest(
    String f,
    String g, {
    required String x,
    required String point,
    required String lang,
  }) => {
    'mode': 'lhopital',
    'input': f,
    'g': g,
    'x': x,
    'point': point,
    'lang': lang,
  };

  Map<String, dynamic> _taylorRequest(
    String input, {
    required String x,
    required double a,
    required int order,
    required String lang,
  }) => {
    'mode': 'taylor',
    'input': input,
    'x': x,
    'a': a,
    'order': order,
    'lang': lang,
  };

  Map<String, dynamic> _integralAppsRequest(
    String kind,
    String input, {
    required String g,
    required String x,
    required double a,
    required double b,
    required String axis,
    required String lang,
  }) => {
    'mode': 'integral_apps',
    'kind': kind,
    'input': input,
    'g': g,
    'x': x,
    'a': a,
    'b': b,
    'axis': axis,
    'lang': lang,
  };

  Map<String, dynamic> _partialRequest(
    String input, {
    required String vars,
    required String point,
    required String direction,
    required String lang,
  }) => {
    'mode': 'partial',
    'input': input,
    'vars': vars,
    'point': point,
    'direction': direction,
    'lang': lang,
  };

  Map<String, dynamic> _seriesRequest(
    String input, {
    required String n,
    required int start,
    required String lang,
  }) => {
    'mode': 'series',
    'input': input,
    'n': n,
    'start': start,
    'lang': lang,
  };

  // ------------------------------------------------------------------- ODE
  SolveResult solveOde(
    String input, {
    String x = 'x',
    String y = 'y',
    String particular = '',
    String lang = 'en',
    Map<String, dynamic>? env,
  }) => solve(
    _odeRequest(
      input,
      x: x,
      y: y,
      particular: particular,
      lang: lang,
      env: env,
    ),
  );

  Future<SolveResult> solveOdeAsync(
    String input, {
    String x = 'x',
    String y = 'y',
    String particular = '',
    String lang = 'en',
    Map<String, dynamic>? env,
  }) => solveAsync(
    _odeRequest(
      input,
      x: x,
      y: y,
      particular: particular,
      lang: lang,
      env: env,
    ),
  );

  // --------------------------------------------------------------- integral
  SolveResult integral(
    String input, {
    String x = 'x',
    List<String>? vars,
    int dimension = 1,
    bool definite = false,
    List<String> lower = const [],
    List<String> upper = const [],
    String lang = 'en',
  }) {
    const defaults = <String>['x', 'y', 'z'];
    final activeVars = vars ?? defaults.take(dimension).toList();
    return solve(
      _integralRequest(
        input,
        x: x,
        vars: activeVars,
        definite: definite,
        lower: lower,
        upper: upper,
        lang: lang,
      ),
    );
  }

  Future<SolveResult> integralAsync(
    String input, {
    String x = 'x',
    List<String>? vars,
    int dimension = 1,
    bool definite = false,
    List<String> lower = const [],
    List<String> upper = const [],
    String lang = 'en',
  }) {
    const defaults = <String>['x', 'y', 'z'];
    final activeVars = vars ?? defaults.take(dimension).toList();
    return solveAsync(
      _integralRequest(
        input,
        x: x,
        vars: activeVars,
        definite: definite,
        lower: lower,
        upper: upper,
        lang: lang,
      ),
    );
  }

  // ------------------------------------------------------------- derivative
  SolveResult derivative(
    String input, {
    String x = 'x',
    int order = 1,
    String lang = 'en',
  }) => solve(_derivativeRequest(input, x: x, order: order, lang: lang));

  Future<SolveResult> derivativeAsync(
    String input, {
    String x = 'x',
    int order = 1,
    String lang = 'en',
  }) => solveAsync(_derivativeRequest(input, x: x, order: order, lang: lang));

  // ------------------------------------------------------------------ limit
  SolveResult limit(
    String input, {
    String x = 'x',
    String point = '0',
    String side = 'both',
    String lang = 'en',
  }) => solve(_limitRequest(input, x: x, point: point, side: side, lang: lang));

  Future<SolveResult> limitAsync(
    String input, {
    String x = 'x',
    String point = '0',
    String side = 'both',
    String lang = 'en',
  }) => solveAsync(
    _limitRequest(input, x: x, point: point, side: side, lang: lang),
  );

  // ------------------------------------------------------------- continuity
  SolveResult continuity(
    String input, {
    String x = 'x',
    String point = '0',
    String lang = 'en',
  }) => solve(_continuityRequest(input, x: x, point: point, lang: lang));

  Future<SolveResult> continuityAsync(
    String input, {
    String x = 'x',
    String point = '0',
    String lang = 'en',
  }) => solveAsync(_continuityRequest(input, x: x, point: point, lang: lang));

  // -------------------------------------------------------------- wronskian
  SolveResult wronskian(
    List<String> functions, {
    String x = 'x',
    String lang = 'en',
  }) => solve(_wronskianRequest(functions, x: x, lang: lang));

  Future<SolveResult> wronskianAsync(
    List<String> functions, {
    String x = 'x',
    String lang = 'en',
  }) => solveAsync(_wronskianRequest(functions, x: x, lang: lang));

  // --------------------------------------------------------------- envelope
  SolveResult envelope(
    String input, {
    String c = 'c',
    bool orthogonal = false,
    String x = 'x',
    String y = 'y',
    String lang = 'en',
  }) => solve(
    _envelopeRequest(
      input,
      c: c,
      orthogonal: orthogonal,
      x: x,
      y: y,
      lang: lang,
    ),
  );

  Future<SolveResult> envelopeAsync(
    String input, {
    String c = 'c',
    bool orthogonal = false,
    String x = 'x',
    String y = 'y',
    String lang = 'en',
  }) => solveAsync(
    _envelopeRequest(
      input,
      c: c,
      orthogonal: orthogonal,
      x: x,
      y: y,
      lang: lang,
    ),
  );

  // ------------------------------------------------------- oblique trajectories
  SolveResult oblique(
    String input, {
    String c = 'c',
    double angle = 45,
    String x = 'x',
    String y = 'y',
    String lang = 'en',
  }) =>
      solve(_obliqueRequest(input, c: c, angle: angle, x: x, y: y, lang: lang));

  Future<SolveResult> obliqueAsync(
    String input, {
    String c = 'c',
    double angle = 45,
    String x = 'x',
    String y = 'y',
    String lang = 'en',
  }) => solveAsync(
    _obliqueRequest(input, c: c, angle: angle, x: x, y: y, lang: lang),
  );

  // ------------------------------------------- applications of the derivative
  Future<SolveResult> behaviourAsync(
    String input, {
    String x = 'x',
    double xmin = -10,
    double xmax = 10,
    String lang = 'en',
  }) => solveAsync(
    _behaviourRequest(input, x: x, xmin: xmin, xmax: xmax, lang: lang),
  );

  Future<SolveResult> tangentAsync(
    String input, {
    String x = 'x',
    String at = '1',
    String lang = 'en',
  }) => solveAsync(_tangentRequest(input, x: x, at: at, lang: lang));

  Future<SolveResult> optimizeAsync(
    String input, {
    String x = 'x',
    double xmin = -5,
    double xmax = 5,
    String lang = 'en',
  }) => solveAsync(
    _optimizeRequest(input, x: x, xmin: xmin, xmax: xmax, lang: lang),
  );

  Future<SolveResult> relatedRatesAsync(
    String input, {
    String variable = 'x',
    String rateVariable = 'y',
    String time = 't',
    String lang = 'en',
    double? qValue,
    double? wValue,
    double? givenRate,
  }) => solveAsync(
    _relatedRatesRequest(
      input,
      variable: variable,
      rateVariable: rateVariable,
      time: time,
      lang: lang,
      qValue: qValue,
      wValue: wValue,
      givenRate: givenRate,
    ),
  );

  Future<SolveResult> meanValueAsync(
    String input, {
    String x = 'x',
    double a = 0,
    double b = 1,
    String lang = 'en',
  }) => solveAsync(_mvtRequest(input, x: x, a: a, b: b, lang: lang));

  Future<SolveResult> cauchyAsync(
    String f,
    String g, {
    String x = 'x',
    double a = 0,
    double b = 1,
    String lang = 'en',
  }) => solveAsync(_cauchyRequest(f, g, x: x, a: a, b: b, lang: lang));

  Future<SolveResult> lhopitalAsync(
    String f,
    String g, {
    String x = 'x',
    String point = '0',
    String lang = 'en',
  }) => solveAsync(_lhopitalRequest(f, g, x: x, point: point, lang: lang));

  // ---------------------------------------------------- Taylor / Maclaurin
  Future<SolveResult> taylorAsync(
    String input, {
    String x = 'x',
    double a = 0,
    int order = 4,
    String lang = 'en',
  }) => solveAsync(_taylorRequest(input, x: x, a: a, order: order, lang: lang));

  // ------------------------------------------------- integral applications
  Future<SolveResult> integralApplicationAsync(
    String kind,
    String input, {
    String g = '',
    String x = 'x',
    double a = 0,
    double b = 1,
    String axis = 'x',
    String lang = 'en',
  }) => solveAsync(
    _integralAppsRequest(
      kind,
      input,
      g: g,
      x: x,
      a: a,
      b: b,
      axis: axis,
      lang: lang,
    ),
  );

  // ------------------------------------------------- partial derivatives
  Future<SolveResult> partialAsync(
    String input, {
    String vars = 'x,y',
    String point = '1,1',
    String direction = '',
    String lang = 'en',
  }) => solveAsync(
    _partialRequest(
      input,
      vars: vars,
      point: point,
      direction: direction,
      lang: lang,
    ),
  );

  // ------------------------------------------------------- series convergence
  Future<SolveResult> seriesAsync(
    String input, {
    String n = 'n',
    int start = 1,
    String lang = 'en',
  }) => solveAsync(_seriesRequest(input, n: n, start: start, lang: lang));

  // ----------------------------------------------------------------- graphs
  Future<Map<String, dynamic>> _graphAsync(Map<String, dynamic> request) async {
    final payload = <String, String>{
      'library': libraryPath,
      'request': _encodeRequest(request),
    };
    final cancel = Completer<void>();
    _cancellations.add(cancel);
    try {
      // Graphs share the solve guard: Cancel must stop a plot wait just like a
      // solve, and a timeout has to surface as EngineTimeout, not a generic
      // EngineUnavailable that the chart banner cannot classify.
      final raw = await _guard(
        Isolate.run(() => _solveInIsolate(payload)),
        cancel,
      );
      final decoded = jsonDecode(raw);
      if (decoded is! Map<String, dynamic>) {
        throw const FormatException('invalid graph response');
      }
      return decoded;
    } finally {
      _cancellations.remove(cancel);
    }
  }

  /// Samples y = f(x) on a uniform grid for plotting.
  Future<SampleResult> sampleAsync(
    String input, {
    String x = 'x',
    double xmin = -10,
    double xmax = 10,
    int samples = 600,
    Map<String, double> constants = const {},
  }) async => SampleResult.fromJson(
    await _graphAsync({
      'mode': 'sample',
      'input': input,
      'x': x,
      'xmin': xmin,
      'xmax': xmax,
      'samples': samples,
      'constants': constants,
    }),
  );

  /// Numeric domain/range scan with holes and asymptotes.
  Future<DomainResult> domainAsync(
    String input, {
    String x = 'x',
    double xmin = -12,
    double xmax = 12,
    int samples = 2401,
  }) async => DomainResult.fromJson(
    await _graphAsync({
      'mode': 'domain',
      'input': input,
      'x': x,
      'xmin': xmin,
      'xmax': xmax,
      'samples': samples,
    }),
  );

  /// Direction field for y' = f(x, y) plus RK4 trajectories.
  Future<FieldResult> fieldAsync(
    String input, {
    String x = 'x',
    String y = 'y',
    double xmin = -6,
    double xmax = 6,
    double ymin = -6,
    double ymax = 6,
    int cols = 21,
    int rows = 21,
    int curves = 6,
    List<List<double>> ics = const [],
  }) async => FieldResult.fromJson(
    await _graphAsync({
      'mode': 'field',
      'input': input,
      'x': x,
      'y': y,
      'xmin': xmin,
      'xmax': xmax,
      'ymin': ymin,
      'ymax': ymax,
      'cols': cols,
      'rows': rows,
      'curves': curves,
      'ics': ics,
    }),
  );

  /// Numeric RK4 trajectories for a second-order equation y'' = f(x, y, y').
  Future<TrajectoryResult> odeTrajectoryAsync(
    String input, {
    String x = 'x',
    String y = 'y',
    double xmin = -6,
    double xmax = 6,
    int curves = 6,
    List<List<double>> ics = const [],
  }) async => TrajectoryResult.fromJson(
    await _graphAsync({
      'mode': 'ode_trajectory',
      'input': input,
      'x': x,
      'y': y,
      'xmin': xmin,
      'xmax': xmax,
      'curves': curves,
      'ics': ics,
    }),
  );

  /// The 2D drawing for a geometry workbench, using the same exact text the
  /// topic request received.
  Future<GeomScene2D> geomScene2dAsync(Map<String, dynamic> params) async =>
      GeomScene2D.fromJson(
        await _graphAsync({'mode': 'geom_scene_2d', ...params}),
      );

  /// Samples z = f(x, y) for a contour/heat map.
  Future<SurfaceResult> surfaceAsync(
    String input, {
    String x = 'x',
    String y = 'y',
    double xmin = -4,
    double xmax = 4,
    double ymin = -4,
    double ymax = 4,
    int nx = 48,
    int ny = 48,
  }) async => SurfaceResult.fromJson(
    await _graphAsync({
      'mode': 'surface',
      'input': input,
      'x': x,
      'y': y,
      'xmin': xmin,
      'xmax': xmax,
      'ymin': ymin,
      'ymax': ymax,
      'nx': nx,
      'ny': ny,
    }),
  );

  /// Meshes the zero set F(x, y, z) = 0 with marching tetrahedra.
  Future<ImplicitMeshResult> implicitSurfaceAsync(
    String input, {
    String x = 'x',
    String y = 'y',
    String z = 'z',
    double xmin = -4,
    double xmax = 4,
    double ymin = -4,
    double ymax = 4,
    double zmin = -4,
    double zmax = 4,
    int n = 32,
    int maxTriangles = 16000,
  }) async => ImplicitMeshResult.fromJson(
    await _graphAsync({
      'mode': 'implicit_3d',
      'input': input,
      'x': x,
      'y': y,
      'z': z,
      'xmin': xmin,
      'xmax': xmax,
      'ymin': ymin,
      'ymax': ymax,
      'zmin': zmin,
      'zmax': zmax,
      'n': n,
      'max_triangles': maxTriangles,
    }),
  );

  /// Samples a parametric space curve (x(t), y(t), z(t)).
  Future<Curve3DResult> curve3DAsync(
    String xExpr, {
    String yExpr = '0',
    String zExpr = '0',
    String varName = 't',
    double t0 = 0,
    double t1 = 6.283185307179586,
    int samples = 240,
  }) async => Curve3DResult.fromJson(
    await _graphAsync({
      'mode': 'curve_3d',
      'input': xExpr,
      'y_expr': yExpr,
      'z_expr': zExpr,
      'var': varName,
      't0': t0,
      't1': t1,
      'samples': samples,
    }),
  );

  /// Samples a parametric surface (x(u, v), y(u, v), z(u, v)).
  Future<ImplicitMeshResult> paramSurfaceAsync(
    String xExpr, {
    String yExpr = '0',
    String zExpr = '0',
    String u = 'u',
    String v = 'v',
    double u0 = 0,
    double u1 = 6.283185307179586,
    double v0 = 0,
    double v1 = 6.283185307179586,
    int nu = 32,
    int nv = 32,
    bool curvature = false,
  }) async => ImplicitMeshResult.fromJson(
    await _graphAsync({
      'mode': 'param_surface_3d',
      'input': xExpr,
      'y_expr': yExpr,
      'z_expr': zExpr,
      'u': u,
      'v': v,
      'u0': u0,
      'u1': u1,
      'v0': v0,
      'v1': v1,
      'nu': nu,
      'nv': nv,
      'curvature': curvature,
    }),
  );
}
