enum GeomPrimKind { line, point, segment, circle }

/// One drawable primitive of the 2D geometry canvas.  Lines keep their
/// coefficients so the painter can clip them to the viewport.
class GeomPrimView {
  const GeomPrimView({
    required this.kind,
    required this.role,
    required this.dashed,
    required this.a,
    required this.b,
    required this.c,
    required this.x,
    required this.y,
    required this.x2,
    required this.y2,
    this.radius = 0,
  });

  final GeomPrimKind kind;
  final String role;
  final bool dashed;
  final double a;
  final double b;
  final double c;
  final double x;
  final double y;
  final double x2;
  final double y2;
  final double radius;

  static GeomPrimView? fromJson(dynamic value) {
    if (value is! Map) return null;
    final kind = switch (value['kind']) {
      'line' => GeomPrimKind.line,
      'segment' => GeomPrimKind.segment,
      'circle' => GeomPrimKind.circle,
      _ => GeomPrimKind.point,
    };
    return GeomPrimView(
      kind: kind,
      role: (value['role'] ?? '').toString(),
      dashed: value['dashed'] == true,
      a: (value['a'] as num?)?.toDouble() ?? 0,
      b: (value['b'] as num?)?.toDouble() ?? 0,
      c: (value['c'] as num?)?.toDouble() ?? 0,
      x: (value['x'] as num?)?.toDouble() ?? 0,
      y: (value['y'] as num?)?.toDouble() ?? 0,
      x2: (value['x2'] as num?)?.toDouble() ?? 0,
      y2: (value['y2'] as num?)?.toDouble() ?? 0,
      radius: (value['r'] as num?)?.toDouble() ?? 0,
    );
  }
}

/// The numeric drawing behind a geometry workbench.  It is separate from the
/// symbolic [SolveResult]; the exact answer never depends on it.
class GeomScene2D {
  const GeomScene2D({
    required this.ok,
    required this.error,
    required this.xmin,
    required this.xmax,
    required this.ymin,
    required this.ymax,
    required this.prims,
  });

  final bool ok;
  final String error;
  final double xmin;
  final double xmax;
  final double ymin;
  final double ymax;
  final List<GeomPrimView> prims;

  factory GeomScene2D.fromJson(Map<String, dynamic> j) => GeomScene2D(
    ok: j['ok'] == true,
    error: (j['error'] ?? '').toString(),
    xmin: (j['xmin'] as num?)?.toDouble() ?? -10,
    xmax: (j['xmax'] as num?)?.toDouble() ?? 10,
    ymin: (j['ymin'] as num?)?.toDouble() ?? -10,
    ymax: (j['ymax'] as num?)?.toDouble() ?? 10,
    prims: j['prims'] is List
        ? (j['prims'] as List)
              .map(GeomPrimView.fromJson)
              .whereType<GeomPrimView>()
              .toList(growable: false)
        : const [],
  );
}

/// JSON numbers may be `null` (native NaN), so this keeps the index alignment
/// of the sample arrays and stores NaN for missing points.
