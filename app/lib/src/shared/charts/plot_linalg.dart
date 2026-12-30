part of 'charts.dart';

/// Geometric diagrams for the advanced linear-algebra workbenches.
///
/// The pictures are schematic: they carry the geometry of the decomposition
/// (unit circle, ellipse, shear grid, condition contours, Krylov vectors,
/// singular spectrum, L-curve, stabilizing field and the complex branch cut)
/// without re-deriving the numerical answer in Dart.
class LinalgTopicChart extends StatelessWidget {
  const LinalgTopicChart({
    super.key,
    required this.family,
    required this.params,
    this.height = 300,
  });

  final String family;
  final Map<String, dynamic> params;
  final double height;

  @override
  Widget build(BuildContext context) {
    if (SettingsScope.maybeOf(context)?.showGraphs == false) {
      return const SizedBox.shrink();
    }
    final c = context.colors;
    return ZoomableDiagramCard(
      height: height,
      builder: (context, chartHeight) => Container(
        height: chartHeight,
        decoration: BoxDecoration(
          color: c.cardAlt,
          borderRadius: BorderRadius.circular(16),
          border: Border.all(color: c.line),
        ),
        clipBehavior: Clip.antiAlias,
        child: CustomPaint(
          painter: _LinalgDiagramPainter(
            family: family,
            params: params,
            colors: c,
          ),
          size: Size.infinite,
        ),
      ),
    );
  }
}

class _LinalgDiagramPainter extends CustomPainter {
  _LinalgDiagramPainter({
    required this.family,
    required this.params,
    required this.colors,
  });

  final String family;
  final Map<String, dynamic> params;
  final OdeColors colors;

  static const _dash = <double>[5, 4];

  @override
  void paint(Canvas canvas, Size size) {
    final area = Rect.fromLTRB(
      size.width * 0.04,
      size.height * 0.07,
      size.width * 0.96,
      size.height * 0.93,
    );
    if (area.width <= 20 || area.height <= 20) return;
    switch (family) {
      case 'complex_hermitian':
        _complexHermitian(canvas, area);
      case 'schur_polar':
        _schurPolar(canvas, area);
      case 'generalized_eigen':
        _generalizedEigen(canvas, area);
      case 'jordan':
        _jordan(canvas, area);
      case 'preconditioning':
        _preconditioning(canvas, area);
      case 'krylov':
        _krylov(canvas, area);
      case 'low_rank':
        _lowRank(canvas, area);
      case 'regularization':
        _regularization(canvas, area);
      case 'matrix_equations':
        _matrixEquations(canvas, area);
      case 'matrix_functions':
        _matrixFunctions(canvas, area);
    }
  }

  Paint _stroke(Color color, {double width = 1.4}) {
    final paint = Paint()
      ..color = color
      ..strokeWidth = width
      ..style = PaintingStyle.stroke
      ..strokeCap = StrokeCap.round;
    return paint;
  }

  void _arrow(
    Canvas canvas,
    Offset from,
    Offset to,
    Color color, {
    double width = 1.6,
    double head = 7,
  }) {
    final paint = _stroke(color, width: width);
    canvas.drawLine(from, to, paint);
    final delta = to - from;
    final len = delta.distance;
    if (len <= 0.01) return;
    final unit = delta / len;
    final normal = Offset(-unit.dy, unit.dx);
    final tip = to;
    final left = tip - unit * head + normal * (head * 0.45);
    final right = tip - unit * head - normal * (head * 0.45);
    final path = Path()
      ..moveTo(tip.dx, tip.dy)
      ..lineTo(left.dx, left.dy)
      ..lineTo(right.dx, right.dy)
      ..close();
    canvas.drawPath(path, Paint()..color = color);
  }

