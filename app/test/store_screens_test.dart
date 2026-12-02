// Captures the store and README screens from the real widget tree.
//
// Run it explicitly; the full suite skips it:
//
//   INFINIT_CAPTURE=1 flutter test --no-pub test/store_screens_test.dart
//
// The raw PNGs land in ../docs/store/myket/screenshots/raw and are framed and
// captioned by scripts/make_store_assets.py. The scene list follows plan §12
// phase 8: home, solved equation, graph, scan review, ink board, matrix
// workbench, study article, dark Persian, plus English and larger breakpoints
// for the README.
import 'dart:io';
import 'dart:ui' as ui;

import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/i18n/catalog.dart';
import 'package:infinit/src/l10n.dart';
import 'package:infinit/src/scanner/board.dart';
import 'package:infinit/src/scanner/scan_flow.dart';
import 'package:infinit/src/scanner_engine.dart';
import 'package:infinit/src/theme.dart';
import 'package:infinit/src/widgets.dart';

import 'support/ux_harness.dart';

const _phone = Size(390, 844);
const _tablet = Size(820, 1180);
const _desktop = Size(1280, 860);

final bool _enabled = Platform.environment['INFINIT_CAPTURE'] == '1';

Future<void> _save(
  WidgetTester tester,
  String name, {
  double pixelRatio = 3,
}) async {
  final boundary = await shotBoundary(tester);
  final bytes = await tester.runAsync(() async {
    final image = await boundary.toImage(pixelRatio: pixelRatio);
    final data = await image.toByteData(format: ui.ImageByteFormat.png);
    image.dispose();
    return data?.buffer.asUint8List();
  });
  final dir = Directory('../docs/store/myket/screenshots/raw');
  dir.createSync(recursive: true);
  File('${dir.path}/$name.png').writeAsBytesSync(bytes!);
}

void _phoneView(WidgetTester tester) {
  tester.view.devicePixelRatio = 1;
  tester.view.physicalSize = _phone;
  addTearDown(tester.view.resetPhysicalSize);
  addTearDown(tester.view.resetDevicePixelRatio);
}

Future<void> _openApp(
  WidgetTester tester,
  L10n l,
  Size size, {
  bool dark = false,
  int startPage = 0,
}) async {
  // A second app in the same test must be a fresh tree; otherwise the shell
  // keeps its first page index and the shot shows the wrong screen.
  await tester.pumpWidget(const SizedBox.shrink());
  await tester.pump();
  tester.view.devicePixelRatio = 1;
  tester.view.physicalSize = size;
  addTearDown(tester.view.resetPhysicalSize);
  addTearDown(tester.view.resetDevicePixelRatio);
  final settings = await uxSettings(
    locale: l.locale,
    dark: dark,
    startPage: startPage,
  );
  await pumpApp(tester, settings, size);
  // pumpApp sets its own view size; restore the requested one for the shot.
  tester.view.physicalSize = size;
  await tester.pump();
}

/// A bare page, for the two screens the shell opens as a sheet from the scan
/// flow. The MaterialApp is needed for the AppBar and for the math renderer.
Widget _page(Widget child, {required bool dark}) => RepaintBoundary(
  key: shotKey,
  child: MaterialApp(
    debugShowCheckedModeBanner: false,
    theme: buildOdeTheme(dark: dark),
    home: Directionality(textDirection: TextDirection.rtl, child: child),
  ),
);

/// Gives an engine call real time to finish. `pumpAndSettle` advances the
/// fake clock, so a pending plot request hits its 60 s timeout before the
/// isolate has replied; a real delay is the only way to wait.
Future<void> _settleEngine(WidgetTester tester) async {
  await tester.pump();
  await tester.runAsync(
    () => Future<void>.delayed(const Duration(milliseconds: 900)),
  );
  await tester.pumpAndSettle();
}

Future<void> _solveOde(
  WidgetTester tester,
  L10n l, {
  String input = "y' = 2*x",
}) async {
  await tester.enterText(find.byType(TextField).first, input);
  await tester.tap(
    find.ancestor(
      of: find.text(l.t('ui.solve_equation')),
      matching: find.byType(FilledButton),
    ),
  );
  await awaitUntil(tester, find.byType(ResultView));
  await tester.pumpAndSettle();
}

