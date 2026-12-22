import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/shared/ui/theme.dart';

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
    const line = Color(0xFF2B2B2B);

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

    for (final palette in OdePalette.all) {
      final c = OdeColors.themed(palette: palette, dark: true);
      expect(c.background, canvas, reason: palette.id);
      expect(c.backgroundAlt, gutter, reason: palette.id);
      expect(c.card, surface, reason: palette.id);
      expect(c.cardAlt, elevated, reason: palette.id);
      expect(c.line, line, reason: palette.id);
      expect(c.text, const Color(0xFFECECEC), reason: palette.id);
      expect(c.muted, const Color(0xFF9A9A9A), reason: palette.id);
    }
  });
}
