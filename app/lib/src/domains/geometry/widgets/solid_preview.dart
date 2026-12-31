// A schematic 3D preview of the solid-geometry workbench.
//
// The engine owns the exact formulas; this file only builds a triangle mesh
// from the same dimensions so the shape can be inspected.  The preview is
// explicitly a sketch, so every coordinate is a double and no exactness is
// claimed for the drawing itself.
import 'dart:math' as math;

import 'package:flutter/material.dart';

import '../../../shared/charts/charts.dart';
import '../../../shared/widgets/calc_widgets.dart';
import '../../../shared/i18n/l10n.dart';
import '../../../../app/shell/app_state.dart';
import '../../../shared/ui/theme.dart';
import 'view3d.dart';
import 'package:infinit/src/shared/i18n/i18n_keys.g.dart';

class SolidPreview extends StatefulWidget {
  const SolidPreview({
    super.key,
    required this.params,
    required this.l10n,
    this.height = 320,
  });

  final Map<String, dynamic> params;
  final L10n l10n;
  final double height;

  @override
  State<SolidPreview> createState() => _SolidPreviewState();
}

class _SolidPreviewState extends State<SolidPreview> {
  final _camera = Mesh3DViewController();

  @override
  void dispose() {
    _camera.dispose();
    super.dispose();
  }

  Widget _view(BuildContext context, Mesh3DData mesh, double height) {
    return Mesh3DView(
      mesh: mesh,
      colors: context.colors,
      height: height,
      graphLabel: widget.l10n.t(I18nKeys.ui_solid_preview),
      resetLabel: widget.l10n.t(I18nKeys.ui_reset_view),
      readyKey: const ValueKey('solid-preview-ready'),
      controller: _camera,
    );
  }

  @override
  Widget build(BuildContext context) {
    if (SettingsScope.maybeOf(context)?.showGraphs == false) {
      return const SizedBox.shrink();
    }
    final mesh = SolidMesh.build(widget.params);
    if (mesh == null) return const SizedBox.shrink();
    final height = responsivePlotHeight(context, widget.height);
    return PlotCard(
      title: widget.l10n.t(I18nKeys.ui_solid_preview),
      actions: [
        PlotToolbar(
          onZoomIn: () => _camera.zoomBy(1.25),
          onZoomOut: () => _camera.zoomBy(1 / 1.25),
          onReset: _camera.reset,
          resetTooltip: widget.l10n.t(I18nKeys.ui_reset_camera),
        ),
      ],
      fullscreen: (context, available) => _view(
        context,
        mesh,
        math.max(180, available),
      ),
      child: _view(context, mesh, height),
    );
  }
}

/// Builds the preview mesh for one solid.  Unknown or non-positive dimensions
/// return null: the engine rejects those inputs, so there is nothing to draw.
class SolidMesh {
  static Mesh3DData? build(Map<String, dynamic> params) {
    final solid = (params['solid'] ?? 'prism').toString().toLowerCase();
    // The workbench keeps what the reader typed so `sqrt(2)` or `pi/3` stay
    // exact, so a dimension can arrive as a string. Parse it with the full
    // scalar grammar instead of silently drawing the fallback shape.
    double? dimension(String raw) => parseScalar(raw.trim());

    double size(String key, double fallback) {
      final value = params[key];
      if (value is num && value.isFinite && value > 0) return value.toDouble();
      if (value is String) {
        final parsed = dimension(value);
        if (parsed != null && parsed > 0) return parsed;
      }
      return fallback;
    }

    final a = size('a', 3);
    final b = size('b', 4);
    final h = size('h', 5);
    final r = size('r', 2);
    final r1 = size('r1', 3);
    final r2 = size('r2', 1);
    final bigR = size('R', 5);

    final builder = _MeshBuilder();
    switch (solid) {
      case 'prism':
        _box(builder, a, b, h);
        break;
      case 'cube':
        _box(builder, a, a, a);
        break;
      case 'pyramid':
        _pyramid(builder, a, h);
        break;
      case 'frustum':
        _frustum(builder, r1, r2, h);
        break;
      case 'cylinder':
        _frustum(builder, r, r, h);
        break;
      case 'cone':
        _cone(builder, r, h);
        break;
      case 'sphere':
        _sphere(builder, r);
        break;
      case 'spherical_cap':
        _sphericalCap(builder, bigR, h);
        break;
      case 'spherical_sector':
        _sphericalSector(builder, bigR, h);
        break;
      case 'torus':
        _torus(builder, bigR, r);
        break;
      case 'tetrahedron':
        _platonic(builder, _tetrahedronVertices(a));
        break;
      case 'octahedron':
        _platonic(builder, _octahedronVertices(a));
        break;
      case 'dodecahedron':
        _platonic(builder, _dodecahedronVertices(a));
        break;
      case 'icosahedron':
        _platonic(builder, _icosahedronVertices(a));
        break;
      default:
        return null;
    }
    return builder.finish();
  }

