// The handwriting board is the recommended input path, so its controls are part
// of the contract: undo/redo, a confirmed clear, the guide-lines toggle and the
// eraser. The board reads ink through the recognizer and has no alternative
// sheet of its own; those live on the review screen.
import 'package:flutter/material.dart';
import 'package:flutter_math_fork/flutter_math.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/i18n/catalog.dart';
import 'package:infinit/src/l10n.dart';
import 'package:infinit/src/scanner/board.dart';
import 'package:infinit/src/scanner/board_store.dart';
import 'package:infinit/src/theme.dart';

class _RecordingBoardStore extends BoardStore {
  _RecordingBoardStore() : super(android: true);

  final saves = <Map<String, dynamic>>[];

  @override
  Future<Map<String, dynamic>?> load() async => null;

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
    await tester.tap(find.text(l10n.t('scan.board.guides')));
    await tester.pumpAndSettle();
    expect((await openMenu()).checked, isFalse);
  });

  testWidgets('clearing the board asks for confirmation first', (tester) async {
    final l10n = const L10n(Locale('en'));
    await pumpBoard(tester, l10n);

    await tester.tap(find.byTooltip(l10n.t('scan.board.more')));
    await tester.pumpAndSettle();
    await tester.tap(find.text(l10n.t('scan.board_clear')));
    await tester.pumpAndSettle();
    expect(find.text(l10n.t('scan.board_clear_confirm')), findsOneWidget);

    await tester.tap(find.widgetWithText(TextButton, l10n.t('ui.cancel')));
    await tester.pumpAndSettle();
    expect(find.text(l10n.t('scan.board_clear_confirm')), findsNothing);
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
}