  void _label(
    Canvas canvas,
    String text,
    Offset at, {
    Color? color,
    double fontSize = OdeType.micro,
    bool alignRight = false,
    bool alignCenter = false,
  }) {
    final painter = TextPainter(
      text: TextSpan(
        text: text,
        style: TextStyle(
          color: color ?? colors.muted,
          fontSize: fontSize,
          fontWeight: FontWeight.w500,
        ),
      ),
      textDirection: TextDirection.ltr,
    )..layout();
    var offset = at;
    if (alignRight) offset = Offset(at.dx - painter.width, at.dy);
    if (alignCenter) {
      offset = Offset(at.dx - painter.width / 2, at.dy - painter.height / 2);
    }
    painter.paint(canvas, offset);
  }

  void _grid(Canvas canvas, Rect area, {int divisions = 8}) {
    final line = _stroke(colors.line.withValues(alpha: 0.55), width: 0.8);
    for (var i = 0; i <= divisions; i++) {
      final t = i / divisions;
      final x = area.left + t * area.width;
      final y = area.top + t * area.height;
      canvas.drawLine(Offset(x, area.top), Offset(x, area.bottom), line);
      canvas.drawLine(Offset(area.left, y), Offset(area.right, y), line);
    }
  }

  Offset _origin(Rect area) => area.center;

  void _axes(Canvas canvas, Rect area, {bool grid = true}) {
    if (grid) _grid(canvas, area);
    final axis = _stroke(colors.muted.withValues(alpha: 0.65), width: 1.0);
    canvas.drawLine(
      Offset(area.left, area.center.dy),
      Offset(area.right, area.center.dy),
      axis,
    );
    canvas.drawLine(
      Offset(area.center.dx, area.top),
      Offset(area.center.dx, area.bottom),
      axis,
    );
    _label(canvas, 'x', Offset(area.right - 10, area.center.dy + 4));
    _label(canvas, 'y', Offset(area.center.dx + 5, area.top + 2));
  }

  Path _ellipsePath(
    Offset center,
    double rx,
    double ry, {
    double rotation = 0,
  }) {
    final path = Path();
    const steps = 96;
    for (var i = 0; i < steps; i++) {
      final t = 2 * math.pi * i / steps;
      final x = rx * math.cos(t);
      final y = ry * math.sin(t);
      final px = center.dx + x * math.cos(rotation) - y * math.sin(rotation);
      final py = center.dy + x * math.sin(rotation) + y * math.cos(rotation);
      if (i == 0) {
        path.moveTo(px, py);
      } else {
        path.lineTo(px, py);
      }
    }
    path.close();
    return path;
  }

  void _dashedPath(Canvas canvas, Path path, Paint paint) {
    for (final metric in path.computeMetrics()) {
      var distance = 0.0;
      var draw = true;
      while (distance < metric.length) {
        final next = math.min(
          distance + (draw ? _dash[0] : _dash[1]),
          metric.length,
        );
        if (draw) {
          canvas.drawPath(metric.extractPath(distance, next), paint);
        }
        distance = next;
        draw = !draw;
      }
    }
  }

