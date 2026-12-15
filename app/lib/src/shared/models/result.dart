// Result, step and check types mirroring the native JSON contract.
import 'dart:convert';

import 'values.dart';

/// Rewrites the engine's `exp(u)` spelling as the printable `e^u`.
///
/// The parser keeps `exp(...)` as valid input, but a result should read like
/// mathematics, not like a function call.  Nested calls are handled, and a
/// compound exponent is parenthesised so `e^2x` can never be misread.
String withoutExp(String text) {
  final out = StringBuffer();
  var i = 0;
  while (i < text.length) {
    final start = text.indexOf('exp(', i);
    if (start < 0) {
      out.write(text.substring(i));
      break;
    }
    final before = start == 0 ? '' : text[start - 1];
    if (RegExp('[A-Za-z0-9_]').hasMatch(before)) {
      out.write(text.substring(i, start + 4));
      i = start + 4;
      continue;
    }
    var depth = 0;
    var end = start + 3;
    var closed = false;
    while (end < text.length) {
      final ch = text[end];
      if (ch == '(') {
        depth++;
      } else if (ch == ')') {
        depth--;
        if (depth == 0) {
          closed = true;
          break;
        }
      }
      end++;
    }
    if (!closed) {
      out.write(text.substring(i));
      break;
    }
    out.write(text.substring(i, start));
    final inner = withoutExp(text.substring(start + 4, end));
    final atom = RegExp(r'^(?:[A-Za-z_][A-Za-z0-9_]*|\d+(?:\.\d+)?)$');
    final rewritten = atom.hasMatch(inner) ? 'e^$inner' : 'e^($inner)';
    // `exp(x)^2` means (e^x)^2.  Without parentheses the right-associative
    // `^` would turn it into e^(x^2), which is a different function.
    var next = end + 1;
    while (next < text.length && text[next] == ' ') {
      next++;
    }
    final raised = next < text.length && text[next] == '^';
    out.write(raised ? '($rewritten)' : rewritten);
    i = end + 1;
  }
  return out.toString();
}

class ExView {
  const ExView({
    required this.plain,
    required this.pretty,
    required this.latex,
  });

  final String plain;
  final String pretty;
  final String latex;

  static ExView? fromJson(dynamic value) {
    // The engine sends `note_math`/`detail_math` as a bare LaTeX string while
    // expressions arrive as {plain, pretty, latex} maps.  A string is already
    // LaTeX, so it can be rendered as-is instead of being dropped.
    if (value is String) {
      if (value.isEmpty) return null;
      return ExView(plain: value, pretty: value, latex: value);
    }
    if (value is! Map) return null;
    final plain = withoutExp((value['plain'] ?? '').toString());
    final pretty = withoutExp((value['pretty'] ?? '').toString());
    final latex = (value['latex'] ?? '').toString();
    // An all-empty map is the same as no math at all; callers rely on null to
    // hide a block instead of rendering a blank one.
    if (plain.isEmpty && pretty.isEmpty && latex.isEmpty) return null;
    return ExView(
      // `plain` is fed back into plots and solver calls.  `withoutExp` keeps
      // the rewrite unambiguous by parenthesising a rewritten term that is
      // raised to a power, so (e^x)^2 cannot collapse into e^(x^2).
      plain: plain,
      pretty: pretty,
      latex: latex,
    );
  }
}

class StepView {
  const StepView({
    required this.title,
    required this.note,
    this.math,
    this.titleKey = '',
    this.noteKey = '',
    this.params = const {},
    this.noteMath,
    this.noteLines = const [],
  });

  final String title;
  final String note;
  final ExView? math;

  /// Catalogue key for the step title; empty for unmigrated sections.
  final String titleKey;

  /// Catalogue key for the note sentence; empty when the note is math or raw.
  final String noteKey;

  /// Plain numeric params for the two keys above.
  final Map<String, Object?> params;

  /// Formula for the note, rendered as its own left-to-right widget.
  final ExView? noteMath;

  /// Per-line form of a mixed note: prose lines stay text, formula lines get
  /// their own [ExView].  Empty when the whole note is prose or one formula.
  final List<NoteLineView> noteLines;