/// A handwritten "x^2 + 1" in board coordinates. The board sizes its canvas at
/// 1600x900, so the demo ink is placed on that grid rather than in screen
/// pixels; a test gesture is turned into a dot by the pan slop.
const _demoInk = <List<Offset>>[
  // x
  [Offset(520, 360), Offset(620, 470), Offset(720, 580)],
  [Offset(720, 360), Offset(620, 470), Offset(510, 580)],
  // superscript 2
  [
    Offset(742, 336),
    Offset(756, 312),
    Offset(782, 302),
    Offset(808, 312),
    Offset(818, 336),
    Offset(812, 358),
    Offset(792, 376),
    Offset(764, 392),
    Offset(742, 406),
    Offset(822, 406),
  ],
  // +
  [Offset(880, 520), Offset(980, 520)],
  [Offset(930, 470), Offset(930, 570)],
  // 1
  [Offset(1035, 400), Offset(1075, 360), Offset(1075, 585)],
  [Offset(1040, 585), Offset(1110, 585)],
];

ScanResult _sampleReading() {
  const boxes = <List<int>>[
    [35, 60, 150, 205],
    [160, 35, 230, 100],
    [245, 110, 325, 145],
    [380, 65, 495, 190],
    [500, 75, 600, 205],
    [615, 95, 695, 150],
    [730, 60, 845, 190],
    [865, 105, 945, 150],
    [965, 55, 1030, 205],
  ];
  const labels = ['x', '2', '-', '5', 'x', '+', '6', '=', '0'];
  final reading = ScanResult(
    expression: 'x^2-5x+6=0',
    latex: r'x^{2}-5x+6=0',
    kind: 'expression',
    parts: const {},
    confidence: 0.91,
    skewDegrees: 0.0,
    binarization: 'sauvola',
    width: 1031,
    height: 221,
    symbols: boxes.length,
    lines: const ['x^2-5x+6=0'],
    glyphs: [
      for (var i = 0; i < boxes.length; i++)
        ScanGlyph(
          id: i,
          label: labels[i],
          score: 0.91,
          margin: 0.4,
          box: boxes[i],
          alternatives: const [],
        ),
    ],
    repaired: false,
    session: 0,
    overrides: const {},
    status: 'ok',
    parseValid: true,
    timing: const {'preprocess': 7.2, 'segment': 0.3},
    alternatives: const [
      ScanReading(
        expression: 'x^2-5x+5=0',
        latex: r'x^{2}-5x+5=0',
        cost: 0.18,
        valid: true,
      ),
      ScanReading(
        expression: 'x^2+5x+6=0',
        latex: r'x^{2}+5x+6=0',
        cost: 0.31,
        valid: true,
      ),
    ],
    engine: 'classical',
  );
  return reading;
}

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();
  setUpAll(() async {
    await loadUxFonts();
    I18n.instance = await I18n.load();
  });
  setUp(guardLayoutErrors);

  // ---- Persian, phone: the primary store set -----------------------------

  testWidgets('home', (tester) async {
    if (!_enabled) return;
    const l = L10n(Locale('fa'));
    await _openApp(tester, l, _phone);
    await _save(tester, '01-home-fa-light');
  }, skip: !_enabled);

  testWidgets('solved equation and graph', (tester) async {
    if (!_enabled) return;
    const l = L10n(Locale('fa'));
    await _openApp(tester, l, _phone, startPage: 2);
    await _solveOde(tester, l);
    await _save(tester, '02-result-fa-light');
    await tester.tap(find.text(l.t('ui.graph')));
    await _settleEngine(tester);
    // Bring the plot itself into the frame; the answer card above it would
    // leave only the top half of the field visible.
    await tester.dragFrom(const Offset(195, 300), const Offset(0, -260));
    await tester.pumpAndSettle();
    await _save(tester, '03-graph-fa-light');
  }, skip: !_enabled);

  testWidgets('scan review', (tester) async {
    if (!_enabled) return;
    const l = L10n(Locale('fa'));
    final bytes = File('../scanner/samples/quadratic_photo.png')
        .readAsBytesSync();
    final reading = _sampleReading();
    _phoneView(tester);
    await tester.runAsync(() async {
      await tester.pumpWidget(
        _page(
          ScanFlowPage(l10n: l, bytes: bytes, debugResult: reading),
          dark: false,
        ),
      );
      for (var i = 0; i < 20; i++) {
        await Future<void>.delayed(const Duration(milliseconds: 25));
        await tester.pump();
      }
    });
    await tester.pump();
    await _save(tester, '04-scan-fa-light');
  }, skip: !_enabled);

  testWidgets('ink board', (tester) async {
    if (!_enabled) return;
    const l = L10n(Locale('fa'));
    _phoneView(tester);
    await tester.pumpWidget(
      _page(
        const HandwritingBoardPage(l10n: l, debugInk: _demoInk),
        dark: false,
      ),
    );
    await tester.pump(const Duration(milliseconds: 400));
    await _save(tester, '05-ink-fa-light');
  }, skip: !_enabled);

  testWidgets('matrix workbench', (tester) async {
    if (!_enabled) return;
    const l = L10n(Locale('fa'));
    await _openApp(tester, l, _phone, startPage: 128);
    await _save(tester, '06-matrix-fa-light');
  }, skip: !_enabled);

  testWidgets('study article', (tester) async {
    if (!_enabled) return;
    const l = L10n(Locale('fa'));
    await _openApp(tester, l, _phone, startPage: 116);
    await _save(tester, '07-study-fa-light');
  }, skip: !_enabled);

  testWidgets('dark Persian', (tester) async {
    if (!_enabled) return;
    const l = L10n(Locale('fa'));
    await _openApp(tester, l, _phone, dark: true, startPage: 2);
    await _solveOde(tester, l);
    await _save(tester, '08-dark-fa');
  }, skip: !_enabled);

  // ---- Persian, dark: the Myket dark set -------------------------------

  testWidgets('dark home', (tester) async {
    if (!_enabled) return;
    const l = L10n(Locale('fa'));
    await _openApp(tester, l, _phone, dark: true);
    await _save(tester, 'd-01-home');
  }, skip: !_enabled);

  testWidgets('dark solved equation and graph', (tester) async {
    if (!_enabled) return;
    const l = L10n(Locale('fa'));
    await _openApp(tester, l, _phone, dark: true, startPage: 2);
    await _solveOde(tester, l);
    await _save(tester, 'd-02-result');
    await tester.tap(find.text(l.t('ui.graph')));
    await _settleEngine(tester);
    await tester.dragFrom(const Offset(195, 300), const Offset(0, -260));
    await tester.pumpAndSettle();
    await _save(tester, 'd-03-graph');
  }, skip: !_enabled);

  testWidgets('dark scan review', (tester) async {
    if (!_enabled) return;
    const l = L10n(Locale('fa'));
    final bytes = File('../scanner/samples/quadratic_photo.png')
        .readAsBytesSync();
    final reading = _sampleReading();
    _phoneView(tester);
    await tester.runAsync(() async {
      await tester.pumpWidget(
        _page(
          ScanFlowPage(l10n: l, bytes: bytes, debugResult: reading),
          dark: true,
        ),
      );
      for (var i = 0; i < 20; i++) {
        await Future<void>.delayed(const Duration(milliseconds: 25));
        await tester.pump();
      }
    });
    await tester.pump();
    await _save(tester, 'd-04-scan');
  }, skip: !_enabled);

  testWidgets('dark ink board', (tester) async {
    if (!_enabled) return;
    const l = L10n(Locale('fa'));
    _phoneView(tester);
    await tester.pumpWidget(
      _page(
        const HandwritingBoardPage(l10n: l, debugInk: _demoInk),
        dark: true,
      ),
    );
    await tester.pump(const Duration(milliseconds: 400));
    await _save(tester, 'd-05-ink');
  }, skip: !_enabled);

  testWidgets('dark matrix workbench', (tester) async {
    if (!_enabled) return;
    const l = L10n(Locale('fa'));
    await _openApp(tester, l, _phone, dark: true, startPage: 128);
    await _save(tester, 'd-06-matrix');
  }, skip: !_enabled);

  testWidgets('dark study article', (tester) async {
    if (!_enabled) return;
    const l = L10n(Locale('fa'));
    await _openApp(tester, l, _phone, dark: true, startPage: 116);
    await _save(tester, 'd-07-study');
  }, skip: !_enabled);

  testWidgets('dark settings', (tester) async {
    if (!_enabled) return;
    const l = L10n(Locale('fa'));
    await _openApp(tester, l, _phone, dark: true, startPage: 22);
    await _save(tester, 'd-08-settings');
  }, skip: !_enabled);

  // ---- Persian, larger breakpoints: README and gallery -------------------

  testWidgets('desktop split', (tester) async {
    if (!_enabled) return;
    const l = L10n(Locale('fa'));
    await _openApp(tester, l, _desktop, startPage: 2);
    await _solveOde(tester, l);
    await _save(tester, '09-desktop-result-fa', pixelRatio: 1.5);
    await _openApp(tester, l, _desktop);
    await _save(tester, '10-desktop-home-fa', pixelRatio: 1.5);
    await _openApp(tester, l, _desktop, dark: true, startPage: 2);
    await _solveOde(tester, l);
    await _save(tester, 'd-desktop-result', pixelRatio: 1.5);
  }, skip: !_enabled);

  testWidgets('tablet workbench', (tester) async {
    if (!_enabled) return;
    const l = L10n(Locale('fa'));
    await _openApp(tester, l, _tablet, startPage: 128);
    await _save(tester, '11-tablet-matrix-fa', pixelRatio: 2);
  }, skip: !_enabled);

  // ---- English secondary set ---------------------------------------------

  testWidgets('English secondary set', (tester) async {
    if (!_enabled) return;
    const l = L10n(Locale('en'));
    await _openApp(tester, l, _phone);
    await _save(tester, 'en-01-home');
    await _openApp(tester, l, _phone, startPage: 2);
    await _solveOde(tester, l);
    await _save(tester, 'en-02-result');
    await tester.tap(find.text(l.t('ui.graph')));
    await _settleEngine(tester);
    await tester.dragFrom(const Offset(195, 300), const Offset(0, -260));
    await tester.pumpAndSettle();
    await _save(tester, 'en-03-graph');
    await _openApp(tester, l, _phone, startPage: 128);
    await _save(tester, 'en-04-matrix');
    await _openApp(tester, l, _desktop, startPage: 2);
    await _solveOde(tester, l);
    await _save(tester, 'en-05-desktop-result', pixelRatio: 1.5);
    await _openApp(tester, l, _desktop);
    await _save(tester, 'en-06-desktop-home', pixelRatio: 1.5);
    await _openApp(tester, l, _desktop, dark: true, startPage: 2);
    await _solveOde(tester, l);
    await _save(tester, 'en-09-desktop-result-dark', pixelRatio: 1.5);
    await _openApp(tester, l, _phone, dark: true, startPage: 2);
    await _solveOde(tester, l);
    await _save(tester, 'en-10-result-dark');
    await _openApp(tester, l, _desktop, dark: true, startPage: 2);
    await _solveOde(tester, l);
    await tester.tap(find.text(l.t('ui.graph')));
    await _settleEngine(tester);
    await _save(tester, 'en-11-desktop-graph-dark', pixelRatio: 1.5);
    await _openApp(tester, l, _phone, dark: true, startPage: 128);
    await _save(tester, 'en-12-matrix-dark');
    await tester.tap(find.text('Show the answer and steps'));
    await _settleEngine(tester);
    await _save(tester, 'en-14-matrix-answer-dark');
  }, skip: !_enabled);

  testWidgets('English scan review', (tester) async {
    if (!_enabled) return;
    const l = L10n(Locale('en'));
    final bytes = File('../scanner/samples/quadratic_photo.png')
        .readAsBytesSync();
    final reading = _sampleReading();
    _phoneView(tester);
    await tester.runAsync(() async {
      await tester.pumpWidget(
        _page(
          ScanFlowPage(l10n: l, bytes: bytes, debugResult: reading),
          dark: false,
        ),
      );
      for (var i = 0; i < 20; i++) {
        await Future<void>.delayed(const Duration(milliseconds: 25));
        await tester.pump();
      }
    });
    await tester.pump();
    await _save(tester, 'en-07-scan');
  }, skip: !_enabled);

  testWidgets('English ink board', (tester) async {
    if (!_enabled) return;
    const l = L10n(Locale('en'));
    _phoneView(tester);
    await tester.pumpWidget(
      _page(
        const HandwritingBoardPage(l10n: l, debugInk: _demoInk),
        dark: false,
      ),
    );
    await tester.pump(const Duration(milliseconds: 400));
    await _save(tester, 'en-08-ink');
  }, skip: !_enabled);
}
