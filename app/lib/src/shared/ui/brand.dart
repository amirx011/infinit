// The in-app brand mark.
//
// The artwork is a white-on-transparent PNG derived from the same SVG geometry
// as the launcher icons (`app/tool/build_brand.py`). It is tinted flat at
// runtime, so the mark follows the active palette without a second asset and
// keeps the one-colour edge that makes it read at 16 px.
import 'dart:math' as math;

import 'package:flutter/material.dart';

import 'theme.dart';

class InfinitMark extends StatelessWidget {
  const InfinitMark({super.key, this.size = 42, this.tilt = 0});

  /// Height of the mark; the artwork is exactly twice as wide as it is tall.
  final double size;

  /// Optional lean in degrees. Headers leave it at 0 so the mark sits square
  /// with the title and the menu button.
  final double tilt;

  static const _aspect = 1024 / 512;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    // Flat one-colour tint: the node and the ribbon carry the mark, so a
    // gradient would only soften the edge that makes it read at 16 px.
    final mark = SizedBox(
      width: size * _aspect,
      height: size,
      child: Image.asset(
        'assets/branding/infinit-mark.png',
        fit: BoxFit.contain,
        filterQuality: FilterQuality.high,
        color: c.accent,
        colorBlendMode: BlendMode.srcIn,
        excludeFromSemantics: true,
      ),
    );
    if (tilt == 0) return mark;
    return Transform.rotate(angle: tilt * math.pi / 180, child: mark);
  }
}
