import 'dart:math' as math;

// A zero-dependency 3D view for a parametric surface P(u, v).
//
// The native engine triangulates the patch; this widget projects it with the
// shared fixed camera and paints the triangles back to front.
import 'package:flutter/material.dart';

import '../../../../app/shell/app_state.dart';
import '../../../shared/i18n/l10n.dart';
import '../../../shared/models/models.dart';
import '../../../engine/native_engine.dart';
import '../../../shared/ui/theme.dart';
import 'view3d.dart';
import '../../../shared/charts/charts.dart';
import '../../../shared/widgets/widgets.dart';
import '../../../shared/ui/design.dart';
import 'package:infinit/src/shared/i18n/i18n_keys.g.dart';

class ParamSurfacePlot extends StatefulWidget {
  const ParamSurfacePlot({
    super.key,
    required this.engine,
    required this.xExpr,
    required this.yExpr,
    required this.zExpr,
    required this.l10n,
    this.u = 'u',
    this.v = 'v',
    this.u0 = 0,
    this.u1 = 6.283185307179586,
    this.v0 = 0,
    this.v1 = 6.283185307179586,
    this.nu = 32,
    this.nv = 32,
    this.height = 380,
    this.title,
    this.curvatureMode = CurvatureMode.none,
  });

  final NativeEngine? engine;
  final String xExpr;
  final String yExpr;
  final String zExpr;
  final L10n l10n;
  final String u;
  final String v;
  final double u0;
  final double u1;
  final double v0;
  final double v1;
  final int nu;
  final int nv;
  final double height;
  final String? title;
  final CurvatureMode curvatureMode;

  @override
  State<ParamSurfacePlot> createState() => _ParamSurfacePlotState();
}

class _ParamSurfacePlotState extends State<ParamSurfacePlot> {
  final _camera = Mesh3DViewController();
  ImplicitMeshResult? _mesh;
  PlotError? _error;
  bool _busy = false;
  int _generation = 0;

