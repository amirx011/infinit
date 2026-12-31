// Shared building blocks for the "applications of the derivative" pages.
//
// The tangent, behaviour and optimisation pages all need the same three things:
// a line drawn next to a curve, a table of reported points, and a compact row of
// hypothesis checks. Keeping them here means each page reads as its own
// mathematics rather than as chart plumbing.
import 'dart:math' as math;

import 'package:flutter/material.dart';

import '../charts/charts.dart';
import '../i18n/sentence.dart';
import '../i18n/l10n.dart';
import '../models/models.dart';
import '../ui/theme.dart';
import 'widgets.dart';
import '../ui/design.dart';
import 'package:infinit/src/shared/i18n/i18n_keys.g.dart';

/// Samples the straight line y = m x + b across the plot window. The tangent and
/// normal pages draw their lines from the exact symbolic slope the engine
/// returned, so the picture matches the algebra.
PlotSeries sampleLine({
  required double slope,
  required double intercept,
  required double xmin,
  required double xmax,
  required Color color,
  required String label,
  int samples = 64,
  bool dashed = false,
  double width = 2,
}) {
  final xs = <double>[];
  final ys = <double>[];
  if (!slope.isFinite || !intercept.isFinite || !(xmax > xmin)) {
    return PlotSeries(
      xs: xs,
      ys: ys,
      color: color,
      label: label,
      dashed: dashed,
      width: width,
    );
  }
  for (var i = 0; i <= samples; i++) {
    final x = xmin + (xmax - xmin) * i / samples;
    xs.add(x);
    ys.add(slope * x + intercept);
  }
  return PlotSeries(
    xs: xs,
    ys: ys,
    color: color,
    label: label,
    dashed: dashed,
    width: width,
  );
}

/// A compact table of the points an analysis reported.
class PointTable extends StatelessWidget {
  const PointTable({
    super.key,
    required this.points,
    required this.l10n,
    this.kindLabels = const {},
  });

  final List<PointView> points;
  final L10n l10n;

  /// Maps the engine's machine kind to a translated label.
  final Map<String, String> kindLabels;

  Color _tone(String kind, OdeColors c) {
    switch (kind) {
      case 'maximum':
        return c.success;
      case 'minimum':
        return c.warning;
      case 'inflection':
        return c.info;
      default:
        return c.accentAlt;
    }
  }

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    if (points.isEmpty) return const SizedBox.shrink();
    return Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        for (var i = 0; i < points.length; i++) ...[
          if (i > 0) const SizedBox(height: 7),
          Container(
            padding: const EdgeInsets.symmetric(horizontal: 12, vertical: 9),
            decoration: BoxDecoration(
              color: c.cardAlt,
              borderRadius: BorderRadius.circular(12),
              border: Border.all(color: c.line),
            ),
            child: Row(
              children: [
                Container(
                  width: 7,
                  height: 7,
                  decoration: BoxDecoration(
                    color: _tone(points[i].kind, c),
                    shape: BoxShape.circle,
                  ),
                ),
                const SizedBox(width: 10),
                Expanded(
                  child: MathInline(
                    math: ExView(
                      plain:
                          'x = ${points[i].x?.plain ?? '?'}'
                          '${points[i].value == null ? '' : '   f(x) = ${points[i].value!.plain}'}',
                      pretty:
                          'x = ${points[i].x?.pretty ?? '?'}'
                          '${points[i].value == null ? '' : '   f(x) = ${points[i].value!.pretty}'}',
                      latex:
                          'x = ${points[i].x?.latex ?? '?'}'
                          '${points[i].value == null ? '' : ', \\quad f(x) = ${points[i].value!.latex}'}',
                    ),
                    size: OdeType.body,
                  ),
                ),
                const SizedBox(width: 8),
                Text(
                  kindLabels[points[i].kind] ?? points[i].kind,
                  style: TextStyle(
                    fontFamily: 'Vazirmatn',
                    fontSize: OdeType.caption,
                    color: _tone(points[i].kind, c),
                  ),
                ),
              ],
            ),
          ),
        ],
      ],
    );
  }
}

/// The rising/falling picture of the function as a single readable strip.
class MonotoneStrip extends StatelessWidget {
  const MonotoneStrip({super.key, required this.pieces, required this.l10n});