  // ------------------------------------------------------------- polyhedra

  static void _box(_MeshBuilder b, double a, double bSize, double h) {
    final hx = a / 2;
    final hy = bSize / 2;
    final hz = h / 2;
    const origin = Vec3(0, 0, 0);
    b.quad(
      [
        Vec3(hx, -hy, -hz),
        Vec3(hx, hy, -hz),
        Vec3(hx, hy, hz),
        Vec3(hx, -hy, hz),
      ],
      origin,
    );
    b.quad(
      [
        Vec3(-hx, hy, -hz),
        Vec3(-hx, -hy, -hz),
        Vec3(-hx, -hy, hz),
        Vec3(-hx, hy, hz),
      ],
      origin,
    );
    b.quad(
      [
        Vec3(-hx, hy, -hz),
        Vec3(hx, hy, -hz),
        Vec3(hx, hy, hz),
        Vec3(-hx, hy, hz),
      ],
      origin,
    );
    b.quad(
      [
        Vec3(hx, -hy, -hz),
        Vec3(-hx, -hy, -hz),
        Vec3(-hx, -hy, hz),
        Vec3(hx, -hy, hz),
      ],
      origin,
    );
    b.quad(
      [
        Vec3(-hx, -hy, hz),
        Vec3(hx, -hy, hz),
        Vec3(hx, hy, hz),
        Vec3(-hx, hy, hz),
      ],
      origin,
    );
    b.quad(
      [
        Vec3(-hx, hy, -hz),
        Vec3(hx, hy, -hz),
        Vec3(hx, -hy, -hz),
        Vec3(-hx, -hy, -hz),
      ],
      origin,
    );
  }

  static void _pyramid(_MeshBuilder b, double a, double h) {
    final half = a / 2;
    final z0 = -h / 2;
    final z1 = h / 2;
    const origin = Vec3(0, 0, 0);
    final base = [
      Vec3(-half, -half, z0),
      Vec3(half, -half, z0),
      Vec3(half, half, z0),
      Vec3(-half, half, z0),
    ];
    final apex = Vec3(0, 0, z1);
    for (var i = 0; i < 4; i++) {
      b.triangle([base[i], base[(i + 1) % 4], apex], origin);
    }
    b.quad(base.reversed.toList(), origin);
  }

  static void _platonic(_MeshBuilder b, List<Vec3> vertices) {
    _convexHull(b, vertices);
  }

  static List<Vec3> _tetrahedronVertices(double a) {
    final s = a / (2 * math.sqrt2);
    return [
      Vec3(s, s, s),
      Vec3(s, -s, -s),
      Vec3(-s, s, -s),
      Vec3(-s, -s, s),
    ];
  }

  static List<Vec3> _octahedronVertices(double a) {
    final s = a / math.sqrt2;
    return [
      Vec3(s, 0, 0),
      Vec3(-s, 0, 0),
      Vec3(0, s, 0),
      Vec3(0, -s, 0),
      Vec3(0, 0, s),
      Vec3(0, 0, -s),
    ];
  }

  static List<Vec3> _dodecahedronVertices(double a) {
    const phi = 1.6180339887498949;
    final s = a * phi / 2;
    const inv = 1 / phi;
    final points = <Vec3>[];
    for (final x in [-1.0, 1.0]) {
      for (final y in [-1.0, 1.0]) {
        for (final z in [-1.0, 1.0]) {
          points.add(Vec3(x * s, y * s, z * s));
        }
      }
    }
    for (final y in [-1.0, 1.0]) {
      for (final z in [-1.0, 1.0]) {
        points.add(Vec3(0, y * inv * s, z * phi * s));
      }
    }
    for (final x in [-1.0, 1.0]) {
      for (final y in [-1.0, 1.0]) {
        points.add(Vec3(x * inv * s, y * phi * s, 0));
      }
    }
    for (final x in [-1.0, 1.0]) {
      for (final z in [-1.0, 1.0]) {
        points.add(Vec3(x * phi * s, 0, z * inv * s));
      }
    }
    return points;
  }

