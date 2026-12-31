import 'dart:async';
import 'dart:convert';
import 'dart:ffi';
import 'dart:isolate';

import 'package:ffi/ffi.dart';

import '../../../engine/native_engine.dart';
import 'package:infinit/src/shared/i18n/i18n_keys.g.dart';

typedef _StringCallNative = Pointer<Utf8> Function(Pointer<Utf8> request);
typedef _StringCallDart = Pointer<Utf8> Function(Pointer<Utf8> request);
typedef _FreeNative = Void Function(Pointer<Utf8> value);
typedef _FreeDart = void Function(Pointer<Utf8> value);

String _callNativeJson(Map<String, String> payload) {
  final library = DynamicLibrary.open(payload['library']!);
  final call = library.lookupFunction<_StringCallNative, _StringCallDart>(
    payload['symbol']!,
  );
  final free = library.lookupFunction<_FreeNative, _FreeDart>(
    payload['free_symbol']!,
  );
  final request = (payload['request'] ?? '').toNativeUtf8();
  Pointer<Utf8> response = nullptr;
  try {
    response = call(request);
    if (response == nullptr) {
      throw StateError('native math core returned no response');
    }
    return response.toDartString();
  } finally {
    if (response != nullptr) free(response);
    calloc.free(request);
  }
}

/// Exact native math backends used by [ToolDispatcher]. Tests inject a fake
/// bridge; production calls the existing `libodecore` symbols in a worker
/// isolate so the UI isolate never blocks on computation.
abstract class MathCoreBridge {
  Future<Map<String, dynamic>> evaluateExpression({
    required String expression,
    required String action,
    String variable = 'x',
    String mode = 'strict_exact',
    Map<String, dynamic>? env,
  });

  Future<Map<String, dynamic>> solveRequest(Map<String, dynamic> request);

  Future<void> dispose();
}

class NativeMathCoreBridge implements MathCoreBridge {
  NativeMathCoreBridge([this._engine]);

  final NativeEngine? _engine;

  NativeEngine get _native => _engine ?? NativeEngine.instance;

  Future<Map<String, dynamic>> _invoke(
    String symbol,
    String freeSymbol,
    Map<String, dynamic> request,
  ) async {
    final payload = <String, String>{
      'library': _native.libraryPath,
      'symbol': symbol,
      'free_symbol': freeSymbol,
      'request': jsonEncode(request),
    };
    final raw = await Isolate.run(() => _callNativeJson(payload))
        .timeout(const Duration(seconds: 60));
    final decoded = jsonDecode(raw);
    if (decoded is! Map) {
      throw const FormatException('native math core returned a non-object');
    }
    return Map<String, dynamic>.from(decoded);
  }

  @override
  Future<Map<String, dynamic>> evaluateExpression({
    required String expression,
    required String action,
    String variable = 'x',
    String mode = 'strict_exact',
    Map<String, dynamic>? env,
  }) {
    final request = <String, dynamic>{
      'expression': expression,
      'action': action,
      'mode': mode,
      'x': variable,
      if (env != null && env.isNotEmpty) 'env': env,
    };
    return _invoke('calc_kernel_eval_json', 'calc_kernel_free_string', request);
  }

  @override
  Future<Map<String, dynamic>> solveRequest(Map<String, dynamic> request) =>
      _invoke('ode_solve', 'ode_free', request);

  @override
  Future<void> dispose() async {}
}

/// Routes the model's two allowed tool calls to the exact Infinit core.
class ToolDispatcher {
  ToolDispatcher({MathCoreBridge? bridge})
    : _bridge = bridge ?? NativeMathCoreBridge();

  final MathCoreBridge _bridge;

  MathCoreBridge get bridge => _bridge;

  Future<Map<String, dynamic>> execute({
    required String tool,
    required Map<String, dynamic> args,
    Map<String, dynamic> notebookEnv = const {},
  }) async {
    try {
      switch (tool) {
        case 'calc_eval':
          return await _calcEval(args, notebookEnv);
        case 'core_solve':
          return await _coreSolve(args, notebookEnv);
        default:
          return _failure(
            I18nKeys.assistant_err_unknown_tool,
            'unknown tool "$tool"; expected calc_eval or core_solve',
          );
      }
    } on _ToolArgumentError catch (error) {
      return _failure(I18nKeys.assistant_err_invalid_tool_args, error.message);
    } on EngineUnavailable catch (error) {
      return _failure(I18nKeys.assistant_err_core_unavailable, error.message);
    } on TimeoutException {
      return _failure(
        I18nKeys.assistant_err_core_unavailable,
        'the exact math core timed out',
      );
    } catch (error) {
      return _failure(I18nKeys.assistant_err_tool_failed, '$error');
    }
  }

  Future<Map<String, dynamic>> _calcEval(
    Map<String, dynamic> args,
    Map<String, dynamic> notebookEnv,
  ) {
    final expr = _stringArg(args, const ['expr', 'expression', 'input']);
    if (expr == null || expr.trim().isEmpty) {
      throw const _ToolArgumentError('calc_eval requires a non-empty expr');
    }
    final action = _stringArg(args, const ['action'])?.trim();
    final variable = _stringArg(args, const ['x', 'variable'])?.trim();
    final mode = _stringArg(args, const ['mode'])?.trim();
    final env = _mergeEnv(
      args['env'] is Map ? Map<String, dynamic>.from(args['env'] as Map) : null,
      notebookEnv,
    );
    return _bridge.evaluateExpression(
      expression: expr.trim(),
      action: (action == null || action.isEmpty) ? 'auto' : action,
      variable: (variable == null || variable.isEmpty) ? 'x' : variable,
      mode: (mode == null || mode.isEmpty) ? 'strict_exact' : mode,
      env: env,
    );
  }

