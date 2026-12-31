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
    double xmin = -10,
    double xmax = 10,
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
    // `2y'` is implicit multiplication, not a word boundary before y.  ASCII
    // quotes are common alternative syntax for y'' (e.g. `y"`).
    r"(?<![A-Za-z_])y\s*['′’‘‛\x22″”‟‴⁗]|"
    r"\bdy\s*/\s*d[xyt]\b|"
    r"\bd\s*\^?\s*\d+\s*y\s*/\s*d[xyt]\s*\^?\s*\d+|"
    r"\bd[²³]\s*y\s*/\s*d[xyt][²³]",
  );

  /// A parenthesised derivative order such as `y^(4)` is unambiguous only for
  /// third order and above; `y^(2)` is normally just a power.
  static final _derivativePower = RegExp(r'\by\s*\^\s*\(\s*(\d+)\s*\)');

  /// Explicit partial-derivative notation: subscript forms such as `u_t` and
  /// `u_{xx}`, or the partial sign itself.
  static final _subscriptDeriv = RegExp(
    r'([A-Za-z]\w*)\s*_\s*(?:\{[^}]*[xyt][^}]*\}|[xyt]+)(?![A-Za-z0-9_])',
  );

  /// Leibniz partial derivatives (`d²u/dx²`, `du/dt`).  One coordinate alone
  /// is an ODE; two distinct coordinates mean a PDE.
  static final _leibnizDeriv = RegExp(
    r'(?:^|[^A-Za-z0-9_])d\s*(?:\^\s*\{?\s*\d+\s*\}?|[²³⁴⁵⁶⁷⁸⁹])?\s*[A-Za-z]\w*\s*/\s*d\s*([xyt])\s*(?:\^\s*\{?\s*\d+\s*\}?|[²³⁴⁵⁶⁷⁸⁹])?',
  );

  static final _wrapperCall = RegExp(
    r'^\s*(dsolve|ode|pde)\s*\(',
    caseSensitive: false,
  );

  /// Strip a function-style wrapper when its closing parenthesis is the last
  /// character.  Inner commas (initial conditions) are preserved.
  static String? _unwrapCall(String text) {
    final match = _wrapperCall.firstMatch(text);
    if (match == null || !text.endsWith(')')) return null;
    var depth = 0;
    for (var i = match.end - 1; i < text.length; i++) {
      final c = text[i];
      if (c == '(') {
        depth++;
      } else if (c == ')') {
        depth--;
        if (depth == 0) {
          if (i != text.length - 1) return null;
          return text.substring(match.end, i).trim();
        }
      }
    }
    return null;
  }

  static bool _looksLikePde(String text) {
    if (!text.contains('=')) return false;
    if (text.contains('∂') || text.contains(r'\partial')) return true;
    final subscripts = <String, int>{};
    for (final match in _subscriptDeriv.allMatches(text)) {
      final name = match.group(1);
      if (name != null) subscripts[name] = (subscripts[name] ?? 0) + 1;
    }
    if (subscripts.values.any((count) => count >= 2)) return true;
    final vars = <String>{};
    for (final match in _leibnizDeriv.allMatches(text)) {
      final v = match.group(1);
      if (v != null) vars.add(v);
    }
    return vars.length >= 2;
  }

  static bool _looksLikeOde(String text) {
    if (!text.contains('=')) return false;
    if (_differential.hasMatch(text)) return true;
    for (final match in _derivativePower.allMatches(text)) {
      final order = int.tryParse(match.group(1) ?? '');
      if (order != null && order >= 3) return true;
    }
    return false;
  }

  Future<KernelResult> _evaluatePde(
    String text, {
    required String lang,
    required SessionEnvironment env,
  }) async {
    final result = await engine.solveAsync({
      'mode': 'pde',
      'input': text,
      'lang': lang,
      if (!env.isEmpty) 'env': env.toJson(),
    });
    return _fromSolveResult(result, action: 'pde', kind: 'pde');
  }

  Future<KernelResult> _evaluateOde(
    String text, {
    required String lang,
    required SessionEnvironment env,
  }) async {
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

  /// The differential-equation route shared by the notebook and Quick Solve.
  /// Returns the mode (`ode` or `pde`) and the expression with any wrapper
  /// removed, or null when the expression belongs to the universal kernel.
  static ({String mode, String input})? differentialRoute(String expression) {
    final text = expression.trim();
    final wrapper = _wrapperCall.firstMatch(text);
    final wrapperName = wrapper?.group(1)?.toLowerCase();
    final unwrapped = wrapper == null ? null : _unwrapCall(text);
    if (wrapperName == 'pde' && unwrapped != null) {
      return (mode: 'pde', input: unwrapped);
    }
    if (wrapperName == 'ode' || wrapperName == 'dsolve') {
      if (unwrapped != null) return (mode: 'ode', input: unwrapped);
      // A malformed wrapper goes to the kernel so it reports its own parse
      // error instead of being mistaken for a bare differential equation.
      return null;
    }
    if (wrapperName == null && _looksLikePde(text)) {
      return (mode: 'pde', input: text);
    }
    if (wrapperName == null && _looksLikeOde(text)) {
      return (mode: 'ode', input: text);
    }
    return null;
  }

  @override
  Future<KernelResult> evaluate(
    String expression, {
    String variable = 'x',
    String lang = 'en',
    SessionEnvironment env = SessionEnvironment.empty,
  }) async {
    final text = expression.trim();
    final differential = differentialRoute(text);
    if (differential != null) {
      if (differential.mode == 'pde') {
        return _evaluatePde(differential.input, lang: lang, env: env);
      }
      return _evaluateOde(differential.input, lang: lang, env: env);
    }
    final literalMatrix = matrixLiteralPayload(text);
    if (literalMatrix != null) {
      return _detOrMatrix(
        await engine.topicAsync(
          'linalg_det',
          params: {'matrix': literalMatrix},
          lang: lang,
        ),
      );
    }
    final detMatrix = _detMatrixText(text);
    if (detMatrix != null) {
      return _detOrMatrix(
        await engine.topicAsync(
          'linalg_det',
          params: {'matrix': detMatrix},
          lang: lang,
        ),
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

  /// A bracket form is unambiguous only when the entire expression is one
  /// matrix literal.  Without brackets, two or more rows with a consistent
  /// column count (at least two) are the signal the scanner emits.  A named
  /// call such as `det([[1,2]])` keeps its brackets but is a document call,
  /// so it stays on the kernel path.
  /// The matrix payload when [text] is a bare matrix literal, else null.
  /// Quick Solve and the notebook share this routing so both answer a matrix
  /// value the same way.
  static String? matrixLiteralPayload(String text) =>
      _looksLikeMatrix(text) ? _matrixText(text) : null;

  static bool _looksLikeMatrix(String text) {
    if (text.contains('=')) return false;
    if (RegExp(r'^\s*[A-Za-z_]\w*\s*\(').hasMatch(text)) return false;
    final trimmed = text.trim();
    if (trimmed.startsWith('[[') && trimmed.endsWith(']]')) {
      if (!RegExp(r'[0-9A-Za-z]').hasMatch(trimmed)) return false;
      var depth = 0;
      for (var i = 0; i < trimmed.length; i++) {
        final c = trimmed[i];
        if (c == '[') {
          depth++;
        } else if (c == ']') {
          depth--;
          if (depth < 0) return false;
        } else if (depth == 0 && c.trim().isNotEmpty) {
          return false;
        }
      }
      return depth == 0;
    }
    final rows = trimmed
        .split(RegExp(r'[\n;]'))
        .map((row) => row.trim())
        .where((row) => row.isNotEmpty)
        .toList();
    if (rows.length < 2) return false;
    int? columns;
    for (final row in rows) {
      final cells = row.contains(',')
          ? row.split(',').map((cell) => cell.trim()).toList()
          : row.split(RegExp(r'\s+'));
      if (cells.length < 2) return false;
      for (final cell in cells) {
        if (cell.isEmpty ||
            !RegExp(r'^[0-9A-Za-z.()+\-*/^]+$').hasMatch(cell) ||
            !RegExp(r'[0-9A-Za-z]').hasMatch(cell)) {
          return false;
        }
      }
      columns ??= cells.length;
      if (cells.length != columns) return false;
    }
    return true;
  }

  /// The matrix payload for a `det(<matrix literal>)` document call.  The
  /// universal kernel evaluates `det` without the elimination proof, so the
  /// notebook routes the call to the determinant topic to keep its steps.
  static String? _detMatrixText(String text) {
    final open = RegExp(r'^\s*det\s*\(', caseSensitive: false).firstMatch(text);
    if (open == null || !text.endsWith(')')) return null;
    var depth = 0;
    for (var i = open.end - 1; i < text.length; i++) {
      final c = text[i];
      if (c == '(') {
        depth++;
      } else if (c == ')') {
        depth--;
        if (depth == 0) {
          if (i != text.length - 1) return null;
          final inner = text.substring(open.end, i).trim();
          return _looksLikeMatrix(inner) ? _matrixText(inner) : null;
        }
      }
    }
    return null;
  }

  static KernelResult _detOrMatrix(SolveResult result) =>
      _fromSolveResult(result, action: 'matrix', kind: 'matrix');

  static String _matrixText(String text) {
    var value = text.trim();
    value = value.replaceAll('[[', '').replaceAll(']]', '');
    // A row ends at `]` followed by another `[` (optionally across a comma,
    // spaces or a line break). Convert that boundary before dropping the
    // brackets so a pasted multi-line matrix keeps its row breaks.
    value = value.replaceAll(RegExp(r'\]\s*,?\s*\['), ';');
    value = value.replaceAll(RegExp(r'[\r\n]+'), ';');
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
            titleKey: step.titleKey,
            noteKey: step.noteKey,
            params: step.params,
            noteMath: step.noteMath?.latex ?? '',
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
    double xmin = -10,
    double xmax = 10,
    Map<String, double> constants = const {},
  }) async {
    if (!xmin.isFinite || !xmax.isFinite || xmin >= xmax) return null;
    try {
      final result = await engine.sampleAsync(
        expression,
        x: variable,
        xmin: xmin,
        xmax: xmax,
        constants: constants,
      );
      if (!result.ok || result.ys.length < 2) return null;
      return result;
    } catch (_) {
      return null;
    }
  }
}