  static StepView fromJson(Map value) => StepView(
    title: (value['title'] ?? '').toString(),
    note: (value['note'] ?? '').toString(),
    math: ExView.fromJson(value['math']),
    titleKey: (value['title_key'] ?? '').toString(),
    noteKey: (value['note_key'] ?? '').toString(),
    params: value['params'] is Map
        ? {
            for (final entry in (value['params'] as Map).entries)
              entry.key.toString(): entry.value,
          }
        : const {},
    noteMath: ExView.fromJson(value['note_math']),
    noteLines: value['note_lines'] is List
        ? [
            for (final line in value['note_lines'] as List)
              if (line is Map) NoteLineView.fromJson(line),
          ]
        : const [],
  );
}

/// One line of a step note.  [math] is non-null when the line is a formula.
class NoteLineView {
  const NoteLineView({required this.text, this.math});

  final String text;
  final ExView? math;

  static NoteLineView fromJson(Map value) => NoteLineView(
    text: (value['text'] ?? '').toString(),
    math: ExView.fromJson(value['latex']),
  );
}

class CheckView {
  const CheckView({
    required this.name,
    required this.ok,
    required this.detail,
    this.nameKey = '',
    this.detailKey = '',
    this.params = const {},
    this.detailMath,
  });

  final String name;
  final bool ok;
  final String detail;

  /// Catalogue key for the check name; empty for unmigrated sections.
  final String nameKey;

  /// Catalogue key for the detail sentence; empty when the detail is math.
  final String detailKey;

  /// Plain numeric params for the two keys above.
  final Map<String, Object?> params;

  /// Formula rendered as its own left-to-right widget next to the sentences.
  final ExView? detailMath;

  static CheckView fromJson(Map value) {
    final math = value['detail_math'];
    return CheckView(
      name: (value['name'] ?? '').toString(),
      ok: value['ok'] == true,
      detail: (value['detail'] ?? '').toString(),
      nameKey: (value['name_key'] ?? '').toString(),
      detailKey: (value['detail_key'] ?? '').toString(),
      params: value['params'] is Map
          ? {
              for (final entry in (value['params'] as Map).entries)
                entry.key.toString(): entry.value,
            }
          : const {},
      detailMath: ExView.fromJson(math),
    );
  }
}

/// A point reported by the behaviour or optimisation analysis.
class PointView {
  const PointView({this.x, this.value, required this.kind});

  final ExView? x;
  final ExView? value;

  /// maximum / minimum / inflection / stationary / endpoint / undecided
  final String kind;

  static PointView? fromJson(dynamic v) {
    if (v is! Map) return null;
    return PointView(
      x: ExView.fromJson(v['x']),
      value: ExView.fromJson(v['value']),
      kind: (v['kind'] ?? '').toString(),
    );
  }
}

/// One monotonicity interval of f, with the sign of f' on it.
class MonotonePieceView {
  const MonotonePieceView({
    required this.lo,
    required this.hi,
    required this.sign,
    required this.trend,
  });

  final double lo;
  final double hi;
  final int sign;
  final String trend;

  static MonotonePieceView? fromJson(dynamic v) {
    if (v is! Map) return null;
    return MonotonePieceView(
      lo: (v['lo'] as num?)?.toDouble() ?? 0,
      hi: (v['hi'] as num?)?.toDouble() ?? 0,
      sign: (v['sign'] as num?)?.toInt() ?? 0,
      trend: (v['trend'] ?? '').toString(),
    );
  }
}

/// One partial derivative (first or second order) with its display label.
class PartialView {
  const PartialView({required this.label, this.value});

  final String label;
  final ExView? value;

  static PartialView? fromJson(dynamic v) {
    if (v is! Map) return null;
    return PartialView(
      label: (v['label'] ?? '').toString(),
      value: ExView.fromJson(v['value']),
    );
  }
}