  final List<MonotonePieceView> pieces;
  final L10n l10n;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    if (pieces.isEmpty) return const SizedBox.shrink();
    return Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        for (var i = 0; i < pieces.length; i++) ...[
          if (i > 0) const SizedBox(height: 6),
          Row(
            children: [
              Icon(
                pieces[i].sign > 0
                    ? Icons.trending_up_rounded
                    : pieces[i].sign < 0
                    ? Icons.trending_down_rounded
                    : Icons.trending_flat_rounded,
                size: 17,
                color: pieces[i].sign > 0
                    ? c.success
                    : pieces[i].sign < 0
                    ? c.warning
                    : c.muted,
              ),
              const SizedBox(width: 9),
              Expanded(
                child: Wrap(
                  spacing: 10,
                  runSpacing: 4,
                  crossAxisAlignment: WrapCrossAlignment.center,
                  children: [
                    MathInline(
                      math: ExView(
                        plain:
                            '[${_short(pieces[i].lo)}, ${_short(pieces[i].hi)}]',
                        pretty:
                            '[${_short(pieces[i].lo)}, ${_short(pieces[i].hi)}]',
                        latex: _intervalLatex(pieces[i].lo, pieces[i].hi),
                      ),
                      size: OdeType.body,
                    ),
                    Text(
                      _trendLabel(pieces[i].trend),
                      textAlign: TextAlign.start,
                      style: TextStyle(
                        fontSize: OdeType.caption,
                        color: c.text,
                      ),
                    ),
                  ],
                ),
              ),
            ],
          ),
        ],
      ],
    );
  }

  String _trendLabel(String trend) => switch (trend) {
    'increasing' => l10n.t(I18nKeys.ui_increasing),
    'decreasing' => l10n.t(I18nKeys.ui_decreasing),
    'constant' => l10n.t(I18nKeys.ui_constant_function),
    'undecided' => l10n.t(I18nKeys.ui_undecided),
    _ => trend,
  };

  static String _intervalLatex(double lo, double hi) =>
      '\\left[${_latexBound(lo)},\\; ${_latexBound(hi)}\\right]';

  static String _latexBound(double v) {
    if (!v.isFinite) return v < 0 ? '-\\infty' : '\\infty';
    var s = v.toStringAsFixed(3);
    s = s.replaceFirst(RegExp(r'0+$'), '');
    s = s.replaceFirst(RegExp(r'\.$'), '');
    return s;
  }

  static String _short(double v) {
    if (!v.isFinite) return v < 0 ? '-∞' : '∞';
    var s = v.toStringAsFixed(3);
    s = s.replaceFirst(RegExp(r'0+$'), '');
    s = s.replaceFirst(RegExp(r'\.$'), '');
    return s.replaceAll('-', '−');
  }
}

/// A row of pass/fail hypothesis checks, used by the mean value theorems.
class HypothesisRow extends StatelessWidget {
  const HypothesisRow({super.key, required this.check, required this.l10n});

  final CheckView check;
  final L10n l10n;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    return Padding(
      padding: const EdgeInsets.only(bottom: 8),
      child: Row(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          Icon(
            check.ok ? Icons.check_circle_rounded : Icons.cancel_rounded,
            size: 18,
            color: check.ok ? c.success : c.warning,
          ),
          const SizedBox(width: 9),
          Expanded(
            child: Column(
              crossAxisAlignment: CrossAxisAlignment.start,
              children: [
                if (check.nameKey.isNotEmpty)
                  LocalizedSentence(
                    l10n: l10n,
                    messageKey: check.nameKey,
                    params: check.params,
                    style: Theme.of(context).textTheme.bodyMedium
                        ?.copyWith(fontWeight: FontWeight.w600),
                  )
                else if (check.name.isNotEmpty)
                  MathText(
                    check.name,
                    style: Theme.of(context).textTheme.bodyMedium
                        ?.copyWith(fontWeight: FontWeight.w600),
                  ),
                if (check.detailMath != null) ...[
                  const SizedBox(height: 4),
                  Directionality(
                    textDirection: TextDirection.ltr,
                    child: MathInline(
                      math: check.detailMath!,
                      size: OdeType.body,
                    ),
                  ),
                ],
                if (check.detailKey.isNotEmpty)
                  LocalizedSentence(
                    l10n: l10n,
                    messageKey: check.detailKey,
                    params: check.params,
                    style: Theme.of(context).textTheme.bodySmall,
                  )
                else if (check.detail.isNotEmpty && check.detailMath == null)
                  MathText(
                    check.detail,
                    style: Theme.of(context).textTheme.bodySmall,
                  ),
              ],
            ),
          ),
        ],
      ),
    );
  }
}

