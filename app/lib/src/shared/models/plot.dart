import 'values.dart';

class IntervalView {
  const IntervalView({
    required this.lo,
    required this.hi,
    required this.loInfinite,
    required this.hiInfinite,
    required this.loOpen,
    required this.hiOpen,
  });

  final double lo;
  final double hi;
  final bool loInfinite;
  final bool hiInfinite;
  final bool loOpen;
  final bool hiOpen;

  bool contains(double v) {
    final above = loInfinite || (loOpen ? v > lo : v >= lo);
    final below = hiInfinite || (hiOpen ? v < hi : v <= hi);
    return above && below;
  }

  static IntervalView? fromJson(dynamic value) {
    if (value is! Map) return null;
    double number(dynamic v, double fallback) =>
        v is num ? v.toDouble() : fallback;
    return IntervalView(
      lo: number(value['lo'], double.negativeInfinity),
      hi: number(value['hi'], double.infinity),
      loInfinite: value['lo_inf'] == true,
      hiInfinite: value['hi_inf'] == true,
      loOpen: value['lo_open'] != false,
      hiOpen: value['hi_open'] != false,
    );
  }
}

class SampleResult {
  const SampleResult({
    required this.ok,
    required this.error,
    required this.xs,
    required this.ys,
  });

  final bool ok;
  final String error;
  final List<double> xs;
  final List<double> ys;

  factory SampleResult.fromJson(Map<String, dynamic> j) => SampleResult(
    ok: j['ok'] == true,
    error: (j['error'] ?? '').toString(),
    xs: doubleList(j['xs']),
    ys: doubleList(j['ys']),
  );
}

class DomainResult {
  const DomainResult({
    required this.ok,
    required this.error,
    required this.kind,
    required this.domain,
    required this.range,
    required this.holes,
    required this.asymptotes,
    required this.rangeHoles,
    required this.xs,
    required this.ys,
    required this.rangeUnboundedBelow,
    required this.rangeUnboundedAbove,
    required this.splitAtZero,
  });

  final bool ok;
  final String error;
  final String kind;
  final List<IntervalView> domain;
  final List<IntervalView> range;
  final List<double> holes;
  final List<double> asymptotes;
  final List<double> rangeHoles;
  final List<double> xs;
  final List<double> ys;
  final bool rangeUnboundedBelow;
  final bool rangeUnboundedAbove;
  final bool splitAtZero;

  factory DomainResult.fromJson(Map<String, dynamic> j) => DomainResult(
    ok: j['ok'] == true,
    error: (j['error'] ?? '').toString(),
    kind: (j['kind'] ?? 'polynomial').toString(),
    domain: intervalList(j['domain']),
    range: intervalList(j['range']),
    holes: doubleList(j['holes']),
    asymptotes: doubleList(j['asymptotes']),
    rangeHoles: doubleList(j['range_holes']),
    xs: doubleList(j['xs']),
    ys: doubleList(j['ys']),
    rangeUnboundedBelow: j['range_unbounded_below'] == true,
    rangeUnboundedAbove: j['range_unbounded_above'] == true,
    splitAtZero: j['split_at_zero'] == true,
  );
}

class FieldCurveView {
  const FieldCurveView({
    required this.icX,
    required this.icY,
    required this.xs,
    required this.ys,
  });

  final double icX;
  final double icY;
  final List<double> xs;
  final List<double> ys;

  static FieldCurveView? fromJson(dynamic value) {
    if (value is! Map) return null;
    return FieldCurveView(
      icX: (value['ic_x'] as num?)?.toDouble() ?? 0,
      icY: (value['ic_y'] as num?)?.toDouble() ?? 0,
      xs: doubleList(value['xs']),
      ys: doubleList(value['ys']),
    );
  }
}

class FieldResult {
  const FieldResult({
    required this.ok,
    required this.error,
    required this.rhs,
    required this.rhsLatex,
    required this.xmin,
    required this.xmax,
    required this.ymin,
    required this.ymax,
    required this.cols,
    required this.rows,
    required this.slopes,
    required this.curves,
  });

  final bool ok;
  final String error;
  final String rhs;
  final String rhsLatex;
  final double xmin;
  final double xmax;
  final double ymin;
  final double ymax;
  final int cols;
  final int rows;

  /// Row-major slopes; NaN marks a singular point.
  final List<List<double>> slopes;
  final List<FieldCurveView> curves;

