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
