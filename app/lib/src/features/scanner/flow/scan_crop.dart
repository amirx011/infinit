part of 'scan_flow.dart';

/// Four-corner crop. The image is fitted with BoxFit.contain; the handles live
/// in normalized coordinates so they survive rotation and different screens.
class CropStage extends StatefulWidget {
  const CropStage({
    super.key,
    required this.l10n,
    required this.image,
    required this.onCancel,
    required this.onConfirm,
    required this.onRotate,
    required this.onRetake,
    required this.onAdjust,
    this.quality,
    this.busy = false,
  });

  final L10n l10n;
  final ui.Image image;
  final ImageQuality? quality;

  /// True while the page is rotating or adjusting the image; every mutating
  /// control is disabled so only one operation runs at a time.
  final bool busy;
  final VoidCallback onCancel;
  final VoidCallback onRotate;
  final VoidCallback onRetake;
  final VoidCallback onAdjust;
  final Future<void> Function(List<Offset> corners) onConfirm;

  @override
  State<CropStage> createState() => _CropStageState();
}

class _CropStageState extends State<CropStage> {
  static const _defaultCorners = <Offset>[
    Offset(0.05, 0.08),
    Offset(0.95, 0.06),
    Offset(0.96, 0.94),
    Offset(0.04, 0.92),
  ];

  var _corners = List<Offset>.of(_defaultCorners);
  int _dragging = -1;
  Offset? _loupe;
  bool _busy = false;
  bool _hintsDismissed = false;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final quality = widget.quality;
    final hints = <String>[
      if (quality != null && quality.isBlurry) widget.l10n.t(I18nKeys.scan_hint_blur),
      if (quality != null && quality.isDark) widget.l10n.t(I18nKeys.scan_hint_dark),
      if (quality != null && quality.isSmall) widget.l10n.t(I18nKeys.scan_hint_small),
    ];
    return Column(
      children: [
        if (hints.isNotEmpty && !_hintsDismissed)
          Container(
            width: double.infinity,
            color: c.warningSoft,
            padding: const EdgeInsets.fromLTRB(16, 8, 8, 8),
            child: Row(
              children: [
                Icon(Icons.info_outline, size: 16, color: c.warning),
                const SizedBox(width: 8),
                Expanded(
                  child: Text(
                    hints.join(' · '),
                    style: Theme.of(context).textTheme.bodySmall
                        ?.copyWith(color: c.warning),
                  ),
                ),
                TextButton(
                  onPressed: widget.onRetake,
                  child: Text(widget.l10n.t(I18nKeys.scan_action_retake)),
                ),
                TextButton(
                  onPressed: () => setState(() => _hintsDismissed = true),
                  child: Text(widget.l10n.t(I18nKeys.scan_action_continue)),
                ),
              ],
            ),
          ),
        Expanded(
          child: Padding(
            padding: const EdgeInsets.all(12),
            child: LayoutBuilder(
              builder: (context, constraints) {
                final imageAspect = widget.image.width / widget.image.height;
                var width = constraints.maxWidth;
                var height = width / imageAspect;
                if (height > constraints.maxHeight) {
                  height = constraints.maxHeight;
                  width = height * imageAspect;
                }
                final left = (constraints.maxWidth - width) / 2;
                final top = (constraints.maxHeight - height) / 2;
                final rect = Rect.fromLTWH(left, top, width, height);

                Offset toPixels(Offset normalized) => Offset(
                  rect.left + normalized.dx * rect.width,
                  rect.top + normalized.dy * rect.height,
                );

                void moveTo(int index, Offset pixels) {
                  final dx = ((pixels.dx - rect.left) / rect.width).clamp(
                    0.0,
                    1.0,
                  );
                  final dy = ((pixels.dy - rect.top) / rect.height).clamp(
                    0.0,
                    1.0,
                  );
                  setState(() => _corners[index] = Offset(dx, dy));
                }

                return GestureDetector(
                  behavior: HitTestBehavior.opaque,
                  onPanStart: (details) {
                    var best = -1;
                    var bestDistance = 44.0;
                    for (var i = 0; i < _corners.length; i++) {
                      final distance =
                          (toPixels(_corners[i]) - details.localPosition)
                              .distance;
                      if (distance < bestDistance) {
                        bestDistance = distance;
                        best = i;
                      }
                    }
                    _dragging = best;
                    if (best >= 0) {
                      setState(() => _loupe = details.localPosition);
                    }
                  },
                  onPanUpdate: (details) {
                    if (_dragging < 0) return;
                    moveTo(_dragging, details.localPosition);
                    setState(() => _loupe = details.localPosition);
                  },
                  onPanEnd: (_) {
                    _dragging = -1;
                    setState(() => _loupe = null);
                  },
                  child: Stack(
                    children: [
                      Positioned.fromRect(
                        rect: rect,
                        child: RawImage(image: widget.image, fit: BoxFit.fill),
                      ),
                      Positioned.fill(
                        child: CustomPaint(
                          painter: _CropPainter(
                            rect: rect,
                            corners: _corners,
                            dim: Colors.black.withValues(alpha: 0.45),
                            accent: c.accent,
                            image: widget.image,
                            loupe: _loupe,
                          ),
                        ),
                      ),
                    ],
                  ),
                );
              },
            ),
          ),
        ),
        Padding(
          padding: const EdgeInsets.fromLTRB(16, 0, 16, 8),
          child: Text(
            widget.l10n.t(I18nKeys.scan_crop_hint),
            style: Theme.of(context).textTheme.bodySmall
                ?.copyWith(color: c.muted),
          ),
        ),
        Padding(
          padding: const EdgeInsets.fromLTRB(16, 0, 16, 12),
          child: Row(
            children: [
              OutlinedButton(
                onPressed: widget.onCancel,
                child: Text(widget.l10n.t(I18nKeys.ui_cancel)),
              ),
              const SizedBox(width: 10),
              IconButton(
                tooltip: widget.l10n.t(I18nKeys.scan_action_rotate),
                onPressed: _busy || widget.busy ? null : widget.onRotate,
                icon: const Icon(Icons.rotate_90_degrees_cw_outlined),
              ),
              IconButton(
                tooltip: widget.l10n.t(I18nKeys.scan_action_adjust),
                onPressed: _busy || widget.busy ? null : widget.onAdjust,
                icon: const Icon(Icons.tune_rounded),
              ),
              IconButton(
                tooltip: widget.l10n.t(I18nKeys.scan_action_reset),
                onPressed: _busy || widget.busy
                    ? null
                    : () =>
                          setState(() => _corners = List<Offset>.of(_defaultCorners)),
                icon: const Icon(Icons.crop_free_rounded),
              ),
              const SizedBox(width: 10),
              Expanded(
                child: FilledButton.icon(
                  onPressed: _busy || widget.busy
                      ? null
                      : () async {
                          if (_busy) return;
                          setState(() => _busy = true);
                          try {
                            await widget.onConfirm(List<Offset>.of(_corners));
                          } finally {
                            if (mounted) setState(() => _busy = false);
                          }
                        },
                  icon: _busy
                      ? const SizedBox(
                          width: 16,
                          height: 16,
                          child: CircularProgressIndicator(strokeWidth: 2),
                        )
                      : const Icon(Icons.document_scanner_outlined, size: 18),
                  label: Text(widget.l10n.t(I18nKeys.scan_action_recognize)),
                ),
              ),
            ],
          ),
        ),
      ],
    );
  }
}

