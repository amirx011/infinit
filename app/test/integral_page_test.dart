// The scanner may rename the integration variable to t, u or anything else.
// The bound fields stay keyed by the fixed x/y/z slots, so a definite integral
// in t must read slot x instead of looking up `_lo['t']`.
import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/shared/i18n/l10n.dart';
import 'package:infinit/src/engine/native_engine.dart';
import 'package:infinit/src/domains/calculus/pages/integral_page.dart';
import 'package:infinit/src/shared/ui/theme.dart';
import 'package:infinit/src/shared/widgets/widgets.dart';

Future<void> _waitFor(WidgetTester tester, Finder finder) async {
  for (var attempt = 0; attempt < 80; attempt++) {
    await tester.runAsync(
      () => Future<void>.delayed(const Duration(milliseconds: 100)),
    );
    await tester.pump();
    if (finder.evaluate().isNotEmpty) return;
  }
  fail('The integral did not finish within 8 seconds.');
}

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();
  setUpAll(() async => I18n.instance = await I18n.load());

  testWidgets('the order label fills its placeholder and follows the chosen order', (
    tester,
  ) async {
    tester.view.physicalSize = const Size(1200, 2600);
    tester.view.devicePixelRatio = 1;
    addTearDown(tester.view.resetPhysicalSize);
    addTearDown(tester.view.resetDevicePixelRatio);

    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false),
        home: Scaffold(
          body: SingleChildScrollView(
            child: IntegralPage(
              engine: null,
              engineError: 'offline',
              l10n: const L10n(Locale('en')),
            ),
          ),
        ),
      ),
    );
    await tester.pump();

    expect(find.text('Order 1'), findsOneWidget);
    final rawPlaceholder = tester
        .widgetList<Text>(find.byType(Text))
        .where((text) => (text.data ?? '').contains('{order}'));
    expect(rawPlaceholder, isEmpty);

    await tester.ensureVisible(find.text('Triple'));
    await tester.tap(find.text('Triple'));
    await tester.pump();
    expect(find.text('Order 3'), findsOneWidget);
  });

  testWidgets('a definite integral in t uses the bound fields', (
    tester,
  ) async {
    await tester.binding.setSurfaceSize(const Size(1200, 2600));
    addTearDown(() => tester.binding.setSurfaceSize(null));

    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false),
        home: Scaffold(
          body: SingleChildScrollView(
            child: IntegralPage(
              engine: NativeEngine.instance,
              l10n: const L10n(Locale('en')),
              initial: const {
                'integrand': '2*t',
                'variable': 't',
                'lower': '0',
                'upper': '3',
              },
            ),
          ),
        ),
      ),
    );
    await tester.pump();
    expect(tester.takeException(), isNull);

    await tester.tap(find.text('Compute integral'));
    await tester.pump();
    await _waitFor(tester, find.byType(ResultView));
    // The definite integral plot is docked beside the answer on desktop and
    // starts sampling right away; let it finish so no engine timer stays open.
    await _waitFor(tester, find.byKey(const ValueKey('curve-ready')));

    final view = tester.widget<ResultView>(find.byType(ResultView));
    expect(view.result.ok, isTrue);
    expect(view.result.solution?.plain, '9');
  });
}