/// One cell of a [ResponsiveFormGrid]. Full-width cells take the whole row;
/// short numeric parameters share the row in two or three columns.
class ResponsiveFormField {
  const ResponsiveFormField(this.child, {this.fullWidth = false});

  final Widget child;
  final bool fullWidth;
}

/// Responsive form grid shared by the topic workbench and the calculus pages.
///
/// Primary expressions, matrices, pickers and long lists span the full row.
/// Short numeric fields align into two columns from 360 dp and three columns
/// from 720 dp, falling back to a single column on the narrowest phones.
class ResponsiveFormGrid extends StatelessWidget {
  const ResponsiveFormGrid({
    super.key,
    required this.fields,
    this.spacing = 12,
  });

  final List<ResponsiveFormField> fields;
  final double spacing;

  @override
  Widget build(BuildContext context) {
    return LayoutBuilder(
      builder: (context, constraints) {
        final width = constraints.maxWidth;
        if (!width.isFinite || width <= 0) {
          return Column(
            crossAxisAlignment: CrossAxisAlignment.stretch,
            children: [
              for (var i = 0; i < fields.length; i++) ...[
                if (i > 0) SizedBox(height: spacing),
                fields[i].child,
              ],
            ],
          );
        }
        final shortCount = fields.where((f) => !f.fullWidth).length;
        final desired = width < 360
            ? 1
            : width < 720
            ? 2
            : 3;
        final columns = shortCount == 1
            ? desired
            : math.max(1, math.min(desired, shortCount));
        final cellWidth = columns <= 1
            ? width
            : (width - spacing * (columns - 1)) / columns;
        return Wrap(
          spacing: spacing,
          runSpacing: spacing,
          children: [
            for (final field in fields)
              SizedBox(
                width: field.fullWidth ? width : cellWidth,
                child: field.child,
              ),
          ],
        );
      },
    );
  }
}

/// A row of short numeric parameters that uses the responsive column count.
class ResponsiveFieldRow extends StatelessWidget {
  const ResponsiveFieldRow({
    super.key,
    required this.children,
    this.spacing = 12,
  });

  final List<Widget> children;
  final double spacing;

  @override
  Widget build(BuildContext context) {
    return ResponsiveFormGrid(
      spacing: spacing,
      fields: [
        for (final child in children) ResponsiveFormField(child),
      ],
    );
  }
}

/// The label + editable field row used by every applications page.
class LabelledField extends StatelessWidget {
  const LabelledField({
    super.key,
    required this.controller,
    required this.label,
    this.hint,
    this.width,
    this.onSubmitted,
    this.focusNode,
  });

  final TextEditingController controller;
  final String label;
  final String? hint;

  /// Explicit width for legacy callers; null fills the parent's width.
  final double? width;
  final VoidCallback? onSubmitted;
  final FocusNode? focusNode;

  @override
  Widget build(BuildContext context) {
    final field = TextField(
        controller: controller,
        focusNode: focusNode,
        textDirection: TextDirection.ltr,
        textAlign: TextAlign.left,
        style: const TextStyle(fontFamily: 'monospace', fontSize: OdeType.body),
        decoration: InputDecoration(
          labelText: label,
          hintText: hint,
          isDense: true,
        ),
        onSubmitted: onSubmitted == null ? null : (_) => onSubmitted!(),
    );
    return width == null ? field : SizedBox(width: width, child: field);
  }
}

/// The monospace expression input shared by the applications pages.
class ExpressionField extends StatelessWidget {
  const ExpressionField({
    super.key,
    required this.controller,
    required this.hint,
    this.onSubmitted,
    this.focusNode,
  });

