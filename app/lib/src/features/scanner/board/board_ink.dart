part of 'board.dart';

/// Quick-symbol keys are painted as text, so the recognizer sees the same
/// glyph the user tapped. The board and its inset use one size.
const double _typedFontSize = 44;

const _typedStyle = TextStyle(
  fontFamily: 'Vazirmatn',
  fontFamilyFallback: ['DejaVu Sans', 'Noto Sans Math', 'STIX Two Math'],
  fontSize: _typedFontSize,
  color: Colors.black,
);

class _InkPainter extends CustomPainter {
  _InkPainter({
    required this.strokes,
    required this.typed,
    required this.preview,
    this.guides = false,
  });

  final List<List<Offset>> strokes;
  final List<({String text, Offset at})> typed;
  final bool preview;

  /// Faint baselines, the plan's optional ruled guide. They are drawn on the
  /// canvas only and never rasterised into the image the recognizer sees.
  final bool guides;

  @override
  void paint(Canvas canvas, Size size) {
    if (guides) {
      final line = Paint()
        ..color = const Color(0x223C6EDB)
        ..strokeWidth = 1.5;
      for (var y = 120.0; y < size.height; y += 170) {
        canvas.drawLine(Offset(0, y), Offset(size.width, y), line);
      }
    }
    final paint = Paint()
      ..color = Colors.black
      ..strokeWidth = 7
      ..strokeCap = StrokeCap.round
      ..strokeJoin = StrokeJoin.round
      ..style = PaintingStyle.stroke;
    for (final stroke in strokes) {
      if (stroke.length == 1) {
        canvas.drawCircle(stroke.first, 3.5, Paint()..color = Colors.black);
        continue;
      }
      final path = Path()..moveTo(stroke.first.dx, stroke.first.dy);
      for (var i = 1; i < stroke.length; i++) {
        path.lineTo(stroke[i].dx, stroke[i].dy);
      }
      canvas.drawPath(path, paint);
    }
    for (final item in typed) {
      final text = TextPainter(
        text: TextSpan(text: item.text, style: _typedStyle),
        textDirection: TextDirection.ltr,
      )..layout();
      text.paint(canvas, item.at);
      text.dispose();
    }
  }

  @override
  bool shouldRepaint(covariant _InkPainter oldDelegate) => true;
}
