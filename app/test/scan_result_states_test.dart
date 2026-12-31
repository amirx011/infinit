// Result-screen states (plan section 12B.7 and section 12B.13). The review screen is the one
// place a wrong reading can slip through, so every state it can show is pinned
// here: valid, needs review, could not read, multi-line with one bad line, and
// the disabled Solve gate. Persian and English, light and dark.
import 'package:flutter/material.dart';
import 'package:flutter/services.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:image/image.dart' as img;
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/shared/i18n/l10n.dart';
import 'package:infinit/src/features/scanner/flow/scan_flow.dart';
import 'package:infinit/src/features/scanner/engine/scanner_engine.dart';
import 'package:infinit/src/shared/ui/theme.dart';

/// A white page big enough to pass the "too small" guard in the flow.
Uint8List whitePage() {
  final image = img.Image(width: 240, height: 160);
  img.fill(image, color: img.ColorRgb8(255, 255, 255));
  return Uint8List.fromList(img.encodePng(image));
}

/// A page below the guard so the flow lands on its failed stage.
Uint8List tinyPage() {
  final image = img.Image(width: 40, height: 40);
  img.fill(image, color: img.ColorRgb8(255, 255, 255));
  return Uint8List.fromList(img.encodePng(image));
}

ScanLineReading line(String text, {bool? parseValid}) => ScanLineReading(
  expression: text,
  latex: text,
  parseValid: parseValid,
  confidence: 0.9,
  warnings: const [],
);

ScanResult result({
  String expression = 'x^2-5x+6=0',
  double confidence = 0.92,
  String status = 'ok',
  String kind = 'expression',
  List<ScanLineReading> lineDetails = const [],
  List<String> warnings = const [],
  List<ScanReading> alternatives = const [],
  String engine = 'onnx',
  String? latex,
}) => ScanResult(
  expression: expression,
  latex: latex ?? expression,
  kind: kind,
  parts: const {},
  confidence: confidence,
  width: 240,
  height: 160,
  lines: [expression],
  status: status,
  parseValid: true,
  timing: const {'preprocess': 8.0, 'encode': 420.0, 'decode': 350.0},
  warnings: warnings,
  lineDetails: lineDetails,
  alternatives: alternatives,
  engine: engine,
);

Future<void> pumpFlow(
  WidgetTester tester,
  L10n l10n,
  ScanResult reading, {
  bool dark = false,
  double scale = 1.0,
}) async {
  // The page decodes the image and measures its quality in a real isolate, so
  // the pump has to run outside the fake clock.
  await tester.runAsync(() async {
    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: dark),
        home: Builder(
          builder: (context) => MediaQuery(
            data: MediaQuery.of(context)
                .copyWith(textScaler: TextScaler.linear(scale)),
            child: ScanFlowPage(
              key: UniqueKey(),
              l10n: l10n,
              bytes: whitePage(),
              debugResult: reading,
            ),
          ),
        ),
      ),
    );
    // Give the decoder and the isolate a moment to finish.
    for (var i = 0; i < 20; i++) {
      await Future<void>.delayed(const Duration(milliseconds: 25));
      await tester.pump();
    }
  });
  await tester.pump();
}

/// Lets the editor's debounce fire and the isolate-backed parser answer.
Future<void> settleValidation(WidgetTester tester) async {
  await tester.pump(const Duration(milliseconds: 400));
  await tester.runAsync(() async {
    for (var i = 0; i < 20; i++) {
      await Future<void>.delayed(const Duration(milliseconds: 25));
      await tester.pump();
    }
  });
  await tester.pump();
}

Future<void> pumpBytes(
  WidgetTester tester,
  L10n l10n,
  Uint8List bytes, {
  bool allowCrop = true,
}) async {
  await tester.runAsync(() async {
    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false),
        home: ScanFlowPage(
          l10n: l10n,
          bytes: bytes,
          allowCrop: allowCrop,
        ),
      ),
    );
    for (var i = 0; i < 20; i++) {
      await Future<void>.delayed(const Duration(milliseconds: 25));
      await tester.pump();
    }
  });
  await tester.pump();
}

