// Lightweight plotting for the Flutter UI.
//
// Every chart is painted with a CustomPainter so the same widget runs on
// Linux, Android and the web without a Python or gnuplot dependency.
import 'dart:math' as math;

import 'package:flutter/foundation.dart' show listEquals, mapEquals, setEquals;
import 'package:flutter/gestures.dart';
import 'package:flutter/material.dart';

import '../../../app/shell/app_state.dart';
import 'plot_models.dart';
import '../i18n/l10n.dart';
import '../models/models.dart';
import '../../engine/native_engine.dart';
import '../ui/theme.dart';
import '../widgets/widgets.dart';
import '../ui/design.dart';
import 'package:infinit/src/shared/i18n/i18n_keys.g.dart';

export 'plot_models.dart';

part 'plot_canvas.dart';
part 'plot_shell.dart';
part 'plot_widgets.dart';
part 'plot_3d.dart';
part 'plot_stats.dart';
part 'plot_linalg.dart';
