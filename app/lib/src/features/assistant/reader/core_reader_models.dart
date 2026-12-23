import '../contracts/contract_version.dart';

/// Broad shape of a mathematical answer.  Solution sets, intervals and
/// parametric/piecewise answers are deliberately distinct from plain
/// expressions so structural comparison never misreads them as ASTs.
enum CoreResultKind {
  expression('expression'),
  solutionSet('solution_set'),
  intervalSet('interval_set'),
  parametric('parametric'),
  piecewise('piecewise'),
  numerical('numerical'),
  emptySet('empty_set'),
  error('error');

  const CoreResultKind(this.wireName);

  final String wireName;
}

class CoreNumericalForm {
  const CoreNumericalForm({
    this.hasNumeric = false,
    this.value,
    this.values = const [],
    this.numericOnly = false,
  });

  final bool hasNumeric;
  final num? value;
  final List<num> values;
  final bool numericOnly;

  factory CoreNumericalForm.fromJson(Object? raw) {
    if (raw is! Map) return const CoreNumericalForm();
    final map = Map<String, dynamic>.from(raw);
    final value = _asNum(map['value']);
    return CoreNumericalForm(
      hasNumeric: map['has_numeric'] == true || value != null,
      value: value,
      values: [
        if (map['values'] is List)
          for (final item in map['values'] as List)
            if (_asNum(item) case final num n) n,
      ],
      numericOnly: map['numeric_only'] == true,
    );
  }

  Map<String, dynamic> toJson() => {
    'has_numeric': hasNumeric,
    'value': value,
    'values': values,
    'numeric_only': numericOnly,
  };

  static num? _asNum(Object? value) {
    if (value is num) {
      if (value is double && (value.isNaN || value.isInfinite)) return null;
      return value;
    }
    if (value is String) return num.tryParse(value);
    return null;
  }
}

class CoreSolutionSet {
  const CoreSolutionSet({this.plain = const [], this.latex = const []});

  final List<String> plain;
  final List<String> latex;

  bool get isEmpty => plain.isEmpty;
  int get length => plain.length;

  String get canonical => plain.isEmpty ? '{}' : '{${plain.join(', ')}}';
}

class CoreParametricForm {
  const CoreParametricForm({
    this.parameter = 'p',
    this.x = '',
    this.y = '',
    this.singular = false,
  });

  final String parameter;
  final String x;
  final String y;
  final bool singular;

  bool get isPresent => x.isNotEmpty || y.isNotEmpty;

  String get canonical => [
    if (x.isNotEmpty) 'x($parameter) = $x',
    if (y.isNotEmpty) 'y($parameter) = $y',
  ].join(', ');

  Map<String, dynamic> toJson() => {
    'parameter': parameter,
    'x': x,
    'y': y,
    'singular': singular,
  };
}

class CoreDomainInfo {
  const CoreDomainInfo({
    this.assumptions = const [],
    this.warnings = const [],
    this.restrictions = const [],
  });

  final List<String> assumptions;
  final List<String> warnings;
  final List<String> restrictions;

  bool get isEmpty =>
      assumptions.isEmpty && warnings.isEmpty && restrictions.isEmpty;
}

class CoreDiagnostic {
  const CoreDiagnostic({this.code = '', this.message = ''});

  final String code;
  final String message;

  factory CoreDiagnostic.fromJson(Object? raw) {
    if (raw is String) return CoreDiagnostic(message: raw);
    if (raw is! Map) return const CoreDiagnostic();
    final code = readJsonString(raw['code']);
    final message = readJsonString(raw['message']);
    if (code.isEmpty && message.isEmpty) {
      return CoreDiagnostic(message: readJsonString(raw['detail']));
    }
    return CoreDiagnostic(code: code, message: message);
  }

  String get text =>
      [if (code.isNotEmpty) code, if (message.isNotEmpty) message].join(': ');

  Map<String, dynamic> toJson() => {'code': code, 'message': message};
}

class CoreReadStep {
  const CoreReadStep({
    this.title = '',
    this.note = '',
    this.plain = '',
    this.latex = '',
    this.rule = '',
  });

  final String title;
  final String note;
  final String plain;
  final String latex;
  final String rule;

  factory CoreReadStep.fromJson(Map<String, dynamic> json) {
    final math = json['math'] is Map
        ? Map<String, dynamic>.from(json['math'] as Map)
        : const <String, dynamic>{};
    String firstString(List<Object?> values) {
      for (final value in values) {
        if (value is String && value.trim().isNotEmpty) return value;
      }
      return '';
    }

    return CoreReadStep(
      title: firstString([
        json['title'],
        json['title_key'],
        json['rule'],
        json['rule_id'],
      ]),
      note: firstString([json['note'], json['note_key']]),
      plain: firstString([math['plain'], json['plain']]),
      latex: firstString([math['latex'], json['latex']]),
      rule: firstString([json['rule'], json['rule_id']]),
    );
  }

  String get summary {
    if (title.isNotEmpty && plain.isNotEmpty) return '$title: $plain';
    if (title.isNotEmpty) return title;
    if (plain.isNotEmpty) return plain;
    return latex;
  }
}

/// Raw trace plus normalized answer forms produced by the C++ core bridge.
class CoreReadResult {
  const CoreReadResult({
    this.version = kAssistantContractVersion,
    required this.envelope,
    required this.rawResult,
    required this.backend,
    required this.status,
    required this.ok,
    required this.verified,
    required this.input,
    required this.parsedExpression,
    required this.rawText,
    required this.canonical,
    required this.simplified,
    required this.equivalentForms,
    required this.numerical,
    required this.kind,
    required this.solutionSet,
    required this.parametric,
    required this.piecewiseBranches,
    required this.domain,
    required this.diagnostics,
    required this.category,
    required this.typeId,
    required this.method,
    required this.steps,
    required this.ast,
    required this.astTruncated,
    required this.errorCode,
    required this.error,
  });

  final int version;
  final Map<String, dynamic> envelope;
  final Map<String, dynamic> rawResult;
  final String backend;
  final String status;
  final bool ok;
  final bool verified;
  final String input;
  final String parsedExpression;
  final String rawText;
  final String canonical;
  final String simplified;
  final List<String> equivalentForms;
  final CoreNumericalForm numerical;
  final CoreResultKind kind;
  final CoreSolutionSet solutionSet;
  final CoreParametricForm parametric;
  final List<String> piecewiseBranches;
  final CoreDomainInfo domain;
  final List<CoreDiagnostic> diagnostics;
  final String category;
  final String typeId;
  final String method;
  final List<CoreReadStep> steps;
  final Map<String, dynamic>? ast;
  final bool astTruncated;
  final String errorCode;
  final String error;

  bool get isError => !ok;
  bool get isExpressionLike => kind == CoreResultKind.expression;

  String get primaryText => canonical.isNotEmpty ? canonical : rawText;
}
