// Lightweight plotting for the Flutter UI.
//
// Every chart is painted with a CustomPainter so the same widget runs on
// Linux, Android and the web without a Python or gnuplot dependency.
import 'dart:math' as math;

import 'package:flutter/foundation.dart' show mapEquals;
import 'package:flutter/material.dart';

import 'app_state.dart';
import 'charts/plot_models.dart';
import 'l10n.dart';
import 'models.dart';
import 'native_engine.dart';
import 'theme.dart';
import 'widgets.dart';

export 'charts/plot_models.dart';

part 'charts/plot_canvas.dart';
part 'charts/plot_widgets.dart';
part 'charts/plot_3d.dart';
part 'charts/plot_stats.dart';