  factory FieldResult.fromJson(Map<String, dynamic> j) => FieldResult(
    ok: j['ok'] == true,
    error: (j['error'] ?? '').toString(),
    rhs: (j['rhs'] ?? '').toString(),
    rhsLatex: (j['rhs_latex'] ?? '').toString(),
    xmin: (j['xmin'] as num?)?.toDouble() ?? -6,
    xmax: (j['xmax'] as num?)?.toDouble() ?? 6,
    ymin: (j['ymin'] as num?)?.toDouble() ?? -6,
    ymax: (j['ymax'] as num?)?.toDouble() ?? 6,
    cols: (j['cols'] as num?)?.toInt() ?? 0,
    rows: (j['rows'] as num?)?.toInt() ?? 0,
    slopes: j['slopes'] is List
        ? (j['slopes'] as List)
              .whereType<List>()
              .map((row) => doubleList(row))
              .toList(growable: false)
        : const [],
    curves: j['curves'] is List
        ? (j['curves'] as List)
              .map(FieldCurveView.fromJson)
              .whereType<FieldCurveView>()
              .toList(growable: false)
        : const [],
  );
}

class TrajectoryCurveView {
  const TrajectoryCurveView({
    required this.x0,
    required this.y0,
    required this.xs,
    required this.ys,
  });

  final double x0;
  final double y0;
  final List<double> xs;
  final List<double> ys;

  static TrajectoryCurveView? fromJson(dynamic value) {
    if (value is! Map) return null;
    return TrajectoryCurveView(
      x0: (value['x0'] as num?)?.toDouble() ?? 0,
      y0: (value['y0'] as num?)?.toDouble() ?? 0,
      xs: doubleList(value['xs']),
      ys: doubleList(value['ys']),
    );
  }
}

class TrajectoryResult {
  const TrajectoryResult({
    required this.ok,
    required this.error,
    required this.rhs,
    required this.rhsLatex,
    required this.order,
    required this.xmin,
    required this.xmax,
    required this.curves,
  });

  final bool ok;
  final String error;
  final String rhs;
  final String rhsLatex;
  final int order;
  final double xmin;
  final double xmax;
  final List<TrajectoryCurveView> curves;

  factory TrajectoryResult.fromJson(Map<String, dynamic> j) => TrajectoryResult(
    ok: j['ok'] == true,
    error: (j['error'] ?? '').toString(),
    rhs: (j['rhs'] ?? '').toString(),
    rhsLatex: (j['rhs_latex'] ?? '').toString(),
    order: (j['order'] as num?)?.toInt() ?? 2,
    xmin: (j['xmin'] as num?)?.toDouble() ?? -6,
    xmax: (j['xmax'] as num?)?.toDouble() ?? 6,
    curves: j['curves'] is List
        ? (j['curves'] as List)
              .map(TrajectoryCurveView.fromJson)
              .whereType<TrajectoryCurveView>()
              .toList(growable: false)
        : const [],
  );
}

class SurfaceResult {
  const SurfaceResult({
    required this.ok,
    required this.error,
    required this.xmin,
    required this.xmax,
    required this.ymin,
    required this.ymax,
    required this.nx,
    required this.ny,
    required this.zs,
  });

  final bool ok;
  final String error;
  final double xmin;
  final double xmax;
  final double ymin;
  final double ymax;
  final int nx;
  final int ny;

  /// Row-major grid; NaN marks an undefined sample.
  final List<List<double>> zs;

  factory SurfaceResult.fromJson(Map<String, dynamic> j) => SurfaceResult(
    ok: j['ok'] == true,
    error: (j['error'] ?? '').toString(),
    xmin: (j['xmin'] as num?)?.toDouble() ?? -4,
    xmax: (j['xmax'] as num?)?.toDouble() ?? 4,
    ymin: (j['ymin'] as num?)?.toDouble() ?? -4,
    ymax: (j['ymax'] as num?)?.toDouble() ?? 4,
    nx: (j['nx'] as num?)?.toInt() ?? 0,
    ny: (j['ny'] as num?)?.toInt() ?? 0,
    zs: j['zs'] is List
        ? (j['zs'] as List)
              .whereType<List>()
              .map(doubleList)
              .toList(growable: false)
        : const [],
  );
}

/// The triangle mesh behind an implicit surface F(x, y, z) = 0.
class ImplicitMeshResult {
  const ImplicitMeshResult({
    required this.ok,
    required this.error,
    required this.xmin,
    required this.xmax,
    required this.ymin,
    required this.ymax,
    required this.zmin,
    required this.zmax,
    required this.nx,
    required this.ny,
    required this.nz,
    required this.capped,
    required this.vertices,
    required this.normals,
    required this.indices,
    this.nu = 0,
    this.nv = 0,
    this.uClosed = false,
    this.vClosed = false,
    this.curvatureNumeric = false,
    this.gaussianCurvature = const [],
    this.meanCurvature = const [],
  });

  final bool ok;
  final String error;
  final double xmin;
  final double xmax;
  final double ymin;
  final double ymax;
  final double zmin;
  final double zmax;
  final int nx;
  final int ny;
  final int nz;
  final bool capped;

