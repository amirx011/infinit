// The review screen is where a board drawing becomes training data: the ink
// only counts once the user confirms the expression, and only when the local,
// opt-in corpus is enabled. Without those two gates nothing is stored.
import 'dart:convert';
import 'dart:typed_data';

import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:image/image.dart' as img;
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/shared/i18n/l10n.dart';
import 'package:infinit/src/features/scanner/capture/capture_store.dart';
import 'package:infinit/src/features/scanner/flow/scan_flow.dart';
import 'package:infinit/src/features/scanner/engine/scanner_engine.dart';
import 'package:infinit/src/shared/ui/theme.dart';

class _RecordingStore extends CaptureStore {
  _RecordingStore({this.enabled = true}) : super(android: true);

  final bool enabled;
  final samples = <Map<String, dynamic>>[];

  @override
  Future<bool> isEnabled() async => enabled;

  @override
  Future<int> count() async => samples.length;

  @override
  Future<bool> append(Map<String, dynamic> sample) async {
    samples.add(sample);
    return true;
  }
}

Uint8List _whitePage() {
  final image = img.Image(width: 240, height: 160);
  img.fill(image, color: img.ColorRgb8(255, 255, 255));
  return Uint8List.fromList(img.encodePng(image));
}

ScanResult _reading({String expression = 'x^2+1'}) => ScanResult(
  expression: expression,
  latex: expression,
  kind: 'expression',
  parts: const {},
  confidence: 0.92,
  width: 240,
  height: 160,
  lines: [expression],
  status: 'ok',
  parseValid: true,
  timing: const {'preprocess': 8.0, 'encode': 420.0, 'decode': 350.0},
);

const _ink = <String, dynamic>{
  'width': 240.0,
  'height': 160.0,
  'strokes': [
    [
      [10, 10],
      [20, 20],
    ],
  ],
  'typed': <dynamic>[],
};

Future<void> _pump(
  WidgetTester tester, {
  required CaptureStore store,
  Map<String, dynamic>? ink = _ink,
  String expression = 'x^2+1',
}) async {
  // The page decodes the image and measures it in real isolates.
  await tester.runAsync(() async {
    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false),
        locale: const Locale('en'),
        home: ScanFlowPage(
          l10n: const L10n(Locale('en')),
          bytes: _whitePage(),
          debugResult: _reading(expression: expression),
          ink: ink,
          captureStore: store,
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

Future<void> _settleValidation(WidgetTester tester) async {
  await tester.pump(const Duration(milliseconds: 400));
  await tester.runAsync(() async {
    for (var i = 0; i < 20; i++) {
      await Future<void>.delayed(const Duration(milliseconds: 25));
      await tester.pump();
    }
  });
  await tester.pump();
}

Future<void> _confirm(WidgetTester tester) async {
  await tester.tap(find.text(const L10n(Locale('en')).t('scan.action.use')));
  // The sample is recorded off the tap, so let any isolate-backed parse and
  // the store write finish before asserting.
  await tester.runAsync(() async {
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

  testWidgets('confirming a board drawing stores the accepted label', (
    tester,
  ) async {
    final store = _RecordingStore();
    await _pump(tester, store: store);
    await _confirm(tester);

    expect(store.samples, hasLength(1));
    final sample = store.samples.single;
    expect(sample['v'], 1);
    expect(sample['source'], 'board');
    expect(sample['expression'], 'x^2+1');
    expect(sample['canvas'], [240, 160]);
    expect(sample['strokes'], [
      [10.0, 10.0, 20.0, 20.0],
    ]);
    expect(sample['typed'], isEmpty);
    // An unedited sample keeps the model's own reading as the target string.
    expect(sample['latex'], 'x^2+1');
    expect(jsonDecode(jsonEncode(sample))['source'], 'board');
  });

  testWidgets('an edited label is what the sample records', (tester) async {
    final store = _RecordingStore();
    await _pump(tester, store: store);

    final field = find.byType(TextField);
    await tester.enterText(field, 'x^2+2');
    await tester.pump();
    await _settleValidation(tester);
    await _confirm(tester);

    expect(store.samples, hasLength(1));
    expect(store.samples.single['expression'], 'x^2+2');
    expect(store.samples.single['edited'], isTrue);
    // The engine formats the confirmed text; it must not solve it.
    expect(store.samples.single['latex'], r'x^{2} + 2');
  });

  testWidgets('an edit is formatted as written, not canonicalised', (
    tester,
  ) async {
    final store = _RecordingStore();
    await _pump(tester, store: store);

    // `parse` would return "5" for this text, which is a different expression
    // from the one the user confirmed; `format` keeps "2+3".
    await tester.enterText(find.byType(TextField), '2+3');
    await tester.pump();
    await _settleValidation(tester);
    await _confirm(tester);

    expect(store.samples, hasLength(1));
    expect(store.samples.single['expression'], '2+3');
    expect(store.samples.single['latex'], '2 + 3');
  });

  testWidgets('collection off means confirming stores nothing', (tester) async {
    final store = _RecordingStore(enabled: false);
    await _pump(tester, store: store);
    await _confirm(tester);
    expect(store.samples, isEmpty);
  });

  testWidgets('a typed-only scan has no ink and stores nothing', (
    tester,
  ) async {
    final store = _RecordingStore();
    await _pump(tester, store: store, ink: null);
    await _confirm(tester);
    expect(store.samples, isEmpty);
  });
}