  static List<Vec3> _icosahedronVertices(double a) {
    const phi = 1.6180339887498949;
    final s = a / 2;
    final points = <Vec3>[];
    for (final y in [-1.0, 1.0]) {
      for (final z in [-1.0, 1.0]) {
        points.add(Vec3(0, y * s, z * phi * s));
        points.add(Vec3(y * s, z * phi * s, 0));
        points.add(Vec3(y * phi * s, 0, z * s));
      }
    }
    return points;
  }

  /// Extracts the supporting planes of a small convex point set and fans each
  /// face.  This keeps the Platonic solids as vertex tables without a separate
  /// face list that could disagree with them.
  static void _convexHull(_MeshBuilder b, List<Vec3> vertices) {
    final extent = vertices
        .map((v) => math.max(v.x.abs(), math.max(v.y.abs(), v.z.abs())))
        .reduce(math.max);
    final eps = 1e-7 * math.max(extent, 1.0);
    final planes = <String, _Plane>{};
    for (var i = 0; i < vertices.length; i++) {
      for (var j = i + 1; j < vertices.length; j++) {
        for (var k = j + 1; k < vertices.length; k++) {
          final normal = (vertices[j] - vertices[i])
              .cross(vertices[k] - vertices[i]);
          if (normal.length < eps) continue;
          var unit = normal.normalized;
          var offset = unit.dot(vertices[i]);
          var above = false;
          var below = false;
          for (final v in vertices) {
            final side = unit.dot(v) - offset;
            if (side > eps) above = true;
            if (side < -eps) below = true;
          }
          if (above && below) continue;
          if (above) {
            unit = unit * -1;
            offset = -offset;
          }
          final key =
              '${(unit.x * 1e6).round()},${(unit.y * 1e6).round()},'
              '${(unit.z * 1e6).round()},${(offset * 1e6).round()}';
          planes.putIfAbsent(key, () => _Plane(unit, offset));
        }
      }
    }
    for (final plane in planes.values) {
      final face = <Vec3>[];
      for (final v in vertices) {
        if ((plane.normal.dot(v) - plane.offset).abs() <= eps) face.add(v);
      }
      if (face.length < 3) continue;
      final center = face.reduce((a, c) => a + c) * (1 / face.length);
      final e1 = (face.first - center).normalized;
      final e2 = plane.normal.cross(e1).normalized;
      face.sort((p, q) {
        final a = math.atan2(
          (p - center).dot(e2),
          (p - center).dot(e1),
        );
        final b = math.atan2(
          (q - center).dot(e2),
          (q - center).dot(e1),
        );
        return a.compareTo(b);
      });
      b.flat(face, const Vec3(0, 0, 0));
    }
  }

  // ------------------------------------------------------------- round bodies

  static void _sphere(_MeshBuilder b, double radius) {
    b.grid(
      40,
      20,
      (u, v) {
        final theta = 2 * math.pi * u;
        final phi = math.pi * v;
        final s = math.sin(phi);
        return Vec3(
          radius * s * math.cos(theta),
          radius * s * math.sin(theta),
          radius * math.cos(phi),
        );
      },
      (u, v) {
        final theta = 2 * math.pi * u;
        final phi = math.pi * v;
        final s = math.sin(phi);
        return Vec3(s * math.cos(theta), s * math.sin(theta), math.cos(phi));
      },
    );
  }

  static void _sphericalCap(_MeshBuilder b, double radius, double h) {
    // h = 2R is the whole sphere (phiMax = pi), not an invalid cap.
    if (h <= 0 || h > 2 * radius) return;
    final phiMax = math.acos((radius - h) / radius);
    b.grid(
      40,
      12,
      (u, v) {
        final theta = 2 * math.pi * u;
        final phi = phiMax * v;
        final s = math.sin(phi);
        return Vec3(
          radius * s * math.cos(theta),
          radius * s * math.sin(theta),
          radius * math.cos(phi),
        );
      },
      (u, v) {
        final theta = 2 * math.pi * u;
        final phi = phiMax * v;
        final s = math.sin(phi);
        return Vec3(s * math.cos(theta), s * math.sin(theta), math.cos(phi));
      },
    );
    final capRadius = math.sqrt(math.max(0, 2 * radius * h - h * h));
    b.disk(capRadius, radius - h, 40, -1);
  }

