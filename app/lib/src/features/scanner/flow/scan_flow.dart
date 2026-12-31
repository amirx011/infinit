// One scan flow shared by every expression field in the app.
//
// The entry point is a single sheet: camera on Android, gallery, handwriting
// board and the keyboard, plus paste on desktop. Whatever the source, the user
// gets the same review screen: the picture, a rendered LaTeX preview, an
// editable expression and a "Use" button. Nothing is solved here; the caller
// only receives the confirmed text.
import 'dart:async';
import 'dart:isolate';
import 'dart:math' as math;
import 'dart:ui' as ui;

import 'package:file_selector/file_selector.dart';
import 'package:flutter/foundation.dart';
import 'package:flutter/material.dart';
import 'package:flutter/semantics.dart';
import 'package:flutter/services.dart';
import 'package:flutter_math_fork/flutter_math.dart';
import 'package:image/image.dart' as img;

import '../../../shared/i18n/l10n.dart';
import '../../../engine/native_engine.dart';
import '../recognition/scan_router.dart';
import '../engine/scanner_engine.dart';
import '../../../shared/ui/theme.dart';
import '../../../shared/widgets/math_text.dart';
import '../board/board.dart';
import '../camera/camera_page.dart';
import '../capture/capture_store.dart';
import '../capture/desktop_import.dart';
import '../processing/perspective.dart';
import '../../../shared/ui/design.dart';
import 'package:infinit/src/shared/i18n/i18n_keys.g.dart';

part 'scan_crop.dart';
part 'scan_entry.dart';
part 'scan_flow_page.dart';
part 'scan_result.dart';
part 'scan_stages.dart';
