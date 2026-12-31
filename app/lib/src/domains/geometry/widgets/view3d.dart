// Shared fixed-camera projection for the 3D graph pages.
//
// The camera is deliberately simple: a yaw around z followed by a pitch around
// the view x axis.  Both the mesh painter and the space-curve painter use it,
// so a curve and a surface drawn side by side share the same orientation.
import 'dart:math' as math;

import 'package:flutter/gestures.dart';
import 'package:flutter/material.dart';

import '../../../engine/native_engine.dart';
import '../../../shared/i18n/l10n.dart';
import '../../../shared/models/models.dart';
import '../../../shared/ui/theme.dart';
import 'package:infinit/src/shared/i18n/i18n_keys.g.dart';

/// A plot error kept as a catalogue key and its parameters so switching the
/// interface language retranslates the banner without another computation.
class PlotError {
  const PlotError(this.key, [this.args]);

  final String key;
  final Map<String, String>? args;

  String text(L10n l10n) => key.isNotEmpty && l10n.has(key)
      ? l10n.t(key, args)
      : l10n.t(I18nKeys.ui_plot_error);
}

/// Converts an engine failure into a retranslatable error; null means the
/// reader cancelled, which is not an error.
PlotError? plotFailure(Object error) {
  if (error is EngineCancelled) return null;
  if (error is EngineTimeout) {
    return PlotError(I18nKeys.ui_engine_timed_out, {
      'seconds': '${NativeEngine.timeout.inSeconds}',
    });
  }
  return const PlotError(I18nKeys.ui_engine_error);
}

class Vec3 {
  const Vec3(this.x, this.y, this.z);

  final double x;
  final double y;
  final double z;

  Vec3 operator +(Vec3 other) => Vec3(x + other.x, y + other.y, z + other.z);
  Vec3 operator -(Vec3 other) => Vec3(x - other.x, y - other.y, z - other.z);
  Vec3 operator *(double scale) => Vec3(x * scale, y * scale, z * scale);

  double dot(Vec3 other) => x * other.x + y * other.y + z * other.z;

  Vec3 cross(Vec3 other) => Vec3(
    y * other.z - z * other.y,
    z * other.x - x * other.z,
    x * other.y - y * other.x,
  );

  double get length => math.sqrt(x * x + y * y + z * z);

  Vec3 get normalized {
    final len = length;
    if (!(len > 1e-12)) return const Vec3(0, 0, 1);
    return Vec3(x / len, y / len, z / len);
  }
}

class View3D {
  View3D({
    required this.center,
    required this.radius,
    required this.size,
    this.yaw = defaultYaw,
    this.pitch = defaultPitch,
    this.zoom = 1.0,
    this.pan = Offset.zero,
  });

  final Vec3 center;
  final double radius;
  final Size size;
  final double yaw;
  final double pitch;
  final double zoom;
  final Offset pan;

  static const double defaultYaw = -0.62;
  static const double defaultPitch = 0.46;

  double get scale =>
      0.40 * math.min(size.width, size.height) / radius * zoom;

  Offset get origin =>
      Offset(size.width / 2 + pan.dx, size.height / 2 + pan.dy);

  late final double _cosYaw = math.cos(yaw);
  late final double _sinYaw = math.sin(yaw);
  late final double _cosPitch = math.cos(pitch);
  late final double _sinPitch = math.sin(pitch);

  /// Rotates a relative vector into view space: x is right, y is depth (into
  /// the screen) and z is up. The view angles are fixed for the lifetime of
  /// this object, so the cosines and sines are computed once per frame instead
  /// of once per vertex and triangle.
  Vec3 rotate(double x, double y, double z) {
    final x1 = x * _cosYaw - y * _sinYaw;
    final y1 = x * _sinYaw + y * _cosYaw;
    final y2 = y1 * _cosPitch - z * _sinPitch;
    final z2 = y1 * _sinPitch + z * _cosPitch;
    return Vec3(x1, y2, z2);
  }

  Offset project(double x, double y, double z) {
    final r = rotate(x - center.x, y - center.y, z - center.z);
    return Offset(origin.dx + r.x * scale, origin.dy - r.z * scale);
  }

