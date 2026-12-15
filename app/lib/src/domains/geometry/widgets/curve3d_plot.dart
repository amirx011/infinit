// A zero-dependency 3D view for a parametric space curve.
//
// The native engine samples (x(t), y(t), z(t)); this widget projects the
// polyline with the same fixed camera as the surface viewer.  A NaN sample is
// a break, not a line through a pole.
import 'dart:math' as math;

import 'package:flutter/material.dart';

import '../../../../app/shell/app_state.dart';
import '../../../shared/i18n/l10n.dart';
import '../../../shared/models/models.dart';
import '../../../engine/native_engine.dart';
import '../../../shared/ui/theme.dart';
import 'view3d.dart';
import '../../../shared/widgets/widgets.dart';

class Curve3DPlot extends StatefulWidget {
  const Curve3DPlot({
    super.key,
    required this.engine,
    required this.xExpr,
    required this.yExpr,
    required this.zExpr,
    required this.l10n,
    this.varName = 't',
    this.t0 = 0,
    this.t1 = 6.283185307179586,
    this.samples = 240,
    this.height = 380,
    this.title,
  });

  final NativeEngine? engine;
  final String xExpr;
  final String yExpr;
  final String zExpr;
  final L10n l10n;
  final String varName;
  final double t0;
  final double t1;
  final int samples;
  final double height;
  final String? title;

  @override
  State<Curve3DPlot> createState() => _Curve3DPlotState();
}

class _Curve3DPlotState extends State<Curve3DPlot> {
  Curve3DResult? _curve;
  String? _error;
  bool _busy = false;
  int _generation = 0;

  @override
  void initState() {
    super.initState();
    // Inherited settings are not readable in initState; wait one frame, then
    // skip the isolate entirely when graphs are switched off.
    WidgetsBinding.instance.addPostFrameCallback((_) {
      if (mounted) _load();
    });
  }

  @override
  void didUpdateWidget(covariant Curve3DPlot oldWidget) {
    super.didUpdateWidget(oldWidget);
    if (oldWidget.engine != widget.engine ||
        oldWidget.xExpr != widget.xExpr ||
        oldWidget.yExpr != widget.yExpr ||
        oldWidget.zExpr != widget.zExpr ||
        oldWidget.varName != widget.varName ||
        oldWidget.t0 != widget.t0 ||
        oldWidget.t1 != widget.t1 ||
        oldWidget.samples != widget.samples) {
      _load();
    }
  }

  String _errorText(String code) {
    return code.isNotEmpty && widget.l10n.has(code)
        ? widget.l10n.t(code)
        : widget.l10n.t('ui.plot_error');
  }

  Future<void> _load() async {
    if (!mounted || SettingsScope.maybeOf(context)?.showGraphs == false) {
      return;
    }
    final engine = widget.engine;
    final generation = ++_generation;
    if (engine == null) {
      setState(() {
        _busy = false;
        _curve = null;
        _error = widget.l10n.t(
          'ui.the_native_engine_is_not_loaded_so_the_curve_c',
        );
      });
      return;
    }
    setState(() {
      _busy = true;
      _error = null;
    });
    try {
      final curve = await engine.curve3DAsync(
        widget.xExpr,
        yExpr: widget.yExpr,
        zExpr: widget.zExpr,
        varName: widget.varName,
        t0: widget.t0,
        t1: widget.t1,
        samples: widget.samples,
      );
      if (!mounted || generation != _generation) return;
      setState(() {
        _busy = false;
        _curve = curve.ok ? curve : null;
        _error = curve.ok ? null : _errorText(curve.error);
      });
    } catch (e) {
      if (!mounted || generation != _generation) return;
      setState(() {
        _busy = false;
        _curve = null;
        _error = engineFailureMessage(e, widget.l10n);
      });
    }
  }

