// The implicit-surface page end to end: the native mesh arrives, the painter
// is attached and the triangle count is reported.
import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/shared/i18n/l10n.dart';
import 'package:infinit/src/engine/native_engine.dart';
import 'package:infinit/src/domains/geometry/pages/implicit_surface_page.dart';
import 'package:infinit/src/shared/ui/theme.dart';

Future<void> _waitFor(WidgetTester tester, Finder finder) async {
  for (var attempt = 0; attempt < 80; attempt++) {
    await tester.runAsync(
      () => Future<void>.delayed(const Duration(milliseconds: 100)),
    );
    await tester.pump();
    if (finder.evaluate().isNotEmpty) return;
  }
  fail('The implicit mesh did not arrive within 8 seconds.');
}

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();

  setUpAll(() async {
    I18n.instance = await I18n.load();
  });

  testWidgets('the implicit surface page draws its mesh', (tester) async {
    await tester.binding.setSurfaceSize(const Size(1200, 2600));
    addTearDown(() => tester.binding.setSurfaceSize(null));

    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: true),
        home: Scaffold(
          body: SingleChildScrollView(
            child: ImplicitSurfacePage(
              engine: NativeEngine.instance,
              l10n: const L10n(Locale('en')),
            ),
          ),
        ),
      ),
    );
    await tester.pump();

    await _waitFor(
      tester,
      find.byKey(const ValueKey('implicit-surface-ready')),
    );
    expect(find.textContaining(RegExp(r'\d+ triangles')), findsOneWidget);
  });
}