class SolveResult {
  const SolveResult({
    required this.ok,
    required this.mode,
    required this.typeId,
    required this.typeFa,
    required this.typeEn,
    this.alsoForms = const [],
    required this.error,
    required this.engine,
    required this.method,
    required this.variable,
    required this.order,
    required this.closedForm,
    required this.timeMs,
    required this.normalized,
    required this.solution,
    this.roots = const [],
    required this.isExplicit,
    required this.explicitY,
    required this.paramX,
    required this.paramY,
    required this.paramName,
    required this.singular,
    required this.wronskian,
    required this.independent,
    required this.envelope,
    required this.orthogonal,
    required this.orthogonalExplicit,
    required this.orthogonalSlope,
    required this.trajectory,
    required this.trajectoryExplicit,
    required this.trajectorySlope,
    required this.trajectoryAngle,
    required this.trajectoryMode,
    required this.familyBranches,
    required this.functions,
    this.functionsLatex = const [],
    required this.family,
    required this.steps,
    required this.checks,
    required this.warnings,
    required this.assumptions,
    required this.dimension,
    required this.definite,
    required this.implicit,
    required this.improper,
    required this.divergent,
    required this.singularities,
    required this.verified,
    required this.hasNumeric,
    required this.numericValue,
    required this.vars,
    required this.lower,
    required this.upper,
    required this.point,
    this.pointLatex = '',
    required this.side,
    required this.limitExists,
    required this.limitInfinite,
    required this.limitSign,
    required this.leftExists,
    required this.rightExists,
    required this.leftInfinite,
    required this.rightInfinite,
    required this.leftSign,
    required this.rightSign,
    required this.leftValue,
    required this.rightValue,
    required this.valueDefined,
    required this.valueAt,
    required this.continuous,
    required this.discontinuity,
    required this.laws,
    this.derivative,
    this.secondDerivative,
    this.value,
    this.slope,
    this.tangent,
    this.normal,
    this.tangentSlope,
    this.normalSlope,
    this.valueA,
    this.valueB,
    this.maximum,
    this.minimum,
    this.maximumAt,
    this.minimumAt,
    this.functionF,
    this.functionG,
    this.critical = const [],
    this.candidates = const [],
    this.inflections = const [],
    this.pieces = const [],
    this.points = const [],
    this.pointValues = const [],
    this.functionValueA,
    this.functionValueB,
    this.hypothesesContinuous = false,
    this.hypothesesDifferentiable = false,
    this.rolleApplies = false,
    this.asymptotes = const [],
    this.xIntercepts = const [],
    this.yIntercept,
    this.hasYIntercept = false,
    this.sketch = const [],
    this.polynomial,
    this.remainder,
    this.coefficients = const [],
    this.integrand,
    this.application = '',
    this.partials = const [],
    this.gradient = const [],
    this.laplacian,
    this.directional,
    this.functionValue,
    this.pointLabel = '',
    this.seriesVerdict = '',
    this.seriesTest = '',
    this.converges = false,
    this.seriesSum,
    this.partialSum = 0,
    this.partialSums = const [],
    this.numericOnly = false,
    this.numericRhs = '',
    this.numericRhsLatex = '',
    this.numericNote = '',
    this.numericNoteParams = const {},
    this.errorCode = '',
    this.errorDetail = '',
    this.errorPoint,
    this.hasErrorPoint = false,
    this.errorParams = const {},
    this.interpretedAs = '',
    this.interpretedAsLatex = '',
    this.latex = '',
  });

  final bool ok;
  final String mode;
  final String typeId;
  final String typeFa;
  final String typeEn;

  /// Every first-order family the equation belongs to, primary included.
  final List<String> alsoForms;
  final String error;

  /// Stable engine error code (`bad_characters`, `singular`,
  /// `not_integrable`, `unknown_function`) used to pick a user-facing message.
  final String errorCode;

  /// Technical context for logs only. Never shown to the student.
  final String errorDetail;

  /// Point where a singular domain error was detected, when known.
  final double? errorPoint;
  final bool hasErrorPoint;

  /// Plain values for the `error.<code>` sentence.
  final Map<String, Object?> errorParams;

  /// Canonical form of the input when the parser had to reinterpret it.
  final String interpretedAs;
  final String interpretedAsLatex;

  /// Display LaTeX of the raw input, filled by `mode: "format"` only. Unlike
  /// `normalized.latex`, it is the confirmed text itself and never a
  /// simplified or canonicalised value.
  final String latex;

  final String engine;
  final String method;
  final String variable;
  final int order;
  final bool closedForm;
  final int timeMs;
  final ExView? normalized;
  final ExView? solution;
  final List<ExView> roots;
  final bool isExplicit;
  final ExView? explicitY;
  final ExView? paramX;
  final ExView? paramY;
  final String paramName;
  final List<ExView> singular;
  final ExView? wronskian;
  final bool independent;
  final List<ExView> envelope;
  final ExView? orthogonal;
  final bool orthogonalExplicit;

  /// Right side of y' = f(x, y) for the orthogonal family after c is removed.
  final ExView? orthogonalSlope;

  /// Oblique/orthogonal trajectory family.  The dedicated oblique mode fills
  /// these fields; the orthogonal mode keeps the legacy [orthogonal] fields.
  final ExView? trajectory;
  final bool trajectoryExplicit;
  final ExView? trajectorySlope;

  /// Requested crossing angle in degrees (90 for orthogonal trajectories).
  final double trajectoryAngle;
  final String trajectoryMode;