  Future<Map<String, dynamic>> _coreSolve(
    Map<String, dynamic> args,
    Map<String, dynamic> notebookEnv,
  ) {
    final workbench = _stringArg(args, const ['workbench'])?.trim() ?? 'ode';
    final rawPayload = args['payload'];
    if (rawPayload is! Map) {
      throw const _ToolArgumentError('core_solve requires an object payload');
    }
    final payload = Map<String, dynamic>.from(rawPayload);
    final request = <String, dynamic>{...payload};

    final explicitMode = _stringArg(payload, const ['mode'])?.trim();
    final topic = _stringArg(payload, const ['topic'])?.trim();
    switch (workbench) {
      case 'ode':
        request['mode'] = (explicitMode == null || explicitMode.isEmpty)
            ? 'ode'
            : explicitMode;
        final equation =
            _stringArg(payload, const ['input', 'equation'])?.trim() ?? '';
        final ivp = _stringArg(payload, const ['ivp', 'initial'])?.trim() ?? '';
        if (equation.isEmpty && ivp.isEmpty) {
          throw const _ToolArgumentError(
            'core_solve ode payload requires equation or input',
          );
        }
        var input = equation;
        if (ivp.isNotEmpty && !input.contains(ivp)) {
          input = input.isEmpty ? ivp : '$input, $ivp';
        }
        request['input'] = input;
        request['x'] = _stringArg(payload, const ['x']) ?? 'x';
        request['y'] = _stringArg(payload, const ['y']) ?? 'y';
        request['lang'] = _stringArg(payload, const ['lang']) ?? 'en';
        request.remove('equation');
        request.remove('ivp');
        request.remove('initial');
        break;
      case 'calculus':
      case 'linalg':
      case 'geometry':
      case 'discrete':
      case 'stats':
        if (explicitMode != null && explicitMode.isNotEmpty) {
          request['mode'] = explicitMode;
        } else if (topic != null && topic.isNotEmpty) {
          request['mode'] = 'topic';
        } else {
          request['mode'] = 'general';
        }
        if (request['mode'] == 'general') {
          final input = _stringArg(payload, const [
            'input',
            'expression',
            'expr',
          ])?.trim();
          if (input == null || input.isEmpty) {
            throw const _ToolArgumentError(
              'core_solve requires mode, topic, or a non-empty input',
            );
          }
          request['input'] = input;
          request['x'] = _stringArg(payload, const ['x']) ?? 'x';
        }
        if (request['lang'] == null) request['lang'] = 'en';
        break;
      default:
        throw _ToolArgumentError(
          'unsupported core_solve workbench "$workbench"',
        );
    }

    final env = _mergeEnv(
      payload['env'] is Map
          ? Map<String, dynamic>.from(payload['env'] as Map)
          : null,
      notebookEnv,
    );
    if (env != null && env.isNotEmpty) request['env'] = env;
    return _bridge.solveRequest(request);
  }

  static String? _stringArg(Map<String, dynamic> map, List<String> keys) {
    for (final key in keys) {
      final value = map[key];
      if (value != null) return value.toString();
    }
    return null;
  }

  /// Combines notebook environment maps. A flat map such as `{a: "2"}` is
  /// treated as the variables section of the kernel env contract.
  static Map<String, dynamic>? _mergeEnv(
    Map<String, dynamic>? base,
    Map<String, dynamic> extra,
  ) {
    Map<String, dynamic> normalize(Map<String, dynamic> env) {
      final hasSections =
          env.containsKey('variables') || env.containsKey('functions');
      if (hasSections) return Map<String, dynamic>.from(env);
      return {'variables': Map<String, dynamic>.from(env)};
    }

    if (base == null && extra.isEmpty) return null;
    final mergedBase = base == null ? <String, dynamic>{} : normalize(base);
    if (extra.isEmpty) return mergedBase;
    final mergedExtra = normalize(extra);
    final result = <String, dynamic>{...mergedBase, ...mergedExtra};
    final baseVars = mergedBase['variables'];
    final extraVars = mergedExtra['variables'];
    if (baseVars is Map || extraVars is Map) {
      result['variables'] = {
        if (baseVars is Map) ...Map<String, dynamic>.from(baseVars),
        if (extraVars is Map) ...Map<String, dynamic>.from(extraVars),
      };
    }
    final baseFns = mergedBase['functions'];
    final extraFns = mergedExtra['functions'];
    if (baseFns is Map || extraFns is Map) {
      result['functions'] = {
        if (baseFns is Map) ...Map<String, dynamic>.from(baseFns),
        if (extraFns is Map) ...Map<String, dynamic>.from(extraFns),
      };
    }
    return result;
  }

  static Map<String, dynamic> _failure(String code, String message) => {
    'ok': false,
    'closed_form': false,
    'error_code': code,
    'error': message,
  };
}

class _ToolArgumentError implements Exception {
  const _ToolArgumentError(this.message);
  final String message;

  @override
  String toString() => message;
}
