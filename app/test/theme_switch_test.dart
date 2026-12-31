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

double _contrast(Color a, Color b) {
  final la = _luminance(a);
  final lb = _luminance(b);
  final hi = math.max(la, lb);
  final lo = math.min(la, lb);
  return (hi + 0.05) / (lo + 0.05);
}

/// A selected switch used to paint its whole track with the accent colour,
/// which made every settings row look like a solid coloured pill.  The track
/// is now a soft tint and the thumb/outline carry the accent.
void main() {
  test('selected switch uses a soft track, not a filled accent pill', () {
    for (final dark in [false, true]) {
      final theme = buildOdeTheme(dark: dark, palette: OdePalette.indigo);
      final c = OdeColors.themed(palette: OdePalette.indigo, dark: dark);
      final selected = <WidgetState>{WidgetState.selected};

      final track = theme.switchTheme.trackColor!.resolve(selected)!;
      final outline = theme.switchTheme.trackOutlineColor!.resolve(selected)!;
      final thumb = theme.switchTheme.thumbColor!.resolve(selected)!;

      expect(track, c.accentSoft, reason: 'track keeps the soft accent tint');
      expect(track, isNot(c.accent));
      expect(outline.a, lessThan(1.0));
      expect(outline.a, greaterThan(0.3));
      expect(thumb, c.accent);
    }
  });

  test('unselected switch outline stays visible on every palette', () {
    for (final palette in OdePalette.all) {
      for (final dark in [false, true]) {
        final theme = buildOdeTheme(dark: dark, palette: palette);
        final c = OdeColors.themed(palette: palette, dark: dark);
        final off = theme.switchTheme.trackOutlineColor!.resolve(
          <WidgetState>{},
        )!;
        expect(
          _contrast(off, c.cardAlt),
          greaterThanOrEqualTo(3.0),
          reason: '${palette.id}/${dark ? 'dark' : 'light'} off outline',
        );
      }
    }
  });

  testWidgets('dark MaterialApp exposes the charcoal scaffold and surface', (
    tester,
  ) async {
    ThemeData? seen;
    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: true),
        home: Builder(
          builder: (context) {
            seen = Theme.of(context);
            return const SizedBox.shrink();
          },
        ),
      ),
    );
    expect(seen!.scaffoldBackgroundColor, const Color(0xFF181818));
    expect(seen!.colorScheme.surface, const Color(0xFF181818));
  });

  test('dark theme uses the Cursor charcoal surface hierarchy', () {
    final theme = buildOdeTheme(dark: true);
    const canvas = Color(0xFF181818);
    const gutter = Color(0xFF141414);
    const surface = Color(0xFF1F1F1F);
    const elevated = Color(0xFF252526);
    final line = Color.alphaBlend(
      const Color(0xFF2B2B2B).withValues(alpha: 0.55),
      canvas,
    );

    expect(theme.scaffoldBackgroundColor, canvas);
    expect(theme.colorScheme.surface, canvas);
    expect(theme.colorScheme.surfaceContainerLowest, gutter);
    expect(theme.colorScheme.surfaceContainerLow, const Color(0xFF1C1C1C));
    expect(theme.colorScheme.surfaceContainer, surface);
    expect(theme.colorScheme.surfaceContainerHigh, elevated);
    expect(theme.colorScheme.surfaceContainerHighest, const Color(0xFF2D2D2E));
    expect(theme.colorScheme.onSurface, const Color(0xFFECECEC));
    expect(theme.colorScheme.onSurfaceVariant, const Color(0xFF9A9A9A));
    expect(theme.colorScheme.outlineVariant, line);

    expect(theme.appBarTheme.backgroundColor, canvas);
    expect(theme.appBarTheme.surfaceTintColor, Colors.transparent);
    expect(theme.navigationBarTheme.backgroundColor, gutter);
    expect(theme.navigationBarTheme.surfaceTintColor, Colors.transparent);
    expect(theme.bottomNavigationBarTheme.backgroundColor, gutter);
    expect(theme.drawerTheme.backgroundColor, gutter);
    expect(theme.dialogTheme.backgroundColor, elevated);
    expect(theme.bottomSheetTheme.backgroundColor, elevated);
    expect(theme.cardTheme.color, surface);
    expect(theme.cardTheme.surfaceTintColor, Colors.transparent);
    expect(theme.dividerTheme.color, line);

    final indigo = OdeColors.themed(palette: OdePalette.indigo, dark: true);
    expect(indigo.background, canvas);
    expect(indigo.backgroundAlt, gutter);
    expect(indigo.surfaceLow, const Color(0xFF1C1C1C));
    expect(indigo.card, surface);
    expect(indigo.cardAlt, elevated);
    expect(indigo.surfaceHighest, const Color(0xFF2D2D2E));
    expect(indigo.line, line);
    expect(indigo.text, const Color(0xFFECECEC));
    expect(indigo.muted, const Color(0xFF9A9A9A));
  });

  test('there are six dark palettes and two light ones', () {
    expect(OdePalette.all, hasLength(8));
    expect(OdePalette.all.where((palette) => palette.isDark).map((p) => p.id), [
      'indigo',
      'catppuccin',
      'dracula',
      'nord',
      'gruvbox',
      'tokyo_night',
    ]);
    expect(
      OdePalette.all.where((palette) => !palette.isDark).map((p) => p.id),
      ['paper', 'frost'],
    );
    expect(OdePalette.all.toSet().length, 8);
  });

  test('each palette uses its native surfaces in its own mode', () {
    for (final palette in OdePalette.all) {
      final native = palette.nativeSurfaces!;
      final c = OdeColors.themed(palette: palette, dark: palette.isDark);
      expect(c.background, native.background, reason: palette.id);
      expect(c.backgroundAlt, native.backgroundAlt, reason: palette.id);
      expect(c.surfaceLow, native.surfaceLow, reason: palette.id);
      expect(c.card, native.card, reason: palette.id);
      expect(c.cardAlt, native.cardAlt, reason: palette.id);
      expect(c.surfaceHighest, native.surfaceHighest, reason: palette.id);
      expect(
        c.line,
        palette.isDark
            ? Color.alphaBlend(
                native.line.withValues(alpha: 0.55),
                c.background,
              )
            : native.line,
        reason: palette.id,
      );
      expect(c.text, native.text, reason: palette.id);
      expect(c.muted, native.muted, reason: palette.id);
      expect(c.warning, native.warning, reason: palette.id);
      expect(c.success, native.success, reason: palette.id);
      expect(
        c.accent,
        palette.isDark ? palette.darkAccent : palette.lightAccent,
        reason: palette.id,
      );
    }
  });

  test('page background blends from the gutter in every palette', () {
    for (final palette in OdePalette.all) {
      final c = OdeColors.themed(palette: palette, dark: palette.isDark);
      final decoration = pageBackground(c);
      final gradient = decoration.gradient! as LinearGradient;
      expect(gradient.begin, Alignment.topLeft, reason: palette.id);
      expect(gradient.end, Alignment.bottomRight, reason: palette.id);
      expect(gradient.colors.first, c.backgroundAlt, reason: palette.id);
      expect(gradient.colors.last, c.background, reason: palette.id);
      expect(gradient.stops, const [0, 0.5, 1], reason: palette.id);
    }
  });

  test('the opposite mode falls back to the base surfaces', () {
    final light = OdeColors.light;
    final dark = OdeColors.dark;
    for (final palette in OdePalette.all) {
      final opposite = OdeColors.themed(
        palette: palette,
        dark: !palette.isDark,
      );
      final base = palette.isDark ? light : dark;
      expect(opposite.background, isNot(palette.nativeSurfaces!.background));
      expect(opposite.card, isNot(palette.nativeSurfaces!.card));
      expect(opposite.text, base.text, reason: palette.id);
      expect(opposite.muted, base.muted, reason: palette.id);
      expect(
        opposite.accent,
        palette.isDark ? palette.lightAccent : palette.darkAccent,
        reason: palette.id,
      );
    }
  });
}
