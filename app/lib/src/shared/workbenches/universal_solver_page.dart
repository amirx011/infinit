import 'dart:async';

import 'package:flutter/material.dart';

import '../i18n/l10n.dart';
import '../models/models.dart';
import '../../engine/native_engine.dart';
import '../ui/theme.dart';
import '../ux/math_editor_field.dart';
import '../ux/two_pane.dart';
import '../widgets/widgets.dart';

/// One workspace for any problem the reader types: equations, expressions,
/// derivatives, integrals, limits and matrices.  The page classifies the text
/// and calls the matching engine entry point, so the home bar never has to
/// guess which workbench the reader meant.
class UniversalSolverPage extends StatefulWidget {
  const UniversalSolverPage({
    super.key,
    required this.engine,
    required this.l10n,
    this.engineError,
    this.initial,
  });

  final NativeEngine? engine;
  final String? engineError;
  final L10n l10n;
  final String? initial;

  @override
  State<UniversalSolverPage> createState() => _UniversalSolverPageState();
}

class _UniversalSolverPageState extends State<UniversalSolverPage> {
  late final TextEditingController _input;
  final _focus = FocusNode();
  final _resultKey = GlobalKey();
  SolveResult? _result;
  String? _error;
  bool _busy = false;
  Timer? _previewTimer;
  int _previewGeneration = 0;
  ExView? _livePreview;
  String? _livePreviewFor;

  /// Parenthesised readings the human parser offered for an ambiguous input,
  /// such as `1/(2*x)` for `1/2x`.  They are suggestions, never applied.
  List<({String labelLatex, String expression})> _ambiguities = const [];

  static const _examples = <String>[
    'x^2 - 4 = 0',
    'log(8, 2)',
    'sin(x) = 0',
    'diff(x^3*sin(x), x)',
    'integral(x^2, x, 0, 1)',
    'lim(sin(x)/x, x->0)',
    'det([[1, 2], [3, 4]])',
    'factor(x^2 - 1)',
  ];

  static const _templates = <({String label, String insert, int back})>[
    (label: '∫', insert: 'integral()', back: 1),
    (label: 'lim', insert: 'lim(, x->0)', back: 7),
    (label: 'd/dx', insert: 'diff(, x)', back: 4),
    (label: 'Σ', insert: 'sum(, k, 1, n)', back: 11),
    (label: 'det', insert: 'det([[]])', back: 3),
    (label: 'solve', insert: 'solve()', back: 1),
  ];

  @override
  void initState() {
    super.initState();
    _input = TextEditingController(text: widget.initial ?? '');
    _input.addListener(_schedulePreview);
    if ((widget.initial ?? '').trim().isNotEmpty) {
      WidgetsBinding.instance.addPostFrameCallback((_) => _solve());
    }
  }

  @override
  void didUpdateWidget(covariant UniversalSolverPage oldWidget) {
    super.didUpdateWidget(oldWidget);
    if (oldWidget.l10n.isFa != widget.l10n.isFa) {
      setState(() {
        _result = null;
        _error = null;
      });
    }
  }

  @override
  void dispose() {
    _previewTimer?.cancel();
    _input.removeListener(_schedulePreview);
    _input.dispose();
    _focus.dispose();
    super.dispose();
  }

