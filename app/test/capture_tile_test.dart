// The corpus tile is the user's only control over the local training data, so
// the switch, the count and the export/clear gates are part of the contract.
import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/shared/i18n/l10n.dart';
import 'package:infinit/src/features/scanner/capture/capture_store.dart';
import 'package:infinit/src/features/scanner/capture/capture_tile.dart';
import 'package:infinit/src/shared/ui/theme.dart';

class _FakeStore extends CaptureStore {
  _FakeStore({this.enabled = false, this.stored = 0}) : super(android: true);

  bool enabled;
  int stored;
  int cleared = 0;

  @override
  Future<bool> isEnabled() async => enabled;

  @override
  Future<void> setEnabled(bool value) async => enabled = value;

  @override
  Future<int> count() async => enabled ? stored : 0;

  @override
  Future<String?> export() async => stored == 0 ? null : '/tmp/out.jsonl';

  @override
  Future<void> clear() async {
    stored = 0;
    cleared++;
  }
}

Future<void> _pump(WidgetTester tester, CaptureStore store) async {
  await tester.pumpWidget(
    MaterialApp(
      theme: buildOdeTheme(dark: false),
      locale: const Locale('en'),
      home: Scaffold(
        body: SingleChildScrollView(
          padding: const EdgeInsets.all(16),
          child: CaptureTile(l10n: const L10n(Locale('en')), store: store),
        ),
      ),
    ),
  );
  await tester.pumpAndSettle();
}

void main() {
  setUpAll(() async {
    I18n.instance = await I18n.load();
  });

  testWidgets('collection starts off and the export actions are hidden', (
    tester,
  ) async {
    final store = _FakeStore();
    await _pump(tester, store);

    final l10n = const L10n(Locale('en'));
    expect(find.text(l10n.t('ui.handwriting_corpus')), findsOneWidget);
    expect(tester.widget<Switch>(find.byType(Switch)).value, isFalse);
    expect(find.text(l10n.t('ui.capture_export')), findsNothing);
    expect(find.text(l10n.t('ui.capture_clear')), findsNothing);
  });

  testWidgets('turning it on stores the preference and shows the count', (
    tester,
  ) async {
    final store = _FakeStore(stored: 3);
    await _pump(tester, store);

    await tester.tap(find.byType(Switch));
    await tester.pumpAndSettle();

    final l10n = const L10n(Locale('en'));
    expect(store.enabled, isTrue);
    expect(tester.widget<Switch>(find.byType(Switch)).value, isTrue);
    expect(
      find.text(l10n.t('ui.capture_count', {'count': l10n.n(3)})),
      findsOneWidget,
    );
    expect(find.text(l10n.t('ui.capture_export')), findsOneWidget);
  });

  testWidgets('a stored sample enables export and clear', (tester) async {
    final store = _FakeStore(enabled: true, stored: 2);
    await _pump(tester, store);

    final l10n = const L10n(Locale('en'));
    final export = find.widgetWithText(
      OutlinedButton,
      l10n.t('ui.capture_export'),
    );
    final clear = find.widgetWithText(
      OutlinedButton,
      l10n.t('ui.capture_clear'),
    );
    expect(tester.widget<OutlinedButton>(export).onPressed, isNotNull);
    expect(tester.widget<OutlinedButton>(clear).onPressed, isNotNull);

    await tester.tap(export);
    await tester.pumpAndSettle();
    expect(
      find.text(l10n.t('ui.capture_exported', {'path': '/tmp/out.jsonl'})),
      findsOneWidget,
    );

    await tester.tap(clear);
    await tester.pumpAndSettle();
    expect(find.text(l10n.t('ui.capture_clear_confirm')), findsOneWidget);
    await tester.tap(find.text(l10n.t('ui.clear')));
    await tester.pumpAndSettle();
    expect(store.cleared, 1);
    expect(
      find.text(l10n.t('ui.capture_count', {'count': l10n.n(0)})),
      findsOneWidget,
    );
  });
}
