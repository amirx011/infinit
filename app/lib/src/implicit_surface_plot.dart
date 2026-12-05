// A zero-dependency 3D view for implicit surfaces F(x, y, z) = 0.
//
// The native engine meshes the surface; this file projects the triangles with
// a fixed isometric camera and paints them back to front with Lambertian
// shading.  No 3D package is involved, so the same painter runs on every
// platform the app supports.
import 'dart:math' as math;

import 'package:flutter/material.dart';

import 'app_state.dart';
import 'l10n.dart';
import 'models.dart';
import 'native_engine.dart';
import 'theme.dart';
import 'widgets.dart';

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
  ImplicitMeshResult? _mesh;
  String? _error;
  bool _busy = false;
  int _generation = 0;

  @override
  void initState() {
    super.initState();
    _load();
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

  String _errorText(String code) {
    return code.isNotEmpty && widget.l10n.has(code)
        ? widget.l10n.t(code)
        : widget.l10n.t('ui.plot_error');
  }

  Future<void> _load() async {
    final engine = widget.engine;
    final generation = ++_generation;
    if (engine == null) {
      setState(() {
        _busy = false;
        _mesh = null;
        _error = widget.l10n.t(
          'ui.the_native_engine_is_not_loaded_so_the_surface_c',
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
        _error = mesh.ok ? null : _errorText(mesh.error);
      });
    } catch (e) {
      if (!mounted || generation != _generation) return;
      setState(() {
        _busy = false;
        _mesh = null;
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
    final mesh = _mesh;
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
                    color: c.accent,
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
          else if (mesh != null) ...[
            Semantics(
              label: widget.l10n.t('ui.graph'),
              child: SizedBox(
                height: widget.height,
                child: CustomPaint(
                  key: const ValueKey('implicit-surface-ready'),
                  painter: _ImplicitSurfacePainter(mesh: mesh, colors: c),
                  size: Size.infinite,
                ),
              ),
            ),
            const SizedBox(height: 10),
            Row(
              children: [
                Icon(Icons.change_history_rounded, size: 15, color: c.muted),
                const SizedBox(width: 6),
                Expanded(
                  child: Text(
                    widget.l10n.t('ui.implicit_triangles', {
                      'n': '${mesh.triangleCount}',
                    }),
                    style: Theme.of(context).textTheme.bodySmall,
                  ),
                ),
                if (mesh.capped)
                  Flexible(
                    child: Text(
                      widget.l10n.t('ui.implicit_mesh_capped'),
                      style: Theme.of(
                        context,
                      ).textTheme.bodySmall?.copyWith(color: c.warning),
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

class _ImplicitSurfacePainter extends CustomPainter {
  _ImplicitSurfacePainter({required this.mesh, required this.colors});

  final ImplicitMeshResult mesh;
  final OdeColors colors;

  static const double _yaw = -0.62;
  static const double _pitch = 0.46;

  @override
  void paint(Canvas canvas, Size size) {
    final vertices = mesh.vertices;
    final normals = mesh.normals;
    final indices = mesh.indices;
    if (vertices.length < 9 || normals.length < vertices.length || indices.length < 3) {
      return;
    }
    final cx = (mesh.xmin + mesh.xmax) / 2;
    final cy = (mesh.ymin + mesh.ymax) / 2;
    final cz = (mesh.zmin + mesh.zmax) / 2;
    final ex = (mesh.xmax - mesh.xmin) / 2;
    final ey = (mesh.ymax - mesh.ymin) / 2;
    final ez = (mesh.zmax - mesh.zmin) / 2;
    final radius = math.sqrt(ex * ex + ey * ey + ez * ez);
    if (!(radius > 0) || !radius.isFinite) return;

    final cosYaw = math.cos(_yaw);
    final sinYaw = math.sin(_yaw);
    final cosPitch = math.cos(_pitch);
    final sinPitch = math.sin(_pitch);
    final scale = 0.40 * math.min(size.width, size.height) / radius;
    final origin = Offset(size.width / 2, size.height / 2);

    Offset project(double x, double y, double z) {
      final rx = x - cx;
      final ry = y - cy;
      final rz = z - cz;
      final x1 = rx * cosYaw - ry * sinYaw;
      final y1 = rx * sinYaw + ry * cosYaw;
      final z2 = y1 * sinPitch + rz * cosPitch;
      return Offset(origin.dx + x1 * scale, origin.dy - z2 * scale);
    }

    double depthOf(double x, double y, double z) {
      final rx = x - cx;
      final ry = y - cy;
      final y1 = rx * sinYaw + ry * cosYaw;
      return y1 * cosPitch - (z - cz) * sinPitch;
    }

    final projected = List<Offset>.filled(mesh.vertexCount, Offset.zero);
    final depths = List<double>.filled(mesh.vertexCount, 0);
    for (var i = 0; i < mesh.vertexCount; i++) {
      final x = vertices[3 * i];
      final y = vertices[3 * i + 1];
      final z = vertices[3 * i + 2];
      projected[i] = project(x, y, z);
      depths[i] = depthOf(x, y, z);
    }

    final light = _unit(-0.38, -0.55, 0.74);
    final triangles = <_Triangle>[];
    for (var i = 0; i + 2 < indices.length; i += 3) {
      final a = indices[i];
      final b = indices[i + 1];
      final c = indices[i + 2];
      if (a < 0 || b < 0 || c < 0 || a >= projected.length || b >= projected.length || c >= projected.length) {
        continue;
      }
      final nx = (normals[3 * a] + normals[3 * b] + normals[3 * c]) / 3;
      final ny = (normals[3 * a + 1] + normals[3 * b + 1] + normals[3 * c + 1]) / 3;
      final nz = (normals[3 * a + 2] + normals[3 * b + 2] + normals[3 * c + 2]) / 3;
      final x1 = nx * cosYaw - ny * sinYaw;
      final y1 = nx * sinYaw + ny * cosYaw;
      final y2 = y1 * cosPitch - nz * sinPitch;
      final z2 = y1 * sinPitch + nz * cosPitch;
      final normal = _unit(x1, y2, z2);
      final intensity = math.max(0.0, normal.dx * light.dx + normal.dy * light.dy + normal.dz * light.dz);
      triangles.add(
        _Triangle(
          a: projected[a],
          b: projected[b],
          c: projected[c],
          depth: (depths[a] + depths[b] + depths[c]) / 3,
          shade: 0.34 + 0.66 * intensity,
        ),
      );
    }
    if (triangles.isEmpty) return;

    // The camera sits on the negative depth side, so larger depth is farther.
    triangles.sort((a, b) => b.depth.compareTo(a.depth));
    final base = Color.lerp(colors.accent, colors.creative, 0.35)!;
    final path = Path();
    final paint = Paint()..style = PaintingStyle.fill;
    for (final t in triangles) {
      path
        ..reset()
        ..moveTo(t.a.dx, t.a.dy)
        ..lineTo(t.b.dx, t.b.dy)
        ..lineTo(t.c.dx, t.c.dy)
        ..close();
      paint.color = Color.lerp(colors.card, base, t.shade.clamp(0.0, 1.0))!;
      canvas.drawPath(path, paint);
    }

    _drawBox(canvas, project);
  }

  void _drawBox(Canvas canvas, Offset Function(double, double, double) project) {
    final corners = <Offset>[
      for (final z in [mesh.zmin, mesh.zmax])
        for (final y in [mesh.ymin, mesh.ymax])
          for (final x in [mesh.xmin, mesh.xmax]) project(x, y, z),
    ];
    const edges = <(int, int)>[
      (0, 1), (2, 3), (4, 5), (6, 7),
      (0, 2), (1, 3), (4, 6), (5, 7),
      (0, 4), (1, 5), (2, 6), (3, 7),
    ];
    final paint = Paint()
      ..style = PaintingStyle.stroke
      ..strokeWidth = 1
      ..color = colors.line.withValues(alpha: 0.55);
    for (final (a, b) in edges) {
      canvas.drawLine(corners[a], corners[b], paint);
    }
  }

  static _Vec3 _unit(double x, double y, double z) {
    final len = math.sqrt(x * x + y * y + z * z);
    if (!(len > 1e-12)) return const _Vec3(0, 0, 1);
    return _Vec3(x / len, y / len, z / len);
  }

  @override
  bool shouldRepaint(covariant _ImplicitSurfacePainter oldDelegate) =>
      oldDelegate.mesh != mesh || oldDelegate.colors != colors;
}

class _Triangle {
  const _Triangle({
    required this.a,
    required this.b,
    required this.c,
    required this.depth,
    required this.shade,
  });

  final Offset a;
  final Offset b;
  final Offset c;
  final double depth;
  final double shade;
}

class _Vec3 {
  const _Vec3(this.dx, this.dy, this.dz);

  final double dx;
  final double dy;
  final double dz;
}
