// A 3D view of a parametric space curve (x(t), y(t), z(t)).
import 'package:flutter/material.dart';

import '../curve3d_plot.dart';
import '../l10n.dart';
import '../native_engine.dart';
import '../theme.dart';
import '../widgets.dart';

class Curve3DPage extends StatefulWidget {
  const Curve3DPage({
    super.key,
    required this.engine,
    required this.l10n,
    this.engineError,
    this.initial,
  });

  final NativeEngine? engine;
  final String? engineError;

  /// Prefilled expression from the scanner or a home card.
  final String? initial;
  final L10n l10n;

  @override
  State<Curve3DPage> createState() => _Curve3DPageState();
}

class _Curve3DPageState extends State<Curve3DPage> {
  late final _xExpr = TextEditingController(
    text: widget.initial ?? 'cos(t)',
  );
  final _yExpr = TextEditingController(text: 'sin(t)');
  final _zExpr = TextEditingController(text: 't/4');
  final _var = TextEditingController(text: 't');
  final _t0 = TextEditingController(text: '-6.283185');
  final _t1 = TextEditingController(text: '6.283185');

  int _samples = 240;
  _Drawing? _drawing;
  String? _error;

  static const _examples = <_Example>[
    _Example('cos(t)', 'sin(t)', 't/4', -6.283185, 6.283185, 240),
    _Example('cos(t)', 'sin(t)', '0', 0, 6.283185, 240),
    _Example(
      'sin(t) + 2*sin(2*t)',
      'cos(t) - 2*cos(2*t)',
      '-sin(3*t)',
      0,
      6.283185,
      480,
    ),
    _Example('t', 't^2', '0', -2, 2, 240),
    _Example('sin(3*t)', 'sin(2*t)', 'cos(t)', 0, 6.283185, 480),
  ];

  @override
  void initState() {
    super.initState();
    _drawing = _readDrawing();
  }

  @override
  void didUpdateWidget(covariant Curve3DPage oldWidget) {
    super.didUpdateWidget(oldWidget);
    if (oldWidget.l10n.isFa != widget.l10n.isFa) {
      setState(() => _error = null);
    }
  }

  @override
  void dispose() {
    _xExpr.dispose();
    _yExpr.dispose();
    _zExpr.dispose();
    _var.dispose();
    _t0.dispose();
    _t1.dispose();
    super.dispose();
  }

  double _number(TextEditingController controller, double fallback) =>
      double.tryParse(controller.text.trim().replaceAll('\u2212', '-')) ??
      fallback;

  _Drawing _readDrawing() => _Drawing(
    xExpr: _xExpr.text.trim(),
    yExpr: _yExpr.text.trim(),
    zExpr: _zExpr.text.trim(),
    varName: _var.text.trim().isEmpty ? 't' : _var.text.trim(),
    t0: _number(_t0, -6.283185),
    t1: _number(_t1, 6.283185),
    samples: _samples,
  );

  void _draw() {
    final drawing = _readDrawing();
    if (drawing.xExpr.isEmpty ||
        drawing.yExpr.isEmpty ||
        drawing.zExpr.isEmpty) {
      setState(() => _error = widget.l10n.t('ui.enter_a_function'));
      return;
    }
    if (!(drawing.t0 < drawing.t1)) {
      setState(() => _error = widget.l10n.t('plot.empty_window'));
      return;
    }
    setState(() {
      _error = null;
      _drawing = drawing;
    });
  }

  void _useExample(_Example example) {
    _xExpr.text = example.xExpr;
    _yExpr.text = example.yExpr;
    _zExpr.text = example.zExpr;
    _t0.text = '${example.t0}';
    _t1.text = '${example.t1}';
    _samples = example.samples;
    _draw();
  }

  Widget _expressionField(
    TextEditingController controller,
    String label,
    String hint,
  ) => TextField(
    controller: controller,
    textDirection: TextDirection.ltr,
    textAlign: TextAlign.left,
    style: const TextStyle(
      fontFamily: 'DejaVu Sans Mono',
      fontFamilyFallback: ['monospace', 'Vazirmatn'],
      fontSize: 15,
      height: 1.5,
    ),
    decoration: InputDecoration(
      labelText: label,
      hintText: hint,
      isDense: true,
      prefixIcon: Icon(
        Icons.functions_rounded,
        size: 18,
        color: context.colors.muted,
      ),
    ),
    onSubmitted: (_) => _draw(),
  );

