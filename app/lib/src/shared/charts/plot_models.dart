// Data models shared by the chart widgets and their painters.
//
// These types describe what to draw; layout and painting live in charts.dart.
import 'package:flutter/material.dart';

import '../models/models.dart';

enum PlotMarkerKind { hole, point, singular }

class PlotSeries {
  const PlotSeries({
    required this.xs,
    required this.ys,
    required this.color,
    this.label,
    this.width = 2.2,
    this.dashed = false,
    this.fill = false,
  });

  final List<double> xs;
  final List<double> ys;
  final Color color;
  final String? label;
  final double width;
  final bool dashed;

  /// Shades the area between the curve and the x-axis.
  final bool fill;
}

class PlotMarker {
  const PlotMarker({
    required this.x,
    required this.y,
    required this.color,
    this.kind = PlotMarkerKind.point,
    this.label,
  });

  final double x;
  final double y;
  final Color color;
  final PlotMarkerKind kind;
  final String? label;
}

/// A vertical shaded band, used to show the domain on an x-axis.
class PlotBand {
  const PlotBand({
    required this.interval,
    required this.color,
    this.label,
    this.horizontal = false,
  });

  final IntervalView interval;
  final Color color;
  final String? label;

  /// When true the interval is shaded on the y-axis (a range band).
  final bool horizontal;
}

/// One direction-field arrow at (x, y) with local slope y'.
class PlotArrow {
  const PlotArrow({required this.x, required this.y, required this.slope});

  final double x;
  final double y;
  final double slope;
}

class PlotSpec {
  const PlotSpec({
    this.series = const [],
    this.markers = const [],
    this.bands = const [],
    this.asymptotes = const [],
    this.guides = const [],
    this.arrows = const [],
    this.xMin,
    this.xMax,
    this.yMin,
    this.yMax,
    this.xLabel,
    this.yLabel,
    this.showGrid = true,
    this.showAxes = true,
    this.emptyMessage,
  });

  final List<PlotSeries> series;
  final List<PlotMarker> markers;
  final List<PlotBand> bands;
  final List<double> asymptotes;

  /// Vertical reference lines (for example the point a limit approaches).
  final List<double> guides;
  final List<PlotArrow> arrows;
  final double? xMin;
  final double? xMax;
  final double? yMin;
  final double? yMax;
  final String? xLabel;
  final String? yLabel;
  final bool showGrid;
  final bool showAxes;
  final String? emptyMessage;

  List<String> get legend {
    final seen = <String>{};
    final out = <String>[];
    for (final s in series) {
      final label = s.label;
      if (label == null || label.isEmpty) continue;
      if (seen.add(label)) out.add(label);
    }
    // A labelled band (the mean ± one standard deviation, for instance) is a
    // first-class part of the plot and belongs in the legend too.
    for (final b in bands) {
      final label = b.label;
      if (label == null || label.isEmpty) continue;
      if (seen.add(label)) out.add(label);
    }
    return out;
  }

  Color? colorOfLabel(String label) {
    for (final s in series) {
      if (s.label == label) return s.color;
    }
    for (final b in bands) {
      if (b.label == label) return b.color;
    }
    return null;
  }
}
