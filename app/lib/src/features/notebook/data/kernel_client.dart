// The notebook's one doorway to the exact kernel.
//
// `KernelClient` is deliberately small: one evaluation, one human parse for
// the preview, one display formatter, and the action registry.  Tests inject a
// fake; production wraps `NativeEngine` and keeps the strict-exact policy.
import '../../../engine/native_engine.dart';
import '../../../shared/models/models.dart';
import '../model/kernel_result.dart';
import '../model/notebook_session.dart';

abstract class KernelClient {
  Future<KernelResult> evaluate(
    String expression, {
    String variable = 'x',
    String lang = 'en',
    SessionEnvironment env = SessionEnvironment.empty,
  });

  Map<String, dynamic>? parseHuman(
    String expression, {
    SessionEnvironment env = SessionEnvironment.empty,
  });

  Set<String> knownActions();

  /// Display LaTeX for the live preview.  Null when the preview cannot be
  /// produced; the typed text is always still usable.
  Future<String?> formatLatex(String expression, {String lang = 'en'});

  /// Samples y = f(x) for the optional plot.  Null when sampling is not
  /// available or the expression cannot be evaluated numerically.
  Future<SampleResult?> sample(
    String expression, {
    String variable = 'x',
    Map<String, double> constants = const {},
  });
}

class NativeKernelClient implements KernelClient {
  NativeKernelClient(this.engine);

  final NativeEngine engine;

  /// A differential equation is a math object, not an algebraic equation.
  /// `calc_kernel_eval_json` with `action: "auto"` treats `y'` as an unknown
  /// symbol and can return a plausible but wrong root set, so the notebook
  /// sends these to the ODE entry of the same exact engine.  Document calls
  /// such as `dsolve(...)` never match this pattern.
  static final _differential = RegExp(
    r"y\s*'|y\s*[″‴]|y''|dy\s*/\s*d[xy]|d\^?\d*y\s*/\s*d[xy]\^?\d*",
  );

  @override
  Future<KernelResult> evaluate(
    String expression, {
    String variable = 'x',
    String lang = 'en',
    SessionEnvironment env = SessionEnvironment.empty,
  }) async {
    final text = expression.trim();
    if (_differential.hasMatch(text)) {
      return _fromSolveResult(
        await engine.solveOdeAsync(
          text,
          lang: lang,
          env: env.isEmpty ? null : env.toJson(),
        ),
        action: 'ode',
        kind: 'ode',
      );
    }
    if (_looksLikeMatrix(text)) {
      return _fromSolveResult(
        await engine.topicAsync(
          'linalg_det',
          params: {'matrix': _matrixText(text)},
          lang: lang,
        ),
        action: 'matrix',
        kind: 'matrix',
      );
    }

    final strict = await engine.kernelEvalJson(
      text,
      x: variable,
      mode: 'strict_exact',
      env: env.isEmpty ? null : env.toJson(),
    );
    if (NativeEngine.blockedByStrictPolicy(strict)) {
      final numeric = await engine.kernelEvalJson(
        text,
        x: variable,
        mode: 'explicit_numeric',
        env: env.isEmpty ? null : env.toJson(),
      );
      return KernelResult.parse(numeric);
    }
    return KernelResult.parse(strict);
  }

  /// A bracket form is unambiguous.  Without brackets, two or more rows are
  /// the signal the scanner emits.  A named call such as `det([[1,2]])` keeps
  /// its brackets but is a document call, so it stays on the kernel path.
  static bool _looksLikeMatrix(String text) {
    if (text.contains('=')) return false;
    if (RegExp(r'^\s*[A-Za-z_]\w*\s*\(').hasMatch(text)) return false;
    if (text.contains('[[') ||
        (text.trimLeft().startsWith('[') && text.contains(']'))) {
      return true;
    }
    final rows = text
        .split(RegExp(r'[\n;]'))
        .where((row) => row.trim().isNotEmpty)
        .toList();
    if (rows.length < 2) return false;
    return rows.every(
      (row) => RegExp(r'^[\s0-9,.;+\-*/^()a-zA-Z]+$').hasMatch(row),
    );
  }

  static String _matrixText(String text) {
    var value = text;
    value = value.replaceAll('[[', '').replaceAll(']]', '');
    value = value
        .replaceAll('],[', ';')
        .replaceAll('], [', ';')
        .replaceAll('][', ';');
    value = value.replaceAll('[', '').replaceAll(']', '');
    return value.trim();
  }

  /// Projects an ODE or matrix result onto the notebook's result contract.
  /// Only the fields both engines share are carried; the original kernel path
  /// still parses its JSON directly.
  static KernelResult _fromSolveResult(
    SolveResult result, {
    required String action,
    required String kind,
  }) {
    final solution = result.solution;
    return KernelResult(
      ok: result.ok,
      engine: result.engine,
      action: action,
      kind: kind,
      typeId: result.typeId,
      variable: result.variable,
      closedForm: result.closedForm,
      numericOnly: result.numericOnly,
      resultExpr: solution?.plain ?? '',
      resultLatex: solution?.latex ?? '',
      resultIr: null,
      finiteSolutions: [for (final root in result.roots) root.plain],
      finiteSolutionsLatex: [for (final root in result.roots) root.latex],
      solutionSet: '',
      diagnosticCode: result.errorCode,
      error: result.error,
      nextActions: const [],
      steps: [
        for (final step in result.steps)
          KernelStep(
            title: step.title,
            latex: step.math?.latex ?? '',
            note: step.note,
            rule: '',
          ),
      ],
    );
  }

  @override
  Map<String, dynamic>? parseHuman(
    String expression, {
    SessionEnvironment env = SessionEnvironment.empty,
  }) {
    return engine.parseHumanSync(
      expression,
      env: env.isEmpty ? null : env.toJson(),
    );
  }

  @override
  Set<String> knownActions() => engine.kernelActionNames();

  @override
  Future<String?> formatLatex(String expression, {String lang = 'en'}) async {
    try {
      final result = await engine.solveAsync({
        'mode': 'format',
        'input': expression,
        'lang': lang,
      });
      return result.latex.trim().isEmpty ? null : result.latex;
    } catch (_) {
      return null;
    }
  }

  @override
  Future<SampleResult?> sample(
    String expression, {
    String variable = 'x',
    Map<String, double> constants = const {},
  }) async {
    try {
      final result = await engine.sampleAsync(
        expression,
        x: variable,
        constants: constants,
      );
      if (!result.ok || result.ys.length < 2) return null;
      return result;
    } catch (_) {
      return null;
    }
  }
}