  // ------------------------------------------------------ phase 1
  void _complexHermitian(Canvas canvas, Rect area) {
    _axes(canvas, area, grid: false);
    final origin = _origin(area);
    final radius = math.min(area.width, area.height) * 0.34;
    final circle = _ellipsePath(origin, radius, radius);
    _dashedPath(canvas, circle, _stroke(colors.muted, width: 1.1));
    _label(
      canvas,
      '|z| = 1',
      origin + Offset(radius * 0.55, -radius * 0.85),
      color: colors.muted,
    );

    // Orthogonal eigenbasis of a Hermitian operator.
    final angle = -math.pi / 7;
    final e1 = Offset(math.cos(angle), math.sin(angle));
    final e2 = Offset(-math.sin(angle), math.cos(angle));
    _arrow(
      canvas,
      origin - e1 * radius * 1.25,
      origin + e1 * radius * 1.25,
      colors.accent,
      width: 2.0,
    );
    _arrow(
      canvas,
      origin - e2 * radius * 1.1,
      origin + e2 * radius * 1.1,
      colors.accentAlt,
      width: 2.0,
    );
    _label(
      canvas,
      'λ₁',
      origin + e1 * radius * 1.25 + const Offset(5, -12),
      color: colors.accent,
    );
    _label(
      canvas,
      'λ₂',
      origin + e2 * radius * 1.1 + const Offset(5, -12),
      color: colors.accentAlt,
    );

    // A unit-modulus rotation and its reflection.
    final z = origin + Offset(math.cos(-0.7), math.sin(-0.7)) * radius;
    final iz =
        origin +
        Offset(math.cos(-0.7 + math.pi / 2), math.sin(-0.7 + math.pi / 2)) *
            radius;
    _arrow(canvas, origin, z, colors.info, width: 1.8);
    _arrow(canvas, origin, iz, colors.creative, width: 1.8);
    canvas.drawCircle(z, 4, Paint()..color = colors.info);
    canvas.drawCircle(iz, 4, Paint()..color = colors.creative);
    _label(canvas, 'z', z + const Offset(6, -14), color: colors.info);
    _label(canvas, 'iz', iz + const Offset(6, -14), color: colors.creative);
  }

  // ------------------------------------------------------ phase 2
  void _schurPolar(Canvas canvas, Rect area) {
    final operation = params['operation']?.toString() ?? 'schur';
    if (operation == 'schur') {
      // A flag of invariant subspaces: rotation followed by triangular shear.
      _axes(canvas, area);
      final origin = _origin(area);
      final r = math.min(area.width, area.height) * 0.32;
      final e1 = Offset(math.cos(0.25), math.sin(0.25));
      final e2 = Offset(-math.sin(0.25), math.cos(0.25));
      final p1 = origin + e1 * r;
      final p2 = origin + e2 * r;
      final quad = Path()
        ..moveTo(origin.dx, origin.dy)
        ..lineTo(p1.dx, p1.dy)
        ..lineTo((p1 + p2).dx, (p1 + p2).dy)
        ..lineTo(p2.dx, p2.dy)
        ..close();
      canvas.drawPath(
        quad,
        Paint()..color = colors.accentSoft.withValues(alpha: 0.75),
      );
      canvas.drawPath(quad, _stroke(colors.accent, width: 1.6));
      _arrow(canvas, origin, p1 * 1.15, colors.accent, width: 1.8);
      _arrow(canvas, origin, p2 * 1.15, colors.accentAlt, width: 1.8);
      _label(
        canvas,
        'Q',
        p1 * 1.15 + const Offset(6, -8),
        color: colors.accent,
      );
      _label(
        canvas,
        'T',
        (p1 + p2) * 0.55 + const Offset(8, -10),
        color: colors.accentAlt,
      );
      _label(
        canvas,
        'A = Q T Qᴴ',
        Offset(area.left + 8, area.bottom - 18),
        color: colors.muted,
      );
      return;
    }
    // Polar decomposition: unit circle -> stretch ellipse -> rotated ellipse.
    final centers = [
      Offset(area.left + area.width * 0.18, area.center.dy),
      Offset(area.left + area.width * 0.50, area.center.dy),
      Offset(area.left + area.width * 0.82, area.center.dy),
    ];
    final radius = math.min(area.width * 0.11, area.height * 0.30);
    _dashedPath(
      canvas,
      _ellipsePath(centers[0], radius, radius),
      _stroke(colors.muted, width: 1.1),
    );
    final stretched = _ellipsePath(centers[1], radius * 1.25, radius * 0.55);
    canvas.drawPath(
      stretched,
      Paint()..color = colors.accentSoft.withValues(alpha: 0.45),
    );
    canvas.drawPath(stretched, _stroke(colors.accent, width: 1.6));
    final rotated = _ellipsePath(
      centers[2],
      radius * 1.25,
      radius * 0.55,
      rotation: -0.6,
    );
    canvas.drawPath(
      rotated,
      Paint()..color = colors.accentAltSoft.withValues(alpha: 0.6),
    );
    canvas.drawPath(rotated, _stroke(colors.accentAlt, width: 1.8));
    _arrow(
      canvas,
      centers[0] + Offset(radius + 10, 0),
      centers[1] - Offset(radius * 1.25 + 10, 0),
      colors.info,
    );
    _arrow(
      canvas,
      centers[1] + Offset(radius * 1.25 + 10, 0),
      centers[2] - Offset(radius * 1.25 + 10, 0),
      colors.info,
    );
    _label(
      canvas,
      'P',
      centers[1] + Offset(0, radius + 10),
      color: colors.accent,
      alignCenter: true,
    );
    _label(
      canvas,
      'U',
      centers[2] + Offset(0, radius + 10),
      color: colors.accentAlt,
      alignCenter: true,
    );
    _label(
      canvas,
      '|z| = 1',
      centers[0] + Offset(0, radius + 10),
      alignCenter: true,
    );
    _label(canvas, 'A = U P', Offset(area.left + 8, area.bottom - 18));
  }

