import 'dart:math' as math;

import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/shared/ui/theme.dart';

/// WCAG 2.1 relative luminance.
double _luminance(Color color) {
  double channel(double c) {
    final v = c <= 0.03928
        ? c / 12.92
        : math.pow((c + 0.055) / 1.055, 2.4).toDouble();
    return v;
  }

  return 0.2126 * channel(color.r) +
      0.7152 * channel(color.g) +
      0.0722 * channel(color.b);
}

double contrast(Color a, Color b) {
  final la = _luminance(a);
  final lb = _luminance(b);
  final hi = math.max(la, lb);
  final lo = math.min(la, lb);
  return (hi + 0.05) / (lo + 0.05);
}

void main() {
  test('text tokens meet WCAG AA on every palette', () {
    final failures = <String>[];
    for (final palette in OdePalette.all) {
      for (final dark in [false, true]) {
        final c = OdeColors.themed(palette: palette, dark: dark);
        void check(String name, Color fg, Color bg, double min) {
          final ratio = contrast(fg, bg);
          if (ratio + 0.01 < min) {
            failures.add(
              '${palette.id}/${dark ? 'dark' : 'light'} $name '
              '= ${ratio.toStringAsFixed(2)} < $min',
            );
          }
        }

        check('text/background', c.text, c.background, 4.5);
        check('text/card', c.text, c.card, 4.5);
        check('text/cardAlt', c.text, c.cardAlt, 4.5);
        check('muted/background', c.muted, c.background, 4.5);
        check('muted/card', c.muted, c.card, 4.5);
        check('accent/background', c.accent, c.background, 4.5);
        check('accent/card', c.accent, c.card, 4.5);
        check('accent/accentSoft', c.accent, c.accentSoft, 3.0);
        check('alt/background', c.accentAlt, c.background, 4.5);
        check('warning/card', c.warning, c.card, 4.5);
        check('success/card', c.success, c.card, 4.5);
        check('info/card', c.info, c.card, 4.5);
        check('creative/card', c.creative, c.card, 4.5);
      }
    }
    expect(failures, isEmpty, reason: failures.join('\n'));
  });

  test('the high-contrast mode never lowers a ratio', () {
    for (final palette in OdePalette.all) {
      for (final dark in [false, true]) {
        final normal = OdeColors.themed(palette: palette, dark: dark);
        final strong = OdeColors.themed(
          palette: palette,
          dark: dark,
          highContrast: true,
        );
        expect(
          contrast(strong.text, strong.background),
          greaterThanOrEqualTo(contrast(normal.text, normal.background)),
          reason: '${palette.id}/${dark ? 'dark' : 'light'}',
        );
        expect(
          contrast(strong.muted, strong.background),
          greaterThanOrEqualTo(contrast(normal.muted, normal.background)),
          reason: '${palette.id}/${dark ? 'dark' : 'light'} muted',
        );
      }
    }
  });
}
