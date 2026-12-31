// A 3D view of an implicit surface F(x, y, z) = 0.
import 'package:flutter/material.dart';

import '../widgets/implicit_surface_plot.dart';
import '../../../shared/i18n/l10n.dart';
import '../../../engine/native_engine.dart';
import '../../../shared/ui/theme.dart';
import '../../../shared/widgets/widgets.dart';
import '../../../shared/ui/design.dart';
import 'package:infinit/src/shared/i18n/i18n_keys.g.dart';

class ImplicitSurfacePage extends StatefulWidget {
  const ImplicitSurfacePage({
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
  State<ImplicitSurfacePage> createState() => _ImplicitSurfacePageState();
}

class _ImplicitSurfacePageState extends State<ImplicitSurfacePage> {
  late final _input = TextEditingController(
    text: widget.initial ?? 'x^2 + y^2 + z^2 - 4',
  );
  final _xv = TextEditingController(text: 'x');
  final _yv = TextEditingController(text: 'y');
  final _zv = TextEditingController(text: 'z');
  final _xmin = TextEditingController(text: '-3');
  final _xmax = TextEditingController(text: '3');
  final _ymin = TextEditingController(text: '-3');
  final _ymax = TextEditingController(text: '3');
  final _zmin = TextEditingController(text: '-3');
  final _zmax = TextEditingController(text: '3');

  int _resolution = 32;
  _Drawing? _drawing;
  String? _error;

  static const _examples = <_Example>[
    _Example('x^2 + y^2 + z^2 - 4', -3, 3, -3, 3, -3, 3, 32),
    _Example(
      '(x^2 + y^2 + z^2 + 3)^2 - 16*(x^2 + y^2)',
      -4,
      4,
      -4,
      4,
      -4,
      4,
      40,
    ),
    _Example('z - (x^2 - y^2)', -2, 2, -2, 2, -2, 2, 24),
    _Example('x*y*z - 1', -2, 2, -2, 2, -2, 2, 32),
    _Example('z', -2, 2, -2, 2, -2, 2, 24),
  ];

  @override
  void initState() {
    super.initState();
    _drawing = _readDrawing();
  }

  @override
  void didUpdateWidget(covariant ImplicitSurfacePage oldWidget) {
    super.didUpdateWidget(oldWidget);
    if (oldWidget.l10n.isFa != widget.l10n.isFa) {
      setState(() => _error = null);
    }
  }

  @override
  void dispose() {
    _input.dispose();
    _xv.dispose();
    _yv.dispose();
    _zv.dispose();
    _xmin.dispose();
    _xmax.dispose();
    _ymin.dispose();
    _ymax.dispose();
    _zmin.dispose();
    _zmax.dispose();
    super.dispose();
  }

  double _number(TextEditingController controller, double fallback) =>
      double.tryParse(controller.text.trim().replaceAll('\u2212', '-')) ??
      fallback;

  _Drawing _readDrawing() => _Drawing(
    expression: _input.text.trim(),
    x: _xv.text.trim().isEmpty ? 'x' : _xv.text.trim(),
    y: _yv.text.trim().isEmpty ? 'y' : _yv.text.trim(),
    z: _zv.text.trim().isEmpty ? 'z' : _zv.text.trim(),
    xmin: _number(_xmin, -3),
    xmax: _number(_xmax, 3),
    ymin: _number(_ymin, -3),
    ymax: _number(_ymax, 3),
    zmin: _number(_zmin, -3),
    zmax: _number(_zmax, 3),
    resolution: _resolution,
  );

  void _draw() {
    final drawing = _readDrawing();
    if (drawing.expression.isEmpty) {
      setState(() => _error = widget.l10n.t(I18nKeys.ui_enter_a_function));
      return;
    }
    if (!drawing.xmin.isFinite ||
        !drawing.xmax.isFinite ||
        !drawing.ymin.isFinite ||
        !drawing.ymax.isFinite ||
        !drawing.zmin.isFinite ||
        !drawing.zmax.isFinite ||
        !(drawing.xmin < drawing.xmax) ||
        !(drawing.ymin < drawing.ymax) ||
        !(drawing.zmin < drawing.zmax)) {
      setState(() => _error = widget.l10n.t(I18nKeys.plot_empty_window));
      return;
    }
    setState(() {
      _error = null;
      _drawing = drawing;
    });
  }

  void _useExample(_Example example) {
    _input.text = example.expression;
    _xv.text = 'x';
    _yv.text = 'y';
    _zv.text = 'z';
    _xmin.text = '${example.xmin}';
    _xmax.text = '${example.xmax}';
    _ymin.text = '${example.ymin}';
    _ymax.text = '${example.ymax}';
    _zmin.text = '${example.zmin}';
    _zmax.text = '${example.zmax}';
    _resolution = example.resolution;
    _draw();
  }

  Widget _axisField(TextEditingController controller, String label) => SizedBox(
    width: 108,
    child: TextField(
      controller: controller,
      textDirection: TextDirection.ltr,
      textAlign: TextAlign.left,
      style: const TextStyle(fontFamily: 'monospace', fontSize: OdeType.body),
      decoration: InputDecoration(labelText: label, isDense: true),
      onSubmitted: (_) => _draw(),
    ),
  );

  Widget _variableField(TextEditingController controller, String label) =>
      SizedBox(
        width: 92,
        child: TextField(
          controller: controller,
          textDirection: TextDirection.ltr,
          textAlign: TextAlign.left,
          style: const TextStyle(
            fontFamily: 'monospace',
            fontSize: OdeType.body,
          ),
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
                icon: Icons.view_in_ar_rounded,
                title: l.t(I18nKeys.ui_implicit_surface),
                subtitle: l.t(I18nKeys.ui_implicit_surface_subtitle),
              ),
              const SizedBox(height: 18),
              TextField(
                controller: _input,
                textDirection: TextDirection.ltr,
                textAlign: TextAlign.left,
                style: const TextStyle(
                  fontFamily: 'DejaVu Sans Mono',
                  fontFamilyFallback: ['monospace', 'Vazirmatn'],
                  fontSize: OdeType.title,
                  height: 1.5,
                ),
                decoration: InputDecoration(
                  labelText: l.t(I18nKeys.ui_expression),
                  hintText: 'x^2 + y^2 + z^2 - 4',
                  prefixIcon: Icon(
                    Icons.functions_rounded,
                    size: 20,
                    color: c.muted,
                  ),
                ),
                onSubmitted: (_) => _draw(),
              ),
              const SizedBox(height: 12),
              Wrap(
                spacing: 10,
                runSpacing: 10,
                crossAxisAlignment: WrapCrossAlignment.center,
                children: [
                  _variableField(_xv, l.t(I18nKeys.ui_variable)),
                  _variableField(_yv, l.t(I18nKeys.ui_variable)),
                  _variableField(_zv, l.t(I18nKeys.ui_variable)),
                ],
              ),
              const SizedBox(height: 12),
              Wrap(
                spacing: 10,
                runSpacing: 10,
                children: [
                  _axisField(_xmin, 'x ${l.t(I18nKeys.ui_window_from)}'),
                  _axisField(_xmax, 'x ${l.t(I18nKeys.ui_window_to)}'),
                  _axisField(_ymin, 'y ${l.t(I18nKeys.ui_window_from)}'),
                  _axisField(_ymax, 'y ${l.t(I18nKeys.ui_window_to)}'),
                  _axisField(_zmin, 'z ${l.t(I18nKeys.ui_window_from)}'),
                  _axisField(_zmax, 'z ${l.t(I18nKeys.ui_window_to)}'),
                ],
              ),
              const SizedBox(height: 14),
              Text(
                l.t(I18nKeys.ui_resolution),
                style: Theme.of(context).textTheme.bodySmall,
              ),
              const SizedBox(height: 8),
              ChoicePicker<int>(
                options: [
                  (16, l.t(I18nKeys.ui_fast)),
                  (24, l.t(I18nKeys.ui_balanced)),
                  (32, l.t(I18nKeys.ui_fine)),
                  (48, l.t(I18nKeys.ui_ultra)),
                ],
                selected: _resolution,
                onSelected: (value) {
                  setState(() => _resolution = value);
                  _draw();
                },
              ),
              const SizedBox(height: 14),
              ExampleList(
                label: l.t(I18nKeys.ui_examples),
                entries: [
                  for (final example in _examples)
                    ExampleEntry(
                      example.expression,
                      () => _useExample(example),
                    ),
                ],
              ),
              const SizedBox(height: 16),
              FilledButton.icon(
                onPressed: _draw,
                icon: const Icon(Icons.view_in_ar_rounded, size: 19),
                label: Text(l.t(I18nKeys.ui_draw_surface)),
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
          ImplicitSurfacePlot(
            engine: widget.engine,
            expression: drawing.expression,
            l10n: l,
            x: drawing.x,
            y: drawing.y,
            z: drawing.z,
            xmin: drawing.xmin,
            xmax: drawing.xmax,
            ymin: drawing.ymin,
            ymax: drawing.ymax,
            zmin: drawing.zmin,
            zmax: drawing.zmax,
            resolution: drawing.resolution,
            title: drawing.expression,
          ),
        ],
      ],
    );
  }
}

class _Drawing {
  const _Drawing({
    required this.expression,
    required this.x,
    required this.y,
    required this.z,
    required this.xmin,
    required this.xmax,
    required this.ymin,
    required this.ymax,
    required this.zmin,
    required this.zmax,
    required this.resolution,
  });

  final String expression;
  final String x;
  final String y;
  final String z;
  final double xmin;
  final double xmax;
  final double ymin;
  final double ymax;
  final double zmin;
  final double zmax;
  final int resolution;
}

class _Example {
  const _Example(
    this.expression,
    this.xmin,
    this.xmax,
    this.ymin,
    this.ymax,
    this.zmin,
    this.zmax,
    this.resolution,
  );

  final String expression;
  final double xmin;
  final double xmax;
  final double ymin;
  final double ymax;
  final double zmin;
  final double zmax;
  final int resolution;
}