class _CropPainter extends CustomPainter {
  _CropPainter({
    required this.rect,
    required this.corners,
    required this.dim,
    required this.accent,
    required this.image,
    required this.loupe,
  });

  final Rect rect;
  final List<Offset> corners;
  final Color dim;
  final Color accent;
  final ui.Image image;

  /// Finger position while a corner is dragged. A 2.5x loupe is drawn above it
  /// so the corner can be placed on the glyph edge, not near it.
  final Offset? loupe;

  @override
  void paint(Canvas canvas, Size size) {
    final points = [
      for (final corner in corners)
        Offset(
          rect.left + corner.dx * rect.width,
          rect.top + corner.dy * rect.height,
        ),
    ];
    final quad = Path()..addPolygon(points, true);
    final outside = Path.combine(
      PathOperation.difference,
      Path()..addRect(Offset.zero & size),
      quad,
    );
    canvas.drawPath(outside, Paint()..color = dim);
    canvas.drawPath(
      quad,
      Paint()
        ..style = PaintingStyle.stroke
        ..strokeWidth = 2
        ..color = accent,
    );
    for (final point in points) {
      canvas.drawCircle(point, 10, Paint()..color = Colors.white);
      canvas.drawCircle(
        point,
        10,
        Paint()
          ..style = PaintingStyle.stroke
          ..strokeWidth = 3
          ..color = accent,
      );
    }

    final focus = loupe;
    if (focus != null) {
      const radius = 58.0;
      const zoom = 2.5;
      var center = focus + const Offset(0, -104);
      center = Offset(
        center.dx.clamp(radius + 4, size.width - radius - 4),
        center.dy.clamp(radius + 4, size.height - radius - 4),
      );
      final lens = Rect.fromCircle(center: center, radius: radius);

      // The finger point in normalized image space, then in source pixels.
      final nx = ((focus.dx - rect.left) / rect.width).clamp(0.0, 1.0);
      final ny = ((focus.dy - rect.top) / rect.height).clamp(0.0, 1.0);
      final sourceHalfWidth =
          radius / zoom * image.width / math.max(1.0, rect.width);
      final sourceHalfHeight =
          radius / zoom * image.height / math.max(1.0, rect.height);
      final sourceCenter = Offset(
        (nx * image.width).clamp(
          sourceHalfWidth,
          math.max(sourceHalfWidth, image.width - sourceHalfWidth),
        ),
        (ny * image.height).clamp(
          sourceHalfHeight,
          math.max(sourceHalfHeight, image.height - sourceHalfHeight),
        ),
      );
      final source = Rect.fromCenter(
        center: sourceCenter,
        width: math.min(image.width.toDouble(), sourceHalfWidth * 2),
        height: math.min(image.height.toDouble(), sourceHalfHeight * 2),
      );

      canvas.save();
      canvas.clipPath(Path()..addOval(lens));
      canvas.drawImageRect(
        image,
        source,
        lens,
        Paint()..filterQuality = FilterQuality.medium,
      );
      canvas.restore();
      canvas.drawCircle(
        center,
        radius,
        Paint()
          ..style = PaintingStyle.stroke
          ..strokeWidth = 3
          ..color = Colors.white,
      );
      canvas.drawCircle(
        center,
        radius - 2,
        Paint()
          ..style = PaintingStyle.stroke
          ..strokeWidth = 1.5
          ..color = accent,
      );
      canvas.drawCircle(center, 2, Paint()..color = accent);
    }
  }

  @override
  bool shouldRepaint(covariant _CropPainter oldDelegate) =>
      oldDelegate.corners != corners ||
      oldDelegate.rect != rect ||
      oldDelegate.accent != accent ||
      oldDelegate.loupe != loupe;
}
