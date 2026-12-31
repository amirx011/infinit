import 'package:flutter/material.dart';
import 'package:flutter/services.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/app/shell/app_state.dart';
import 'package:infinit/main.dart';
import 'package:infinit/src/domains/calculus/pages/integral_page.dart';
import 'package:infinit/src/features/settings/settings_store.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/shared/models/library.dart';
import 'package:infinit/src/shared/ui/brand.dart';
import 'package:infinit/src/shared/ui/design.dart';
import 'package:infinit/src/shared/ui/theme.dart';
import 'support/locale_manifest.dart';

Future<AppSettings> _settings({Locale locale = const Locale('en')}) async {
  final settings = AppSettings(persistence: MemorySettingsPersistence());
  await settings.load();
  await settings.setLocale(locale);
  return settings;
}

void _size(WidgetTester tester, double width, [double height = 900]) {
  tester.view.physicalSize = Size(width, height);
  tester.view.devicePixelRatio = 1;
  addTearDown(tester.view.resetPhysicalSize);
  addTearDown(tester.view.resetDevicePixelRatio);
}

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();
  setUpAll(() async => I18n.instance = await I18n.load());

  testWidgets(
    'desktop sidebar has brand, collapse, fitted icons and palette dot',
    (tester) async {
      _size(tester, 1280, 900);
      final settings = await _settings();
      await tester.pumpWidget(InfinitApp(settings: settings));
      await tester.pump(const Duration(milliseconds: 300));

      final side = find.byKey(const ValueKey('nav-side'));
      expect(side, findsOneWidget);
      expect(
        find.descendant(of: side, matching: find.byType(InfinitMark)),
        findsOneWidget,
      );
      expect(
        find.descendant(of: side, matching: find.text('infinit')),
        findsOneWidget,
      );
      expect(find.byTooltip('Show or hide the sidebar'), findsOneWidget);
      expect(
        find.descendant(
          of: side,
          matching: find.byIcon(Icons.edit_note_rounded),
        ),
        findsOneWidget,
      );
      expect(
        find.descendant(
          of: side,
          matching: find.byIcon(Icons.widgets_outlined),
        ),
        findsOneWidget,
      );
      expect(
        find.descendant(of: side, matching: find.byIcon(Icons.widgets_rounded)),
        findsNothing,
      );
      expect(
        find.descendant(of: side, matching: find.text('Theme')),
        findsOneWidget,
      );

      // The live palette quick switcher cycles to the next theme.
      final before = settings.palette;
      await tester.tap(find.descendant(of: side, matching: find.text('Theme')));
      await tester.pump(const Duration(milliseconds: 250));
      expect(settings.palette, isNot(before));

      // Collapsing keeps the mark and collapse affordance, drops labels/search.
      await tester.tap(find.byTooltip('Show or hide the sidebar'));
      await tester.pumpAndSettle();
      expect(
        find.descendant(of: side, matching: find.byType(InfinitMark)),
        findsOneWidget,
      );
      expect(find.byTooltip('Show or hide the sidebar'), findsOneWidget);
      expect(
        find.descendant(of: side, matching: find.text('infinit')),
        findsNothing,
      );
      expect(find.byKey(const ValueKey('sidebar-search')), findsNothing);
      expect(tester.takeException(), isNull);
    },
  );

  testWidgets(
    'tablet rail has mark, search and bottom settings/palette buttons',
    (tester) async {
      _size(tester, 800, 900);
      final settings = await _settings();
      await tester.pumpWidget(InfinitApp(settings: settings));
      await tester.pump(const Duration(milliseconds: 300));

      final rail = find.byKey(const ValueKey('nav-rail'));
      expect(rail, findsOneWidget);
      expect(
        find.descendant(of: rail, matching: find.byType(InfinitMark)),
        findsOneWidget,
      );
      expect(find.byKey(const ValueKey('rail-search')), findsOneWidget);
      expect(find.byKey(const ValueKey('rail-settings')), findsOneWidget);
      expect(find.byKey(const ValueKey('rail-theme')), findsOneWidget);

      final before = settings.palette;
      await tester.tap(find.byKey(const ValueKey('rail-theme')));
      await tester.pump(const Duration(milliseconds: 250));
      expect(settings.palette, isNot(before));

      await tester.tap(find.byKey(const ValueKey('rail-search')));
      await tester.pumpAndSettle();
      expect(find.byType(Dialog), findsOneWidget);
      await tester.sendKeyEvent(LogicalKeyboardKey.escape);
      await tester.pumpAndSettle();
      expect(find.byType(Dialog), findsNothing);

      await tester.tap(find.byKey(const ValueKey('rail-settings')));
      await tester.pumpAndSettle();
      expect(find.text('Appearance & Language'), findsWidgets);
    },
  );

  testWidgets(
    'bottom navigation is tonal with a hairline and filled active icon',
    (tester) async {
      _size(tester, 360, 800);
      final settings = await _settings();
      await tester.pumpWidget(InfinitApp(settings: settings));
      await tester.pump(const Duration(milliseconds: 300));

      final bar = find.byKey(const ValueKey('nav-bottom'));
      expect(bar, findsOneWidget);
      expect(
        find.descendant(of: bar, matching: find.byType(NavigationBar)),
        findsOneWidget,
      );
      final context = tester.element(bar);
      final colors = Theme.of(context).extension<OdeColors>()!;
      final decoration =
          tester.widget<Container>(bar).decoration! as BoxDecoration;
      expect(decoration.color, colors.backgroundAlt);
      final border = decoration.border! as Border;
      expect(border.top.width, OdeBorder.hairline);
      expect(border.top.color, colors.line);
      expect(
        find.descendant(
          of: bar,
          matching: find.byIcon(Icons.edit_note_rounded),
        ),
        findsOneWidget,
      );
      expect(
        find.descendant(of: bar, matching: find.byIcon(Icons.widgets_outlined)),
        findsOneWidget,
      );
      expect(tester.takeException(), isNull);
    },
  );

  testWidgets('bottom navigation fits all six locales at 320, 360 and 390 dp', (
    tester,
  ) async {
    for (final width in const [320.0, 360.0, 390.0]) {
      for (final code in shippingLocaleCodes()) {
        _size(tester, width, 800);
        final settings = await _settings(locale: Locale(code));
        await tester.pumpWidget(
          InfinitApp(key: ValueKey('nav-$width-$code'), settings: settings),
        );
        await tester.pump(const Duration(milliseconds: 250));
        expect(tester.takeException(), isNull, reason: '$width/$code');
        final bar = find.byKey(const ValueKey('nav-bottom'));
        expect(bar, findsOneWidget, reason: '$width/$code');
        await tester.pumpWidget(const SizedBox.shrink());
      }
    }
  });

  testWidgets('header is compact, hairline bordered and contextual per tier', (
    tester,
  ) async {
    _size(tester, 1280, 1000);
    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    final header = find.byKey(const ValueKey('app-header'));
    expect(tester.getSize(header).height, 54);
    expect(
      find.descendant(of: header, matching: find.byType(InfinitMark)),
      findsNothing,
    );
    expect(
      find.descendant(of: header, matching: find.text('infinit')),
      findsNothing,
    );
    expect(
      find.descendant(of: header, matching: find.text('Home')),
      findsOneWidget,
    );
    expect(
      find.byKey(const ValueKey('header-assistant-toggle')),
      findsOneWidget,
    );
    final decoration =
        tester.widget<Container>(header).decoration! as BoxDecoration;
    final border = decoration.border! as Border;
    expect(border.bottom.width, OdeBorder.hairline);

    // Nested tools carry a subtle parent breadcrumb before the title.
    await tester.tap(
      find.descendant(
        of: find.byKey(const ValueKey('nav-side')),
        matching: find.text('Tools'),
      ),
    );
    await tester.pumpAndSettle();
    await tester.enterText(
      find.byKey(const ValueKey('tools-search')),
      'Taylor',
    );
    await tester.pumpAndSettle();
    await tester.tap(find.text('Taylor & Maclaurin'));
    await tester.pumpAndSettle();
    expect(
      find.descendant(of: header, matching: find.text('Taylor & Maclaurin')),
      findsOneWidget,
    );
    expect(
      find.descendant(
        of: header,
        matching: find.byIcon(Icons.chevron_right_rounded),
      ),
      findsOneWidget,
    );

    // Phones keep the compact brand lockup, search, assistant and settings.
    await tester.pumpWidget(const SizedBox.shrink());
    _size(tester, 390, 800);
    final phone = await _settings();
    await tester.pumpWidget(InfinitApp(settings: phone));
    await tester.pump(const Duration(milliseconds: 300));
    final phoneHeader = find.byKey(const ValueKey('app-header'));
    expect(tester.getSize(phoneHeader).height, 54);
    expect(
      find.descendant(of: phoneHeader, matching: find.byType(InfinitMark)),
      findsOneWidget,
    );
    expect(
      find.descendant(of: phoneHeader, matching: find.text('infinit')),
      findsOneWidget,
    );
    expect(
      find.descendant(
        of: phoneHeader,
        matching: find.byIcon(Icons.search_rounded),
      ),
      findsOneWidget,
    );
    expect(
      find.byKey(const ValueKey('header-assistant-toggle')),
      findsOneWidget,
    );
    expect(
      find.descendant(
        of: phoneHeader,
        matching: find.byIcon(Icons.settings_rounded),
      ),
      findsOneWidget,
    );
  });

  testWidgets('command palette groups pages, tools and pinned with key hints', (
    tester,
  ) async {
    _size(tester, 1280, 900);
    final settings = await _settings();
    await settings.toggleModuleFavorite(kGeomTriangleSolverPage);
    await settings.toggleFavorite(
      const LibraryEntry(page: 5, input: 'x^2', answer: '2x', at: 1),
    );
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    await tester.tap(find.byKey(const ValueKey('sidebar-search')));
    await tester.pumpAndSettle();

    final dialog = find.byType(Dialog);
    expect(
      find.descendant(of: dialog, matching: find.text('Pages')),
      findsOneWidget,
    );
    expect(
      find.descendant(of: dialog, matching: find.text('Tools')),
      findsWidgets,
    );
    expect(
      find.descendant(of: dialog, matching: find.text('Pinned')),
      findsOneWidget,
    );
    expect(
      find.descendant(of: dialog, matching: find.text('Navigate')),
      findsOneWidget,
    );
    expect(
      find.descendant(of: dialog, matching: find.text('Open')),
      findsOneWidget,
    );
    expect(
      find.descendant(of: dialog, matching: find.text('Close')),
      findsOneWidget,
    );
    expect(
      find.descendant(of: dialog, matching: find.text('↑')),
      findsOneWidget,
    );
    expect(
      find.descendant(of: dialog, matching: find.text('↓')),
      findsOneWidget,
    );
    expect(
      find.descendant(of: dialog, matching: find.text('↵')),
      findsOneWidget,
    );
    expect(
      find.descendant(of: dialog, matching: find.text('Esc')),
      findsOneWidget,
    );
    expect(
      find.byKey(const ValueKey('command-palette-item-0')),
      findsOneWidget,
    );
    expect(tester.takeException(), isNull);
  });

  testWidgets('command palette pinned favorite restores its seed and fields', (
    tester,
  ) async {
    _size(tester, 1280, 900);
    final settings = await _settings();
    await settings.toggleFavorite(
      const LibraryEntry(
        page: 6,
        input: 'x^3',
        answer: 'x^4/4',
        at: 1,
        fields: {'variable': 't', 'lower': '2', 'upper': '5'},
      ),
    );
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    await tester.tap(find.byKey(const ValueKey('sidebar-search')));
    await tester.pumpAndSettle();
    await tester.enterText(find.byType(TextField).last, 'x^3');
    await tester.pumpAndSettle();
    final pinned = find.byKey(const ValueKey('command-palette-item-0'));
    expect(pinned, findsOneWidget);
    expect(
      find.descendant(of: pinned, matching: find.text('x^3')),
      findsOneWidget,
    );
    await tester.tap(pinned);
    await tester.pumpAndSettle();

    final page = tester.widget<IntegralPage>(find.byType(IntegralPage));
    expect(page.initial?['integrand'], 'x^3');
    expect(page.initial?['variable'], 't');
    expect(page.initial?['lower'], '2');
    expect(page.initial?['upper'], '5');
  });

  testWidgets('Persian shell keeps RTL sidebar and palette overflow-free', (
    tester,
  ) async {
    _size(tester, 1280, 900);
    final settings = await _settings(locale: const Locale('fa'));
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    final side = find.byKey(const ValueKey('nav-side'));
    expect(side, findsOneWidget);
    expect(tester.takeException(), isNull);
    await tester.tap(find.byKey(const ValueKey('sidebar-search')));
    await tester.pumpAndSettle();
    expect(find.byType(Dialog), findsOneWidget);
    expect(tester.takeException(), isNull);
  });
}
