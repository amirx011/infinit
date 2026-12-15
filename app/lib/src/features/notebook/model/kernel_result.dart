// The notebook's own result type.
//
// The guided workbenches speak `SolveResult`; the notebook speaks the kernel
// contract directly.  Projecting onto `SolveResult` used to drop
// `solution_set`, `next_actions`, `action`, `kind` and `steps[].rule_id`, so a
// set answer and a list of roots looked the same.  This type keeps every field
// the kernel emits and fails loudly on a malformed envelope.
import 'dart:convert';

import '../../../shared/models/models.dart';

class KernelProtocolException implements Exception {
  const KernelProtocolException(this.message);

  final String message;

  @override
  String toString() => 'KernelProtocolException: $message';
}

/// One proof step exactly as the kernel numbered it.
class KernelStep {
  const KernelStep({
    required this.title,
    required this.latex,
    required this.note,
    required this.rule,
    this.titleKey = '',
    this.noteKey = '',
    this.params = const {},
    this.noteMath = '',
  });

  final String title;
  final String latex;
  final String note;

  /// The kernel's stable rule id.  The reader sees [title]; tests and
  /// diagnostics read [rule].
  final String rule;

  /// Catalogue keys for a localized step title and note.  Empty for the
  /// legacy/raw steps whose text is already final.
  final String titleKey;
  final String noteKey;

  /// Plain numeric parameters substituted into [titleKey] and [noteKey].
  final Map<String, Object?> params;

  /// Optional LaTeX formula for the note, separate from the prose.
  final String noteMath;

  factory KernelStep.fromJson(Map<String, dynamic> json) {
    final rawParams = json['params'];
    return KernelStep(
      title: (json['title'] ?? '').toString(),
      latex: (json['latex'] ?? '').toString(),
      note: (json['note'] ?? '').toString(),
      rule: (json['rule_id'] ?? json['rule'] ?? '').toString(),
      titleKey: (json['title_key'] ?? '').toString(),
      noteKey: (json['note_key'] ?? '').toString(),
      params: rawParams is Map
          ? {
              for (final entry in rawParams.entries)
                entry.key.toString(): entry.value,
            }
          : const {},
      noteMath: (json['note_math'] ?? '').toString(),
    );
  }

  Map<String, dynamic> toJson() => {
    'title': title,
    'latex': latex,
    'note': note,
    'rule_id': rule,
    if (titleKey.isNotEmpty) 'title_key': titleKey,
    if (noteKey.isNotEmpty) 'note_key': noteKey,
    if (params.isNotEmpty) 'params': params,
    if (noteMath.isNotEmpty) 'note_math': noteMath,
  };
}

/// The full response of `calc_kernel_eval_json`.
class KernelResult {
  const KernelResult({
    required this.ok,
    required this.engine,
    required this.action,
    required this.kind,
    required this.variable,
    required this.closedForm,
    required this.numericOnly,
    required this.resultExpr,
    required this.resultLatex,
    required this.resultIr,
    required this.finiteSolutions,
    required this.finiteSolutionsLatex,
    required this.solutionSet,
    required this.diagnosticCode,
    required this.error,
    required this.nextActions,
    required this.steps,
    this.typeId = '',
  });

  final bool ok;
  final String engine;
  final String action;
  final String kind;

  /// The ODE/matrix engine's classification, when the response came from that
  /// entry point.  Empty for a direct kernel response.
  final String typeId;
  final String variable;
  final bool closedForm;
  final bool numericOnly;
  final String resultExpr;
  final String resultLatex;
  final Object? resultIr;
  final List<String> finiteSolutions;
  final List<String> finiteSolutionsLatex;
  final String solutionSet;
  final String diagnosticCode;
  final String error;
  final List<String> nextActions;
  final List<KernelStep> steps;

  factory KernelResult.fromJson(Map<String, dynamic> json) {
    List<String> strings(Object? value) {
      if (value is! List) return const [];
      return [
        for (final item in value)
          if (item != null) item.toString(),
      ];
    }

    final steps = <KernelStep>[];
    final rawSteps = json['steps'];
    if (rawSteps is List) {
      for (final item in rawSteps) {
        if (item is Map) {
          steps.add(
            KernelStep.fromJson({
              for (final entry in item.entries)
                entry.key.toString(): entry.value,
            }),
          );
        }
      }
    }

    return KernelResult(
      ok: json['ok'] == true,
      engine: (json['engine'] ?? '').toString(),
      action: (json['action'] ?? '').toString(),
      kind: (json['kind'] ?? '').toString(),
      typeId: (json['type_id'] ?? '').toString(),
      variable: (json['variable'] ?? 'x').toString(),
      closedForm: json['closed_form'] != false,
      numericOnly: json['numeric_only'] == true,
      resultExpr: (json['result_expr'] ?? '').toString(),
      resultLatex: (json['result_latex'] ?? '').toString(),
      resultIr: json['result_ir'],
      finiteSolutions: strings(json['finite_solutions']),
      finiteSolutionsLatex: strings(json['finite_solutions_latex']),
      solutionSet: (json['solution_set'] ?? '').toString(),
      diagnosticCode: (json['diagnostic_code'] ?? '').toString(),
      error: (json['error'] ?? '').toString(),
      nextActions: strings(json['next_actions']),
      steps: steps,
    );
  }

