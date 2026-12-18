// Captures the store and README screens from the real widget tree.
//
// Run it explicitly; the full suite skips it:
//
//   INFINIT_CAPTURE=1 flutter test --no-pub test/store_screens_test.dart
//
// Every run starts by deleting ../docs/store/captures, so a scene that no
// longer exists cannot leave a stale image behind. Ten scenes are captured in
// four sets - Persian light/dark for Myket, English light/dark for the English
// reference - and the English extras add one README hero, a result/graph pair
// and six desktop workbenches (notebook included). scripts/common/make_store_assets.py
// and scripts/common/make_github_assets.py frame them.
import 'dart:io';
import 'dart:ui' as ui;

import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/shared/i18n/l10n.dart';
import 'package:infinit/src/features/scanner/board/board.dart';
import 'package:infinit/src/features/scanner/flow/scan_flow.dart';
import 'package:infinit/src/features/scanner/engine/scanner_engine.dart';
import 'package:infinit/src/shared/ui/theme.dart';
import 'package:infinit/src/shared/widgets/widgets.dart';

import 'support/ux_harness.dart';

const _phone = Size(390, 844);
const _desktop = Size(1280, 860);

final bool _enabled = Platform.environment['INFINIT_CAPTURE'] == '1';

/// A focused run (--plain-name) sets this so it does not wipe the other sets.
final bool _keepCaptures = Platform.environment['INFINIT_CAPTURE_KEEP'] == '1';

/// One output set: a locale, a theme and the folder under docs/store/captures.
class _Set {
  const _Set(this.folder, this.locale, this.dark);

  final String folder;
  final String locale;
  final bool dark;
}

const _sets = <_Set>[
  _Set('fa-light', 'fa', false),
  _Set('fa-dark', 'fa', true),
  _Set('en-light', 'en', false),
  _Set('en-dark', 'en', true),
];

Directory get _captures => Directory('../docs/store/captures');