  final TextEditingController controller;
  final String hint;
  final VoidCallback? onSubmitted;
  final FocusNode? focusNode;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    return TextField(
      controller: controller,
      focusNode: focusNode,
      textDirection: TextDirection.ltr,
      textAlign: TextAlign.left,
      style: const TextStyle(
        fontFamily: 'DejaVu Sans Mono',
        fontFamilyFallback: ['monospace', 'Vazirmatn'],
        fontSize: OdeType.title,
        height: 1.5,
      ),
      decoration: InputDecoration(
        hintText: hint,
        prefixIcon: Icon(Icons.edit_outlined, size: 20, color: c.muted),
      ),
      onSubmitted: onSubmitted == null ? null : (_) => onSubmitted!(),
    );
  }
}

/// The shared examples disclosure used by the module pages.
class ExampleRow extends StatelessWidget {
  const ExampleRow({
    super.key,
    required this.examples,
    required this.l10n,
    required this.onPick,
  });

  final List<String> examples;
  final L10n l10n;
  final ValueChanged<String> onPick;

  @override
  Widget build(BuildContext context) {
    return ExampleList(
      label: l10n.t(I18nKeys.ui_examples),
      entries: [for (final ex in examples) ExampleEntry(ex, () => onPick(ex))],
    );
  }
}

/// The standard error card.
class ErrorCard extends StatelessWidget {
  const ErrorCard({super.key, required this.message});

  final String message;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    return SoftCard(
      color: c.warningSoft,
      borderColor: c.warning.withValues(alpha: 0.4),
      padding: const EdgeInsets.all(16),
      child: Row(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          Icon(Icons.error_outline_rounded, color: c.warning, size: 20),
          const SizedBox(width: 10),
          Expanded(
            child: MathText(
              message,
              style: Theme.of(context).textTheme.bodyMedium,
            ),
          ),
        ],
      ),
    );
  }
}

/// Formats a real number for the axis labels and captions.
String formatReal(double v) {
  if (!v.isFinite) return v < 0 ? '−∞' : '∞';
  if (v.abs() < 1e-12) return '0';
  var s = v.toStringAsFixed(4);
  s = s.replaceFirst(RegExp(r'0+$'), '');
  s = s.replaceFirst(RegExp(r'\.$'), '');
  return s.replaceAll('-', '−');
}

/// Convert an [ExView] to a double when it is a plain scalar, else null.
double? exToDouble(ExView? e) {
  if (e == null) return null;
  return parseScalar(e.plain);
}

/// Parses a plain scalar as the input fields accept it: a decimal, a simple
/// fraction (`3/4`), the constants `pi`/`e`, `sqrt(...)`, and products,
/// quotients, powers and parentheses over those (`pi/4`, `2*pi/3`,
/// `-e^(1/2)`, `2*sqrt(2)`). Symbolic input returns null so callers can fall
/// back to the engine.
double? parseScalar(String raw) {
  final parser = _ScalarParser(raw);
  final value = parser.parse();
  return value != null && value.isFinite ? value : null;
}

class _ScalarParser {
  _ScalarParser(String text)
    : _text = text.replaceAll('−', '-').replaceAll('π', 'pi');

  final String _text;
  int _pos = 0;

  double? parse() {
    final value = _sum();
    _skipSpaces();
    return _pos == _text.length ? value : null;
  }

  double? _sum() {
    var left = _product();
    while (left != null) {
      _skipSpaces();
      if (_eat('+')) {
        final right = _product();
        if (right == null) return null;
        left = left + right;
      } else if (_eat('-')) {
        final right = _product();
        if (right == null) return null;
        left = left - right;
      } else {
        break;
      }
    }
    return left;
  }

  double? _product() {
    var left = _unary();
    while (left != null) {
      _skipSpaces();
      if (_eat('*')) {
        final right = _unary();
        if (right == null) return null;
        left = left * right;
      } else if (_eat('/')) {
        final right = _unary();
        if (right == null || right == 0) return null;
        left = left / right;
      } else {
        break;
      }
    }
    return left;
  }