  @override
  void dispose() {
    _camera.dispose();
    super.dispose();
  }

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
  void didUpdateWidget(covariant ParamSurfacePlot oldWidget) {
    super.didUpdateWidget(oldWidget);
    if (oldWidget.engine != widget.engine ||
        oldWidget.xExpr != widget.xExpr ||
        oldWidget.yExpr != widget.yExpr ||
        oldWidget.zExpr != widget.zExpr ||
        oldWidget.u != widget.u ||
        oldWidget.v != widget.v ||
        oldWidget.u0 != widget.u0 ||
        oldWidget.u1 != widget.u1 ||
        oldWidget.v0 != widget.v0 ||
        oldWidget.v1 != widget.v1 ||
        oldWidget.nu != widget.nu ||
        oldWidget.nv != widget.nv ||
        oldWidget.curvatureMode != widget.curvatureMode) {
      _load();
    }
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
        _mesh = null;
        _error = const PlotError(
          I18nKeys.ui_the_native_engine_is_not_loaded_so_the_surface_c,
        );
      });
      return;
    }
    setState(() {
      _busy = true;
      _error = null;
    });
    try {
      final mesh = await engine.paramSurfaceAsync(
        widget.xExpr,
        yExpr: widget.yExpr,
        zExpr: widget.zExpr,
        u: widget.u.trim().isEmpty ? 'u' : widget.u.trim(),
        v: widget.v.trim().isEmpty ? 'v' : widget.v.trim(),
        u0: widget.u0,
        u1: widget.u1,
        v0: widget.v0,
        v1: widget.v1,
        nu: widget.nu,
        nv: widget.nv,
        curvature: widget.curvatureMode != CurvatureMode.none,
      );
      if (!mounted || generation != _generation) return;
      setState(() {
        _busy = false;
        _mesh = mesh.ok ? mesh : null;
        _error = mesh.ok ? null : PlotError(mesh.error);
      });
    } catch (e) {
      if (!mounted || generation != _generation) return;
      setState(() {
        _busy = false;
        _mesh = null;
        _error = plotFailure(e);
      });
    }
  }

  Widget _curvatureLegend(ImplicitMeshResult mesh) {
    final c = context.colors;
    final field = widget.curvatureMode == CurvatureMode.gaussian
        ? mesh.gaussianCurvature
        : mesh.meanCurvature;
    var lo = double.infinity;
    var hi = -double.infinity;
    for (final value in field) {
      if (!value.isFinite) continue;
      if (value < lo) lo = value;
      if (value > hi) hi = value;
    }
    if (!lo.isFinite || !hi.isFinite) return const SizedBox.shrink();
    final scale = lo.abs() > hi.abs() ? lo.abs() : hi.abs();
    final label = widget.curvatureMode == CurvatureMode.gaussian
        ? widget.l10n.t(I18nKeys.ui_gaussian_curvature)
        : widget.l10n.t(I18nKeys.ui_mean_curvature);
    final neutral = Color.lerp(c.card, c.line, 0.45)!;
    return Padding(
      padding: const EdgeInsets.only(top: 10),
      child: Row(
        children: [
          MathText(
            label,
            interactive: false,
            style: Theme.of(context).textTheme.bodySmall,
          ),
          const SizedBox(width: 10),
          Expanded(
            child: Container(
              height: 8,
              decoration: BoxDecoration(
                borderRadius: BorderRadius.circular(4),
                gradient: LinearGradient(colors: [c.info, neutral, c.warning]),
              ),
            ),
          ),
          const SizedBox(width: 10),
          Text(
            '-${scale.toStringAsFixed(3)} … ${scale.toStringAsFixed(3)}',
            style: Theme.of(context).textTheme.bodySmall,
          ),
        ],
      ),
    );
  }

  @override
  Widget build(BuildContext context) {
    if (SettingsScope.maybeOf(context)?.showGraphs == false) {
      return const SizedBox.shrink();
    }
    final c = context.colors;
    final mesh = _mesh;
    final error = _error?.text(widget.l10n);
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
          Row(
            children: [
              Container(
                width: 3,
                height: 17,
                decoration: BoxDecoration(
                  color: c.accent,
                  borderRadius: BorderRadius.circular(4),
                ),
              ),
              const SizedBox(width: 9),
              Expanded(
                child: MathText(
                  widget.title ?? widget.l10n.t(I18nKeys.ui_graph),
                  style: Theme.of(context).textTheme.titleMedium
                      ?.copyWith(fontSize: OdeType.body),
                ),
              ),
              if (mesh != null)
                PlotToolbar(
                  onZoomIn: () => _camera.zoomBy(1.25),
                  onZoomOut: () => _camera.zoomBy(1 / 1.25),
                  onReset: _camera.reset,
                  resetTooltip: widget.l10n.t(I18nKeys.ui_reset_camera),
                  onFullscreen: () => showPlotFullscreen(
                    context,
                    title: widget.title ?? widget.l10n.t(I18nKeys.ui_graph),
                    builder: (context, available) => Mesh3DView(
                      mesh: Mesh3DData.fromImplicit(mesh),
                      colors: context.colors,
                      height: math.max(180, available),
                      graphLabel: widget.l10n.t(I18nKeys.ui_graph),
                      resetLabel: widget.l10n.t(I18nKeys.ui_reset_view),
                      controller: _camera,
                    ),
                  ),
                ),
            ],
          ),
          const SizedBox(height: 12),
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
          else if (error != null)
            SizedBox(
              height: widget.height,
              child: Center(
                child: ErrorBanner(
                  title: widget.l10n.t(I18nKeys.ui_could_not_draw_the_plot),
                  message: error,
                  hint: widget.l10n.t(I18nKeys.ui_try_a_smaller_interval),
                  onRetry: _load,
                  retryLabel: widget.l10n.t(I18nKeys.ui_try_again),
                ),
              ),
            )
          else if (mesh != null) ...[
            Mesh3DView(
              mesh: Mesh3DData.fromImplicit(mesh),
              colors: c,
              height: widget.height,
              graphLabel: widget.l10n.t(I18nKeys.ui_graph),
              resetLabel: widget.l10n.t(I18nKeys.ui_reset_view),
              curvatureMode: widget.curvatureMode,
              readyKey: const ValueKey('param-surface-ready'),
              controller: _camera,
            ),
            const SizedBox(height: 10),
            Row(
              children: [
                Icon(Icons.change_history_rounded, size: 15, color: c.muted),
                const SizedBox(width: 6),
                Expanded(
                  child: Text(
                    widget.l10n.t(I18nKeys.ui_param_triangles, {
                      'n': '${mesh.triangleCount}',
                    }),
                    style: Theme.of(context).textTheme.bodySmall,
                  ),
                ),
              ],
            ),
            _curvatureLegend(mesh),
          ],
        ],
      ),
    );
  }
}