  /// Explicit y(x, c) branches of the original family, used to overlay it on
  /// the trajectory direction field.
  final List<ExView> familyBranches;
  final List<String> functions;

  /// LaTeX for the entries of [functions] that are formulas.  An empty string
  /// at position `i` means the entry is prose or a fixed-width table.
  final List<String> functionsLatex;
  final String family;
  final List<StepView> steps;
  final List<CheckView> checks;
  final List<String> warnings;
  final List<String> assumptions;

  /// 1, 2 or 3 for single / double / triple integrals.
  final int dimension;
  final bool definite;
  final bool implicit;
  final bool improper;
  final bool divergent;
  final List<String> singularities;
  final bool verified;
  final bool hasNumeric;
  final double numericValue;
  final List<String> vars;
  final List<String> lower;
  final List<String> upper;

  /// Limit / continuity payload.
  final String point;
  final String pointLatex;
  final String side;
  final bool limitExists;
  final bool limitInfinite;
  final int limitSign;
  final bool leftExists;
  final bool rightExists;
  final bool leftInfinite;
  final bool rightInfinite;
  final int leftSign;
  final int rightSign;
  final ExView? leftValue;
  final ExView? rightValue;
  final bool valueDefined;
  final ExView? valueAt;
  final bool continuous;
  final String discontinuity;
  final List<String> laws;

  /// Applications of the derivative. The behaviour, tangent, optimisation,
  /// related-rates and mean-value modes fill these in.
  final ExView? derivative;
  final ExView? secondDerivative;
  final ExView? value;
  final ExView? slope;
  final ExView? tangent;
  final ExView? normal;
  final ExView? tangentSlope;
  final ExView? normalSlope;
  final ExView? valueA;
  final ExView? valueB;
  final ExView? maximum;
  final ExView? minimum;
  final ExView? maximumAt;
  final ExView? minimumAt;
  final ExView? functionF;
  final ExView? functionG;
  final List<PointView> critical;
  final List<PointView> candidates;
  final List<PointView> inflections;
  final List<MonotonePieceView> pieces;
  final List<ExView> points;

  /// f(c) for each entry of [points], in the same order.
  final List<ExView> pointValues;

  /// Cauchy: the values g(a) and g(b).
  final ExView? functionValueA;
  final ExView? functionValueB;
  final bool hypothesesContinuous;
  final bool hypothesesDifferentiable;
  final bool rolleApplies;

  /// Asymptotes and curve-sketch summary (behaviour mode).
  final List<String> asymptotes;
  final List<ExView> xIntercepts;
  final ExView? yIntercept;
  final bool hasYIntercept;
  final List<String> sketch;

  /// Taylor / Maclaurin payload.
  final ExView? polynomial;
  final ExView? remainder;
  final List<ExView> coefficients;

  /// Definite-integral applications: the integrand and the application id.
  final ExView? integrand;
  final String application;

  /// Partial derivatives and gradient.
  final List<PartialView> partials;
  final List<ExView> gradient;
  final ExView? laplacian;
  final ExView? directional;
  final ExView? functionValue;
  final String pointLabel;

  /// Series convergence.
  final String seriesVerdict;
  final String seriesTest;
  final bool converges;
  final ExView? seriesSum;
  final double partialSum;

  /// S_1 ... S_400 for the partial-sum graph.
  final List<double> partialSums;

  /// True when the engine could not find a closed form and returned RK4
  /// trajectories instead. The UI must label the answer as approximate.
  final bool numericOnly;
  final String numericRhs;
  final String numericRhsLatex;
  final String numericNote;
  final Map<String, Object?> numericNoteParams;

  static List<ExView> _exList(dynamic value) {
    if (value is! List) return const [];
    return value
        .map(ExView.fromJson)
        .whereType<ExView>()
        .toList(growable: false);
  }

  static List<String> _strList(dynamic value) {
    if (value is! List) return const [];
    return value.map((e) => e.toString()).toList(growable: false);
  }

