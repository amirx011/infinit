// Design tokens shared by every screen.
//
// Screens used to carry their own 4/8/12/16/24 values. That works until two
// cards disagree by two pixels, so the scale lives here and new components
// read from it. The values are deliberately small: this app is dense, and the
// scale is 4 dp based to match Material's spacing guidance.
//
// Colour roles live in OdeColors (theme.dart); this file never defines a
// colour, so a palette change cannot break spacing.
import 'package:flutter/widgets.dart';

import 'breakpoints.dart';

/// 4 dp spacing scale.
abstract final class OdeSpace {
  static const double xxs = 2;
  static const double xs = 4;
  static const double sm = 8;
  static const double md = 12;
  static const double lg = 16;
  static const double xl = 20;
  static const double xxl = 24;
  static const double xxxl = 32;
  static const double huge = 40;
  static const double giant = 48;
  static const double monster = 64;

  /// Page gutter derived from the four-tier responsive breakpoints.
  static EdgeInsets page(double width) => OdeBreakpoints.outerPadding(width);

  /// Fluid spacing: scales a 4 dp token with the viewport's fluid factor.
  static double fluid(double width, double base) =>
      OdeBreakpoints.scaled(width, base);

  /// Fluid gutter for one horizontal side.
  static double gutter(double width) => OdeBreakpoints.horizontalGutter(width);

  static const EdgeInsets card = EdgeInsets.all(xxl);
  static const EdgeInsets cardTight = EdgeInsets.symmetric(
    horizontal: lg,
    vertical: md,
  );
  static const EdgeInsets pill = EdgeInsets.symmetric(
    horizontal: md,
    vertical: 6,
  );
  static const EdgeInsets chip = EdgeInsets.symmetric(
    horizontal: md,
    vertical: sm,
  );
}

/// Type scale, matching the theme's text roles plus compact chrome steps.
///
/// Prefer a theme text style (`titleMedium`, `bodyMedium`, `bodySmall`, ...)
/// when a role exists. When a widget must override a size, use one of these
/// tokens so every screen shares one closed scale instead of adding one-off
/// values such as 9.5 or 13.2.
abstract final class OdeType {
  /// Keycaps, counters, axis ticks and tiny badges.
  static const double micro = 11;

  /// `bodySmall`: captions, hints and dense metadata.
  static const double caption = 12;

  /// `textButton` / segmented controls: small labels and compact buttons.
  static const double label = 13;

  /// `bodyMedium` / `labelLarge`: reading copy and primary button labels.
  static const double body = 14;

  /// `titleMedium`: card titles, section labels and step titles.
  static const double title = 15.5;

  /// `titleLarge`: page groups and display formulas.
  static const double titleLarge = 19;

  /// `headlineSmall`: page titles and enlarged math previews.
  static const double headline = 25;
}

/// Border strokes. Every standard surface, input and divider uses the same
/// one-pixel hairline; only keyboard focus rings are allowed to be heavier so
/// they stay visible against busy content.
abstract final class OdeBorder {
  static const double hairline = 1;
  static const double focusRing = 1.6;
}

/// Corner radii. Cards are rounder than controls so the hierarchy is visible
/// before reading a label.
abstract final class OdeRadius {
  static const double xs = 8;
  static const double sm = 10;
  static const double md = 14;
  static const double field = 16;
  static const double lg = 18;
  static const double xl = 20;
  static const double xxl = 24;
  static const double pill = 999;

  static BorderRadius get control => BorderRadius.circular(md);
  static BorderRadius get card => BorderRadius.circular(xl);
  static BorderRadius get sheet => BorderRadius.circular(xxl);
}

/// The one drop shadow used by raised cards in light mode.
abstract final class OdeElevation {
  static List<BoxShadow> card(bool dark) => dark
      ? const []
      : [
          BoxShadow(
            color: const Color(0xFF000000).withValues(alpha: 0.05),
            blurRadius: 18,
            offset: const Offset(0, 8),
          ),
        ];
}

/// Minimum interactive sizes. 48 dp is the Material recommendation and the
/// value the accessibility tests check; compact mode may shrink visuals but
/// never the hit area of a primary action.
abstract final class OdeTarget {
  static const double min = 48;
  static const double icon = 44;
}

/// Named durations so "reduce motion" has one place to turn everything off.
abstract final class OdeMotion {
  static const Duration fast = Duration(milliseconds: 120);
  static const Duration base = Duration(milliseconds: 220);
  static const Duration slow = Duration(milliseconds: 240);

  static Duration of(BuildContext context, Duration duration) =>
      MediaQuery.maybeDisableAnimationsOf(context) ?? false
      ? Duration.zero
      : duration;
}