  /// A debounced render of exactly what the reader typed. `mode: "format"`
  /// converts the project syntax to display LaTeX without simplifying it, so
  /// an unbalanced bracket shows up before the solve button is pressed.
  void _schedulePreview() {
    _previewTimer?.cancel();
    final text = _input.text.trim();
    final generation = ++_previewGeneration;
    if (text.isEmpty) {
      setState(() {
        _livePreview = null;
        _livePreviewFor = null;
        _ambiguities = const [];
      });
      return;
    }
    _previewTimer = Timer(const Duration(milliseconds: 350), () async {
      final engine = widget.engine;
      if (engine == null) return;
      final parsed = engine.parseHumanSync(text);
      final nextAmbiguities = <({String labelLatex, String expression})>[];
      if (parsed != null && parsed['ambiguities'] is List) {
        for (final item in parsed['ambiguities'] as List) {
          if (item is Map &&
              item['label_latex'] is String &&
              item['expression'] is String) {
            nextAmbiguities.add((
              labelLatex: item['label_latex'] as String,
              expression: item['expression'] as String,
            ));
          }
        }
      }
      final canonical =
          (parsed?['ok'] == true &&
              parsed?['canonical_expr'] is String &&
              (parsed!['canonical_expr'] as String).isNotEmpty)
          ? parsed['canonical_expr'] as String
          : text;
      try {
        final result = await engine.solveAsync({
          'mode': 'format',
          'input': canonical,
          'lang': widget.l10n.isFa ? 'fa' : 'en',
        });
        if (!mounted || generation != _previewGeneration) return;
        setState(() {
          _ambiguities = nextAmbiguities;
          if (result.latex.trim().isNotEmpty) {
            _livePreview = ExView(
              plain: text,
              pretty: text,
              latex: result.latex,
            );
            _livePreviewFor = text;
          } else {
            _livePreview = null;
            _livePreviewFor = null;
          }
        });
      } catch (_) {
        // A preview never blocks the typed text.
        if (!mounted || generation != _previewGeneration) return;
        setState(() => _ambiguities = nextAmbiguities);
      }
    });
  }

  void _insertTemplate(String insert, int back) {
    final value = _input.value;
    final selection = value.selection;
    final start = selection.isValid ? selection.start : value.text.length;
    final end = selection.isValid ? selection.end : value.text.length;
    final text = value.text.replaceRange(start, end, insert);
    _input.value = TextEditingValue(
      text: text,
      selection: TextSelection.collapsed(
        offset: (start + insert.length - back).clamp(0, text.length),
      ),
    );
    _focus.requestFocus();
  }

  /// A valid example that shares the shape of the failing input.
  String _nearbyExample(String raw) {
    final text = raw.toLowerCase();
    if (text.startsWith('lim')) return 'lim(sin(x)/x, x->0)';
    if (text.startsWith('integral') || text.startsWith('int')) {
      return 'integral(x^2, x, 0, 1)';
    }
    if (text.startsWith('diff') || text.startsWith('deriv')) {
      return 'diff(x^3*sin(x), x)';
    }
    if (text.contains('sum')) return 'sum(k, k, 1, 10)';
    if (text.contains('det') || text.contains('[') || _looksLikeMatrix(raw)) {
      return 'det([[1, 2], [3, 4]])';
    }
    return 'x^2 - 4 = 0';
  }

  String _stripPrefix(String text, List<String> prefixes) {
    final lower = text.toLowerCase();
    for (final prefix in prefixes) {
      if (lower.startsWith(prefix)) {
        return text.substring(prefix.length).trim();
      }
    }
    return text;
  }

  String _variableFor(String text) {
    for (final variable in const ['x', 't', 'z', 'y']) {
      if (RegExp('(^|[^a-zA-Z])$variable([^a-zA-Z]|\$)').hasMatch(text)) {
        return variable;
      }
    }
    return 'x';
  }

  String _trimBrackets(String text) {
    var value = text.trim();
    while (value.length >= 2) {
      final open = value[0];
      final close = value[value.length - 1];
      final pair =
          (open == '(' && close == ')') || (open == '[' && close == ']');
      // `(x+1)*(x-1)` begins with "(" and ends with ")", but the first bracket
      // closes long before the end. Stripping would corrupt the expression, so
      // only remove a pair that encloses the whole string.
      if (!pair || !_outerPairEncloses(value)) break;
      value = value.substring(1, value.length - 1).trim();
    }
    return value;
  }

  /// True when the first bracket of [value] closes at its final character.
  bool _outerPairEncloses(String value) {
    final open = value[0];
    final close = value[value.length - 1];
    var depth = 0;
    for (var i = 0; i < value.length; ++i) {
      final c = value[i];
      if (c == open) depth++;
      if (c == close) {
        depth--;
        if (depth < 0) return false;
        if (depth == 0 && i != value.length - 1) return false;
      }
    }
    return depth == 0;
  }