  factory SolveResult.fromJson(Map<String, dynamic> j) => SolveResult(
    ok: j['ok'] == true,
    mode: (j['mode'] ?? '').toString(),
    typeId: (j['type_id'] ?? '').toString(),
    typeFa: (j['type_fa'] ?? '').toString(),
    typeEn: (j['type_en'] ?? '').toString(),
    alsoForms: _strList(j['also_forms']),
    error: (j['error'] ?? '').toString(),
    errorCode: (j['error_code'] ?? '').toString(),
    errorDetail: (j['error_detail'] ?? '').toString(),
    errorPoint: (j['error_point'] as num?)?.toDouble(),
    errorParams: (j['error_params'] is Map)
        ? (j['error_params'] as Map).cast<String, Object?>()
        : const {},
    hasErrorPoint: j['error_point'] != null,
    interpretedAs: (j['interpreted_as'] ?? '').toString(),
    interpretedAsLatex: (j['interpreted_as_latex'] ?? '').toString(),
    latex: (j['latex'] ?? '').toString(),
    engine: (j['engine'] ?? 'native').toString(),
    method: (j['method'] ?? '').toString(),
    variable: (j['variable'] ?? 'x').toString(),
    order: (j['order'] as num?)?.toInt() ?? 0,
    closedForm: j['closed_form'] != false,
    timeMs: (j['time_ms'] as num?)?.toInt() ?? 0,
    normalized: ExView.fromJson(j['normalized']),
    solution: ExView.fromJson(j['solution']),
    roots: _exList(j['roots']),
    isExplicit: j['is_explicit'] == true,
    explicitY: ExView.fromJson(j['explicit_y']),
    paramX: ExView.fromJson(j['param_x']),
    paramY: ExView.fromJson(j['param_y']),
    paramName: (j['param_name'] ?? 'p').toString(),
    singular: _exList(j['singular']),
    wronskian: ExView.fromJson(j['wronskian']),
    independent: j['independent'] == true,
    envelope: _exList(j['envelope']),
    orthogonal: ExView.fromJson(j['orthogonal']),
    orthogonalExplicit: j['orthogonal_explicit'] == true,
    orthogonalSlope: ExView.fromJson(j['orthogonal_slope']),
    trajectory: ExView.fromJson(j['trajectory']),
    trajectoryExplicit: j['trajectory_explicit'] == true,
    trajectorySlope: ExView.fromJson(j['trajectory_slope']),
    trajectoryAngle: (j['trajectory_angle'] as num?)?.toDouble() ?? 90,
    trajectoryMode: (j['trajectory_mode'] ?? '').toString(),
    familyBranches: _exList(j['family_branches']),
    functions: _strList(j['functions']),
    functionsLatex: _strList(j['functions_latex']),
    family: (j['family'] ?? '').toString(),
    steps: (j['steps'] is List)
        ? (j['steps'] as List).whereType<Map>().map(StepView.fromJson).toList()
        : const [],
    checks: (j['checks'] is List)
        ? (j['checks'] as List)
              .whereType<Map>()
              .map(CheckView.fromJson)
              .toList()
        : const [],
    warnings: _strList(j['warnings']),
    assumptions: _strList(j['assumptions']),
    dimension: (j['dimension'] as num?)?.toInt() ?? 1,
    definite: j['definite'] == true,
    implicit: j['implicit'] == true,
    improper: j['improper'] == true,
    divergent: j['divergent'] == true,
    singularities: _strList(j['singularities']),
    verified: j['verified'] != false,
    hasNumeric: j['has_numeric'] == true,
    numericValue: (j['numeric_value'] as num?)?.toDouble() ?? 0,
    vars: _strList(j['vars']),
    lower: _strList(j['lower']),
    upper: _strList(j['upper']),
    point: (j['point'] ?? '').toString(),
    pointLatex: (j['point_latex'] ?? '').toString(),
    side: (j['side'] ?? 'both').toString(),
    limitExists: j['limit_exists'] == true,
    limitInfinite: j['limit_infinite'] == true,
    limitSign: (j['limit_sign'] as num?)?.toInt() ?? 1,
    leftExists: j['left_exists'] == true,
    rightExists: j['right_exists'] == true,
    leftInfinite: j['left_infinite'] == true,
    rightInfinite: j['right_infinite'] == true,
    leftSign: (j['left_sign'] as num?)?.toInt() ?? 1,
    rightSign: (j['right_sign'] as num?)?.toInt() ?? 1,
    leftValue: ExView.fromJson(j['left_value']),
    rightValue: ExView.fromJson(j['right_value']),
    valueDefined: j['value_defined'] == true,
    valueAt: ExView.fromJson(j['value_at']),
    continuous: j['continuous'] == true,
    discontinuity: (j['discontinuity'] ?? '').toString(),
    laws: _strList(j['laws']),
    derivative: ExView.fromJson(j['derivative']),
    secondDerivative: ExView.fromJson(j['second_derivative']),
    value: ExView.fromJson(j['value']),
    slope: ExView.fromJson(j['slope']),
    tangent: ExView.fromJson(j['tangent']),
    normal: ExView.fromJson(j['normal']),
    tangentSlope: ExView.fromJson(j['tangent_slope']),
    normalSlope: ExView.fromJson(j['normal_slope']),
    valueA: ExView.fromJson(j['value_a']),
    valueB: ExView.fromJson(j['value_b']),
    maximum: ExView.fromJson(j['maximum']),
    minimum: ExView.fromJson(j['minimum']),
    maximumAt: ExView.fromJson(j['maximum_at']),
    minimumAt: ExView.fromJson(j['minimum_at']),
    functionF: ExView.fromJson(j['function_f']),
    functionG: ExView.fromJson(j['function_g']),
    critical: _pointList(j['critical']),
    candidates: _pointList(j['candidates']),
    inflections: _pointList(j['inflections']),
    pieces: j['pieces'] is List
        ? (j['pieces'] as List)
              .map(MonotonePieceView.fromJson)
              .whereType<MonotonePieceView>()
              .toList(growable: false)
        : const [],
    points: _exList(j['points']),
    pointValues: _exList(j['point_values']),
    functionValueA: ExView.fromJson(j['function_value_a']),
    functionValueB: ExView.fromJson(j['function_value_b']),
    hypothesesContinuous: j['hypotheses_continuous'] == true,
    hypothesesDifferentiable: j['hypotheses_differentiable'] == true,
    rolleApplies: j['rolle_applies'] == true,
    asymptotes: _strList(j['asymptotes']),
    xIntercepts: _exList(j['x_intercepts']),
    yIntercept: ExView.fromJson(j['y_intercept']),
    hasYIntercept: j['has_y_intercept'] == true,
    sketch: _strList(j['sketch']),
    polynomial: ExView.fromJson(j['polynomial']),
    remainder: ExView.fromJson(j['remainder']),
    coefficients: _exList(j['coefficients']),
    integrand: ExView.fromJson(j['integrand']),
    application: (j['application'] ?? '').toString(),
    partials: j['partials'] is List
        ? (j['partials'] as List)
              .map(PartialView.fromJson)
              .whereType<PartialView>()
              .toList(growable: false)
        : const [],
    gradient: _exList(j['gradient']),
    laplacian: ExView.fromJson(j['laplacian']),
    directional: ExView.fromJson(j['directional']),
    functionValue: ExView.fromJson(j['function_value']),
    pointLabel: (j['point_label'] ?? '').toString(),
    seriesVerdict: (j['series_verdict'] ?? '').toString(),
    seriesTest: (j['series_test'] ?? '').toString(),
    converges: j['converges'] == true,
    seriesSum: ExView.fromJson(j['series_sum']),
    partialSum: (j['partial_sum'] as num?)?.toDouble() ?? 0,
    partialSums: doubleList(j['partial_sums']),
    numericOnly: j['numeric_only'] == true,
    numericRhs: (j['numeric_rhs'] ?? '').toString(),
    numericRhsLatex: (j['numeric_rhs_latex'] ?? '').toString(),
    numericNote: (j['numeric_note'] ?? '').toString(),
    numericNoteParams: (j['numeric_note_params'] is Map)
        ? (j['numeric_note_params'] as Map).cast<String, Object?>()
        : const {},
  );

  static List<PointView> _pointList(dynamic value) {
    if (value is! List) return const [];
    return value
        .map(PointView.fromJson)
        .whereType<PointView>()
        .toList(growable: false);
  }

  factory SolveResult.fromRaw(String raw) {
    final dynamic decoded = jsonDecode(raw);
    if (decoded is! Map<String, dynamic>) {
      throw const FormatException('invalid engine response');
    }
    return SolveResult.fromJson(decoded);
  }

  /// The expression that should be shown as the main answer.
  ExView? get primary {
    if (mode == 'wronskian') return wronskian;
    if (mode == 'envelope') return envelope.isEmpty ? null : envelope.first;
    if (mode == 'oblique') return trajectory ?? solution;
    if (mode == 'topic') return solution ?? value;
    if (isExplicit && explicitY != null) return explicitY;
    return solution;
  }

  /// The trajectory family for the orthogonal/oblique modes.
  ExView? get trajectorySolution => trajectory ?? orthogonal;
  bool get trajectoryIsExplicit =>
      trajectory != null ? trajectoryExplicit : orthogonalExplicit;

  bool get parametricAvailable => paramX != null || paramY != null;
}

/// A closed, open or infinite interval reported by the native domain scan.