Future<void> _save(
  WidgetTester tester,
  String folder,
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
  final dir = Directory('${_captures.path}/$folder');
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
Widget _page(Widget child, {required bool dark, required bool rtl}) =>
    RepaintBoundary(
      key: shotKey,
      child: MaterialApp(
        debugShowCheckedModeBanner: false,
        theme: buildOdeTheme(dark: dark),
        home: Directionality(
          textDirection: rtl ? TextDirection.rtl : TextDirection.ltr,
          child: child,
        ),
      ),
    );

/// Gives an engine call real time to finish. `pumpAndSettle` advances the
/// fake clock, so a pending plot request hits its 60 s timeout before the
/// isolate has replied; a real delay is the only way to wait.
Future<void> _settleEngine(
  WidgetTester tester, {
  int milliseconds = 900,
}) async {
  await tester.pump();
  await tester.runAsync(
    () => Future<void>.delayed(Duration(milliseconds: milliseconds)),
  );
  await tester.pumpAndSettle();
}

Future<void> _pinch(WidgetTester tester, Offset center, double fromHalf, double toHalf) async {
  final a = await tester.startGesture(center - Offset(fromHalf, 0));
  final b = await tester.startGesture(center + Offset(fromHalf, 0));
  await tester.pump();
  await a.moveTo(center - Offset(toHalf, 0));
  await b.moveTo(center + Offset(toHalf, 0));
  await tester.pump();
  await a.up();
  await b.up();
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
  final reading = ScanResult(
    expression: 'x^2-5x+6=0',
    latex: r'x^{2}-5x+6=0',
    kind: 'expression',
    parts: const {},
    confidence: 0.91,
    width: 1031,
    height: 221,
    lines: const ['x^2-5x+6=0'],
    status: 'ok',
    parseValid: true,
    timing: const {'preprocess': 7.2, 'encode': 410.0, 'decode': 340.0},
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
    engine: 'onnx',
  );
  return reading;
}

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();
  setUpAll(() async {
    if (_enabled && !_keepCaptures && _captures.existsSync()) {
      _captures.deleteSync(recursive: true);
    }
    await loadUxFonts();
    I18n.instance = await I18n.load();
  });
  setUp(guardLayoutErrors);

  // ---- Ten scenes, each captured in all four sets ------------------------

  testWidgets('home', (tester) async {
    for (final set in _sets) {
      final l = L10n(Locale(set.locale));
      await _openApp(tester, l, _phone, dark: set.dark);
      await _save(tester, set.folder, '01-home');
    }
  }, skip: !_enabled);

  testWidgets('solved equation', (tester) async {
    for (final set in _sets) {
      final l = L10n(Locale(set.locale));
      await _openApp(tester, l, _phone, dark: set.dark, startPage: 2);
      await _solveOde(tester, l);
      await _save(tester, set.folder, '02-result');
    }
  }, skip: !_enabled);

  testWidgets('direction field', (tester) async {
    for (final set in _sets) {
      final l = L10n(Locale(set.locale));
      await _openApp(tester, l, _phone, dark: set.dark, startPage: 2);
      await _solveOde(tester, l);
      await tester.tap(find.text(l.t('ui.graph')));
      await _settleEngine(tester);
      // Bring the plot itself into the frame; the answer card above it would
      // leave only the top half of the field visible.
      await tester.dragFrom(const Offset(195, 300), const Offset(0, -260));
      await tester.pumpAndSettle();
      await _save(tester, set.folder, '03-graph');
    }
  }, skip: !_enabled);

  testWidgets('scan review', (tester) async {
    final bytes = File('../scanner/samples/quadratic_photo.png')
        .readAsBytesSync();
    for (final set in _sets) {
      final l = L10n(Locale(set.locale));
      final reading = _sampleReading();
      _phoneView(tester);
      await tester.runAsync(() async {
        await tester.pumpWidget(
          _page(
            ScanFlowPage(l10n: l, bytes: bytes, debugResult: reading),
            dark: set.dark,
            rtl: l.isRtl,
          ),
        );
        for (var i = 0; i < 20; i++) {
          await Future<void>.delayed(const Duration(milliseconds: 25));
          await tester.pump();
        }
      });
      await tester.pump();
      await _save(tester, set.folder, '04-scan');
    }
  }, skip: !_enabled);

  testWidgets('ink board', (tester) async {
    for (final set in _sets) {
      final l = L10n(Locale(set.locale));
      _phoneView(tester);
      await tester.pumpWidget(
        _page(
          HandwritingBoardPage(l10n: l, debugInk: _demoInk),
          dark: set.dark,
          rtl: l.isRtl,
        ),
      );
      await tester.pump(const Duration(milliseconds: 400));
      await _save(tester, set.folder, '05-ink');
    }
  }, skip: !_enabled);

  testWidgets('matrix determinant', (tester) async {
    for (final set in _sets) {
      final l = L10n(Locale(set.locale));
      await _openApp(tester, l, _phone, dark: set.dark, startPage: 128);
      await _save(tester, set.folder, '06-matrix');
    }
  }, skip: !_enabled);

  testWidgets('3D curve', (tester) async {
    for (final set in _sets) {
      final l = L10n(Locale(set.locale));
      await _openApp(tester, l, _phone, dark: set.dark, startPage: 213);
      await _settleEngine(tester, milliseconds: 1600);
      // The plot sits below the input card; scroll it into the frame.
      for (var i = 0; i < 3; i++) {
        await tester.dragFrom(const Offset(195, 700), const Offset(0, -520));
        await tester.pumpAndSettle();
      }
      await _settleEngine(tester, milliseconds: 1600);
      await _save(tester, set.folder, '07-curve');
    }
  }, skip: !_enabled);

  testWidgets('parametric surface', (tester) async {
    for (final set in _sets) {
      final l = L10n(Locale(set.locale));
      await _openApp(tester, l, _phone, dark: set.dark, startPage: 214);
      await _settleEngine(tester, milliseconds: 1600);
      // This form is taller than the curve one.
      for (var i = 0; i < 4; i++) {
        await tester.dragFrom(const Offset(195, 700), const Offset(0, -520));
        await tester.pumpAndSettle();
      }
      await _settleEngine(tester, milliseconds: 1600);
      await _save(tester, set.folder, '08-surface');
    }
  }, skip: !_enabled);

  testWidgets('settings', (tester) async {
    for (final set in _sets) {
      final l = L10n(Locale(set.locale));
      await _openApp(tester, l, _phone, dark: set.dark, startPage: 22);
      await _save(tester, set.folder, '09-settings');
    }
  }, skip: !_enabled);

  testWidgets('about', (tester) async {
    for (final set in _sets) {
      final l = L10n(Locale(set.locale));
      await _openApp(tester, l, _phone, dark: set.dark, startPage: 164);
      await _save(tester, set.folder, '10-about');
    }
  }, skip: !_enabled);

  // ---- English extras for the README composites and desktop gallery ------

  testWidgets('English desktop set', (tester) async {
    const l = L10n(Locale('en'));
    await _openApp(tester, l, _desktop, dark: true, startPage: 2);
    await _solveOde(tester, l);
    await _save(tester, 'en-extra', 'desktop-result-dark', pixelRatio: 1.5);
    await tester.tap(find.text(l.t('ui.graph')));
    await _settleEngine(tester);
    // The wide graph sits below the answer card; scroll it into the frame the
    // README hero crops, otherwise the crop lands on the study note.
    await tester.dragFrom(const Offset(1000, 620), const Offset(0, -540));
    await tester.pumpAndSettle();
    await _save(tester, 'en-extra', 'desktop-graph-dark', pixelRatio: 1.5);
  }, skip: !_enabled);

  testWidgets('English desktop pages', (tester) async {
    const l = L10n(Locale('en'));

    await _openApp(tester, l, _desktop, dark: true, startPage: 128);
    await tester.tap(find.text(l.t('ui.show_the_answer_and_steps')));
    await _settleEngine(tester);
    await _save(tester, 'en-extra', 'desktop-matrix-dark', pixelRatio: 1.5);

    await _openApp(tester, l, _desktop, dark: true, startPage: 213);
    await _settleEngine(tester, milliseconds: 1600);
    // The 3D plot sits below the parameter form; bring it into frame.
    await tester.dragFrom(const Offset(1000, 620), const Offset(0, -430));
    await tester.pumpAndSettle();
    await _save(tester, 'en-extra', 'desktop-curve-dark', pixelRatio: 1.5);

    await _openApp(tester, l, _desktop, dark: true, startPage: 214);
    await _settleEngine(tester, milliseconds: 1600);
    await tester.dragFrom(const Offset(1000, 620), const Offset(0, -500));
    await tester.pumpAndSettle();
    await _save(tester, 'en-extra', 'desktop-surface-dark', pixelRatio: 1.5);

    await _openApp(tester, l, _desktop, dark: true, startPage: 22);
    await _save(tester, 'en-extra', 'desktop-settings-dark', pixelRatio: 1.5);
  }, skip: !_enabled);

  testWidgets('English desktop stats extras', (tester) async {
    const l = L10n(Locale('en'));

    Future<void> runAndWait(String label) async {
      final button = find.text(l.t('ui.show_the_answer_and_steps'));
      await tester.ensureVisible(button);
      await tester.pumpAndSettle();
      await tester.tap(button);
      for (var i = 0; i < 40; i++) {
        await tester.runAsync(() => Future<void>.delayed(const Duration(milliseconds: 150)));
        await tester.pump();
        if (find.text(l.t('ui.simplest_answer')).evaluate().isNotEmpty) break;
      }
      await _settleEngine(tester, milliseconds: 500);
    }

    // Probability: normal distribution with CDF and chart.
    await _openApp(tester, l, _desktop, dark: true, startPage: 241);
    await _settleEngine(tester, milliseconds: 400);
    await _save(tester, 'en-extra', 'desktop-prob-normal-top-dark', pixelRatio: 1.5);
    await runAndWait('normal');
    await _save(tester, 'en-extra', 'desktop-prob-normal-result-dark', pixelRatio: 1.5);
    await tester.tap(find.text(l.t('ui.graph')));
    await tester.pumpAndSettle();
    await _save(tester, 'en-extra', 'desktop-prob-normal-graph-dark', pixelRatio: 1.5);
    await tester.dragFrom(const Offset(1000, 720), const Offset(0, -330));
    await tester.pumpAndSettle();
    await _save(tester, 'en-extra', 'desktop-prob-normal-chart-dark', pixelRatio: 1.5);

    // Statistics: descriptive statistics with sample and histogram.
    await _openApp(tester, l, _desktop, dark: true, startPage: 247);
    await _settleEngine(tester, milliseconds: 400);
    await runAndWait('describe');
    await _save(tester, 'en-extra', 'desktop-stats-describe-dark', pixelRatio: 1.5);
    await tester.dragFrom(const Offset(1000, 720), const Offset(0, -520));
    await tester.pumpAndSettle();
    await _save(tester, 'en-extra', 'desktop-stats-describe-lower-dark', pixelRatio: 1.5);

    // Probability: binomial distribution chart.
    await _openApp(tester, l, _desktop, dark: true, startPage: 236);
    await _settleEngine(tester, milliseconds: 400);
    await runAndWait('binomial');
    await tester.dragFrom(const Offset(1000, 720), const Offset(0, -400));
    await tester.pumpAndSettle();
    await _save(tester, 'en-extra', 'desktop-prob-binomial-dark', pixelRatio: 1.5);
  }, skip: !_enabled);

  testWidgets('English desktop notebook steps', (tester) async {
    const l = L10n(Locale('en'));
    await _openApp(tester, l, _desktop, dark: true, startPage: 263);
    await tester.pumpAndSettle();
    await tester.tap(find.byTooltip(l.t('ui.notebook_file')));
    await tester.pumpAndSettle();
    await tester.tap(find.text(l.t('ui.notebook_templates')));
    await tester.pumpAndSettle();
    await tester.tap(find.text(l.t('ui.notebook_template_calculus')));
    await tester.pumpAndSettle();
    await tester.tap(find.text(l.t('ui.notebook_run_all')));
    for (var i = 0; i < 24; i++) {
      await tester.runAsync(() => Future<void>.delayed(const Duration(milliseconds: 300)));
      await tester.pump();
    }
    await _settleEngine(tester, milliseconds: 600);
    await tester.tap(find.textContaining('${l.t('ui.notebook_steps')} (').first);
    await tester.pumpAndSettle();
    await _save(tester, 'en-extra', 'desktop-notebook-steps-top-dark', pixelRatio: 1.5);
    await tester.dragFrom(const Offset(1000, 700), const Offset(0, -430));
    await tester.pumpAndSettle();
    await _save(tester, 'en-extra', 'desktop-notebook-steps-dark', pixelRatio: 1.5);
  }, skip: !_enabled);

  testWidgets('English matrix answer', (tester) async {
    const l = L10n(Locale('en'));
    await _openApp(tester, l, _phone, dark: true, startPage: 128);
    await tester.tap(find.text(l.t('ui.show_the_answer_and_steps')));
    await _settleEngine(tester);
    await _save(tester, 'en-extra', 'matrix-answer-dark');
  }, skip: !_enabled);

  testWidgets('English desktop notebook', (tester) async {
    const l = L10n(Locale('en'));
    await _openApp(tester, l, _desktop, dark: true, startPage: 263);
    await tester.pumpAndSettle();
    await tester.tap(find.byTooltip(l.t('ui.notebook_file')));
    await tester.pumpAndSettle();
    await tester.tap(find.text(l.t('ui.notebook_templates')));
    await tester.pumpAndSettle();
    await tester.tap(find.text(l.t('ui.notebook_template_calculus')));
    await tester.pumpAndSettle();
    await tester.tap(find.text(l.t('ui.notebook_run_all')));
    for (var i = 0; i < 24; i++) {
      await tester.runAsync(() => Future<void>.delayed(const Duration(milliseconds: 300)));
      await tester.pump();
    }
    await _settleEngine(tester, milliseconds: 600);
    await _save(tester, 'en-extra', 'desktop-notebook-dark', pixelRatio: 1.5);
    await tester.dragFrom(const Offset(1000, 700), const Offset(0, -610));
    await tester.pumpAndSettle();
    await _save(tester, 'en-extra', 'desktop-notebook-results-a-dark', pixelRatio: 1.5);
    await tester.dragFrom(const Offset(1000, 700), const Offset(0, -140));
    await tester.pumpAndSettle();
    await _save(tester, 'en-extra', 'desktop-notebook-results-b-dark', pixelRatio: 1.5);
    await tester.dragFrom(const Offset(1000, 700), const Offset(0, -420));
    await tester.pumpAndSettle();
    await _save(tester, 'en-extra', 'desktop-notebook-results-c-dark', pixelRatio: 1.5);
  }, skip: !_enabled);

  testWidgets('English desktop 3d extras', (tester) async {
    const l = L10n(Locale('en'));

    // 3D curve: the four-petal bow.
    await _openApp(tester, l, _desktop, dark: true, startPage: 213);
    await _settleEngine(tester, milliseconds: 1200);
    await tester.ensureVisible(find.byKey(const ValueKey('examples-toggle')));
    await tester.pumpAndSettle();
    await tester.tap(find.byKey(const ValueKey('examples-toggle')));
    await tester.pumpAndSettle();
    await tester.tap(find.text('(sin(t) + 2*sin(2*t), cos(t) - 2*cos(2*t), -sin(3*t))'));
    await tester.pump();
    await _settleEngine(tester, milliseconds: 2000);
    await tester.dragFrom(const Offset(1000, 620), const Offset(0, -430));
    await tester.pumpAndSettle();
    await _settleEngine(tester, milliseconds: 1200);
    await _save(tester, 'en-extra', 'desktop-curve-bow-dark', pixelRatio: 1.5);

    // Parametric surface: torus with Gaussian curvature heat map.
    await _openApp(tester, l, _desktop, dark: true, startPage: 214);
    await _settleEngine(tester, milliseconds: 1200);
    await tester.ensureVisible(find.byKey(const ValueKey('examples-toggle')));
    await tester.pumpAndSettle();
    await tester.tap(find.byKey(const ValueKey('examples-toggle')));
    await tester.pumpAndSettle();
    await tester.tap(find.text('((2 + cos(u))*cos(v), (2 + cos(u))*sin(v), sin(u))'));
    await tester.pump();
    await _settleEngine(tester, milliseconds: 1200);
    final gaussian = find.byWidgetPredicate(
      (w) => w is ChoiceChip && w.label is MathText && (w.label as MathText).text == r'Gaussian $K$',
    );
    await tester.ensureVisible(gaussian);
    await tester.pumpAndSettle();
    await tester.tap(gaussian);
    await tester.pump();
    await _settleEngine(tester, milliseconds: 2200);
    await tester.dragFrom(const Offset(1000, 700), const Offset(0, -560));
    await tester.pumpAndSettle();
    await _settleEngine(tester, milliseconds: 1600);
    await _pinch(tester, const Offset(640, 520), 50, 120);
    await tester.dragFrom(const Offset(640, 520), const Offset(70, -20));
    await tester.pumpAndSettle();
    await _save(tester, 'en-extra', 'desktop-surface-curvature-dark', pixelRatio: 1.5);

    // Implicit surface: torus.
    await _openApp(tester, l, _desktop, dark: true, startPage: 206);
    await _settleEngine(tester, milliseconds: 1200);
    await tester.ensureVisible(find.byKey(const ValueKey('examples-toggle')));
    await tester.pumpAndSettle();
    await tester.tap(find.byKey(const ValueKey('examples-toggle')));
    await tester.pumpAndSettle();
    await tester.tap(find.text('(x^2 + y^2 + z^2 + 3)^2 - 16*(x^2 + y^2)'));
    await tester.pump();
    await _settleEngine(tester, milliseconds: 3000);
    await tester.dragFrom(const Offset(1000, 700), const Offset(0, -560));
    await tester.pumpAndSettle();
    await _settleEngine(tester, milliseconds: 1600);
    await _pinch(tester, const Offset(640, 520), 50, 125);
    await tester.dragFrom(const Offset(640, 520), const Offset(55, -25));
    await tester.pumpAndSettle();
    await _save(tester, 'en-extra', 'desktop-implicit-torus-dark', pixelRatio: 1.5);

    // Implicit surface: hyperbolic saddle.
    await _openApp(tester, l, _desktop, dark: true, startPage: 206);
    await _settleEngine(tester, milliseconds: 1200);
    await tester.ensureVisible(find.byKey(const ValueKey('examples-toggle')));
    await tester.pumpAndSettle();
    await tester.tap(find.byKey(const ValueKey('examples-toggle')));
    await tester.pumpAndSettle();
    await tester.tap(find.text('z - (x^2 - y^2)'));
    await tester.pump();
    await _settleEngine(tester, milliseconds: 2500);
    await tester.dragFrom(const Offset(1000, 700), const Offset(0, -560));
    await tester.pumpAndSettle();
    await _settleEngine(tester, milliseconds: 1600);
    await _pinch(tester, const Offset(640, 520), 50, 125);
    await tester.dragFrom(const Offset(640, 520), const Offset(55, -25));
    await tester.pumpAndSettle();
    await _save(tester, 'en-extra', 'desktop-implicit-saddle-dark', pixelRatio: 1.5);

    // Implicit surface: x*y*z = 1.
    await _openApp(tester, l, _desktop, dark: true, startPage: 206);
    await _settleEngine(tester, milliseconds: 1200);
    await tester.ensureVisible(find.byKey(const ValueKey('examples-toggle')));
    await tester.pumpAndSettle();
    await tester.tap(find.byKey(const ValueKey('examples-toggle')));
    await tester.pumpAndSettle();
    await tester.tap(find.text('x*y*z - 1'));
    await tester.pump();
    await _settleEngine(tester, milliseconds: 2500);
    await tester.dragFrom(const Offset(1000, 700), const Offset(0, -560));
    await tester.pumpAndSettle();
    await _settleEngine(tester, milliseconds: 1600);
    await _pinch(tester, const Offset(640, 520), 50, 125);
    await tester.dragFrom(const Offset(640, 520), const Offset(55, -25));
    await tester.pumpAndSettle();
    await _save(tester, 'en-extra', 'desktop-implicit-xyz-dark', pixelRatio: 1.5);
  }, skip: !_enabled);

  testWidgets('English desktop notebook plot', (tester) async {
    const l = L10n(Locale('en'));
    await _openApp(tester, l, _desktop, dark: true, startPage: 263);
    await tester.pumpAndSettle();
    await tester.tap(find.byTooltip(l.t('ui.notebook_file')));
    await tester.pumpAndSettle();
    await tester.tap(find.text(l.t('ui.notebook_templates')));
    await tester.pumpAndSettle();
    await tester.tap(find.text(l.t('ui.notebook_template_calculus')));
    await tester.pumpAndSettle();
    await tester.tap(find.text(l.t('ui.notebook_run_all')));
    for (var i = 0; i < 24; i++) {
      await tester.runAsync(() => Future<void>.delayed(const Duration(milliseconds: 300)));
      await tester.pump();
    }
    await _settleEngine(tester, milliseconds: 600);
    await tester.tap(find.text(l.t('ui.notebook_plot')).first);
    for (var i = 0; i < 30; i++) {
      await tester.runAsync(() => Future<void>.delayed(const Duration(milliseconds: 200)));
      await tester.pump();
    }
    await _settleEngine(tester, milliseconds: 800);
    await _save(tester, 'en-extra', 'desktop-notebook-plot-top-dark', pixelRatio: 1.5);
    await tester.dragFrom(const Offset(1000, 700), const Offset(0, -260));
    await tester.pumpAndSettle();
    await _save(tester, 'en-extra', 'desktop-notebook-plot-dark', pixelRatio: 1.5);
    await tester.dragFrom(const Offset(1000, 700), const Offset(0, -140));
    await tester.pumpAndSettle();
    await _save(tester, 'en-extra', 'desktop-notebook-plot-lower-dark', pixelRatio: 1.5);
  }, skip: !_enabled);
}