  void _generalizedEigen(Canvas canvas, Rect area) {
    _axes(canvas, area);
    final origin = _origin(area);
    final r = math.min(area.width, area.height) * 0.34;
    final first = _ellipsePath(origin, r * 1.05, r * 0.55, rotation: 0.25);
    final second = _ellipsePath(origin, r * 0.62, r * 0.42, rotation: -0.45);
    canvas.drawPath(
      first,
      Paint()..color = colors.accentSoft.withValues(alpha: 0.35),
    );
    canvas.drawPath(first, _stroke(colors.accent, width: 1.6));
    _dashedPath(canvas, second, _stroke(colors.accentAlt, width: 1.5));
    _label(
      canvas,
      'xᵀ A x',
      origin + Offset(r * 0.95, -r * 0.55),
      color: colors.accent,
    );
    _label(
      canvas,
      'xᵀ B x',
      origin + Offset(-r * 0.95, r * 0.55),
      color: colors.accentAlt,
    );
    final angle = -0.35;
    final dir = Offset(math.cos(angle), math.sin(angle));
    _arrow(canvas, origin, origin + dir * r * 1.15, colors.info, width: 1.8);
    _label(
      canvas,
      'v',
      origin + dir * r * 1.15 + const Offset(6, -10),
      color: colors.info,
    );
    _label(canvas, 'A v = λ B v', Offset(area.left + 8, area.bottom - 18));
  }

  void _jordan(Canvas canvas, Rect area) {
    final origin = _origin(area);
    final r = math.min(area.width, area.height) * 0.42;
    // Action of [[λ, 1], [0, λ]] with λ = 2, normalized to fit the panel.
    Offset map(double x, double y) {
      final tx = (2 * x + y) / 3;
      final ty = (2 * y) / 3;
      return origin + Offset(tx * r, -ty * r);
    }

    final grid = _stroke(colors.line, width: 0.9);
    for (var i = -4; i <= 4; i++) {
      final c = i / 4;
      final v = Path()..moveTo(map(c, -1).dx, map(c, -1).dy);
      for (var j = -3; j <= 4; j++) {
        final p = map(c, j / 4);
        v.lineTo(p.dx, p.dy);
      }
      canvas.drawPath(v, grid);
      final h = Path()..moveTo(map(-1, c).dx, map(-1, c).dy);
      for (var j = -3; j <= 4; j++) {
        final p = map(j / 4, c);
        h.lineTo(p.dx, p.dy);
      }
      canvas.drawPath(h, grid);
    }
    // The single invariant eigenline y = 0.
    final start = map(-1, 0);
    final end = map(1, 0);
    _arrow(canvas, start, end, colors.accent, width: 2.4);
    final v = map(0.32, 0);
    final av = map(0.64, 0);
    canvas.drawCircle(v, 4, Paint()..color = colors.accentAlt);
    canvas.drawCircle(av, 4, Paint()..color = colors.creative);
    _arrow(canvas, origin, v, colors.accentAlt, width: 1.8, head: 6);
    _arrow(canvas, origin, av, colors.creative, width: 1.8, head: 6);
    _label(canvas, 'v', v + const Offset(6, -14), color: colors.accentAlt);
    _label(
      canvas,
      'Av = λv',
      av + const Offset(8, -12),
      color: colors.creative,
    );
    _label(canvas, 'J = λ I + N', Offset(area.left + 8, area.bottom - 18));
  }