  Widget _smallField(TextEditingController controller, String label) =>
      SizedBox(
        width: 118,
        child: TextField(
          controller: controller,
          textDirection: TextDirection.ltr,
          textAlign: TextAlign.left,
          style: const TextStyle(fontFamily: 'monospace', fontSize: 14),
          decoration: InputDecoration(labelText: label, isDense: true),
          onSubmitted: (_) => _draw(),
        ),
      );

  @override
  Widget build(BuildContext context) {
    final l = widget.l10n;
    final c = context.colors;
    final drawing = _drawing;
    return Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        SoftCard(
          child: Column(
            crossAxisAlignment: CrossAxisAlignment.start,
            children: [
              PageTitle(
                tone: c.creative,
                icon: Icons.timeline_rounded,
                title: l.t('ui.curve_3d'),
                subtitle: l.t('ui.curve_3d_subtitle'),
              ),
              const SizedBox(height: 18),
              _expressionField(_xExpr, l.t('ui.curve_x'), 'cos(t)'),
              const SizedBox(height: 10),
              _expressionField(_yExpr, l.t('ui.curve_y'), 'sin(t)'),
              const SizedBox(height: 10),
              _expressionField(_zExpr, l.t('ui.curve_z'), 't/4'),
              const SizedBox(height: 12),
              Wrap(
                spacing: 10,
                runSpacing: 10,
                crossAxisAlignment: WrapCrossAlignment.center,
                children: [
                  _smallField(_var, l.t('ui.variable')),
                  _smallField(_t0, 't ${l.t('ui.window_from')}'),
                  _smallField(_t1, 't ${l.t('ui.window_to')}'),
                ],
              ),
              const SizedBox(height: 14),
              Text(
                l.t('ui.resolution'),
                style: Theme.of(context).textTheme.bodySmall,
              ),
              const SizedBox(height: 8),
              SegmentedButton<int>(
                segments: [
                  ButtonSegment(value: 120, label: Text(l.t('ui.fast'))),
                  ButtonSegment(value: 240, label: Text(l.t('ui.balanced'))),
                  ButtonSegment(value: 480, label: Text(l.t('ui.fine'))),
                  ButtonSegment(value: 960, label: Text(l.t('ui.ultra'))),
                ],
                selected: {_samples},
                showSelectedIcon: false,
                onSelectionChanged: (value) {
                  setState(() => _samples = value.first);
                  _draw();
                },
              ),
              const SizedBox(height: 14),
              Text(
                l.t('ui.examples'),
                style: Theme.of(context).textTheme.bodySmall,
              ),
              const SizedBox(height: 8),
              Wrap(
                spacing: 7,
                runSpacing: 7,
                children: [
                  for (final example in _examples)
                    ExampleChip(
                      label: example.label,
                      onTap: () => _useExample(example),
                    ),
                ],
              ),
              const SizedBox(height: 16),
              FilledButton.icon(
                onPressed: _draw,
                icon: const Icon(Icons.timeline_rounded, size: 19),
                label: Text(l.t('ui.draw_curve')),
              ),
            ],
          ),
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
                  child: MathText(
                    _error!,
                    style: Theme.of(context).textTheme.bodyMedium,
                  ),
                ),
              ],
            ),
          ),
        ],
        if (drawing != null) ...[
          const SizedBox(height: 16),
          Curve3DPlot(
            engine: widget.engine,
            xExpr: drawing.xExpr,
            yExpr: drawing.yExpr,
            zExpr: drawing.zExpr,
            l10n: l,
            varName: drawing.varName,
            t0: drawing.t0,
            t1: drawing.t1,
            samples: drawing.samples,
            title:
                'x = ${drawing.xExpr},  y = ${drawing.yExpr},  z = ${drawing.zExpr}',
          ),
        ],
      ],
    );
  }
}

class _Drawing {
  const _Drawing({
    required this.xExpr,
    required this.yExpr,
    required this.zExpr,
    required this.varName,
    required this.t0,
    required this.t1,
    required this.samples,
  });

  final String xExpr;
  final String yExpr;
  final String zExpr;
  final String varName;
  final double t0;
  final double t1;
  final int samples;
}

class _Example {
  const _Example(
    this.xExpr,
    this.yExpr,
    this.zExpr,
    this.t0,
    this.t1,
    this.samples,
  );

  final String xExpr;
  final String yExpr;
  final String zExpr;
  final double t0;
  final double t1;
  final int samples;

  String get label => '($xExpr, $yExpr, $zExpr)';
}
