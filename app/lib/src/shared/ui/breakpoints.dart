// Four-tier responsive breakpoints and fluid scaling utilities.
//
// The shell, page gutters and cards all derive their spacing from one width
// table so a maximised desktop window grows smoothly instead of hitting a
// fixed column cap. The thresholds match the redesign specification:
//
//   compact  (< 600 dp)        bottom navigation, 12-16 dp gutters, 1.0x
//   medium   (600-1023 dp)     navigation rail, 20 dp gutters, 1.0x
//   expanded (1024-1359 dp)    collapsible sidebar, 24 dp gutters, 1.04x
//   ultra    (>= 1360 dp)      sidebar + two-pane, 28-32 dp, 1.08-1.12x
import 'package:flutter/widgets.dart';

enum OdeBreakpointTier { compact, medium, expanded, ultra }

abstract final class OdeBreakpoints {
  /// Width at which the compact phone layout ends and the rail begins.
  static const double compact = 600;

  /// Width at which the rail gives way to the collapsible desktop sidebar.
  static const double medium = 1024;

  /// Width at which the workbench splits into two independently scrolling panes.
  static const double expanded = 1360;

  /// Minimum width of the workbench body itself for the graph pane to dock
  /// beside the input and answer. The shell subtracts navigation and gutters
  /// before testing this, so a 1280 dp desktop window shows the graph beside
  /// the workspace while narrower windows keep the stacked reading order.
  static const double workbenchSplit = 900;

  /// Whether a plot can dock beside the workbench at this body width.
  static bool workbenchSplits(double workbenchWidth) =>
      workbenchWidth >= workbenchSplit;

  /// Width at which the Assistant docks beside the workspace instead of
  /// opening as an overlay sheet.
  static const double assistantDock = 1280;

  /// Width above which fluid typography reaches its full 1.12x scale.
  static const double ultraWide = 1920;

  static const double railWidth = 72;
  static const double collapsedSidebarWidth = 72;

  static OdeBreakpointTier tierFor(double width) {
    if (width < compact) return OdeBreakpointTier.compact;
    if (width < medium) return OdeBreakpointTier.medium;
    if (width < expanded) return OdeBreakpointTier.expanded;
    return OdeBreakpointTier.ultra;
  }

  static bool isCompact(double width) => width < compact;
  static bool isMedium(double width) => width >= compact && width < medium;
  static bool isExpanded(double width) => width >= medium && width < expanded;
  static bool isUltra(double width) => width >= expanded;
  static bool hasSidebar(double width) => width >= medium;
  static bool hasRail(double width) => width >= compact && width < medium;

  /// Outer page padding for a viewport width.
  ///
  /// Phones get 12 dp on very narrow screens and 16 dp otherwise; tablets 20,
  /// standard laptops 24 and wide desktops 28-32 dp.
  static EdgeInsets outerPadding(double width) {
    final double horizontal;
    final double vertical;
    switch (tierFor(width)) {
      case OdeBreakpointTier.compact:
        horizontal = width < 360 ? 12 : 16;
        vertical = width < 360 ? 12 : 16;
      case OdeBreakpointTier.medium:
        horizontal = 20;
        vertical = 20;
      case OdeBreakpointTier.expanded:
        horizontal = 24;
        vertical = 24;
      case OdeBreakpointTier.ultra:
        horizontal = width >= ultraWide ? 32 : 28;
        vertical = width >= ultraWide ? 32 : 28;
    }
    return EdgeInsets.symmetric(horizontal: horizontal, vertical: vertical);
  }

  static double horizontalGutter(double width) => outerPadding(width).left;

  /// Smooth fluid scale factor: 1.0 on compact/medium, 1.04 on expanded and
  /// 1.08-1.12 between 1360 and 1920+ dp.
  static double fluidScale(double width) {
    if (width < medium) return 1.0;
    if (width < expanded) return 1.04;
    final t = ((width - expanded) / (ultraWide - expanded)).clamp(0.0, 1.0);
    return 1.08 + t * 0.04;
  }

  static double scaled(double width, double base) => base * fluidScale(width);

  /// Sidebar width falls inside the blueprint ranges: 240-264 dp on laptops
  /// and 264-288 dp on wide desktops.
  static double sidebarWidth(double width) {
    if (width >= ultraWide) return 280;
    if (width >= expanded) return 272;
    return 248;
  }

  /// Notebook inspector width: clamp(280, viewportWidth * 0.22, 380).
  static double inspectorWidth(double viewportWidth) =>
      (viewportWidth * 0.22).clamp(280.0, 380.0).toDouble();
}