  static void _sphericalSector(_MeshBuilder b, double radius, double h) {
    // h = 2R is the whole sphere (phiMax = pi), not an invalid sector.
    if (h <= 0 || h > 2 * radius) return;
    final phiMax = math.acos((radius - h) / radius);
    b.grid(
      40,
      12,
      (u, v) {
        final theta = 2 * math.pi * u;
        final phi = phiMax * v;
        final s = math.sin(phi);
        return Vec3(
          radius * s * math.cos(theta),
          radius * s * math.sin(theta),
          radius * math.cos(phi),
        );
      },
      (u, v) {
        final theta = 2 * math.pi * u;
        final phi = phiMax * v;
        final s = math.sin(phi);
        return Vec3(s * math.cos(theta), s * math.sin(theta), math.cos(phi));
      },
    );
    final capRadius = math.sqrt(math.max(0, 2 * radius * h - h * h));
    final z = radius - h;
    for (var i = 0; i < 40; i++) {
      final t0 = 2 * math.pi * i / 40;
      final t1 = 2 * math.pi * (i + 1) / 40;
      final p0 = Vec3(capRadius * math.cos(t0), capRadius * math.sin(t0), z);
      final p1 = Vec3(capRadius * math.cos(t1), capRadius * math.sin(t1), z);
      final normal = p0.cross(p1).normalized;
      final radial = Vec3(p0.x + p1.x, p0.y + p1.y, 0);
      b.triangleWithNormal(
        const Vec3(0, 0, 0),
        p0,
        p1,
        normal.dot(radial) < 0 ? normal * -1 : normal,
      );
    }
  }

  static void _torus(_MeshBuilder b, double major, double minor) {
    b.grid(
      48,
      24,
      (u, v) {
        final theta = 2 * math.pi * u;
        final phi = 2 * math.pi * v;
        final ring = major + minor * math.cos(phi);
        return Vec3(
          ring * math.cos(theta),
          ring * math.sin(theta),
          minor * math.sin(phi),
        );
      },
      (u, v) {
        final theta = 2 * math.pi * u;
        final phi = 2 * math.pi * v;
        return Vec3(
          math.cos(phi) * math.cos(theta),
          math.cos(phi) * math.sin(theta),
          math.sin(phi),
        );
      },
    );
  }

  static void _frustum(_MeshBuilder b, double r1, double r2, double h) {
    final z0 = -h / 2;
    final z1 = h / 2;
    b.grid(
      48,
      1,
      (u, v) {
        final theta = 2 * math.pi * u;
        final radius = r1 + (r2 - r1) * v;
        return Vec3(
          radius * math.cos(theta),
          radius * math.sin(theta),
          z0 + h * v,
        );
      },
      (u, v) {
        final theta = 2 * math.pi * u;
        final normal = Vec3(h * math.cos(theta), h * math.sin(theta), r1 - r2);
        return normal.normalized;
      },
    );
    b.disk(r1, z0, 48, -1);
    b.disk(r2, z1, 48, 1);
  }

  static void _cone(_MeshBuilder b, double radius, double h) {
    final z0 = -h / 2;
    final z1 = h / 2;
    final apex = Vec3(0, 0, z1);
    for (var i = 0; i < 48; i++) {
      final t0 = 2 * math.pi * i / 48;
      final t1 = 2 * math.pi * (i + 1) / 48;
      final p0 = Vec3(radius * math.cos(t0), radius * math.sin(t0), z0);
      final p1 = Vec3(radius * math.cos(t1), radius * math.sin(t1), z0);
      final normal = (p0 - apex).cross(p1 - apex).normalized;
      final radial = Vec3(p0.x + p1.x, p0.y + p1.y, 0);
      b.triangleWithNormal(
        apex,
        p0,
        p1,
        normal.dot(radial) < 0 ? normal * -1 : normal,
      );
    }
    b.disk(radius, z0, 48, -1);
  }
}

class _Plane {
  const _Plane(this.normal, this.offset);

  final Vec3 normal;
  final double offset;
}

class _MeshBuilder {
  final List<double> _vertices = [];
  final List<double> _normals = [];
  final List<int> _indices = [];

  int get vertexCount => _vertices.length ~/ 3;