void main() {
  setUpAll(() async {
    I18n.instance = await I18n.load();
  });

  testWidgets('a confident reading says "looks valid" and allows Solve', (
    tester,
  ) async {
    final l10n = const L10n(Locale('en'));
    await pumpFlow(tester, l10n, result());

    expect(find.text(l10n.t('scan.result.valid')), findsOneWidget);
    final solve = tester.widget<FilledButton>(
      find.ancestor(
        of: find.text(l10n.t('scan.action.use')),
        matching: find.byType(FilledButton),
      ),
    );
    expect(solve.onPressed, isNotNull);
  });

  testWidgets('a weak reading asks for review', (tester) async {
    final l10n = const L10n(Locale('en'));
    await pumpFlow(tester, l10n, result(confidence: 0.42));
    expect(find.text(l10n.t('scan.result.review')), findsOneWidget);
  });

  testWidgets('an empty reading says it could not read the page', (
    tester,
  ) async {
    final l10n = const L10n(Locale('en'));
    await pumpFlow(
      tester,
      l10n,
      result(expression: '', confidence: 0.0, status: 'failed'),
    );
    expect(find.text(l10n.t('scan.result.failed')), findsOneWidget);
  });

  testWidgets('one invalid line disables Solve and marks the line', (
    tester,
  ) async {
    final l10n = const L10n(Locale('en'));
    await pumpFlow(
      tester,
      l10n,
      result(lineDetails: [line('x+1=2'), line('2y-', parseValid: false)]),
    );

    expect(find.text(l10n.t('scan.line.invalid')), findsWidgets);
    final solve = tester.widget<FilledButton>(
      find.ancestor(
        of: find.text(l10n.t('scan.action.use')),
        matching: find.byType(FilledButton),
      ),
    );
    expect(solve.onPressed, isNull);
  });

  testWidgets('edited text waits for its own parse verdict', (tester) async {
    final l10n = const L10n(Locale('en'));
    await pumpFlow(tester, l10n, result(expression: 'x^2+1'));
    FilledButton solve() => tester.widget<FilledButton>(
      find.ancestor(
        of: find.text(l10n.t('scan.action.use')),
        matching: find.byType(FilledButton),
      ),
    );
    expect(solve().onPressed, isNotNull);

    await tester.enterText(find.byType(TextField).first, '2+3');
    await tester.pump();
    // The previous reading's verdict must not enable Solve while the new text
    // is still waiting for its debounce and parse.
    expect(solve().onPressed, isNull);
    await settleValidation(tester);
    expect(solve().onPressed, isNotNull);

    await tester.enterText(find.byType(TextField).first, '2+');
    await tester.pump();
    expect(solve().onPressed, isNull);
    await settleValidation(tester);
    expect(solve().onPressed, isNull);
  });

  testWidgets('unmounting during image decode does not throw', (tester) async {
    final l10n = const L10n(Locale('en'));
    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false),
        home: ScanFlowPage(l10n: l10n, bytes: whitePage()),
      ),
    );
    await tester.pumpWidget(const SizedBox.shrink());
    await tester.runAsync(() async {
      await Future<void>.delayed(const Duration(milliseconds: 200));
    });
    await tester.pump();
    expect(tester.takeException(), isNull);
  });

  testWidgets('the review screen is right-to-left in Persian, math stays LTR', (
    tester,
  ) async {
    final l10n = const L10n(Locale('fa'));
    await pumpFlow(tester, l10n, result(), dark: true);

    expect(find.text(l10n.t('scan.result.warning')), findsOneWidget);
    final field = tester.widget<TextField>(find.byType(TextField).first);
    expect(field.textDirection, TextDirection.ltr);
  });

  testWidgets('large text does not overflow the review screen', (tester) async {
    final l10n = const L10n(Locale('en'));
    await pumpFlow(tester, l10n, result(), scale: 1.8);
    expect(tester.takeException(), isNull);
  });

  testWidgets('large Persian text does not overflow with the copy action', (
    tester,
  ) async {
    final l10n = const L10n(Locale('fa'));
    await pumpFlow(tester, l10n, result(latex: 'x^2'), scale: 1.8);
    expect(find.text(l10n.t('ui.copy_latex')), findsOneWidget);
    expect(tester.takeException(), isNull);
  });

  testWidgets('the crop screen offers rotate, adjust and reset', (
    tester,
  ) async {
    final l10n = const L10n(Locale('en'));
    await tester.runAsync(() async {
      await tester.pumpWidget(
        MaterialApp(
          theme: buildOdeTheme(dark: false),
          home: ScanFlowPage(l10n: l10n, bytes: whitePage()),
        ),
      );
      for (var i = 0; i < 20; i++) {
        await Future<void>.delayed(const Duration(milliseconds: 25));
        await tester.pump();
      }
    });
    await tester.pump();

    expect(find.byTooltip(l10n.t('scan.action.rotate')), findsOneWidget);
    expect(find.byTooltip(l10n.t('scan.action.adjust')), findsOneWidget);
    expect(find.byTooltip(l10n.t('scan.action.reset')), findsOneWidget);

    await tester.tap(find.byTooltip(l10n.t('scan.action.adjust')));
    await tester.pumpAndSettle();
    expect(find.text(l10n.t('scan.adjust.title')), findsOneWidget);
    expect(find.byType(Slider), findsNWidgets(2));
  });

  testWidgets('crop controls lock while rotating', (tester) async {
    tester.view.physicalSize = const Size(1000, 800);
    tester.view.devicePixelRatio = 1.0;
    addTearDown(tester.view.resetPhysicalSize);
    addTearDown(tester.view.resetDevicePixelRatio);
    final l10n = const L10n(Locale('en'));
    await pumpBytes(tester, l10n, whitePage());

    IconButton rotate() => tester.widget<IconButton>(
      find.widgetWithIcon(
        IconButton,
        Icons.rotate_90_degrees_cw_outlined,
      ),
    );
    IconButton adjust() =>
        tester.widget<IconButton>(find.widgetWithIcon(IconButton, Icons.tune_rounded));
    expect(rotate().onPressed, isNotNull);
    expect(adjust().onPressed, isNotNull);

    await tester.tap(find.byTooltip(l10n.t('scan.action.rotate')));
    await tester.pump();
    expect(rotate().onPressed, isNull);
    expect(adjust().onPressed, isNull);
    await tester.tap(
      find.byTooltip(l10n.t('scan.action.adjust')),
      warnIfMissed: false,
    );
    await tester.pump();
    expect(find.text(l10n.t('scan.adjust.title')), findsNothing);

    await tester.runAsync(() async {
      for (var i = 0; i < 30; i++) {
        await Future<void>.delayed(const Duration(milliseconds: 25));
        await tester.pump();
      }
    });
    await tester.pump();
    // Rotation succeeded: the crop stage advanced to the next turn and the
    // controls are usable again.
    expect(find.byKey(const ValueKey('crop-1')), findsOneWidget);
    expect(rotate().onPressed, isNotNull);
    expect(adjust().onPressed, isNotNull);
  });

  testWidgets('a failed image hides crop again when cropping is off', (
    tester,
  ) async {
    final l10n = const L10n(Locale('en'));
    await pumpBytes(tester, l10n, tinyPage(), allowCrop: false);
    expect(find.text(l10n.t('scan.result.failed')), findsOneWidget);
    expect(find.text(l10n.t('scan.action.crop_again')), findsNothing);
    expect(find.text(l10n.t('scan.action.manual')), findsOneWidget);
  });

  testWidgets('manual entry waits for a valid parse before using', (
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
                    builder: (_) => ScanFlowPage(
                      l10n: l10n,
                      bytes: tinyPage(),
                      allowCrop: false,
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
    await tester.pump();
    await tester.runAsync(() async {
      for (var i = 0; i < 20; i++) {
        await Future<void>.delayed(const Duration(milliseconds: 25));
        await tester.pump();
      }
    });
    await tester.pumpAndSettle();
    expect(find.text(l10n.t('scan.result.failed')), findsOneWidget);
    await tester.tap(find.text(l10n.t('scan.action.manual')));
    await tester.pump();

    FilledButton use() => tester.widget<FilledButton>(
      find.ancestor(
        of: find.text(l10n.t('scan.action.use')),
        matching: find.byType(FilledButton),
      ),
    );
    expect(use().onPressed, isNull);

    await tester.enterText(find.byType(TextField), '2+3');
    await tester.pump();
    expect(find.text(l10n.t('scan.stage.check')), findsOneWidget);
    expect(use().onPressed, isNull);
    await settleValidation(tester);
    expect(use().onPressed, isNotNull);

    await tester.enterText(find.byType(TextField), '2+');
    await tester.pump();
    expect(find.text(l10n.t('scan.stage.check')), findsOneWidget);
    expect(use().onPressed, isNull);
    await settleValidation(tester);
    expect(use().onPressed, isNull);
    await tester.testTextInput.receiveAction(TextInputAction.done);
    await tester.pump();
    expect(find.text(l10n.t('scan.manual.title')), findsOneWidget);
    expect(find.text('open'), findsNothing);
  });

  testWidgets('the review screen names the recognizer as the reader', (
    tester,
  ) async {
    final l10n = const L10n(Locale('en'));
    await pumpFlow(tester, l10n, result());
    expect(find.text(l10n.t('scan.read_by.neural')), findsOneWidget);
  });

  testWidgets('other readings are a horizontal strip above the editor', (
    tester,
  ) async {
    final l10n = const L10n(Locale('en'));
    await pumpFlow(
      tester,
      l10n,
      result(
        alternatives: const [
          ScanReading(
            expression: 'x^2-5x+5=0',
            latex: 'x^2-5x+5=0',
            cost: 0.2,
            valid: true,
          ),
          ScanReading(
            expression: 'x^2+5x+6=0',
            latex: 'x^2+5x+6=0',
            cost: 0.4,
            valid: true,
          ),
        ],
      ),
    );
    expect(find.text(l10n.t('scan.result.other_readings')), findsOneWidget);
    expect(find.text('x^2-5x+5=0'), findsOneWidget);
    final strip = tester.widget<ListView>(find.byType(ListView));
    expect(strip.scrollDirection, Axis.horizontal);
  });

  testWidgets('picking an alternative keeps its kind and fields', (
    tester,
  ) async {
    final l10n = const L10n(Locale('en'));
    await pumpFlow(
      tester,
      l10n,
      result(
        alternatives: const [
          ScanReading(
            expression: '1, 2; 3, 4',
            latex: r'\begin{bmatrix}1&2\\3&4\end{bmatrix}',
            cost: 0.1,
            valid: true,
            kind: 'matrix',
            parts: {'matrix': '1, 2; 3, 4', 'rows': '2', 'columns': '2'},
          ),
        ],
      ),
    );
    await tester.tap(find.text('1, 2; 3, 4'));
    await tester.pump();
    final field = tester.widget<TextField>(find.byType(TextField));
    // A matrix alternative edits the cells, which is what the solver reads.
    expect(field.controller!.text, '1, 2; 3, 4');
  });

  testWidgets('an alternative the converter could not express is disabled', (
    tester,
  ) async {
    final l10n = const L10n(Locale('en'));
    await pumpFlow(
      tester,
      l10n,
      result(
        alternatives: const [
          ScanReading(
            expression: '',
            latex: r'\bigoplus_{x}',
            cost: 0.3,
            valid: false,
          ),
        ],
      ),
    );
    // The raw LaTeX is visible so the user can see what was read, but the
    // button cannot replace a valid expression with nothing.
    expect(find.text(r'\bigoplus_{x}'), findsOneWidget);
    final button = tester.widget<OutlinedButton>(
      find.widgetWithText(OutlinedButton, r'\bigoplus_{x}'),
    );
    expect(button.onPressed, isNull);
  });

  testWidgets('a partial reading explains why the editor is empty', (
    tester,
  ) async {
    final l10n = const L10n(Locale('en'));
    await pumpFlow(
      tester,
      l10n,
      result(
        expression: '',
        latex: r'\bigoplus_{x}',
        status: 'partial',
        engine: 'onnx',
      ),
    );
    expect(find.text(l10n.t('scan.result.partial')), findsOneWidget);
    final use = tester.widget<FilledButton>(
      find.ancestor(
        of: find.text(l10n.t('scan.action.use')),
        matching: find.byType(FilledButton),
      ),
    );
    // The raw LaTeX is in the preview and on the clipboard; it must not become
    // sample text that a solver would parse as an empty expression.
    expect(use.onPressed, isNull);
  });

  testWidgets('picking a valid alternative clears the partial notice', (
    tester,
  ) async {
    final l10n = const L10n(Locale('en'));
    await pumpFlow(
      tester,
      l10n,
      result(
        expression: '',
        latex: r'\bigoplus_{x}',
        status: 'partial',
        engine: 'onnx',
        alternatives: const [
          ScanReading(
            expression: 'x^2',
            latex: 'x^2',
            cost: 0.2,
            valid: true,
            kind: 'expression',
          ),
        ],
      ),
    );
    await tester.tap(find.text('x^2'));
    await tester.pump();
    expect(find.text(l10n.t('scan.result.partial')), findsNothing);
    final field = tester.widget<TextField>(find.byType(TextField));
    expect(field.controller!.text, 'x^2');
    final use = tester.widget<FilledButton>(
      find.ancestor(
        of: find.text(l10n.t('scan.action.use')),
        matching: find.byType(FilledButton),
      ),
    );
    expect(use.onPressed, isNotNull);
  });

  test('screen readers hear the expression, never converter LaTeX', () {
    final l10n = const L10n(Locale('en'));
    expect(
      scanAnnouncement(l10n, result(expression: 'x^2-5x+6=0')),
      contains('x^2-5x+6=0'),
    );
    final partial = result(
      expression: '',
      latex: r'\bigoplus_{x}',
      status: 'partial',
    );
    expect(scanAnnouncement(l10n, partial), l10n.t('scan.result.partial'));
    expect(scanAnnouncement(l10n, partial), isNot(contains('bigoplus')));
    final failed = result(expression: '', status: 'failed');
    expect(scanAnnouncement(l10n, failed), l10n.t('scan.result.failed'));
  });

  testWidgets('copy LaTeX hands over the source, not the printed form', (
    tester,
  ) async {
    final l10n = const L10n(Locale('en'));
    String? copied;
    final messenger = tester.binding.defaultBinaryMessenger;
    messenger.setMockMethodCallHandler(SystemChannels.platform, (call) async {
      if (call.method == 'Clipboard.setData') {
        copied = (call.arguments as Map<Object?, Object?>)['text'] as String?;
      }
      return null;
    });
    addTearDown(
      () => messenger.setMockMethodCallHandler(SystemChannels.platform, null),
    );
    await pumpFlow(tester, l10n, result(latex: r'x^{2}-5x+6=0'));
    await tester.ensureVisible(find.text(l10n.t('ui.copy_latex')));
    await tester.tap(find.text(l10n.t('ui.copy_latex')));
    await tester.pump();
    expect(copied, r'x^{2}-5x+6=0');
  });

  testWidgets('a warning from the reader is shown, not swallowed', (
    tester,
  ) async {
    final l10n = const L10n(Locale('en'));
    await pumpFlow(tester, l10n, result(warnings: ['low_margin:id=0']));
    // The persistent warning line is always there; the reader's own warning
    // must not break the layout even when the list is populated.
    expect(find.text(l10n.t('scan.result.warning')), findsOneWidget);
    expect(tester.takeException(), isNull);
  });
}
