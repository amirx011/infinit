// In-app handwriting board. Strokes stay on the device and go straight to the
// recognizer, which returns the reading. Recognition runs on a short debounce
// for a live preview; the user confirms before anything is solved.
import 'dart:async';
import 'dart:math' as math;
import 'dart:typed_data';
import 'dart:ui' as ui;

import 'package:flutter/material.dart';
import 'package:flutter/semantics.dart';
import 'package:flutter_math_fork/flutter_math.dart';

import '../../../shared/i18n/l10n.dart';
import '../../../shared/widgets/widgets.dart';
import '../recognition/scan_router.dart';
import '../engine/scanner_engine.dart';
import '../../../shared/ui/theme.dart';
import 'board_store.dart';
import '../../../shared/ui/design.dart';
import 'package:infinit/src/shared/i18n/i18n_keys.g.dart';

part 'board_page.dart';
part 'board_ink.dart';

/// The board's result: the ink as pixels plus the reading that belongs to
/// those pixels. Passing the reading along skips a second recognition of the
/// same strokes on the review screen.
class BoardCapture {
  const BoardCapture({required this.bytes, this.reading, this.ink});

  final Uint8List bytes;
  final ScanResult? reading;

  /// The strokes behind [bytes], in board coordinates, plus what the user typed
  /// into the board. The review screen needs them to record a training sample
  /// only after the expression is confirmed.
  final Map<String, dynamic>? ink;
}

class HandwritingBoardPage extends StatefulWidget {
  const HandwritingBoardPage({
    super.key,
    required this.l10n,
    this.debugInk,
    this.store,
  });

  final L10n l10n;

  /// Strokes in board coordinates, for screenshot capture and tests. When set,
  /// the saved board is not restored.
  final List<List<Offset>>? debugInk;

  /// Storage override for tests; production uses the platform store.
  final BoardStore? store;

  @override
  State<HandwritingBoardPage> createState() => _HandwritingBoardPageState();
}
