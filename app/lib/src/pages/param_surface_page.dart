// A 3D view of a parametric surface (x(u, v), y(u, v), z(u, v)).
import 'package:flutter/material.dart';

import '../l10n.dart';
import '../native_engine.dart';
import '../param_surface_plot.dart';
import '../theme.dart';
import '../view3d.dart';
import '../widgets.dart';

class ParamSurfacePage extends StatefulWidget {
  const ParamSurfacePage({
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
  State<ParamSurfacePage> createState() => _ParamSurfacePageState();
}

class _ParamSurfacePageState extends State<ParamSurfacePage> {
  late final _xExpr = TextEditingController(
    text: widget.initial ?? 'sin(u)*cos(v)',
  );
  final _yExpr = TextEditingController(text: 'sin(u)*sin(v)');
  final _zExpr = TextEditingController(text: 'cos(u)');
  final _uVar = TextEditingController(text: 'u');
  final _vVar = TextEditingController(text: 'v');
  final _u0 = TextEditingController(text: '0');
  final _u1 = TextEditingController(text: '3.141593');
  final _v0 = TextEditingController(text: '0');
  final _v1 = TextEditingController(text: '6.283185');

  int _resolution = 32;
  CurvatureMode _curvatureMode = CurvatureMode.none;
  _Drawing? _drawing;
  String? _error;

  static const _examples = <_Example>[
    _Example(
      'sin(u)*cos(v)',
      'sin(u)*sin(v)',
      'cos(u)',
      0,
      3.141593,
      0,
      6.283185,
      32,
    ),
    _Example(
      '(2 + cos(u))*cos(v)',
      '(2 + cos(u))*sin(v)',
      'sin(u)',
      0,
      6.283185,
      0,
      6.283185,
      32,
    ),
    _Example('u', 'v', 'u^2 - v^2', -2, 2, -2, 2, 32),
    _Example('cos(u)', 'sin(u)', 'v', 0, 6.283185, -2, 2, 32),
    _Example('u*cos(v)', 'u*sin(v)', 'u', 0, 2, 0, 6.283185, 32),
    _Example(
      '(2 + u*cos(v/2))*cos(v)',
      '(2 + u*cos(v/2))*sin(v)',
      'u*sin(v/2)',
      -1,
      1,
      0,
      6.283185,
      48,
    ),
  ];

  @override
  void initState() {
    super.initState();
    _drawing = _readDrawing();
  }

  @override
  void didUpdateWidget(covariant ParamSurfacePage oldWidget) {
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
    _uVar.dispose();
    _vVar.dispose();
    _u0.dispose();
    _u1.dispose();
    _v0.dispose();
    _v1.dispose();
    super.dispose();
  }

  double _number(TextEditingController controller, double fallback) =>
      double.tryParse(controller.text.trim().replaceAll('\u2212', '-')) ??
      fallback;

  _Drawing _readDrawing() => _Drawing(
    xExpr: _xExpr.text.trim(),
    yExpr: _yExpr.text.trim(),
    zExpr: _zExpr.text.trim(),
    u: _uVar.text.trim().isEmpty ? 'u' : _uVar.text.trim(),
    v: _vVar.text.trim().isEmpty ? 'v' : _vVar.text.trim(),
    u0: _number(_u0, 0),
    u1: _number(_u1, 3.141593),
    v0: _number(_v0, 0),
    v1: _number(_v1, 6.283185),
    nu: _resolution,
    nv: _resolution,
  );

  void _draw() {
    final drawing = _readDrawing();
    if (drawing.xExpr.isEmpty ||
        drawing.yExpr.isEmpty ||
        drawing.zExpr.isEmpty) {
      setState(() => _error = widget.l10n.t('ui.enter_a_function'));
      return;
    }
    if (!(drawing.u0 < drawing.u1) || !(drawing.v0 < drawing.v1)) {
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
    _u0.text = '${example.u0}';
    _u1.text = '${example.u1}';
    _v0.text = '${example.v0}';
    _v1.text = '${example.v1}';
    _resolution = example.resolution;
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
                icon: Icons.grid_3x3_rounded,
                title: l.t('ui.param_surface_3d'),
                subtitle: l.t('ui.param_surface_3d_subtitle'),
              ),
              const SizedBox(height: 18),
              _expressionField(
                _xExpr,
                l.t('ui.surface_x'),
                'sin(u)*cos(v)',
              ),
              const SizedBox(height: 10),
              _expressionField(
                _yExpr,
                l.t('ui.surface_y'),
                'sin(u)*sin(v)',
              ),
              const SizedBox(height: 10),
              _expressionField(_zExpr, l.t('ui.surface_z'), 'cos(u)'),
              const SizedBox(height: 12),
              Wrap(
                spacing: 10,
                runSpacing: 10,
                crossAxisAlignment: WrapCrossAlignment.center,
                children: [
                  _smallField(_uVar, l.t('ui.variable')),
                  _smallField(_vVar, l.t('ui.variable')),
                  _smallField(_u0, 'u ${l.t('ui.window_from')}'),
                  _smallField(_u1, 'u ${l.t('ui.window_to')}'),
                  _smallField(_v0, 'v ${l.t('ui.window_from')}'),
                  _smallField(_v1, 'v ${l.t('ui.window_to')}'),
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
                  ButtonSegment(value: 16, label: Text(l.t('ui.fast'))),
                  ButtonSegment(value: 24, label: Text(l.t('ui.balanced'))),
                  ButtonSegment(value: 32, label: Text(l.t('ui.fine'))),
                  ButtonSegment(value: 48, label: Text(l.t('ui.ultra'))),
                ],
                selected: {_resolution},
                showSelectedIcon: false,
                onSelectionChanged: (value) {
                  setState(() => _resolution = value.first);
                  _draw();
                },
              ),
              const SizedBox(height: 14),
              Text(
                l.t('ui.curvature'),
                style: Theme.of(context).textTheme.bodySmall,
              ),
              const SizedBox(height: 8),
              SegmentedButton<CurvatureMode>(
                segments: [
                  ButtonSegment(
                    value: CurvatureMode.none,
                    label: Text(l.t('ui.curvature_none')),
                  ),
                  ButtonSegment(
                    value: CurvatureMode.gaussian,
                    label: Text(l.t('ui.gaussian_curvature')),
                  ),
                  ButtonSegment(
                    value: CurvatureMode.mean,
                    label: Text(l.t('ui.mean_curvature')),
                  ),
                ],
                selected: {_curvatureMode},
                showSelectedIcon: false,
                onSelectionChanged: (value) {
                  setState(() => _curvatureMode = value.first);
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
                icon: const Icon(Icons.grid_3x3_rounded, size: 19),
                label: Text(l.t('ui.draw_surface')),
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
          ParamSurfacePlot(
            engine: widget.engine,
            xExpr: drawing.xExpr,
            yExpr: drawing.yExpr,
            zExpr: drawing.zExpr,
            l10n: l,
            u: drawing.u,
            v: drawing.v,
            u0: drawing.u0,
            u1: drawing.u1,
            v0: drawing.v0,
            v1: drawing.v1,
            nu: drawing.nu,
            nv: drawing.nv,
            curvatureMode: _curvatureMode,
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
    required this.u,
    required this.v,
    required this.u0,
    required this.u1,
    required this.v0,
    required this.v1,
    required this.nu,
    required this.nv,
  });

  final String xExpr;
  final String yExpr;
  final String zExpr;
  final String u;
  final String v;
  final double u0;
  final double u1;
  final double v0;
  final double v1;
  final int nu;
  final int nv;
}

class _Example {
  const _Example(
    this.xExpr,
    this.yExpr,
    this.zExpr,
    this.u0,
    this.u1,
    this.v0,
    this.v1,
    this.resolution,
  );

  final String xExpr;
  final String yExpr;
  final String zExpr;
  final double u0;
  final double u1;
  final double v0;
  final double v1;
  final int resolution;

  String get label => '($xExpr, $yExpr, $zExpr)';
}