  /// Parametric grids report their own counts and seam flags; the implicit
  /// mesher leaves them at zero.
  final int nu;
  final int nv;
  final bool uClosed;
  final bool vClosed;

  /// Numeric K/H per vertex for a heat map.  Empty unless the caller asked
  /// the engine for curvature; NaN marks an undefined grid point.
  final bool curvatureNumeric;
  final List<double> gaussianCurvature;
  final List<double> meanCurvature;

  /// Flat xyz triples; [normals] has the same length.
  final List<double> vertices;
  final List<double> normals;

  /// Triangle corners, three entries per triangle.
  final List<int> indices;

  int get vertexCount => vertices.length ~/ 3;
  int get triangleCount => indices.length ~/ 3;

  factory ImplicitMeshResult.fromJson(Map<String, dynamic> j) =>
      ImplicitMeshResult(
        ok: j['ok'] == true,
        error: (j['error'] ?? '').toString(),
        xmin: (j['xmin'] as num?)?.toDouble() ?? -4,
        xmax: (j['xmax'] as num?)?.toDouble() ?? 4,
        ymin: (j['ymin'] as num?)?.toDouble() ?? -4,
        ymax: (j['ymax'] as num?)?.toDouble() ?? 4,
        zmin: (j['zmin'] as num?)?.toDouble() ?? -4,
        zmax: (j['zmax'] as num?)?.toDouble() ?? 4,
        nx: (j['nx'] as num?)?.toInt() ?? 0,
        ny: (j['ny'] as num?)?.toInt() ?? 0,
        nz: (j['nz'] as num?)?.toInt() ?? 0,
        capped: j['capped'] == true,
        vertices: doubleList(j['vertices']),
        normals: doubleList(j['normals']),
        indices: j['indices'] is List
            ? (j['indices'] as List)
                  .whereType<num>()
                  .map((e) => e.toInt())
                  .toList(growable: false)
            : const [],
        nu: (j['nu'] as num?)?.toInt() ?? 0,
        nv: (j['nv'] as num?)?.toInt() ?? 0,
        uClosed: j['u_closed'] == true,
        vClosed: j['v_closed'] == true,
        curvatureNumeric: j['curvature_numeric'] == true,
        gaussianCurvature: doubleList(j['gaussian_curvature']),
        meanCurvature: doubleList(j['mean_curvature']),
      );
}

/// One sampled parametric curve.  A NaN sample is a deliberate break: the
/// painter must not connect across a pole.
class Curve3DSeries {
  const Curve3DSeries({
    required this.role,
    required this.numericOnly,
    required this.ts,
    required this.xs,
    required this.ys,
    required this.zs,
  });

  final String role;
  final bool numericOnly;
  final List<double> ts;
  final List<double> xs;
  final List<double> ys;
  final List<double> zs;

  int get pointCount => xs.length;

  factory Curve3DSeries.fromJson(Map<String, dynamic> j) => Curve3DSeries(
    role: (j['role'] ?? 'primary').toString(),
    numericOnly: j['numeric_only'] == true,
    ts: doubleList(j['ts']),
    xs: doubleList(j['xs']),
    ys: doubleList(j['ys']),
    zs: doubleList(j['zs']),
  );
}

class Curve3DResult {
  const Curve3DResult({
    required this.ok,
    required this.error,
    required this.xmin,
    required this.xmax,
    required this.ymin,
    required this.ymax,
    required this.zmin,
    required this.zmax,
    required this.curves,
  });

  final bool ok;
  final String error;
  final double xmin;
  final double xmax;
  final double ymin;
  final double ymax;
  final double zmin;
  final double zmax;
  final List<Curve3DSeries> curves;

  factory Curve3DResult.fromJson(Map<String, dynamic> j) => Curve3DResult(
    ok: j['ok'] == true,
    error: (j['error'] ?? '').toString(),
    xmin: (j['xmin'] as num?)?.toDouble() ?? -5,
    xmax: (j['xmax'] as num?)?.toDouble() ?? 5,
    ymin: (j['ymin'] as num?)?.toDouble() ?? -5,
    ymax: (j['ymax'] as num?)?.toDouble() ?? 5,
    zmin: (j['zmin'] as num?)?.toDouble() ?? -5,
    zmax: (j['zmax'] as num?)?.toDouble() ?? 5,
    curves: j['curves'] is List
        ? (j['curves'] as List)
              .whereType<Map<String, dynamic>>()
              .map(Curve3DSeries.fromJson)
              .toList(growable: false)
        : const [],
  );
}

List<IntervalView> intervalList(dynamic value) {
  if (value is! List) return const [];
  return value
      .map(IntervalView.fromJson)
      .whereType<IntervalView>()
      .toList(growable: false);
}
