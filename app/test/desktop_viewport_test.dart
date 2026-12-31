// A minimized window or the first layout pass can report a zero-size viewport.
// Scaling by fit = width / designWidth then height / scale used to divide by
// zero and lay the child out at Infinity.
import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/app/shell/desktop_viewport.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/shared/i18n/l10n.dart';
import 'package:infinit/src/shared/ui/theme.dart';

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();
  setUpAll(() async => I18n.instance = await I18n.load());

  testWidgets('a zero-size viewport still lays out its child', (tester) async {
    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false),
        home: Center(
          child: SizedBox(
            width: 0,
            height: 0,
            child: DesktopViewport(
              l10n: const L10n(Locale('en')),
              child: const Text('desktop child'),
            ),
          ),
        ),
      ),
    );
    await tester.pump();
    expect(tester.takeException(), isNull);
    expect(find.text('desktop child'), findsOneWidget);
  });

  testWidgets(
    'pinch zoom keeps the current zoom when the pointer pair changes',
    (tester) async {
      await tester.pumpWidget(
        MaterialApp(
          theme: buildOdeTheme(dark: false),
          home: DesktopViewport(
            l10n: const L10n(Locale('en')),
            designWidth: 1100,
            child: const SizedBox(width: 1100, height: 200),
          ),
        ),
      );
      await tester.pump();
      double scale() => tester
          .widget<Transform>(
            find.byKey(const ValueKey('desktop-viewport-transform')),
          )
          .transform
          .storage[0];
      final base = scale();

      final first = await tester.startGesture(
        const Offset(100, 200),
        pointer: 1,
      );
      final second = await tester.startGesture(
        const Offset(200, 200),
        pointer: 2,
      );
      await tester.pump();
      await second.moveBy(const Offset(50, 0));
      await tester.pump();
      final zoomed = scale();
      expect(zoomed / base, greaterThan(1.4));

      // A third finger joins. Lifting the first one leaves a new active pair
      // whose baseline must be captured at the current zoom.
      final third = await tester.startGesture(
        const Offset(350, 200),
        pointer: 3,
      );
      await tester.pump();
      await first.up();
      await tester.pump();
      await third.moveBy(const Offset(10, 0));
      await tester.pump();
      expect(scale() / base, greaterThan(zoomed / base));

      await second.up();
      await third.up();
      await tester.pump();
      expect(tester.takeException(), isNull);
    },
  );

  testWidgets('a real size still scales the desktop canvas', (tester) async {
    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false),
        home: Center(
          child: SizedBox(
            width: 400,
            height: 700,
            child: DesktopViewport(
              l10n: const L10n(Locale('en')),
              designWidth: 1100,
              child: const SizedBox(width: 1100, height: 200),
            ),
          ),
        ),
      ),
    );
    await tester.pump();
    expect(tester.takeException(), isNull);
    expect(
      find.byKey(const ValueKey('desktop-viewport-transform')),
      findsOneWidget,
    );
  });
}