  double? _power() {
    final base = _atom();
    if (base == null) return null;
    _skipSpaces();
    if (_eat('^')) {
      final exponent = _unary();
      if (exponent == null) return null;
      return math.pow(base, exponent).toDouble();
    }
    return base;
  }

  double? _unary() {
    _skipSpaces();
    if (_eat('+')) return _unary();
    if (_eat('-')) {
      final value = _unary();
      return value == null ? null : -value;
    }
    return _power();
  }

  double? _atom() {
    _skipSpaces();
    if (_eat('(')) {
      final value = _sum();
      _skipSpaces();
      if (!_eat(')')) return null;
      return value;
    }
    if (_pos >= _text.length) return null;
    final start = _pos;
    if (_isDigit(_text[_pos]) || _text[_pos] == '.') {
      while (_pos < _text.length &&
          (_isDigit(_text[_pos]) || _text[_pos] == '.')) {
        _pos++;
      }
      // Scientific notation: 1e-3.
      if (_pos < _text.length && (_text[_pos] == 'e' || _text[_pos] == 'E')) {
        final save = _pos;
        _pos++;
        if (_pos < _text.length && (_text[_pos] == '+' || _text[_pos] == '-')) {
          _pos++;
        }
        if (_pos < _text.length && _isDigit(_text[_pos])) {
          while (_pos < _text.length && _isDigit(_text[_pos])) {
            _pos++;
          }
        } else {
          _pos = save;
        }
      }
      return double.tryParse(_text.substring(start, _pos));
    }
    if (_isLetter(_text[_pos])) {
      while (_pos < _text.length && _isLetter(_text[_pos])) {
        _pos++;
      }
      final name = _text.substring(start, _pos).toLowerCase();
      if (name == 'pi') return math.pi;
      if (name == 'e') return math.e;
      if (const {
        'sqrt',
        'sin',
        'cos',
        'tan',
        'cot',
        'sec',
        'csc',
        'asin',
        'acos',
        'atan',
        'sinh',
        'cosh',
        'tanh',
        'ln',
        'log',
        'exp',
        'abs',
      }.contains(name)) {
        _skipSpaces();
        if (!_eat('(')) return null;
        final value = _sum();
        _skipSpaces();
        if (!_eat(')') || value == null) return null;
        return switch (name) {
          'sqrt' => value < 0 ? null : math.sqrt(value),
          'sin' => math.sin(value),
          'cos' => math.cos(value),
          'tan' => math.tan(value),
          'cot' => 1 / math.tan(value),
          'sec' => 1 / math.cos(value),
          'csc' => 1 / math.sin(value),
          'asin' => math.asin(value),
          'acos' => math.acos(value),
          'atan' => math.atan(value),
          'sinh' => (math.exp(value) - math.exp(-value)) / 2,
          'cosh' => (math.exp(value) + math.exp(-value)) / 2,
          'tanh' => (math.exp(value) - math.exp(-value)) /
              (math.exp(value) + math.exp(-value)),
          'ln' || 'log' => value <= 0 ? null : math.log(value),
          'exp' => math.exp(value),
          'abs' => value.abs(),
          _ => null,
        };
      }
      return null;
    }
    return null;
  }

  void _skipSpaces() {
    while (_pos < _text.length && _text[_pos].trim().isEmpty) {
      _pos++;
    }
  }

  bool _eat(String ch) {
    if (_pos < _text.length && _text[_pos] == ch) {
      _pos++;
      return true;
    }
    return false;
  }

  static bool _isDigit(String ch) =>
      ch.codeUnitAt(0) >= 48 && ch.codeUnitAt(0) <= 57;

  static bool _isLetter(String ch) {
    final code = ch.codeUnitAt(0);
    return (code >= 65 && code <= 90) || (code >= 97 && code <= 122);
  }
}

/// Chooses a symmetric plot window around the values a page cares about.
(double, double) plotWindowAround(
  Iterable<double> values, {
  double fallback = 6,
}) {
  final finite = values.where((v) => v.isFinite).toList();
  if (finite.isEmpty) return (-fallback, fallback);
  final lo = finite.reduce(math.min);
  final hi = finite.reduce(math.max);
  final span = math.max(hi - lo, 1);
  return (lo - span * 0.6, hi + span * 0.6);
}