  /// True when [text] is a top-level call the general-calculator kernel owns.
  ///
  /// These names mirror `isActionCall` in `core/calc_kernel/src/internal.cpp`.
  /// The legacy branches below are for natural-language prose and the wider
  /// workbenches, so a document call must reach `solveAnythingAsync` first
  /// instead of being re-parsed (and mis-parsed) by them.
  bool _isKernelCall(String text) {
    final value = text.trim();
    final open = value.indexOf('(');
    if (open <= 0) return false;
    final name = value.substring(0, open).trim().toLowerCase();
    // The kernel registry knows every alias; the fallback keeps an older
    // native library working.
    final dynamicActions =
        widget.engine?.kernelActionNames() ?? const <String>{};
    const fallback = <String>{
      'simplify',
      'expand',
      'factor',
      'factorize',
      'solve',
      'roots',
      'inequality',
      'solve_system',
      'diff',
      'derivative',
      'differentiate',
      'integral',
      'integrate',
      'int',
      'lim',
      'limit',
      'sum',
      'series',
      'product',
      'taylor',
      'maclaurin',
      'subs',
      'evalf',
      'gcd',
      'lcm',
      'prime_factor',
      'factor_integer',
      'isprime',
      'sqrt',
      'root',
      'apart',
      'partial_fractions',
      'det',
      'inverse',
      'rank',
      'transpose',
      'multiply',
      'product_matrix',
      'rref',
      'trace',
      'eigenvalues',
      'ode',
      'dsolve',
      'comb',
      'perm',
      'crt',
      'modinv',
      'stirling1',
      'stirling2',
      'derangement',
      'bell',
      'catalan',
      'partition',
      'fib',
      'lucas',
      'euler_phi',
      'carmichael',
      'jacobi',
      'primitive_root',
      'recurrence',
      'berlekamp_massey',
      'truth_table',
      'relation_analyze',
      'graph_shortest',
      'graph_mst',
      'graph_maxflow',
      'graph_trees',
      'graph_scc',
      'graph_bridges',
      'graph_bipartite',
      'graph_chromatic',
      'graph_bellman_ford',
      'bayes',
      'total_prob',
      'binom_pmf',
      'binom_cdf',
      'geom_pmf',
      'geom_cdf',
      'negbinom_pmf',
      'hypergeom_pmf',
      'poisson_pmf',
      'poisson_cdf',
      'norm_pdf',
      'norm_cdf',
      'norm_quantile',
      'gamma_cdf',
      'beta_cdf',
      'chi2_cdf',
      't_cdf',
      'f_cdf',
      'exp_cdf',
      'weibull_cdf',
      'lognormal_cdf',
      't_quantile',
      'chi2_quantile',
      'f_quantile',
      'gamma_quantile',
      'beta_quantile',
      'describe',
      'pearson',
      'spearman',
      'linreg',
      'multireg',
      'ztest',
      'ttest1',
      'ttest2',
      'chisq_gof',
      'chisq_ind',
      'anova',
      'ci_mean',
      'markov',
      'markov_power',
      'mgf_binom',
      'mgf_pmf',
      'jacobian_det',
      'moments',
    };
    final allowed = dynamicActions.isNotEmpty ? dynamicActions : fallback;
    if (!allowed.contains(name)) return false;
    final suffix = value.substring(open);
    return suffix.length >= 2 &&
        suffix.endsWith(')') &&
        _outerPairEncloses(suffix);
  }

