import 'dart:convert';
import 'package:infinit/src/shared/i18n/i18n_keys.g.dart';

/// Result of a gatekeeper check; rejected calls never reach native FFI.
class ToolGateDecision {
  const ToolGateDecision._({
    required this.allowed,
    this.code,
    this.message,
    this.failure,
  });

  const ToolGateDecision.allow() : this._(allowed: true);

  final bool allowed;
  final String? code;
  final String? message;
  final Map<String, dynamic>? failure;

  static ToolGateDecision deny(String code, String message) =>
      ToolGateDecision._(
        allowed: false,
        code: code,
        message: message,
        failure: <String, dynamic>{
          'ok': false,
          'error_code': code,
          'error': message,
        },
      );
}

/// Whitelists tools, validates arguments before FFI and stops loops.
class ToolGatekeeper {
  ToolGatekeeper({this.maxToolCalls = 3, Set<String>? whitelist})
    : whitelist = whitelist ?? const {'calc_eval', 'core_solve'};

  static const maxToolCallsLimit = 3;
  static const allowedWorkbenches = {
    'ode',
    'calculus',
    'linalg',
    'geometry',
    'discrete',
    'stats',
  };

  final int maxToolCalls;
  final Set<String> whitelist;

  int _calls = 0;
  final Set<String> _seen = {};

  int get calls => _calls;

  void beginTurn() {
    _calls = 0;
    _seen.clear();
  }

  /// Checks and, when allowed, records the call against this turn's budget.
  ToolGateDecision authorize(String tool, Map<String, dynamic> args) {
    if (!whitelist.contains(tool)) {
      return ToolGateDecision.deny(
        I18nKeys.assistant_err_unknown_tool,
        'tool "$tool" is not available',
      );
    }
    if (_calls >= maxToolCalls) {
      return ToolGateDecision.deny(
        I18nKeys.assistant_err_max_steps_exceeded,
        'tool-call budget of $maxToolCalls reached',
      );
    }
    final signature = _signature(tool, args);
    if (_seen.contains(signature)) {
      return ToolGateDecision.deny(
        I18nKeys.assistant_err_tool_loop,
        'identical $tool call repeated; stopping the loop',
      );
    }
    final validation = _validate(tool, args);
    if (validation != null) return validation;

    _calls += 1;
    _seen.add(signature);
    return const ToolGateDecision.allow();
  }

  ToolGateDecision? _validate(String tool, Map<String, dynamic> args) {
    if (tool == 'calc_eval') {
      final expr = '${args['expr'] ?? args['expression'] ?? ''}'.trim();
      if (expr.isEmpty) {
        return ToolGateDecision.deny(
          I18nKeys.assistant_err_invalid_tool_args,
          'calc_eval requires a non-empty expr',
        );
      }
      if (!looksLikeMathExpression(expr)) {
        return ToolGateDecision.deny(
          I18nKeys.assistant_err_invalid_tool_args,
          'calc_eval expr does not look like a math expression',
        );
      }
      return null;
    }
    if (tool == 'core_solve') {
      final workbench = '${args['workbench'] ?? ''}'.trim();
      if (!allowedWorkbenches.contains(workbench)) {
        return ToolGateDecision.deny(
          I18nKeys.assistant_err_invalid_tool_args,
          'core_solve requires a known workbench',
        );
      }
      final payload = args['payload'];
      if (payload is! Map || payload.isEmpty) {
        return ToolGateDecision.deny(
          I18nKeys.assistant_err_invalid_tool_args,
          'core_solve requires a non-empty payload object',
        );
      }
      return null;
    }
    return null;
  }

  /// Rejects plain greetings/prose before they can reach the native
  /// calculator.  Symbolic expressions, numbers and short variable names pass.
  static bool looksLikeMathExpression(String expr) {
    final text = expr.trim();
    if (text.isEmpty) return false;
    if (RegExp(r'^[A-Za-z]$').hasMatch(text)) return true;
    if (RegExp(r'[0-9]').hasMatch(text)) return true;
    if (RegExp(r'[+\-*/^=<>!%(),\[\]{}]').hasMatch(text)) return true;
    if (RegExp(
      r'\b(?:sin|cos|tan|cot|sec|csc|asin|acos|atan|sinh|cosh|tanh|log|ln|'
      r'exp|sqrt|abs|floor|ceil|pi|inf|oo|det|diff|factor|expand)\b',
      caseSensitive: false,
    ).hasMatch(text)) {
      return true;
    }
    // A short symbolic identifier such as x, y, alpha, omega.
    return RegExp(r'^[A-Za-z]{1,3}[0-9_]*$').hasMatch(text);
  }

  static String _signature(String tool, Map<String, dynamic> args) {
    try {
      final normalized = _canonical(args);
      return '$tool:${jsonEncode(normalized)}';
    } catch (_) {
      return '$tool:${args.toString()}';
    }
  }

  static Object? _canonical(Object? value) {
    if (value is Map) {
      final keys = value.keys.map((key) => '$key').toList()..sort();
      return <String, Object?>{
        for (final key in keys) key: _canonical(value[key]),
      };
    }
    if (value is List) return value.map(_canonical).toList();
    return value;
  }
}
