import 'package:flutter/foundation.dart';
import 'package:flutter/material.dart';
import 'package:flutter/services.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/shared/i18n/l10n.dart';
import 'package:infinit/src/shared/ui/theme.dart';
import 'package:infinit/src/features/scanner/capture/desktop_import.dart';
import 'package:infinit/src/features/scanner/flow/scan_flow.dart';

void main() {
  setUpAll(() async {
    I18n.instance = await I18n.load();
  });

  testWidgets('the source sheet offers every Android way in', (tester) async {
    debugDefaultTargetPlatformOverride = TargetPlatform.android;
    addTearDown(() => debugDefaultTargetPlatformOverride = null);
    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false),
        locale: const Locale('en'),
        home: Scaffold(
          body: Builder(
            builder: (context) => TextButton(
              onPressed: () => scanExpression(context),
              child: const Text('open'),
            ),
          ),
        ),
      ),
    );
    await tester.tap(find.text('open'));
    await tester.pumpAndSettle();

    final l10n = const L10n(Locale('en'));
    expect(find.text(l10n.t('scan.entry_title')), findsOneWidget);
    expect(find.text(l10n.t('scan.source.gallery')), findsOneWidget);
    expect(find.text(l10n.t('scan.source.handwrite')), findsOneWidget);
    expect(find.text(l10n.t('scan.source.type')), findsOneWidget);
    expect(find.text(l10n.t('scan.source.camera')), findsOneWidget);

    await tester.tap(find.text(l10n.t('scan.source.type')));
    await tester.pumpAndSettle();
    expect(find.text(l10n.t('scan.entry_title')), findsNothing);
  });

  testWidgets('the source sheet fits a 320 dp phone at 200 percent text', (
    tester,
  ) async {
    tester.view.physicalSize = const Size(320, 568);
    tester.view.devicePixelRatio = 1.0;
    addTearDown(tester.view.resetPhysicalSize);
    addTearDown(tester.view.resetDevicePixelRatio);

    final problems = <String>[];
    final previous = FlutterError.onError;
    FlutterError.onError = (details) =>
        problems.add(details.exceptionAsString());
    try {
      await tester.pumpWidget(
        MaterialApp(
          theme: buildOdeTheme(dark: false),
          home: MediaQuery(
            data: const MediaQueryData(
              size: Size(320, 568),
              textScaler: TextScaler.linear(2),
            ),
            child: Scaffold(
              body: Builder(
                builder: (context) => TextButton(
                  onPressed: () => scanExpression(context),
                  child: const Text('open'),
                ),
              ),
            ),
          ),
        ),
      );
      await tester.tap(find.text('open'));
      await tester.pumpAndSettle();

      // The last sources sit below the fold at this size; the sheet must
      // scroll to them instead of clipping them at the screen edge.
      final l10n = const L10n(Locale('en'));
      await tester.scrollUntilVisible(
        find.text(l10n.t('scan.source.type')),
        120,
        scrollable: find.byType(Scrollable).last,
      );
      expect(find.text(l10n.t('scan.source.handwrite')), findsOneWidget);
      expect(find.text(l10n.t('scan.source.type')), findsOneWidget);
    } finally {
      FlutterError.onError = previous;
    }
    await tester.pumpWidget(const SizedBox.shrink());
    expect(problems, isEmpty, reason: problems.join('\n'));
  });

  testWidgets('desktop offers paste and reports an empty clipboard', (
    tester,
  ) async {
    debugDefaultTargetPlatformOverride = TargetPlatform.linux;
    try {
      final messenger =
          TestDefaultBinaryMessengerBinding.instance.defaultBinaryMessenger;
      const channel = MethodChannel(DesktopImageImport.channelName);
      // The real runner turns "paste" into a clipboard read; here it reports
      // an empty clipboard so the sheet's fallback path is covered.
      messenger.setMockMethodCallHandler(channel, (call) async => null);
      addTearDown(() => messenger.setMockMethodCallHandler(channel, null));
      await tester.pumpWidget(
        MaterialApp(
          theme: buildOdeTheme(dark: false),
          locale: const Locale('en'),
          home: Scaffold(
            body: Builder(
              builder: (context) => TextButton(
                onPressed: () => scanExpression(context),
                child: const Text('open'),
              ),
            ),
          ),
        ),
      );
      await tester.tap(find.text('open'));
      await tester.pumpAndSettle();

      final l10n = const L10n(Locale('en'));
      expect(find.text(l10n.t('scan.source.camera')), findsNothing);
      expect(find.text(l10n.t('scan.source.paste')), findsOneWidget);
      expect(find.text(l10n.t('scan.import.drop_hint')), findsOneWidget);

      // The mocked channel reports an empty clipboard, so the sheet closes and
      // the fallback message appears instead of the flow hanging.
      await tester.tap(find.text(l10n.t('scan.source.paste')));
      await tester.pumpAndSettle();
      await tester.pump();
      await tester.pump(const Duration(milliseconds: 500));
      expect(find.text(l10n.t('scan.entry_title')), findsNothing);
      expect(find.text(l10n.t('scan.import.empty')), findsOneWidget);
    } finally {
      debugDefaultTargetPlatformOverride = null;
    }
  });

  testWidgets('the sheet is localized in Persian', (tester) async {
    const fa = L10n(Locale('fa'));
    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false),
        locale: const Locale('fa'),
        home: Scaffold(
          body: Builder(
            builder: (context) => TextButton(
              onPressed: () => scanExpression(context, l10n: fa),
              child: const Text('open'),
            ),
          ),
        ),
      ),
    );
    await tester.tap(find.text('open'));
    await tester.pumpAndSettle();

    expect(find.text(fa.t('scan.source.gallery')), findsOneWidget);
    expect(find.text(fa.t('scan.source.handwrite')), findsOneWidget);
  });
}