  int _add(Vec3 p, Vec3 n) {
    _vertices.addAll([p.x, p.y, p.z]);
    _normals.addAll([n.x, n.y, n.z]);
    return vertexCount - 1;
  }

  void _tri(int a, int b, int c) => _indices.addAll([a, b, c]);

  void triangle(List<Vec3> points, Vec3 outwardFrom) {
    final normal = (points[1] - points[0])
        .cross(points[2] - points[0])
        .normalized;
    final center = points.reduce((a, b) => a + b) * (1 / points.length);
    final oriented = normal.dot(center - outwardFrom) < 0
        ? normal * -1
        : normal;
    final ids = [for (final p in points) _add(p, oriented)];
    _tri(ids[0], ids[1], ids[2]);
  }

  void triangleWithNormal(Vec3 a, Vec3 b, Vec3 c, Vec3 normal) {
    final ids = [_add(a, normal), _add(b, normal), _add(c, normal)];
    _tri(ids[0], ids[1], ids[2]);
  }

  void quad(List<Vec3> points, Vec3 outwardFrom) {
    final normal = (points[1] - points[0])
        .cross(points[2] - points[0])
        .normalized;
    final center = points.reduce((a, b) => a + b) * (1 / points.length);
    final oriented = normal.dot(center - outwardFrom) < 0
        ? normal * -1
        : normal;
    final ids = [for (final p in points) _add(p, oriented)];
    _tri(ids[0], ids[1], ids[2]);
    _tri(ids[0], ids[2], ids[3]);
  }

  void flat(List<Vec3> points, Vec3 outwardFrom) {
    final normal = (points[1] - points[0])
        .cross(points[2] - points[0])
        .normalized;
    final center = points.reduce((a, b) => a + b) * (1 / points.length);
    final oriented = normal.dot(center - outwardFrom) < 0
        ? normal * -1
        : normal;
    final ids = [for (final p in points) _add(p, oriented)];
    for (var i = 1; i + 1 < ids.length; i++) {
      _tri(ids[0], ids[i], ids[i + 1]);
    }
  }

  void disk(double radius, double z, int segments, double normalZ) {
    final normal = Vec3(0, 0, normalZ);
    final center = _add(Vec3(0, 0, z), normal);
    final first = vertexCount;
    for (var i = 0; i < segments; i++) {
      final theta = 2 * math.pi * i / segments;
      _add(
        Vec3(radius * math.cos(theta), radius * math.sin(theta), z),
        normal,
      );
    }
    for (var i = 0; i < segments; i++) {
      _tri(center, first + i, first + (i + 1) % segments);
    }
  }

  void grid(
    int nu,
    int nv,
    Vec3 Function(double u, double v) position,
    Vec3 Function(double u, double v) normal,
  ) {
    final base = vertexCount;
    final stride = nu + 1;
    for (var j = 0; j <= nv; j++) {
      final v = j / nv;
      for (var i = 0; i <= nu; i++) {
        final u = i / nu;
        _add(position(u, v), normal(u, v));
      }
    }
    for (var j = 0; j < nv; j++) {
      for (var i = 0; i < nu; i++) {
        final a = base + j * stride + i;
        final b = a + 1;
        final c = a + stride + 1;
        final d = a + stride;
        _tri(a, b, c);
        _tri(a, c, d);
      }
    }
  }

  Mesh3DData? finish() {
    if (_vertices.length < 9 || _indices.length < 3) return null;
    var xmin = double.infinity;
    var xmax = double.negativeInfinity;
    var ymin = double.infinity;
    var ymax = double.negativeInfinity;
    var zmin = double.infinity;
    var zmax = double.negativeInfinity;
    for (var i = 0; i + 2 < _vertices.length; i += 3) {
      final x = _vertices[i];
      final y = _vertices[i + 1];
      final z = _vertices[i + 2];
      xmin = math.min(xmin, x);
      xmax = math.max(xmax, x);
      ymin = math.min(ymin, y);
      ymax = math.max(ymax, y);
      zmin = math.min(zmin, z);
      zmax = math.max(zmax, z);
    }
    return Mesh3DData(
      xmin: xmin,
      xmax: xmax,
      ymin: ymin,
      ymax: ymax,
      zmin: zmin,
      zmax: zmax,
      vertices: _vertices,
      normals: _normals,
      indices: _indices,
    );
  }
}