  // ------------------------------------------------------ phase 3
  void _preconditioning(Canvas canvas, Rect area) {
    final left = Offset(area.left + area.width * 0.25, area.center.dy);
    final right = Offset(area.left + area.width * 0.75, area.center.dy);
    final r = math.min(area.width * 0.17, area.height * 0.34);
    for (var i = 0; i < 3; i++) {
      final f = 1 - i * 0.26;
      canvas.drawPath(
        _ellipsePath(left, r * 1.05 * f, r * 0.34 * f),
        _stroke(colors.accent.withValues(alpha: 0.45 + i * 0.2), width: 1.4),
      );
      canvas.drawPath(
        _ellipsePath(right, r * 0.62 * f, r * 0.62 * f),
        _stroke(colors.accentAlt.withValues(alpha: 0.45 + i * 0.2), width: 1.4),
      );
    }
    _arrow(
      canvas,
      left + Offset(r * 1.1, 0),
      right - Offset(r * 1.1, 0),
      colors.info,
      width: 2.0,
    );
    _label(
      canvas,
      'κ ≫ 1',
      left + Offset(0, r * 0.75),
      alignCenter: true,
      color: colors.accent,
    );
    _label(
      canvas,
      'κ ≈ 1',
      right + Offset(0, r * 1.05),
      alignCenter: true,
      color: colors.accentAlt,
    );
    _label(
      canvas,
      'A',
      left + Offset(0, -r * 0.65),
      alignCenter: true,
      color: colors.accent,
    );
    _label(
      canvas,
      'M⁻¹ᐟ² A M⁻¹ᐟ²',
      right + Offset(0, -r * 1.0),
      alignCenter: true,
      color: colors.accentAlt,
    );
  }

  void _krylov(Canvas canvas, Rect area) {
    _axes(canvas, area);
    final origin = _origin(area);
    final r = math.min(area.width, area.height) * 0.36;
    Offset vec(double x, double y) => origin + Offset(x * r, -y * r);
    final v0 = vec(0.95, 0.05);
    final v1 = vec(0.15, 0.72);
    final v2 = vec(-0.45, 0.36);
    _dashedPath(
      canvas,
      Path()
        ..moveTo(origin.dx, origin.dy)
        ..lineTo(v2.dx, v2.dy),
      _stroke(colors.muted, width: 1.0),
    );
    _arrow(canvas, origin, v0, colors.accent, width: 2.0);
    _arrow(canvas, origin, v1, colors.accentAlt, width: 2.0);
    _arrow(canvas, origin, v2, colors.info, width: 2.0);
    _label(canvas, 'v', v0 + const Offset(6, -10), color: colors.accent);
    _label(canvas, 'Av', v1 + const Offset(6, -10), color: colors.accentAlt);
    _label(canvas, 'A²v', v2 + const Offset(6, -10), color: colors.info);
    _label(canvas, 'Kₖ(A, v)', Offset(area.left + 8, area.bottom - 18));
  }

