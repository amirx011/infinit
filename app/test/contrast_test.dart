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

class _Tokens {
  _Tokens(this.palette, this.dark, this.highContrast)
    : theme = buildOdeTheme(
        dark: dark,
        palette: palette,
        highContrast: highContrast,
      ) {
    colors = theme.extension<OdeColors>()!;
  }

  final OdePalette palette;
  final bool dark;
  final bool highContrast;
  final ThemeData theme;
  late final OdeColors colors;

  String get tag =>
      '${palette.id}/${dark ? 'dark' : 'light'}${highContrast ? '/hc' : ''}';

  Map<String, Color> roles() => {
    'text': colors.text,
    'muted': colors.muted,
    'accent': colors.accent,
    'accentAlt': colors.accentAlt,
    'warning': colors.warning,
    'success': colors.success,
    'info': colors.info,
    'creative': colors.creative,
    'error': theme.colorScheme.error,
  };

  Map<String, Color> surfaces() => {
    'background': colors.background,
    'backgroundAlt': colors.backgroundAlt,
    'surfaceLow': colors.surfaceLow,
    'card': colors.card,
    'cardAlt': colors.cardAlt,
    'surfaceHighest': colors.surfaceHighest,
  };

  Map<String, (String, Color, Color)> softPairs() => {
    'accent/accentSoft': ('accent', colors.accent, colors.accentSoft),
    'accentAlt/accentAltSoft': (
      'accentAlt',
      colors.accentAlt,
      colors.accentAltSoft,
    ),
    'warning/warningSoft': ('warning', colors.warning, colors.warningSoft),
    'success/successSoft': ('success', colors.success, colors.successSoft),
    'info/infoSoft': ('info', colors.info, colors.infoSoft),
    'creative/creativeSoft': ('creative', colors.creative, colors.creativeSoft),
  };
}

Iterable<_Tokens> _allTokens() sync* {
  for (final palette in OdePalette.all) {
    for (final dark in [false, true]) {
      for (final highContrast in [false, true]) {
        yield _Tokens(palette, dark, highContrast);
      }
    }
  }
}

void main() {
  test('every role meets WCAG AA on every surface and soft tint', () {
    final failures = <String>[];
    void check(String tag, String name, Color fg, Color bg, double min) {
      final ratio = contrast(fg, bg);
      if (ratio + 0.01 < min) {
        failures.add('$tag $name = ${ratio.toStringAsFixed(2)} < $min');
      }
    }

    for (final t in _allTokens()) {
      for (final role in t.roles().entries) {
        for (final surface in t.surfaces().entries) {
          check(
            t.tag,
            '${role.key}/${surface.key}',
            role.value,
            surface.value,
            4.5,
          );
        }
      }
      for (final pair in t.softPairs().values) {
        check(t.tag, pair.$1, pair.$2, pair.$3, 4.5);
      }
      check(
        t.tag,
        'onPrimary/accent',
        t.theme.colorScheme.onPrimary,
        t.colors.accent,
        4.5,
      );
      check(
        t.tag,
        'error/errorContainer',
        t.theme.colorScheme.error,
        t.theme.colorScheme.errorContainer,
        4.5,
      );
    }
    expect(failures, isEmpty, reason: failures.join('\n'));
  });

  test('borders stay visible on every surface and mode', () {
    final failures = <String>[];
    void check(String tag, String name, Color fg, Color bg, double min) {
      final ratio = contrast(fg, bg);
      if (ratio + 0.01 < min) {
        failures.add('$tag $name = ${ratio.toStringAsFixed(2)} < $min');
      }
    }

    for (final t in _allTokens()) {
      expect(t.theme.colorScheme.outlineVariant, t.colors.line, reason: t.tag);
      for (final surface in t.surfaces().entries) {
        if (t.highContrast) continue;
        // Elevated `surfaceHighest` sits closest to the line colour; it keeps
        // a visible border, while the main surfaces reach the 2:1 dark target.
        final min = surface.key == 'surfaceHighest'
            ? (t.dark ? 1.7 : 1.45)
            : (t.dark ? 2.0 : 1.6);
        check(t.tag, 'line/${surface.key}', t.colors.line, surface.value, min);
      }
      if (t.highContrast) {
        final background = t.surfaces()['background']!;
        final normal = _Tokens(t.palette, t.dark, false);
        final before = contrast(normal.colors.line, normal.colors.background);
        final after = contrast(t.colors.line, background);
        if (after + 1e-9 < before) {
          failures.add(
            '${t.tag} line ${before.toStringAsFixed(2)} -> ${after.toStringAsFixed(2)}',
          );
        }
      }
    }
    expect(failures, isEmpty, reason: failures.join('\n'));
  });

  test('the high-contrast mode never lowers a ratio', () {
    final failures = <String>[];
    for (final palette in OdePalette.all) {
      for (final dark in [false, true]) {
        final normal = _Tokens(palette, dark, false);
        final strong = _Tokens(palette, dark, true);
        void check(String name, Color fgA, Color bgA, Color fgB, Color bgB) {
          final before = contrast(fgA, bgA);
          final after = contrast(fgB, bgB);
          if (after + 1e-9 < before) {
            failures.add(
              '${normal.tag} $name '
              '${before.toStringAsFixed(2)} -> ${after.toStringAsFixed(2)}',
            );
          }
        }

        final normalRoles = normal.roles();
        final strongRoles = strong.roles();
        final normalSurfaces = normal.surfaces();
        final strongSurfaces = strong.surfaces();
        for (final role in normalRoles.keys) {
          for (final surface in normalSurfaces.keys) {
            check(
              '$role/$surface',
              normalRoles[role]!,
              normalSurfaces[surface]!,
              strongRoles[role]!,
              strongSurfaces[surface]!,
            );
          }
        }
        for (final pair in normal.softPairs().entries) {
          final n = pair.value;
          final s = strong.softPairs()[pair.key]!;
          check('${pair.key} (soft)', n.$2, n.$3, s.$2, s.$3);
        }
        check(
          'error/errorContainer',
          normal.theme.colorScheme.error,
          normal.theme.colorScheme.errorContainer,
          strong.theme.colorScheme.error,
          strong.theme.colorScheme.errorContainer,
        );
      }
    }
    expect(failures, isEmpty, reason: failures.join('\n'));
  });
}