  double depth(double x, double y, double z) =>
      rotate(x - center.x, y - center.y, z - center.z).y;

  static Vec3 unit(double x, double y, double z) {
    final len = math.sqrt(x * x + y * y + z * z);
    if (!(len > 1e-12)) return const Vec3(0, 0, 1);
    return Vec3(x / len, y / len, z / len);
  }

  static void drawBox(
    Canvas canvas,
    View3D view, {
    required double xmin,
    required double xmax,
    required double ymin,
    required double ymax,
    required double zmin,
    required double zmax,
    required OdeColors colors,
  }) {
    final corners = <Offset>[
      for (final z in [zmin, zmax])
        for (final y in [ymin, ymax])
          for (final x in [xmin, xmax]) view.project(x, y, z),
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
}

/// The geometry the shared mesh painter needs, independent of where the mesh
/// came from: an implicit surface, a parametric surface, or a solid preview.
class Mesh3DData {
  const Mesh3DData({
    required this.xmin,
    required this.xmax,
    required this.ymin,
    required this.ymax,
    required this.zmin,
    required this.zmax,
    required this.vertices,
    required this.normals,
    required this.indices,
    this.gaussianCurvature = const [],
    this.meanCurvature = const [],
  });

  factory Mesh3DData.fromImplicit(ImplicitMeshResult mesh) => Mesh3DData(
    xmin: mesh.xmin,
    xmax: mesh.xmax,
    ymin: mesh.ymin,
    ymax: mesh.ymax,
    zmin: mesh.zmin,
    zmax: mesh.zmax,
    vertices: mesh.vertices,
    normals: mesh.normals,
    indices: mesh.indices,
    gaussianCurvature: mesh.gaussianCurvature,
    meanCurvature: mesh.meanCurvature,
  );

  final double xmin;
  final double xmax;
  final double ymin;
  final double ymax;
  final double zmin;
  final double zmax;
  final List<double> vertices;
  final List<double> normals;
  final List<int> indices;
  final List<double> gaussianCurvature;
  final List<double> meanCurvature;

  int get vertexCount => vertices.length ~/ 3;
}

/// Which numeric curvature field colours the mesh.  [none] keeps the plain
/// shaded material.
enum CurvatureMode { none, gaussian, mean }

/// Paints a triangle mesh with back-to-front depth sorting and Lambertian
/// shading from its per-vertex normals.  No 3D package is involved, so the
/// same painter runs on every platform the app supports.
class Mesh3DPainter extends CustomPainter {
  Mesh3DPainter({
    required this.mesh,
    required this.colors,
    this.curvatureMode = CurvatureMode.none,
    this.yaw = View3D.defaultYaw,
    this.pitch = View3D.defaultPitch,
    this.zoom = 1.0,
    this.pan = Offset.zero,
  });

  final Mesh3DData mesh;
  final OdeColors colors;
  final CurvatureMode curvatureMode;
  final double yaw;
  final double pitch;
  final double zoom;
  final Offset pan;

  @override
  void paint(Canvas canvas, Size size) {
    final vertices = mesh.vertices;
    final normals = mesh.normals;
    final indices = mesh.indices;
    if (vertices.length < 9 ||
        normals.length < vertices.length ||
        indices.length < 3) {
      return;
    }
    final ex = (mesh.xmax - mesh.xmin) / 2;
    final ey = (mesh.ymax - mesh.ymin) / 2;
    final ez = (mesh.zmax - mesh.zmin) / 2;
    final radius = math.sqrt(ex * ex + ey * ey + ez * ez);
    if (!(radius > 0) || !radius.isFinite) return;
    final view = View3D(
      center: Vec3(
        (mesh.xmin + mesh.xmax) / 2,
        (mesh.ymin + mesh.ymax) / 2,
        (mesh.zmin + mesh.zmax) / 2,
      ),
      radius: radius,
      size: size,
      yaw: yaw,
      pitch: pitch,
      zoom: zoom,
      pan: pan,
    );

    final projected = List<Offset>.filled(mesh.vertexCount, Offset.zero);
    final depths = List<double>.filled(mesh.vertexCount, 0);
    for (var i = 0; i < mesh.vertexCount; i++) {
      final x = vertices[3 * i];
      final y = vertices[3 * i + 1];
      final z = vertices[3 * i + 2];
      projected[i] = view.project(x, y, z);
      depths[i] = view.depth(x, y, z);
    }

    final light = View3D.unit(-0.38, -0.55, 0.74);
    final field = curvatureMode == CurvatureMode.gaussian
        ? mesh.gaussianCurvature
        : (curvatureMode == CurvatureMode.mean
              ? mesh.meanCurvature
              : const <double>[]);
    final heatmap = field.length == mesh.vertexCount;
    var heatScale = 0.0;
    if (heatmap) {
      for (final value in field) {
        if (value.isFinite) {
          heatScale = math.max(heatScale, value.abs());
        }
      }
      if (!(heatScale > 1e-12)) heatScale = 0.0;
    }
    final triangles = <_Triangle>[];
    for (var i = 0; i + 2 < indices.length; i += 3) {
      final a = indices[i];
      final b = indices[i + 1];
      final c = indices[i + 2];
      if (a < 0 ||
          b < 0 ||
          c < 0 ||
          a >= projected.length ||
          b >= projected.length ||
          c >= projected.length) {
        continue;
      }
      final pa = projected[a];
      final pb = projected[b];
      final pc = projected[c];
      if (!pa.dx.isFinite || !pa.dy.isFinite ||
          !pb.dx.isFinite || !pb.dy.isFinite ||
          !pc.dx.isFinite || !pc.dy.isFinite) {
        continue;
      }
      final nx = (normals[3 * a] + normals[3 * b] + normals[3 * c]) / 3;
      final ny =
          (normals[3 * a + 1] + normals[3 * b + 1] + normals[3 * c + 1]) / 3;
      final nz =
          (normals[3 * a + 2] + normals[3 * b + 2] + normals[3 * c + 2]) / 3;
      final rotated = view.rotate(nx, ny, nz);
      final normal = View3D.unit(rotated.x, rotated.y, rotated.z);
      final intensity = math.max(
        0.0,
        normal.x * light.x + normal.y * light.y + normal.z * light.z,
      );
      double? curvature;
      if (heatmap) {
        final ka = field[a];
        final kb = field[b];
        final kc = field[c];
        if (ka.isFinite && kb.isFinite && kc.isFinite) {
          curvature = (ka + kb + kc) / 3;
        }
      }
      triangles.add(
        _Triangle(
          a: pa,
          b: pb,
          c: pc,
          depth: (depths[a] + depths[b] + depths[c]) / 3,
          shade: 0.34 + 0.66 * intensity,
          curvature: curvature,
        ),
      );
    }
    if (triangles.isEmpty) return;

    // The projected mesh can extend past the widget while rotated or zoomed;
    // clip it so it never paints over neighbouring widgets.
    canvas.save();
    canvas.clipRect(Offset.zero & size);

    // The camera sits on the negative depth side, so larger depth is farther.
    triangles.sort((a, b) => b.depth.compareTo(a.depth));
    final base = Color.lerp(colors.accent, colors.creative, 0.35)!;
    final path = Path();
    final paint = Paint()..style = PaintingStyle.fill;
    final neutral = Color.lerp(colors.card, colors.line, 0.45)!;
    for (final t in triangles) {
      path
        ..reset()
        ..moveTo(t.a.dx, t.a.dy)
        ..lineTo(t.b.dx, t.b.dy)
        ..lineTo(t.c.dx, t.c.dy)
        ..close();
      final curvature = t.curvature;
      if (heatmap && heatScale > 0 && curvature != null) {
        final ratio = (curvature / heatScale).clamp(-1.0, 1.0);
        final tint = ratio < 0
            ? Color.lerp(neutral, colors.info, -ratio)!
            : Color.lerp(neutral, colors.warning, ratio)!;
        paint.color = Color.lerp(colors.card, tint, 0.35 + 0.65 * t.shade)!;
      } else {
        paint.color = Color.lerp(colors.card, base, t.shade.clamp(0.0, 1.0))!;
      }
      canvas.drawPath(path, paint);
    }

    View3D.drawBox(
      canvas,
      view,
      xmin: mesh.xmin,
      xmax: mesh.xmax,
      ymin: mesh.ymin,
      ymax: mesh.ymax,
      zmin: mesh.zmin,
      zmax: mesh.zmax,
      colors: colors,
    );
    canvas.restore();
  }

  @override
  bool shouldRepaint(covariant Mesh3DPainter oldDelegate) =>
      oldDelegate.mesh != mesh ||
      oldDelegate.colors != colors ||
      oldDelegate.curvatureMode != curvatureMode ||
      oldDelegate.yaw != yaw ||
      oldDelegate.pitch != pitch ||
      oldDelegate.zoom != zoom ||
      oldDelegate.pan != pan;
}

/// External camera control for a [Mesh3DView].  A toolbar card registers
/// itself on the view so its Reset Camera and zoom buttons drive the same
/// camera that gestures move; the view remains usable without a controller.
class Mesh3DViewController extends ChangeNotifier {
  final _attachments = <_Mesh3DAttachment>[];

  _Mesh3DAttachment _attach(
    VoidCallback reset,
    void Function(double factor) zoomBy,
  ) {
    final attachment = _Mesh3DAttachment(reset, zoomBy);
    _attachments.add(attachment);
    return attachment;
  }

  void _detach(_Mesh3DAttachment attachment) {
    _attachments.remove(attachment);
  }

  bool get isAttached => _attachments.isNotEmpty;

  void reset() {
    if (_attachments.isEmpty) return;
    _attachments.last.reset();
  }

  void zoomBy(double factor) {
    if (!(factor > 0) || !factor.isFinite) return;
    if (_attachments.isEmpty) return;
    _attachments.last.zoomBy(factor);
  }
}

/// One mounted [Mesh3DView]'s registration.  Inline and fullscreen views can
/// share a controller at the same time; detaching the fullscreen copy pops
/// only its own registration and leaves the inline view in control again.
class _Mesh3DAttachment {
  _Mesh3DAttachment(this.reset, this.zoomBy);

  final VoidCallback reset;
  final void Function(double factor) zoomBy;
}

/// An interactive wrapper around [Mesh3DPainter]: one-finger drag orbits,
/// two-finger drag pans, pinch zooms, and a double tap (or the reset button)
/// returns to the fitted isometric view.
class Mesh3DView extends StatefulWidget {
  const Mesh3DView({
    super.key,
    required this.mesh,
    required this.colors,
    required this.graphLabel,
    required this.resetLabel,
    this.curvatureMode = CurvatureMode.none,
    this.height = 320,
    this.readyKey,
    this.controller,
  });

  final Mesh3DData mesh;
  final OdeColors colors;
  final String graphLabel;
  final String resetLabel;
  final CurvatureMode curvatureMode;
  final double height;
  final Key? readyKey;
  final Mesh3DViewController? controller;

  @override
  State<Mesh3DView> createState() => _Mesh3DViewState();
}

class _Mesh3DViewState extends State<Mesh3DView> {
  double _yaw = View3D.defaultYaw;
  double _pitch = View3D.defaultPitch;
  double _zoom = 1.0;
  Offset _pan = Offset.zero;
  double _startYaw = View3D.defaultYaw;
  double _startPitch = View3D.defaultPitch;
  double _startZoom = 1.0;
  Offset _startPan = Offset.zero;
  Offset _startFocal = Offset.zero;
  int _pointerCount = 0;
  _Mesh3DAttachment? _attachment;

  @override
  void initState() {
    super.initState();
    _attachController();
  }

  @override
  void didUpdateWidget(covariant Mesh3DView oldWidget) {
    super.didUpdateWidget(oldWidget);
    if (oldWidget.controller != widget.controller) {
      _detachController(oldWidget.controller);
      _attachController();
    }
  }

  @override
  void dispose() {
    _detachController(widget.controller);
    super.dispose();
  }

  void _attachController() {
    final controller = widget.controller;
    _attachment = controller?._attach(_reset, _zoomBy);
  }

  void _detachController(Mesh3DViewController? controller) {
    final attachment = _attachment;
    if (controller != null && attachment != null) {
      controller._detach(attachment);
    }
    _attachment = null;
  }

  void _zoomBy(double factor) {
    if (!mounted) return;
    setState(() {
      _zoom = (_zoom * factor).clamp(0.45, 8.0);
    });
  }

  bool get _moved =>
      _zoom != 1.0 ||
      _pan != Offset.zero ||
      _yaw != View3D.defaultYaw ||
      _pitch != View3D.defaultPitch;

  void _reset() {
    setState(() {
      _yaw = View3D.defaultYaw;
      _pitch = View3D.defaultPitch;
      _zoom = 1.0;
      _pan = Offset.zero;
    });
  }

  @override
  Widget build(BuildContext context) {
    final c = widget.colors;
    return Semantics(
      label: widget.graphLabel,
      child: SizedBox(
        height: widget.height,
        child: Stack(
          children: [
            Positioned.fill(
              child: Listener(
                onPointerSignal: (event) {
                  if (event is! PointerScrollEvent) return;
                  _zoomBy(event.scrollDelta.dy < 0 ? 1.12 : 1 / 1.12);
                },
                child: GestureDetector(
                behavior: HitTestBehavior.opaque,
                onScaleStart: (details) {
                  _pointerCount = details.pointerCount;
                  _startYaw = _yaw;
                  _startPitch = _pitch;
                  _startZoom = _zoom;
                  _startPan = _pan;
                  _startFocal = details.localFocalPoint;
                },
                onScaleUpdate: (details) {
                  if (details.pointerCount != _pointerCount) {
                    // A finger was added or lifted mid-gesture. Re-anchor to
                    // the current pose so the view does not jump when the
                    // gesture switches between rotate and zoom.
                    _pointerCount = details.pointerCount;
                    _startYaw = _yaw;
                    _startPitch = _pitch;
                    _startZoom = _zoom;
                    _startPan = _pan;
                    _startFocal = details.localFocalPoint;
                  }
                  setState(() {
                    if (details.pointerCount >= 2) {
                      _zoom = (_startZoom * details.scale).clamp(0.45, 8.0);
                      _pan =
                          _startPan + (details.localFocalPoint - _startFocal);
                    } else {
                      final dx = details.localFocalPoint.dx - _startFocal.dx;
                      final dy = details.localFocalPoint.dy - _startFocal.dy;
                      _yaw = _startYaw + dx * 0.012;
                      _pitch = (_startPitch - dy * 0.012).clamp(-1.45, 1.45);
                    }
                  });
                },
                onScaleEnd: (_) => _pointerCount = 0,
                onDoubleTap: _reset,
                child: CustomPaint(
                  key: widget.readyKey,
                  painter: Mesh3DPainter(
                    mesh: widget.mesh,
                    colors: c,
                    curvatureMode: widget.curvatureMode,
                    yaw: _yaw,
                    pitch: _pitch,
                    zoom: _zoom,
                    pan: _pan,
                  ),
                  size: Size.infinite,
                ),
              ),
              ),
            ),
            if (_moved)
              Positioned(
                top: 4,
                right: 4,
                child: Material(
                  color: c.card.withValues(alpha: 0.88),
                  shape: const CircleBorder(),
                  child: IconButton(
                    tooltip: widget.resetLabel,
                    iconSize: 18,
                    onPressed: _reset,
                    icon: const Icon(Icons.restart_alt_rounded),
                  ),
                ),
              ),
          ],
        ),
      ),
    );
  }
}

class _Triangle {
  const _Triangle({
    required this.a,
    required this.b,
    required this.c,
    required this.depth,
    required this.shade,
    this.curvature,
  });

  final Offset a;
  final Offset b;
  final Offset c;
  final double depth;
  final double shade;
  final double? curvature;
}