  void _lowRank(Canvas canvas, Rect area) {
    final rank = int.tryParse(params['target_rank']?.toString() ?? '') ?? 2;
    final bars = 6;
    final baseY = area.bottom - 26;
    final top = area.top + 14;
    final height = baseY - top;
    final slot = area.width / (bars + 0.5);
    final values = [1.0, 0.72, 0.46, 0.28, 0.16, 0.08];
    for (var i = 0; i < bars; i++) {
      final x = area.left + slot * (i + 0.35);
      final w = slot * 0.52;
      final h = height * values[i];
      final keep = i < rank;
      final rect = Rect.fromLTWH(x, baseY - h, w, h);
      canvas.drawRRect(
        RRect.fromRectAndRadius(rect, const Radius.circular(4)),
        Paint()
          ..color = keep
              ? colors.accent.withValues(alpha: 0.85)
              : colors.muted.withValues(alpha: 0.30),
      );
    }
    final cutX = area.left + slot * (rank + 0.1);
    final cutPaint = _stroke(colors.warning, width: 1.5);
    final cutPath = Path()
      ..moveTo(cutX, top)
      ..lineTo(cutX, baseY + 8);
    _dashedPath(canvas, cutPath, cutPaint);
    final axis = _stroke(colors.muted, width: 1.1);
    canvas.drawLine(Offset(area.left, baseY), Offset(area.right, baseY), axis);
    canvas.drawLine(Offset(area.left, baseY), Offset(area.left, top), axis);
    _label(canvas, 'σᵢ', Offset(area.left + 6, top - 2));
    _label(
      canvas,
      'rank = $rank',
      Offset(cutX + 6, top + 2),
      color: colors.warning,
    );
    _label(canvas, 'A ≈ U S Vᴴ', Offset(area.left + 8, area.bottom - 18));
  }

  // ------------------------------------------------------ phase 4
  void _regularization(Canvas canvas, Rect area) {
    _axes(canvas, area, grid: false);
    final left = area.left + 22;
    final right = area.right - 16;
    final top = area.top + 12;
    final bottom = area.bottom - 26;
    final curve = Path();
    const count = 64;
    Offset? corner;
    for (var i = 0; i <= count; i++) {
      final t = i / count;
      // L-curve: log residual norm rises while log solution norm falls.
      final u = 0.12 + 0.78 * (1 - t);
      final v = 0.12 + 0.78 * math.pow(1 - math.pow(1 - t, 0.35), 1.8);
      final px = left + u * (right - left);
      final py = bottom - v * (bottom - top);
      if (i == 0) {
        curve.moveTo(px, py);
      } else {
        curve.lineTo(px, py);
      }
      if (i == count ~/ 2) corner = Offset(px, py);
    }
    canvas.drawPath(curve, _stroke(colors.accent, width: 2.2));
    if (corner != null) {
      canvas.drawCircle(corner, 5.5, Paint()..color = colors.warning);
      _dashedPath(
        canvas,
        Path()
          ..moveTo(corner.dx, corner.dy)
          ..lineTo(corner.dx, bottom),
        _stroke(colors.warning, width: 1.0),
      );
      _dashedPath(
        canvas,
        Path()
          ..moveTo(corner.dx, corner.dy)
          ..lineTo(left, corner.dy),
        _stroke(colors.warning, width: 1.0),
      );
      _label(canvas, 'λ*', corner + const Offset(8, -8), color: colors.warning);
    }
    _label(canvas, '||x||', Offset(right - 34, bottom + 8));
    _label(canvas, '||Ax − b||', Offset(left + 4, top - 2));
  }