  /// Parses a raw kernel string.  A response that is not a JSON object is a
  /// protocol failure, not an empty answer.
  factory KernelResult.parse(String raw) {
    final dynamic decoded;
    try {
      decoded = jsonDecode(raw);
    } on FormatException catch (error) {
      throw KernelProtocolException('invalid kernel JSON: ${error.message}');
    }
    if (decoded is! Map<String, dynamic>) {
      throw const KernelProtocolException('kernel response is not an object');
    }
    return KernelResult.fromJson(decoded);
  }

  /// The answer line: the finite solution set when the kernel reported one,
  /// otherwise the result expression.
  ExView? get answerMath {
    if (finiteSolutions.isNotEmpty) {
      final latex = <String>[];
      for (var i = 0; i < finiteSolutions.length; i++) {
        final value =
            i < finiteSolutionsLatex.length &&
                finiteSolutionsLatex[i].isNotEmpty
            ? finiteSolutionsLatex[i]
            : finiteSolutions[i];
        latex.add(value);
      }
      return ExView(
        plain: finiteSolutions.join(', '),
        pretty: finiteSolutions.join(', '),
        latex: latex.join(r',\quad '),
      );
    }
    if (resultExpr.isEmpty && resultLatex.isEmpty) return null;
    return ExView(
      plain: resultExpr,
      pretty: resultExpr,
      latex: resultLatex.isEmpty ? resultExpr : resultLatex,
    );
  }

  ExView? get solutionSetMath {
    if (solutionSet.isEmpty) return null;
    return ExView(plain: solutionSet, pretty: solutionSet, latex: solutionSet);
  }

  /// A list-of-lists IR is a matrix and can be shown as a table instead of a
  /// literal such as `[[1, 3], [2, 4]]`.  Null for every other shape.
  List<List<String>>? get matrixRows {
    final ir = resultIr;
    if (ir is! Map) return null;
    if (ir['kind'] != 'list') return null;
    final rows = ir['args'];
    if (rows is! List || rows.isEmpty) return null;
    final out = <List<String>>[];
    for (final row in rows) {
      if (row is! Map || row['kind'] != 'list' || row['args'] is! List) {
        return null;
      }
      out.add([for (final cell in row['args'] as List) _irText(cell)]);
    }
    if (out.length == 1 && out.first.length == 1) return null;
    return out;
  }

  static String _irText(Object? value) {
    if (value is Map) {
      final kind = value['kind'];
      if (kind == 'number') return (value['value'] ?? '').toString();
      if (kind == 'symbol') return (value['name'] ?? '').toString();
      if (kind == 'list') {
        final args = value['args'];
        if (args is List) {
          return '[${[for (final item in args) _irText(item)].join(', ')}]';
        }
      }
      final text = value['value'] ?? value['name'];
      if (text != null) return text.toString();
    }
    return value?.toString() ?? '';
  }

  /// Plain text a follow-up action can consume.
  String get actionExpression {
    if (resultExpr.isNotEmpty) return resultExpr;
    if (finiteSolutions.length == 1) return finiteSolutions.single;
    return '';
  }

  Map<String, dynamic> toJson() => {
    'ok': ok,
    'engine': engine,
    'action': action,
    'kind': kind,
    if (typeId.isNotEmpty) 'type_id': typeId,
    'variable': variable,
    'closed_form': closedForm,
    'numeric_only': numericOnly,
    'result_expr': resultExpr,
    'result_latex': resultLatex,
    'result_ir': resultIr,
    'finite_solutions': finiteSolutions,
    'finite_solutions_latex': finiteSolutionsLatex,
    'solution_set': solutionSet,
    'diagnostic_code': diagnosticCode,
    'error': error,
    'next_actions': nextActions,
    'steps': [for (final step in steps) step.toJson()],
  };
}