  bool _looksLikeMatrix(String text) {
    if (text.contains('=')) return false;
    // A bracket form is unambiguous.  Without brackets, two or more rows are
    // the signal: the scanner emits "1, 2; 3, 4" or one row per line, and a
    // single line of arithmetic must still simplify rather than become a
    // one-row matrix.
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

  String _matrixText(String text) {
    var value = text;
    value = value.replaceAll('[[', '').replaceAll(']]', '');
    value = value
        .replaceAll('],[', ';')
        .replaceAll('], [', ';')
        .replaceAll('][', ';');
    value = value.replaceAll('[', '').replaceAll(']', '');
    return value.trim();
  }

  Future<void> _solve() async {
    if (_busy) return;
    final engine = widget.engine;
    final l = widget.l10n;
    if (engine == null) {
      setState(
        () => _error =
            widget.engineError ??
            l.t('ui.the_computation_engine_is_unavailable'),
      );
      return;
    }
    final raw = _input.text.trim();
    if (raw.isEmpty) {
      setState(() => _error = l.t('ui.enter_an_expression'));
      return;
    }
    setState(() {
      _busy = true;
      _error = null;
      _result = null;
    });
    final lang = l.isFa ? 'fa' : 'en';
    try {
      final SolveResult result;
      if (_isKernelCall(raw)) {
        // Document calls belong to the exact kernel.  Routing them first keeps
        // `lim(...)`, `integral(...)` and `det(...)` from being taken apart by
        // the natural-language branches below.
        result = await engine.solveAnythingAsync(
          raw,
          x: _variableFor(raw),
          lang: lang,
        );
      } else if (_looksLikeMatrix(raw)) {
        result = await engine.topicAsync(
          'linalg_det',
          params: {'matrix': _matrixText(raw)},
          lang: lang,
        );
      } else if (RegExp(
        r"y\s*'|y\s*[″‴]|y''|dy\s*/\s*d[xy]|d\^?\d*y\s*/\s*d[xy]\^?\d*",
      ).hasMatch(raw)) {
        result = await engine.solveOdeAsync(raw, lang: lang);
      } else if (raw.toLowerCase().startsWith('lim')) {
        final match = RegExp(
          r'^\s*lim(?:it)?\s*(?:_\s*\{?|\{\s*)?\s*([a-zA-Z])\s*(?:->|→|to)\s*([^}\s]+)\s*\}?\s*(.+)$',
          caseSensitive: false,
        ).firstMatch(raw);
        if (match == null) {
          throw const FormatException('bad limit');
        }
        result = await engine.limitAsync(
          match.group(3)!.trim(),
          x: match.group(1)!,
          point: match.group(2)!,
          lang: lang,
        );
      } else if (RegExp(
            r'^\s*(?:derivative|differentiate)\b',
            caseSensitive: false,
          ).hasMatch(raw) ||
          RegExp(r'^\s*d(?:\^\d+)?\s*/\s*d[a-zA-Z]').hasMatch(raw)) {
        final op = RegExp(
          r'^\s*d(?:\^(\d+))?\s*/\s*d([a-zA-Z])(?:\^\d+)?\s*(.*)$',
        ).firstMatch(raw);
        final String expression;
        final String variable;
        final int order;
        if (op != null) {
          expression = _trimBrackets(op.group(3) ?? '');
          variable = op.group(2) ?? 'x';
          order = int.tryParse(op.group(1) ?? '1') ?? 1;
        } else {
          expression = _trimBrackets(
            _stripPrefix(raw, const [
              'derivative of ',
              'derivative ',
              'differentiate ',
            ]),
          );
          variable = _variableFor(expression);
          order = 1;
        }
        result = await engine.derivativeAsync(
          expression,
          x: variable,
          order: order,
          lang: lang,
        );
      } else if (RegExp(
        r'^\s*(?:integral|integrate|int)\b',
        caseSensitive: false,
      ).hasMatch(raw)) {
        var body = _stripPrefix(raw, const ['integral ', 'integrate ', 'int ']);
        var definite = false;
        var lower = <String>[];
        var upper = <String>[];
        final bounds = RegExp(
          r'^from\s+(\S+)\s+to\s+(\S+)\s+(.*)$',
          caseSensitive: false,
        ).firstMatch(body);
        if (bounds != null) {
          definite = true;
          lower = [bounds.group(1)!];
          upper = [bounds.group(2)!];
          body = bounds.group(3)!;
        }
        var variable = 'x';
        final differential = RegExp(r'^(.*?)\s*d([a-zA-Z])\s*$')
            .firstMatch(body);
        if (differential != null) {
          body = differential.group(1)!;
          variable = differential.group(2)!;
        }
        result = await engine.integralAsync(
          _trimBrackets(body),
          x: variable,
          definite: definite,
          lower: lower,
          upper: upper,
          lang: lang,
        );
      } else {
        var text = raw;
        final solvePrefix = RegExp(
          r'^\s*solve\b',
          caseSensitive: false,
        ).hasMatch(text);
        text = _stripPrefix(text, const ['solve ', 'simplify ']);
        if (solvePrefix && !text.contains('=')) text = '$text = 0';
        result = await engine.solveAnythingAsync(
          text,
          x: _variableFor(text),
          lang: lang,
        );
      }
      if (!mounted) return;
      setState(() {
        _result = result;
        _busy = false;
      });
      revealWidget(_resultKey);
    } on EngineCancelled {
      if (mounted) setState(() => _busy = false);
    } catch (e) {
      if (!mounted) return;
      setState(() {
        _error = engineFailureMessage(e, l);
        _busy = false;
      });
    }
  }

  /// Returns the first argument of a call, honouring nested commas such as
  /// `diff(log(x, 2), x)`.
  String _firstTopLevelArg(String body) {
    var paren = 0, bracket = 0, brace = 0;
    for (var i = 0; i < body.length; i++) {
      final c = body[i];
      if (c == '(')
        paren++;
      else if (c == ')')
        paren--;
      else if (c == '[')
        bracket++;
      else if (c == ']')
        bracket--;
      else if (c == '{')
        brace++;
      else if (c == '}')
        brace--;
      else if (c == ',' && paren == 0 && bracket == 0 && brace == 0) {
        return body.substring(0, i).trim();
      }
    }
    return body.trim();
  }

  /// Strips one layer of a document call so a follow-up action works on the
  /// expression the reader means, not on `factor(diff(...))`.
  String _bareExpression(String raw) {
    final call = RegExp(
      r'^\s*(?:factor|expand|diff|derivative|integral|integrate|int|simplify)\s*\((.*)\)\s*$',
      caseSensitive: false,
      dotAll: true,
    ).firstMatch(raw);
    if (call == null) return raw;
    return _firstTopLevelArg(call.group(1)!);
  }

  void _runAction(String text) {
    _input.text = text;
    _input.selection = TextSelection.collapsed(offset: text.length);
    _solve();
  }

  Widget _actionChips(L10n l) {
    final raw = _input.text.trim();
    if (raw.isEmpty) return const SizedBox.shrink();
    // A matrix operation or a limit/sum is already a complete request; there
    // is no expression to factor or differentiate in the answer's place.
    if (_looksLikeMatrix(raw) ||
        RegExp(
          r'^\s*(?:det|inverse|rank|transpose|multiply|lim|limit|sum)\s*\(',
          caseSensitive: false,
        ).hasMatch(raw)) {
      return const SizedBox.shrink();
    }
    // A complete kernel call such as solve(...) or a probability query has no
    // expression to offer factor/diff chips for; only the wrappers that
    // return an expression keep the follow-up row.
    if (_isKernelCall(raw)) {
      final name = raw.substring(0, raw.indexOf('(')).trim().toLowerCase();
      const expressionWrappers = <String>{
        'simplify',
        'expand',
        'factor',
        'factorize',
        'diff',
        'derivative',
        'differentiate',
        'integral',
        'integrate',
        'int',
      };
      if (!expressionWrappers.contains(name)) return const SizedBox.shrink();
    }
    final inner = _bareExpression(raw);
    final hasEquation = raw.contains('=');
    final variable = _variableFor(inner);
    final chips = <Widget>[
      if (!hasEquation) ...[
        ExampleChip(
          label: l.t('ui.factor'),
          onTap: () => _runAction('factor($inner)'),
        ),
        ExampleChip(
          label: l.t('ui.expand'),
          onTap: () => _runAction('expand($inner)'),
        ),
        ExampleChip(
          label: l.t('ui.derivative'),
          onTap: () => _runAction('diff($inner, $variable)'),
        ),
        ExampleChip(
          label: l.t('ui.integral'),
          onTap: () => _runAction('integral($inner, $variable)'),
        ),
        ExampleChip(
          label: l.t('ui.solve_for_zero'),
          onTap: () => _runAction('$inner = 0'),
        ),
      ],
    ];
    if (chips.isEmpty) return const SizedBox.shrink();
    return Wrap(spacing: 8, runSpacing: 8, children: chips);
  }

  @override
  Widget build(BuildContext context) {
    final l = widget.l10n;
    final c = context.colors;
    final input = SoftCard(
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          PageTitle(
            icon: Icons.auto_awesome_rounded,
            title: l.t('ui.solve_anything'),
          ),
          const SizedBox(height: 18),
          MathEditorField(
            plainController: _input,
            l10n: l,
            focusNode: _focus,
            engine: widget.engine,
            hint: l.t('ui.ask_hint'),
            onSubmitted: _solve,
            // The page opens in the linear field so a phone keyboard and the
            // existing keypad work immediately; the 2D editor is one tap away.
            compact: true,
            initialMode2D: false,
          ),
          if (_livePreview != null &&
              _livePreviewFor == _input.text.trim()) ...[
            const SizedBox(height: 6),
            Text(
              l.t('ui.input_preview'),
              style: Theme.of(context).textTheme.bodySmall
                  ?.copyWith(fontSize: 11, letterSpacing: 0.2, color: c.muted),
            ),
            MathBlock(math: _livePreview!, size: 17),
          ],
          if (_ambiguities.isNotEmpty) ...[
            const SizedBox(height: 6),
            Wrap(
              spacing: 8,
              runSpacing: 6,
              crossAxisAlignment: WrapCrossAlignment.center,
              children: [
                Text(
                  l.t('ui.did_you_mean'),
                  style: Theme.of(context).textTheme.bodySmall
                      ?.copyWith(color: c.warning),
                ),
                for (final opt in _ambiguities)
                  ActionChip(
                    label: MathText(
                      '\$${opt.labelLatex}\$',
                      interactive: false,
                    ),
                    onPressed: () {
                      _input.text = opt.expression;
                      _input.selection = TextSelection.collapsed(
                        offset: opt.expression.length,
                      );
                      _solve();
                    },
                  ),
              ],
            ),
          ],
          const SizedBox(height: 10),
          Wrap(
            spacing: 6,
            runSpacing: 6,
            children: [
              for (final template in _templates)
                ActionChip(
                  label: Text(template.label),
                  visualDensity: VisualDensity.compact,
                  onPressed: () =>
                      _insertTemplate(template.insert, template.back),
                ),
            ],
          ),
          const SizedBox(height: 14),
          ExampleList(
            label: l.t('ui.examples'),
            entries: [
              for (final example in _examples)
                ExampleEntry(example, () {
                  _input.text = example;
                  _solve();
                }),
            ],
          ),
          const SizedBox(height: 16),
          FilledButton.icon(
            onPressed: _busy ? null : _solve,
            icon: _busy
                ? const SizedBox(
                    width: 17,
                    height: 17,
                    child: CircularProgressIndicator(
                      strokeWidth: 2,
                      color: Colors.white,
                    ),
                  )
                : const Icon(Icons.auto_awesome_rounded, size: 19),
            label: Text(_busy ? l.t('ui.solving') : l.t('ui.solve_button')),
          ),
        ],
      ),
    );
    final result = Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        if (_result == null && _error == null)
          EmptyState(
            icon: Icons.auto_awesome_rounded,
            title: l.t('ui.answer_appears_here'),
          ),
        if (_error != null) ...[
          const SizedBox(height: 16),
          SoftCard(
            color: c.warningSoft,
            borderColor: c.warning.withValues(alpha: 0.4),
            padding: const EdgeInsets.all(16),
            child: Row(
              crossAxisAlignment: CrossAxisAlignment.start,
              children: [
                Icon(Icons.error_outline_rounded, color: c.warning, size: 20),
                const SizedBox(width: 10),
                Expanded(
                  child: Column(
                    crossAxisAlignment: CrossAxisAlignment.start,
                    children: [
                      MathText(
                        _error!,
                        style: Theme.of(context).textTheme.bodyMedium,
                      ),
                      if (_input.text.trim().isNotEmpty) ...[
                        const SizedBox(height: 6),
                        Text(
                          l.t('ui.try_a_nearby_example', {
                            'example': _nearbyExample(_input.text),
                          }),
                          style: Theme.of(context).textTheme.bodySmall
                              ?.copyWith(color: c.warning, height: 1.4),
                        ),
                      ],
                    ],
                  ),
                ),
              ],
            ),
          ),
        ],
        if (_result != null) ...[
          const SizedBox(height: 18),
          Container(
            key: _resultKey,
            child: ResultView(
              result: _result!,
              l10n: l,
              problem: _input.text.trim(),
              onEditInput: () {
                _focus.requestFocus();
                _input.selection = TextSelection(
                  baseOffset: 0,
                  extentOffset: _input.text.length,
                );
              },
            ),
          ),
          if (_result!.ok) ...[const SizedBox(height: 14), _actionChips(l)],
        ],
      ],
    );
    return TwoPaneWorkbench(
      onSolve: _solve,
      onFocusInput: () => _focus.requestFocus(),
      input: input,
      result: result,
    );
  }
}