  void _matrixEquations(Canvas canvas, Rect area) {
    _axes(canvas, area);
    final origin = _origin(area);
    final r = math.min(area.width, area.height) * 0.38;
    final arrowPaint = _stroke(
      colors.accent.withValues(alpha: 0.65),
      width: 1.2,
    );
    for (var ix = -2; ix <= 2; ix++) {
      for (var iy = -2; iy <= 2; iy++) {
        if (ix == 0 && iy == 0) continue;
        final x = ix / 2.5;
        final y = iy / 2.5;
        final from = origin + Offset(x * r, -y * r);
        // Stable vector field of a Riccati/Sylvester Hamiltonian flow.
        final dx = -x - 0.35 * y;
        final dy = -1.6 * y + 0.18 * x;
        final to = origin + Offset((x + 0.22 * dx) * r, -(y + 0.22 * dy) * r);
        canvas.drawLine(from, to, arrowPaint);
        final delta = to - from;
        final len = delta.distance;
        if (len > 0.1) {
          final unit = delta / len;
          final normal = Offset(-unit.dy, unit.dx);
          final tip = to;
          final head = 5.0;
          final left = tip - unit * head + normal * (head * 0.45);
          final right = tip - unit * head - normal * (head * 0.45);
          canvas.drawPath(
            Path()
              ..moveTo(tip.dx, tip.dy)
              ..lineTo(left.dx, left.dy)
              ..lineTo(right.dx, right.dy)
              ..close(),
            Paint()..color = colors.accent,
          );
        }
      }
    }
    canvas.drawCircle(origin, 4.5, Paint()..color = colors.warning);
    _label(canvas, '0', origin + const Offset(7, -14), color: colors.warning);
    _label(canvas, 'A X + X B = C', Offset(area.left + 8, area.top + 6));
    _label(
      canvas,
      'X → X*',
      Offset(area.left + 8, area.bottom - 18),
      color: colors.accent,
    );
  }

  void _matrixFunctions(Canvas canvas, Rect area) {
    _axes(canvas, area, grid: false);
    final origin = _origin(area);
    final r = math.min(area.width, area.height) * 0.36;
    final unit = _ellipsePath(origin, r, r);
    _dashedPath(canvas, unit, _stroke(colors.muted, width: 1.0));
    // Principal branch cut on the negative real axis.
    final branch = _stroke(colors.warning, width: 3.0);
    canvas.drawLine(
      origin + Offset(-r * 1.12, 0),
      origin + Offset(-r * 0.04, 0),
      branch,
    );
    // Positive-real half-plane samples and their square roots.
    final right = _stroke(colors.accent, width: 1.8);
    final arc = Path();
    for (var i = 0; i <= 40; i++) {
      final t = -math.pi / 2 + math.pi * i / 40;
      final x = 0.28 * r + 0.16 * r * math.cos(t);
      final y = 0.55 * r * math.sin(t);
      final p = origin + Offset(x, -y);
      if (i == 0) {
        arc.moveTo(p.dx, p.dy);
      } else {
        arc.lineTo(p.dx, p.dy);
      }
    }
    canvas.drawPath(arc, right);
    _arrow(
      canvas,
      origin + Offset(0.22 * r, 0),
      origin + Offset(0.78 * r, 0),
      colors.accentAlt,
      width: 1.8,
    );
    _arrow(
      canvas,
      origin + Offset(0.28 * r, 0),
      origin + Offset(0.38 * r, 0),
      colors.info,
      width: 1.6,
      head: 6,
    );
    _label(canvas, '−1', origin + Offset(-r * 1.02, 8));
    _label(canvas, '1', origin + Offset(r * 1.0, 8));
    _label(canvas, 'Re', Offset(area.right - 22, area.center.dy + 5));
    _label(canvas, 'Im', Offset(area.center.dx + 6, area.top + 2));
    _label(
      canvas,
      '√z',
      origin + Offset(0.62 * r, -0.18 * r),
      color: colors.accentAlt,
    );
    _label(
      canvas,
      'log z',
      origin + Offset(0.38 * r, -0.62 * r),
      color: colors.accent,
    );
    _label(
      canvas,
      'branch cut',
      Offset(area.left + 8, area.bottom - 18),
      color: colors.warning,
    );
  }

  @override
  bool shouldRepaint(covariant _LinalgDiagramPainter oldDelegate) =>
      oldDelegate.family != family ||
      oldDelegate.colors != colors ||
      !mapEquals(oldDelegate.params, params);
}
