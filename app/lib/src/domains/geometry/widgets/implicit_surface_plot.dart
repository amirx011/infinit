import 'dart:math' as math;

// A zero-dependency 3D view for implicit surfaces F(x, y, z) = 0.
//
// The native engine meshes the surface; this file projects the triangles with
// a fixed isometric camera and paints them back to front with Lambertian
// shading.  No 3D package is involved, so the same painter runs on every
// platform the app supports.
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

class ImplicitSurfacePlot extends StatefulWidget {
  const ImplicitSurfacePlot({
    super.key,
    required this.engine,
    required this.expression,
    required this.l10n,
    this.x = 'x',
    this.y = 'y',
    this.z = 'z',
    this.xmin = -4,
    this.xmax = 4,
    this.ymin = -4,
    this.ymax = 4,
    this.zmin = -4,
    this.zmax = 4,
    this.resolution = 32,
    this.height = 380,
    this.title,
  });

  final NativeEngine? engine;
  final String expression;
  final L10n l10n;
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
  final double height;
  final String? title;

  @override
  State<ImplicitSurfacePlot> createState() => _ImplicitSurfacePlotState();
}

class _ImplicitSurfacePlotState extends State<ImplicitSurfacePlot> {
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
  void didUpdateWidget(covariant ImplicitSurfacePlot oldWidget) {
    super.didUpdateWidget(oldWidget);
    if (oldWidget.engine != widget.engine ||
        oldWidget.expression != widget.expression ||
        oldWidget.x != widget.x ||
        oldWidget.y != widget.y ||
        oldWidget.z != widget.z ||
        oldWidget.xmin != widget.xmin ||
        oldWidget.xmax != widget.xmax ||
        oldWidget.ymin != widget.ymin ||
        oldWidget.ymax != widget.ymax ||
        oldWidget.zmin != widget.zmin ||
        oldWidget.zmax != widget.zmax ||
        oldWidget.resolution != widget.resolution) {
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
      final mesh = await engine.implicitSurfaceAsync(
        widget.expression,
        x: widget.x.trim().isEmpty ? 'x' : widget.x.trim(),
        y: widget.y.trim().isEmpty ? 'y' : widget.y.trim(),
        z: widget.z.trim().isEmpty ? 'z' : widget.z.trim(),
        xmin: widget.xmin,
        xmax: widget.xmax,
        ymin: widget.ymin,
        ymax: widget.ymax,
        zmin: widget.zmin,
        zmax: widget.zmax,
        n: widget.resolution,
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
              readyKey: const ValueKey('implicit-surface-ready'),
              controller: _camera,
            ),
            const SizedBox(height: 10),
            Row(
              children: [
                Icon(Icons.change_history_rounded, size: 15, color: c.muted),
                const SizedBox(width: 6),
                Expanded(
                  child: Text(
                    widget.l10n.t(I18nKeys.ui_implicit_triangles, {
                      'n': '${mesh.triangleCount}',
                    }),
                    style: Theme.of(context).textTheme.bodySmall,
                  ),
                ),
                if (mesh.capped)
                  Flexible(
                    child: Text(
                      widget.l10n.t(I18nKeys.ui_implicit_mesh_capped),
                      style: Theme.of(context).textTheme.bodySmall
                          ?.copyWith(color: c.warning),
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
