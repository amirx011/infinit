// The handwriting board is the recommended input path, so its controls are part
// of the contract: undo/redo, a confirmed clear, the guide-lines toggle and the
// eraser. The board reads ink through the recognizer and has no alternative
// sheet of its own; those live on the review screen.
import 'dart:async';
import 'dart:math' as math;

import 'package:flutter/material.dart';
import 'package:flutter_math_fork/flutter_math.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/shared/i18n/l10n.dart';
import 'package:infinit/src/features/scanner/board/board.dart';
import 'package:infinit/src/features/scanner/board/board_store.dart';
import 'package:infinit/src/shared/ui/theme.dart';
import 'support/locale_manifest.dart';

class _RecordingBoardStore extends BoardStore {
  _RecordingBoardStore({this.initial}) : super(android: true);

  final Map<String, dynamic>? initial;
  final saves = <Map<String, dynamic>>[];

  @override
  Future<Map<String, dynamic>?> load() async => initial;

  @override
  Future<void> save(Map<String, dynamic> ink) async => saves.add(ink);

  @override
  Future<void> clear() async {}
}

class _DelayedBoardStore extends BoardStore {
  _DelayedBoardStore(this.initial) : super(android: true);

  final Map<String, dynamic>? initial;
  final gate = Completer<void>();
  final saves = <Map<String, dynamic>>[];

  @override
  Future<Map<String, dynamic>?> load() async {
    await gate.future;
    return initial;
  }

  @override
  Future<void> save(Map<String, dynamic> ink) async => saves.add(ink);

  @override
  Future<void> clear() async {}
}