  @override
  Widget build(BuildContext context) {
    if (SettingsScope.maybeOf(context)?.showGraphs == false) {
      return const SizedBox.shrink();
    }
    final c = context.colors;
    final curve = _curve;
    final points = curve == null || curve.curves.isEmpty
        ? 0
        : curve.curves.first.pointCount;
    return Container(
      decoration: BoxDecoration(
        color: c.card,
        borderRadius: BorderRadius.circular(22),
        border: Border.all(color: c.line),
      ),
      padding: const EdgeInsets.all(18),
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.stretch,
        children: [
          if (widget.title != null) ...[
            Row(
              children: [
                Container(
                  width: 3,
                  height: 17,
                  decoration: BoxDecoration(
                    color: c.creative,
                    borderRadius: BorderRadius.circular(4),
                  ),
                ),
                const SizedBox(width: 9),
                Expanded(
                  child: MathText(
                    widget.title!,
                    style: Theme.of(
                      context,
                    ).textTheme.titleMedium?.copyWith(fontSize: 14),
                  ),
                ),
              ],
            ),
            const SizedBox(height: 12),
          ],
          if (_busy)
            SizedBox(
              height: widget.height,
              child: Center(
                child: SizedBox(
                  width: 26,
                  height: 26,
                  child: CircularProgressIndicator(
                    strokeWidth: 2.4,
                    color: c.accent,
                  ),
                ),
              ),
            )
          else if (_error != null)
            SizedBox(
              height: widget.height,
              child: Center(
                child: ErrorBanner(
                  title: widget.l10n.t('ui.could_not_draw_the_plot'),
                  message: _error!,
                  hint: widget.l10n.t('ui.try_a_smaller_interval'),
                  onRetry: _load,
                  retryLabel: widget.l10n.t('ui.try_again'),
                ),
              ),
            )
          else if (curve != null) ...[
            Semantics(
              label: widget.l10n.t('ui.graph'),
              child: SizedBox(
                height: widget.height,
                child: CustomPaint(
                  key: const ValueKey('curve3d-ready'),
                  painter: Curve3DPainter(curve: curve, colors: c),
                  size: Size.infinite,
                ),
              ),
            ),
            const SizedBox(height: 10),
            Row(
              children: [
                Icon(Icons.timeline_rounded, size: 15, color: c.muted),
                const SizedBox(width: 6),
                Expanded(
                  child: Text(
                    widget.l10n.t('ui.curve_points', {'n': '$points'}),
                    style: Theme.of(context).textTheme.bodySmall,
                  ),
                ),
              ],
            ),
          ],
        ],
      ),
    );
  }
}

class Curve3DPainter extends CustomPainter {
  Curve3DPainter({required this.curve, required this.colors});

  final Curve3DResult curve;
  final OdeColors colors;

  @override
  void paint(Canvas canvas, Size size) {
    if (curve.curves.isEmpty) return;
    final ex = (curve.xmax - curve.xmin) / 2;
    final ey = (curve.ymax - curve.ymin) / 2;
    final ez = (curve.zmax - curve.zmin) / 2;
    final radius = math.sqrt(ex * ex + ey * ey + ez * ez);
    if (!(radius > 0) || !radius.isFinite) return;
    final view = View3D(
      center: Vec3(
        (curve.xmin + curve.xmax) / 2,
        (curve.ymin + curve.ymax) / 2,
        (curve.zmin + curve.zmax) / 2,
      ),
      radius: radius,
      size: size,
    );

    View3D.drawBox(
      canvas,
      view,
      xmin: curve.xmin,
      xmax: curve.xmax,
      ymin: curve.ymin,
      ymax: curve.ymax,
      zmin: curve.zmin,
      zmax: curve.zmax,
      colors: colors,
    );

    final glow = Paint()
      ..style = PaintingStyle.stroke
      ..strokeCap = StrokeCap.round
      ..strokeJoin = StrokeJoin.round
      ..strokeWidth = 6
      ..color = colors.accent.withValues(alpha: 0.18);
    final line = Paint()
      ..style = PaintingStyle.stroke
      ..strokeCap = StrokeCap.round
      ..strokeJoin = StrokeJoin.round
      ..strokeWidth = 2.2
      ..color = colors.accent;

    for (final series in curve.curves) {
      final count = [
        series.xs.length,
        series.ys.length,
        series.zs.length,
      ].reduce((a, b) => a < b ? a : b);
      if (count < 2) continue;
      final path = Path();
      var open = false;
      Offset? first;
      Offset? last;
      for (var i = 0; i < count; i++) {
        final x = series.xs[i];
        final y = series.ys[i];
        final z = series.zs[i];
        if (!x.isFinite || !y.isFinite || !z.isFinite) {
          open = false;
          continue;
        }
        final p = view.project(x, y, z);
        if (!open) {
          path.moveTo(p.dx, p.dy);
          open = true;
          first ??= p;
        } else {
          path.lineTo(p.dx, p.dy);
        }
        last = p;
      }
      canvas.drawPath(path, glow);
      canvas.drawPath(path, line);
      for (final end in [first, last]) {
        if (end == null) continue;
        canvas.drawCircle(end, 3, Paint()..color = colors.creative);
      }
    }
  }

  @override
  bool shouldRepaint(covariant Curve3DPainter oldDelegate) =>
      oldDelegate.curve != curve || oldDelegate.colors != colors;
}
