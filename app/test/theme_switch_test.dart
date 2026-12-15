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
}