void main() {
  setUpAll(() async {
    I18n.instance = await I18n.load();
  });

  Future<void> pumpBoard(WidgetTester tester, L10n l10n) async {
    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false),
        home: HandwritingBoardPage(l10n: l10n),
      ),
    );
    await tester.pump();
  }

  testWidgets('the board exposes its toolbar actions', (tester) async {
    final l10n = const L10n(Locale('en'));
    await pumpBoard(tester, l10n);

    expect(find.text(l10n.t('scan.handwrite')), findsOneWidget);
    expect(find.byTooltip(l10n.t('scan.board_undo')), findsOneWidget);
    expect(find.byTooltip(l10n.t('scan.board_redo')), findsOneWidget);
    expect(find.byTooltip(l10n.t('scan.board_eraser')), findsOneWidget);
    expect(find.byIcon(Icons.spellcheck_rounded), findsNothing);
    expect(find.byIcon(Icons.fit_screen_rounded), findsNothing);
    expect(find.text(l10n.t('scan.board.empty_reading')), findsOneWidget);

    await tester.tap(find.byTooltip(l10n.t('scan.board.more')));
    await tester.pumpAndSettle();
    expect(find.text(l10n.t('scan.board_clear')), findsOneWidget);
    expect(find.text(l10n.t('scan.board.guides')), findsOneWidget);
  });

  testWidgets('every palette symbol typesets, including the radical', (
    tester,
  ) async {
    final l10n = const L10n(Locale('en'));
    await pumpBoard(tester, l10n);

    // A bare \sqrt used to reach the typesetter and paint
    // "Parser Error: Expected group after \sqrt"; the radical must be
    // typeset, so its fallback glyph stays unused.
    expect(find.text('√'), findsNothing);
    expect(find.textContaining('Parser Error'), findsNothing);
    expect(find.byType(Math), findsNWidgets(14));
  });

  testWidgets('the guide-lines toggle flips the board style', (tester) async {
    final l10n = const L10n(Locale('en'));
    await pumpBoard(tester, l10n);

    Future<CheckedPopupMenuItem<String>> openMenu() async {
      await tester.tap(find.byTooltip(l10n.t('scan.board.more')));
      await tester.pumpAndSettle();
      return tester.widget<CheckedPopupMenuItem<String>>(
        find.widgetWithText(
          CheckedPopupMenuItem<String>,
          l10n.t('scan.board.guides'),
        ),
      );
    }

    expect((await openMenu()).checked, isTrue);
    await tester.tap(
      find.widgetWithText(
        CheckedPopupMenuItem<String>,
        l10n.t('scan.board.guides'),
      ),
    );
    await tester.pumpAndSettle();
    expect((await openMenu()).checked, isFalse);
  });

  testWidgets('clearing the board asks for confirmation first', (tester) async {
    final l10n = const L10n(Locale('en'));
    await pumpBoard(tester, l10n);

    await tester.tap(find.byTooltip(l10n.t('scan.board.more')));
    await tester.pumpAndSettle();
    await tester.tap(
      find.widgetWithText(PopupMenuItem<String>, l10n.t('scan.board_clear')),
    );
    await tester.pumpAndSettle();
    expect(find.text(l10n.t('scan.board_clear_confirm')), findsOneWidget);

    await tester.tap(find.widgetWithText(TextButton, l10n.t('ui.cancel')));
    await tester.pumpAndSettle();
    expect(find.text(l10n.t('scan.board_clear_confirm')), findsNothing);
  });

  testWidgets('a draft from an earlier session is announced', (tester) async {
    final l10n = const L10n(Locale('en'));
    Map<String, dynamic> draft(int savedAt) => {
      'width': 390.0,
      'height': 500.0,
      'savedAt': savedAt,
      'strokes': [
        [
          [100.0, 100.0],
          [150.0, 150.0],
        ],
      ],
      'typed': <dynamic>[],
    };

    Future<void> pumpWith(Map<String, dynamic> data) async {
      await tester.pumpWidget(
        MaterialApp(
          theme: buildOdeTheme(dark: false),
          home: HandwritingBoardPage(
            key: UniqueKey(),
            l10n: l10n,
            store: _RecordingBoardStore(initial: data),
          ),
        ),
      );
      await tester.pump();
      await tester.pump();
    }

    await pumpWith(draft(1));
    expect(find.text(l10n.t('scan.board.resumed')), findsOneWidget);

    await tester.tap(find.byTooltip(l10n.t('ui.close')));
    await tester.pump();
    expect(find.text(l10n.t('scan.board.resumed')), findsNothing);

    // A draft saved moments ago belongs to this session and needs no banner.
    await pumpWith(draft(DateTime.now().millisecondsSinceEpoch));
    expect(find.text(l10n.t('scan.board.resumed')), findsNothing);
  });

  testWidgets('a malformed draft does not crash or drop valid ink', (
    tester,
  ) async {
    tester.view.physicalSize = const Size(800, 800);
    tester.view.devicePixelRatio = 1.0;
    addTearDown(tester.view.resetPhysicalSize);
    addTearDown(tester.view.resetDevicePixelRatio);
    final l10n = const L10n(Locale('en'));
    final store = _RecordingBoardStore(
      initial: {
        'width': 'wide',
        'height': true,
        'savedAt': 'yesterday',
        'strokes': [
          null,
          ['bad', 2],
          [1, 'bad'],
          [
            ['bad', 2],
            [1, 'bad'],
            [12, 34],
          ],
        ],
        'typed': [
          {'text': 'π', 'x': 'bad', 'y': null},
          {'text': 9, 'x': 1, 'y': 2},
        ],
      },
    );
    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false),
        home: HandwritingBoardPage(l10n: l10n, store: store),
      ),
    );
    await tester.pump();
    await tester.pump();
    expect(tester.takeException(), isNull);
    expect(find.text(l10n.t('scan.board.resumed')), findsOneWidget);

    await tester.tap(find.byType(OutlinedButton).at(3));
    await tester.pump(const Duration(milliseconds: 800));
    final saved = store.saves.last;
    final strokes = saved['strokes'] as List;
    expect(strokes, hasLength(1));
    expect(strokes.single as List, hasLength(1));
    final typed = (saved['typed'] as List).cast<Map>();
    expect(typed, hasLength(2));
  });

  testWidgets('a typed symbol joins the ink instead of a fixed corner', (
    tester,
  ) async {
    tester.view.physicalSize = const Size(800, 800);
    tester.view.devicePixelRatio = 1.0;
    addTearDown(tester.view.resetPhysicalSize);
    addTearDown(tester.view.resetDevicePixelRatio);
    final l10n = const L10n(Locale('en'));
    final store = _RecordingBoardStore();
    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false),
        home: HandwritingBoardPage(l10n: l10n, store: store),
      ),
    );
    await tester.pump();

    final canvas = find.byWidgetPredicate(
      (widget) =>
          widget is CustomPaint &&
          '${widget.painter.runtimeType}' == '_InkPainter',
    );
    await tester.drag(canvas, const Offset(60, 60));
    await tester.pump();
    // The fourth palette key is π; the palette starts with ∫ ∑ √.
    await tester.tap(find.byType(OutlinedButton).at(3));
    await tester.pump(const Duration(milliseconds: 800));

    expect(store.saves, isNotEmpty);
    final saved = store.saves.last;
    final stroke = (saved['strokes'] as List).first as List;
    final maxX = stroke
        .map((point) => (point[0] as num).toDouble())
        .reduce((a, b) => a > b ? a : b);
    final typed = (saved['typed'] as List).single as Map;
    expect(typed['text'], 'π');
    expect((typed['x'] as num).toDouble(), greaterThan(maxX));
  });

  testWidgets('typed symbols start a new line at the right edge', (
    tester,
  ) async {
    tester.view.physicalSize = const Size(800, 800);
    tester.view.devicePixelRatio = 1.0;
    addTearDown(tester.view.resetPhysicalSize);
    addTearDown(tester.view.resetDevicePixelRatio);
    final l10n = const L10n(Locale('en'));
    final store = _RecordingBoardStore(
      initial: {
        'width': 800.0,
        'height': 800.0,
        'savedAt': DateTime.now().millisecondsSinceEpoch,
        'strokes': [
          [
            [200.0, 300.0],
            [700.0, 300.0],
          ],
        ],
        'typed': <dynamic>[],
      },
    );
    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false),
        home: HandwritingBoardPage(l10n: l10n, store: store),
      ),
    );
    await tester.pump();
    await tester.pump();

    // The stroke reaches the right side of the board; once the row fills, the
    // next symbol starts a new line and the ones after it follow that line
    // sideways instead of stacking in the same spot.
    for (var i = 0; i < 6; i++) {
      await tester.tap(find.byType(OutlinedButton).at(3));
      await tester.pump();
    }
    await tester.pump(const Duration(milliseconds: 800));

    final saved = store.saves.last;
    final typed = ((saved['typed'] as List).cast<Map>());
    expect(typed, hasLength(6));
    final firstY = (typed.first['y'] as num).toDouble();
    final wrapped = typed
        .where((item) => (item['y'] as num).toDouble() > firstY)
        .toList();
    expect(wrapped.length, greaterThan(1), reason: 'the row never wrapped');
    expect(
      (wrapped.first['y'] as num).toDouble(),
      (wrapped.last['y'] as num).toDouble(),
      reason: 'the wrapped symbols should share one line',
    );
    for (var i = 1; i < wrapped.length; i++) {
      expect(
        (wrapped[i]['x'] as num).toDouble(),
        greaterThan((wrapped[i - 1]['x'] as num).toDouble()),
      );
    }
  });

  testWidgets('the board is localized in Persian', (tester) async {
    final l10n = const L10n(Locale('fa'));
    await pumpBoard(tester, l10n);
    expect(find.text(l10n.t('scan.board_hint')), findsOneWidget);
  });

  testWidgets('the writable canvas fills a portrait phone', (tester) async {
    tester.view.physicalSize = const Size(390, 844);
    tester.view.devicePixelRatio = 1.0;
    addTearDown(tester.view.resetPhysicalSize);
    addTearDown(tester.view.resetDevicePixelRatio);
    final l10n = const L10n(Locale('en'));
    await pumpBoard(tester, l10n);
    await tester.pump();

    final canvas = tester
        .widgetList<CustomPaint>(find.byType(CustomPaint))
        .firstWhere((paint) => '${paint.painter.runtimeType}' == '_InkPainter');
    // The old fixed 1600×900 surface was fitted into a ~390×220 strip on a
    // portrait phone. The canvas now owns the whole visible board area.
    expect(canvas.size.width, greaterThan(300));
    expect(canvas.size.height, greaterThan(400));
    expect(canvas.size.width, isNot(1600));
  });

  testWidgets('the writable canvas fills a landscape window', (tester) async {
    tester.view.physicalSize = const Size(1280, 720);
    tester.view.devicePixelRatio = 1.0;
    addTearDown(tester.view.resetPhysicalSize);
    addTearDown(tester.view.resetDevicePixelRatio);
    final l10n = const L10n(Locale('en'));
    await pumpBoard(tester, l10n);
    await tester.pump();

    final canvas = tester
        .widgetList<CustomPaint>(find.byType(CustomPaint))
        .firstWhere((paint) => '${paint.painter.runtimeType}' == '_InkPainter');
    expect(canvas.size.width, greaterThan(1000));
    expect(canvas.size.height, greaterThan(400));
  });

  testWidgets('the board fits a 320 dp phone at 200% text', (tester) async {
    tester.view.physicalSize = const Size(320, 568);
    tester.view.devicePixelRatio = 1.0;
    addTearDown(tester.view.resetPhysicalSize);
    addTearDown(tester.view.resetDevicePixelRatio);

    // The controls panel scrolls inside a capped share of the page, so the
    // tightest phone at the largest text size must not overflow and must keep
    // a usable canvas. Every shipped catalogue is exercised because the hint,
    // the warning and the button labels have different lengths.
    final problems = <String>[];
    final previous = FlutterError.onError;
    FlutterError.onError = (details) =>
        problems.add(details.exceptionAsString());
    try {
      for (final language in shippingLocaleCodes()) {
        await tester.pumpWidget(
          MaterialApp(
            theme: buildOdeTheme(dark: false),
            home: MediaQuery(
              data: const MediaQueryData(
                size: Size(320, 568),
                textScaler: TextScaler.linear(2),
              ),
              child: HandwritingBoardPage(l10n: L10n(Locale(language))),
            ),
          ),
        );
        await tester.pump();
        await tester.pump(const Duration(milliseconds: 400));

        final canvas = tester
            .widgetList<CustomPaint>(find.byType(CustomPaint))
            .firstWhere(
              (paint) => '${paint.painter.runtimeType}' == '_InkPainter',
            );
        expect(canvas.size.width, greaterThan(250), reason: language);
        expect(canvas.size.height, greaterThan(140), reason: language);
      }
    } finally {
      FlutterError.onError = previous;
    }
    await tester.pumpWidget(const SizedBox.shrink());
    expect(problems, isEmpty, reason: problems.join('\n'));
  });

  testWidgets('undo followed by redo restores the stroke', (tester) async {
    tester.view.physicalSize = const Size(800, 800);
    tester.view.devicePixelRatio = 1.0;
    addTearDown(tester.view.resetPhysicalSize);
    addTearDown(tester.view.resetDevicePixelRatio);
    final l10n = const L10n(Locale('en'));
    final store = _RecordingBoardStore();
    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false),
        home: HandwritingBoardPage(l10n: l10n, store: store),
      ),
    );
    await tester.pump();

    final canvas = find.byWidgetPredicate(
      (widget) =>
          widget is CustomPaint &&
          '${widget.painter.runtimeType}' == '_InkPainter',
    );
    await tester.drag(canvas, const Offset(60, 60));
    await tester.pump();

    await tester.tap(find.byTooltip(l10n.t('scan.board_undo')));
    await tester.pump();
    await tester.tap(find.byTooltip(l10n.t('scan.board_redo')));
    await tester.pump();
    await tester.pump(const Duration(milliseconds: 800));

    expect(store.saves, isNotEmpty);
    expect(store.saves.last['strokes'], hasLength(1));
  });

  testWidgets('undo walks ink and typed symbols in chronological order', (
    tester,
  ) async {
    tester.view.physicalSize = const Size(800, 800);
    tester.view.devicePixelRatio = 1.0;
    addTearDown(tester.view.resetPhysicalSize);
    addTearDown(tester.view.resetDevicePixelRatio);
    final l10n = const L10n(Locale('en'));
    final store = _RecordingBoardStore();
    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false),
        home: HandwritingBoardPage(l10n: l10n, store: store),
      ),
    );
    await tester.pump();

    final canvas = find.byWidgetPredicate(
      (widget) =>
          widget is CustomPaint &&
          '${widget.painter.runtimeType}' == '_InkPainter',
    );
    await tester.drag(canvas, const Offset(60, 60));
    await tester.pump();
    // π is the fourth palette key, so the ink came first and the symbol second.
    await tester.tap(find.byType(OutlinedButton).at(3));
    await tester.pump(const Duration(milliseconds: 800));

    await tester.tap(find.byTooltip(l10n.t('scan.board_undo')));
    await tester.pump(const Duration(milliseconds: 800));
    var saved = store.saves.last;
    expect(saved['typed'], isEmpty);
    expect(saved['strokes'], hasLength(1));

    await tester.tap(find.byTooltip(l10n.t('scan.board_undo')));
    await tester.pump(const Duration(milliseconds: 800));
    saved = store.saves.last;
    expect(saved['strokes'], isEmpty);
    expect(saved['typed'], isEmpty);

    await tester.tap(find.byTooltip(l10n.t('scan.board_redo')));
    await tester.pump(const Duration(milliseconds: 800));
    await tester.tap(find.byTooltip(l10n.t('scan.board_redo')));
    await tester.pump(const Duration(milliseconds: 800));
    saved = store.saves.last;
    expect(saved['strokes'], hasLength(1));
    expect(saved['typed'], hasLength(1));
  });

  testWidgets('typed undo survives a board resize', (tester) async {
    tester.view.physicalSize = const Size(800, 800);
    tester.view.devicePixelRatio = 1.0;
    addTearDown(tester.view.resetPhysicalSize);
    addTearDown(tester.view.resetDevicePixelRatio);
    final l10n = const L10n(Locale('en'));
    final store = _RecordingBoardStore();
    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false),
        home: HandwritingBoardPage(l10n: l10n, store: store),
      ),
    );
    await tester.pump();
    await tester.pump();

    // π joins the board, then the viewport changes and rescales the symbol.
    await tester.tap(find.byType(OutlinedButton).at(3));
    await tester.pump();
    tester.view.physicalSize = const Size(1000, 700);
    await tester.pump();
    await tester.pump();

    await tester.tap(find.byTooltip(l10n.t('scan.board_undo')));
    await tester.pump(const Duration(milliseconds: 800));
    expect(store.saves.last['typed'], isEmpty);

    await tester.tap(find.byTooltip(l10n.t('scan.board_redo')));
    await tester.pump(const Duration(milliseconds: 800));
    expect(store.saves.last['typed'], hasLength(1));
  });

  testWidgets('redo after a board resize restores the scaled stroke', (
    tester,
  ) async {
    tester.view.physicalSize = const Size(800, 800);
    tester.view.devicePixelRatio = 1.0;
    addTearDown(tester.view.resetPhysicalSize);
    addTearDown(tester.view.resetDevicePixelRatio);
    final l10n = const L10n(Locale('en'));
    final store = _RecordingBoardStore();
    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false),
        home: HandwritingBoardPage(l10n: l10n, store: store),
      ),
    );
    await tester.pump();
    await tester.pump();

    final canvas = find.byWidgetPredicate(
      (widget) =>
          widget is CustomPaint &&
          '${widget.painter.runtimeType}' == '_InkPainter',
    );
    await tester.drag(canvas, const Offset(80, 60));
    await tester.pump(const Duration(milliseconds: 800));

    final before = store.saves.last;
    final oldWidth = (before['width'] as num).toDouble();
    final oldHeight = (before['height'] as num).toDouble();
    final oldStroke = ((before['strokes'] as List).single as List)
        .map((p) => Offset((p[0] as num).toDouble(), (p[1] as num).toDouble()))
        .toList();
    expect(oldStroke, isNotEmpty);

    await tester.tap(find.byTooltip(l10n.t('scan.board_undo')));
    await tester.pump(const Duration(milliseconds: 800));
    expect(store.saves.last['strokes'], isEmpty);

    // Rotate/resize the board while the stroke is sitting in the redo stack.
    tester.view.physicalSize = const Size(1000, 700);
    await tester.pump();
    await tester.pump();
    await tester.pump();

    await tester.tap(find.byTooltip(l10n.t('scan.board_redo')));
    await tester.pump(const Duration(milliseconds: 800));
    final after = store.saves.last;
    final newWidth = (after['width'] as num).toDouble();
    final newHeight = (after['height'] as num).toDouble();
    expect(newWidth, greaterThan(oldWidth + 100));
    final redone = ((after['strokes'] as List).single as List)
        .map((p) => Offset((p[0] as num).toDouble(), (p[1] as num).toDouble()))
        .toList();
    expect(redone, hasLength(oldStroke.length));

    final scale = math.min(newWidth / oldWidth, newHeight / oldHeight);
    final dx = (newWidth - oldWidth * scale) / 2;
    final dy = (newHeight - oldHeight * scale) / 2;
    for (var i = 0; i < oldStroke.length; i++) {
      final expected = oldStroke[i] * scale + Offset(dx, dy);
      // Saved snapshots round coordinates, so allow the rounding drift while
      // still catching an unscaled pre-resize position.
      expect(redone[i].dx, closeTo(expected.dx, 2.0));
      expect(redone[i].dy, closeTo(expected.dy, 2.0));
    }
  });

  testWidgets('using the board twice does not pop the underlying route', (
    tester,
  ) async {
    final l10n = const L10n(Locale('en'));
    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false),
        home: Builder(
          builder: (context) => Scaffold(
            body: Center(
              child: TextButton(
                onPressed: () => Navigator.of(context).push(
                  MaterialPageRoute(
                    builder: (_) => HandwritingBoardPage(
                      l10n: l10n,
                      debugInk: const [
                        [Offset(100, 120), Offset(180, 200)],
                      ],
                    ),
                  ),
                ),
                child: const Text('open'),
              ),
            ),
          ),
        ),
      ),
    );
    await tester.tap(find.text('open'));
    await tester.pumpAndSettle();

    await tester.runAsync(() async {
      await tester.tap(find.text(l10n.t('scan.board_use')));
      await tester.tap(
        find.text(l10n.t('scan.board_use')),
        warnIfMissed: false,
      );
      for (var i = 0; i < 20; i++) {
        await Future<void>.delayed(const Duration(milliseconds: 25));
        await tester.pump();
      }
    });
    await tester.pumpAndSettle();

    expect(find.text('open'), findsOneWidget);
    expect(find.text(l10n.t('scan.board_use')), findsNothing);
  });

  testWidgets('leaving the board flushes the pending autosave', (tester) async {
    tester.view.physicalSize = const Size(800, 800);
    tester.view.devicePixelRatio = 1.0;
    addTearDown(tester.view.resetPhysicalSize);
    addTearDown(tester.view.resetDevicePixelRatio);
    final l10n = const L10n(Locale('en'));
    final store = _RecordingBoardStore();
    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false),
        home: HandwritingBoardPage(l10n: l10n, store: store),
      ),
    );
    await tester.pump();

    final canvas = find.byWidgetPredicate(
      (widget) =>
          widget is CustomPaint &&
          '${widget.painter.runtimeType}' == '_InkPainter',
    );
    await tester.drag(canvas, const Offset(60, 60));
    await tester.pump();
    // The 700 ms debounce has not fired yet.
    expect(store.saves, isEmpty);

    // Disposing the page must not drop the last stroke.
    await tester.pumpWidget(const SizedBox());
    expect(store.saves, isNotEmpty);
    final saved = store.saves.last;
    expect(saved['strokes'], isA<List<dynamic>>());
  });

  testWidgets('using the board returns the ink geometry with the image', (
    tester,
  ) async {
    final l10n = const L10n(Locale('en'));
    BoardCapture? captured;
    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false),
        home: Builder(
          builder: (context) => Scaffold(
            body: Center(
              child: TextButton(
                onPressed: () async {
                  captured = await Navigator.of(context).push<BoardCapture>(
                    MaterialPageRoute(
                      builder: (_) => HandwritingBoardPage(
                        l10n: l10n,
                        debugInk: const [
                          [Offset(100, 120), Offset(180, 200)],
                        ],
                      ),
                    ),
                  );
                },
                child: const Text('open'),
              ),
            ),
          ),
        ),
      ),
    );
    await tester.tap(find.text('open'));
    await tester.pumpAndSettle();

    // Rasterising the board goes through the real image codec.
    await tester.runAsync(() async {
      await tester.tap(find.text(l10n.t('scan.board_use')));
      for (var i = 0; i < 20; i++) {
        await Future<void>.delayed(const Duration(milliseconds: 25));
        await tester.pump();
      }
    });
    await tester.pumpAndSettle();

    expect(captured, isNotNull);
    expect(captured!.bytes, isNotEmpty);
    final ink = captured!.ink;
    expect(ink, isNotNull);
    expect(ink!['width'], greaterThan(0));
    expect(ink['height'], greaterThan(0));
    final strokes = ink['strokes'] as List;
    expect(strokes, hasLength(1));
    final stroke = strokes.single as List;
    expect(stroke, hasLength(2));
    for (final point in stroke) {
      expect(point, hasLength(2));
      expect((point as List)[0], isA<num>());
      expect(point[1], isA<num>());
    }
    expect(ink['typed'], isEmpty);
  });
  testWidgets('ink drawn while the draft loads is not overwritten', (
    tester,
  ) async {
    tester.view.physicalSize = const Size(800, 800);
    tester.view.devicePixelRatio = 1.0;
    addTearDown(tester.view.resetPhysicalSize);
    addTearDown(tester.view.resetDevicePixelRatio);
    final l10n = const L10n(Locale('en'));
    final store = _DelayedBoardStore({
      'width': 400.0,
      'height': 400.0,
      'savedAt': 1,
      'strokes': [
        [
          [1, 1],
          [2, 2],
        ],
      ],
      'typed': <dynamic>[],
    });
    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false),
        home: HandwritingBoardPage(l10n: l10n, store: store),
      ),
    );
    await tester.pump();

    final canvas = find.byWidgetPredicate(
      (widget) =>
          widget is CustomPaint &&
          '${widget.painter.runtimeType}' == '_InkPainter',
    );
    final gesture = await tester.startGesture(tester.getCenter(canvas));
    await tester.pump();
    await gesture.moveBy(const Offset(22, 22));
    await tester.pump();
    await gesture.moveBy(const Offset(22, 22));
    await tester.pump();
    await gesture.moveBy(const Offset(22, 22));
    await tester.pump();
    await gesture.up();
    await tester.pump();

    store.gate.complete();
    await tester.pump();
    await tester.pump();

    // Moving to the next second flushes the debounced save.
    await tester.pump(const Duration(milliseconds: 800));
    expect(store.saves, isNotEmpty);
    final saved = store.saves.last;
    final strokes = saved['strokes'] as List;
    expect(strokes, hasLength(1));
    // The local stroke never carries the coordinates of the delayed draft.
    expect((strokes.single as List).first, isNot(equals([1, 1])));
    expect((saved['width'] as num).toDouble(), isNot(400.0));
    expect((saved['height'] as num).toDouble(), isNot(400.0));
  });
}
