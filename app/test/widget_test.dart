import 'package:flutter/foundation.dart';
import 'package:flutter/material.dart';
import 'package:flutter/services.dart';
import 'package:flutter_math_fork/flutter_math.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/main.dart';
import 'package:infinit/app/shell/app_state.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/features/notebook/data/notebook_store.dart';
import 'package:infinit/src/features/settings/settings_store.dart';
import 'package:infinit/src/shared/i18n/l10n.dart';
import 'package:infinit/src/shared/ui/theme.dart';

Future<AppSettings> _settings() async {
  final settings = AppSettings(persistence: MemorySettingsPersistence());
  await settings.load();
  return settings;
}

/// Native calls run on a background isolate, so widget tests must give the real
/// event loop time to deliver the result before pumping a frame. Poll for the
/// expected widget so slow CI runners do not fail on a fixed delay.
Future<void> _awaitEngine(WidgetTester tester, Finder done) async {
  for (var attempt = 0; attempt < 50; attempt++) {
    await tester.runAsync(
      () => Future<void>.delayed(const Duration(milliseconds: 100)),
    );
    await tester.pump();
    if (done.evaluate().isNotEmpty) return;
  }
  fail('The native engine did not finish within 5 seconds.');
}

/// The result panel keeps Steps, Graph and Families in one segmented control;
/// only the selected body is built. A test that needs the plot must open the
/// Graph segment first, then wait for it.
Future<void> _openGraphTab(WidgetTester tester) async {
  final graph = find.text('Graph');
  if (graph.evaluate().isEmpty) return;
  await tester.ensureVisible(graph.first);
  await tester.pumpAndSettle();
  await tester.tap(graph.first);
  await tester.pump();
}

/// Taps one segment of the result control, scrolling it into view first.
Future<void> _selectResultTab(WidgetTester tester, String label) async {
  final tab = find.text(label);
  await tester.ensureVisible(tab.first);
  await tester.pumpAndSettle();
  await tester.tap(tab.first);
  await tester.pump();
}

/// Opens a destination through the command palette.
///
/// The drawer only carries the six destinations and the quick areas; the full
/// module tree lives behind "All modules". The palette is the one search that
/// still reaches every leaf, so navigation tests use the same path a reader
/// would: search by name, open the first match.
///
/// Group headings that used to be expanded by hand are no longer navigation
/// rows. When a test taps one, the palette finds nothing; the helper closes it
/// and returns, and the next call opens the real leaf.
Future<void> _drawerTap(WidgetTester tester, String label) async {
  if (find.byType(Drawer).evaluate().isNotEmpty) {
    await tester.sendKeyEvent(LogicalKeyboardKey.escape);
    await tester.pumpAndSettle();
  }
  if (find.byType(Dialog).evaluate().isNotEmpty) {
    await tester.sendKeyEvent(LogicalKeyboardKey.escape);
    await tester.pumpAndSettle();
  }
  final searchIcon = find.byIcon(Icons.search_rounded);
  if (searchIcon.evaluate().isEmpty) {
    fail('No search button on the screen for "$label".');
  }
  await tester.tap(searchIcon.first);
  await tester.pumpAndSettle();
  final field = find.descendant(
    of: find.byType(Dialog),
    matching: find.byType(TextField),
  );
  await tester.enterText(field, label);
  await tester.pumpAndSettle();
  final result = find.descendant(
    of: find.byType(Dialog),
    matching: find.text(label),
  );
  // The typed query itself is also a Text inside the field's InputDecorator,
  // so pick the first match that actually sits in a result row.
  Finder? tile;
  for (final element in result.evaluate()) {
    final ancestor = find.ancestor(
      of: find.byWidget(element.widget),
      matching: find.byType(InkWell),
    );
    if (ancestor.evaluate().isNotEmpty) {
      tile = ancestor;
      break;
    }
  }
  if (tile == null) {
    await tester.sendKeyEvent(LogicalKeyboardKey.escape);
    await tester.pumpAndSettle();
    return;
  }
  await tester.tap(tile.first);
  await tester.pumpAndSettle();
}

void main() {
  setUpAll(() async {
    I18n.instance = await I18n.load();
  });

  testWidgets('defaults to the indigo palette and English', (tester) async {
    final settings = await _settings();
    expect(settings.isDark, isTrue);
    expect(settings.locale.languageCode, 'en');
    expect(settings.palette, 'indigo');

    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    expect(find.text('infinit'), findsOneWidget);
    expect(find.text('Type here…'), findsNothing);
    expect(find.byKey(const ValueKey('home-notebook')), findsOneWidget);
    expect(find.text('Run all'), findsOneWidget);
    expect(find.text('Areas'), findsOneWidget);
    expect(find.text('Differential equations'), findsWidgets);
    // The notebook is the workspace; the old example list and tip card are
    // gone from the entry page.
    expect(find.text('Examples'), findsNothing);
    expect(find.text('How to read a solution'), findsNothing);
  });

  testWidgets('desktop home lists advanced tools, numerical methods and 3D', (
    tester,
  ) async {
    debugDefaultTargetPlatformOverride = TargetPlatform.linux;
    try {
      await tester.binding.setSurfaceSize(const Size(1200, 3000));
      addTearDown(() => tester.binding.setSurfaceSize(null));
      final settings = await _settings();
      await tester.pumpWidget(InfinitApp(settings: settings));
      await tester.pump(const Duration(milliseconds: 300));

      expect(find.byKey(const ValueKey('home-tools')), findsOneWidget);
      expect(find.text('Advanced math tools'), findsOneWidget);
      expect(find.text('Laplace & inverse transforms'), findsOneWidget);
      expect(find.byKey(const ValueKey('home-numerical')), findsOneWidget);
      expect(find.text('Euler method'), findsOneWidget);
      expect(find.byKey(const ValueKey('home-visual3d')), findsOneWidget);
      expect(find.text('Parametric surfaces'), findsOneWidget);
      expect(find.byKey(const ValueKey('home-study')), findsOneWidget);

      await tester.ensureVisible(find.text('Laplace & inverse transforms'));
      await tester.pumpAndSettle();
      await tester.tap(find.text('Laplace & inverse transforms'));
      await tester.pumpAndSettle();
      expect(find.byKey(const ValueKey('home-notebook')), findsNothing);
      expect(find.byKey(const ValueKey('topic-laplace-37-0')), findsOneWidget);
    } finally {
      debugDefaultTargetPlatformOverride = null;
    }
  });

  testWidgets('mobile home stays compact and the drawer carries the tools', (
    tester,
  ) async {
    debugDefaultTargetPlatformOverride = TargetPlatform.android;
    try {
      await tester.binding.setSurfaceSize(const Size(390, 1600));
      addTearDown(() => tester.binding.setSurfaceSize(null));
      final settings = await _settings();
      await tester.pumpWidget(InfinitApp(settings: settings));
      await tester.pump(const Duration(milliseconds: 300));

      expect(find.byKey(const ValueKey('home-notebook')), findsOneWidget);
      expect(find.byKey(const ValueKey('home-tools')), findsNothing);
      expect(find.byKey(const ValueKey('home-numerical')), findsNothing);
      expect(find.text('Advanced math tools'), findsNothing);

      await tester.tap(find.byIcon(Icons.menu_rounded).first);
      await tester.pumpAndSettle();
      expect(find.text('Advanced math tools'), findsOneWidget);
      expect(find.text('Laplace & inverse transforms'), findsOneWidget);
      await tester.ensureVisible(find.text('Laplace & inverse transforms'));
      await tester.pumpAndSettle();
      await tester.tap(find.text('Laplace & inverse transforms'));
      await tester.pumpAndSettle();
      expect(find.byKey(const ValueKey('home-notebook')), findsNothing);
      expect(find.byKey(const ValueKey('topic-laplace-37-0')), findsOneWidget);
    } finally {
      debugDefaultTargetPlatformOverride = null;
    }
  });

  testWidgets('module examples stay collapsed until opened', (tester) async {
    await tester.binding.setSurfaceSize(const Size(1200, 1800));
    addTearDown(() => tester.binding.setSurfaceSize(null));
    final settings = await _settings();
    await settings.setStartPage(7);
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    // The six limit examples are out of the tree while the list is closed.
    expect(find.text('(x^2-4)/(x-2)'), findsNothing);
    final toggle = find.byKey(const ValueKey('examples-toggle'));
    await tester.ensureVisible(toggle);
    await tester.pumpAndSettle();
    await tester.tap(toggle);
    await tester.pumpAndSettle();
    expect(find.text('(x^2-4)/(x-2)'), findsOneWidget);
    expect(find.text('(3*x^2+2)/(x^2-1)'), findsOneWidget);

    await tester.tap(find.text('(x^2-4)/(x-2)'));
    await tester.pump();
    expect(find.widgetWithText(TextField, '2'), findsOneWidget);

    await tester.tap(toggle);
    await tester.pumpAndSettle();
    // The picked expression now lives in the input field, so the closed list is
    // checked against an example that was not tapped.
    expect(find.text('(3*x^2+2)/(x^2-1)'), findsNothing);
  });

  testWidgets('a persisted solve-anything route opens the notebook', (
    tester,
  ) async {
    final settings = await _settings();
    await settings.setStartPage(kUniversalSolverPage);
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    expect(find.text('Notebook'), findsWidgets);
    expect(find.text('Run all'), findsOneWidget);
    expect(find.text('Solve anything'), findsNothing);
  });

  testWidgets('solves any problem from the home notebook', (tester) async {
    await tester.binding.setSurfaceSize(const Size(1200, 1800));
    addTearDown(() => tester.binding.setSurfaceSize(null));
    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    expect(find.text('Notebook'), findsWidgets);
    expect(find.text('Type here…'), findsNothing);

    await tester.enterText(find.byType(TextField).first, 'x^2 - 4 = 0');
    await tester.tap(find.byTooltip('Evaluate this cell'));
    await _awaitEngine(tester, find.text('Out [1]'));
    await tester.pumpAndSettle();

    expect(find.text('Out [1]'), findsOneWidget);
    expect(find.byType(Math), findsWidgets);
  });

  testWidgets('home and the notebook page share the active document', (
    tester,
  ) async {
    await tester.binding.setSurfaceSize(const Size(1200, 2200));
    addTearDown(() => tester.binding.setSurfaceSize(null));
    final settings = await _settings();
    final store = NotebookStore.memory();
    await tester.pumpWidget(
      InfinitApp(settings: settings, notebookStore: store),
    );
    await tester.pump(const Duration(milliseconds: 300));

    await tester.enterText(find.byType(TextField).first, 'x^2 + 1');
    await tester.tap(find.byTooltip('Evaluate this cell').first);
    await _awaitEngine(tester, find.text('Out [1]'));
    await tester.pumpAndSettle();
    expect(find.text('Out [1]'), findsOneWidget);

    await tester.tap(find.byIcon(Icons.menu_rounded).first);
    await tester.pumpAndSettle();
    await tester.tap(
      find.descendant(of: find.byType(Drawer), matching: find.text('Notebook')),
    );
    await tester.pumpAndSettle();

    expect(find.byKey(const ValueKey('notebook')), findsOneWidget);
    final sources = tester
        .widgetList<TextField>(find.byType(TextField))
        .map((field) => field.controller?.text)
        .toList();
    expect(sources, contains('x^2 + 1'));
    expect(find.text('Out [1]'), findsOneWidget);
  });

  testWidgets('a matrix literal keeps a matrix answer', (tester) async {
    await tester.binding.setSurfaceSize(const Size(1200, 1800));
    addTearDown(() => tester.binding.setSurfaceSize(null));
    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    await tester.enterText(find.byType(TextField).first, '[[1, 2], [3, 4]]');
    await tester.tap(find.byTooltip('Evaluate this cell'));
    await _awaitEngine(tester, find.text('Out [1]'));
    await tester.pumpAndSettle();

    expect(find.text('Out [1]'), findsOneWidget);
    expect(find.byType(Math), findsWidgets);
    expect(find.textContaining('calc.bad_expression'), findsNothing);
  });

  testWidgets('area cards open a section overview, not one tool', (
    tester,
  ) async {
    await tester.binding.setSurfaceSize(const Size(1200, 1800));
    addTearDown(() => tester.binding.setSurfaceSize(null));
    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    await tester.tap(find.text('Differential equations').last);
    await tester.pumpAndSettle();

    // The overview lists the whole section, starting with its solver.
    expect(find.text('Solve an equation'), findsOneWidget);
    expect(find.text('Series & special functions'), findsWidgets);
  });

  testWidgets('switches to Persian and back', (tester) async {
    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    await settings.setLocale(const Locale('fa'));
    await tester.pump(const Duration(milliseconds: 300));
    expect(find.text('infinit'), findsOneWidget);
    expect(
      find.text('\u0634\u0627\u062e\u0647\u200c\u0647\u0627'),
      findsOneWidget,
    );

    await settings.setLocale(const Locale('en'));
    await tester.pump(const Duration(milliseconds: 300));
    expect(find.text('infinit'), findsOneWidget);
  });

  testWidgets('opens the drawer and enters the integral module', (
    tester,
  ) async {
    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    await tester.tap(find.byIcon(Icons.menu_rounded).first);
    await tester.pumpAndSettle();
    expect(find.text('All modules'), findsOneWidget);
    expect(find.text('Differential equations'), findsWidgets);

    await _drawerTap(tester, 'Differential & integral');
    await tester.pumpAndSettle();
    await _drawerTap(tester, 'Integral');
    expect(find.text('Integrals'), findsOneWidget);
    expect(find.text('Study note'), findsNothing);
    expect(find.text('Self-check'), findsNothing);
  });

  testWidgets('opens the dedicated orthogonal-trajectories page', (
    tester,
  ) async {
    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    await tester.tap(find.byIcon(Icons.menu_rounded).first);
    await tester.pumpAndSettle();
    await tester.tap(find.text('Differential equations').last);
    await tester.pumpAndSettle();
    await _drawerTap(tester, 'Applications');
    await _drawerTap(tester, 'Orthogonal trajectories');

    expect(find.text('Orthogonal trajectories'), findsWidgets);
    expect(find.text('Find orthogonal trajectories'), findsOneWidget);
    expect(find.byType(SwitchListTile), findsNothing);
    expect(find.textContaining('replace y′ by −1/y′'), findsOneWidget);

    await tester.tap(find.text('Find orthogonal trajectories'));
    await _awaitEngine(tester, find.text('Orthogonal family'));
    expect(find.text('Orthogonal trajectories'), findsWidgets);
    await _openGraphTab(tester);
    await _awaitEngine(tester, find.byKey(const ValueKey('field-ready')));
    expect(find.textContaining('direction field'), findsOneWidget);
  });

  testWidgets('the module tree no longer lists oblique trajectories', (
    tester,
  ) async {
    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    await tester.tap(find.byIcon(Icons.menu_rounded).first);
    await tester.pumpAndSettle();
    // Navigation is destinations only; the module tree moved behind the
    // command palette and All modules.
    expect(
      find.descendant(
        of: find.byType(Drawer),
        matching: find.text('Solve an equation'),
      ),
      findsNothing,
    );

    await _drawerTap(tester, 'Oblique trajectories');
    expect(find.text('Oblique trajectories'), findsNothing);

    await _drawerTap(tester, 'Orthogonal trajectories');
    expect(find.text('Orthogonal trajectories'), findsWidgets);
  });

  testWidgets('all modules reaches nested derivative applications', (
    tester,
  ) async {
    await tester.binding.setSurfaceSize(const Size(1200, 2200));
    addTearDown(() => tester.binding.setSurfaceSize(null));
    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    await tester.tap(find.byIcon(Icons.menu_rounded).first);
    await tester.pumpAndSettle();
    await tester.tap(find.text('All modules'));
    await tester.pumpAndSettle();

    final search = find.byType(TextField).first;
    await tester.enterText(search, 'related rates');
    await tester.pumpAndSettle();
    expect(find.text('Related rates'), findsOneWidget);

    // Cauchy's theorem is reached from the MVT page, not from this directory.
    await tester.enterText(search, 'cauchy');
    await tester.pumpAndSettle();
    expect(find.text("Cauchy's theorem"), findsNothing);

    await tester.enterText(search, "l'hôpital");
    await tester.pumpAndSettle();
    expect(find.text("L'Hôpital's rule"), findsOneWidget);
    await tester.tap(find.text("L'Hôpital's rule"));
    await tester.pumpAndSettle();
    expect(find.text("L'Hôpital's rule"), findsWidgets);
  });

  testWidgets('the study library is a drawer shortcut to the site', (
    tester,
  ) async {
    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    await tester.tap(find.byIcon(Icons.menu_rounded).first);
    await tester.pumpAndSettle();
    expect(find.text('Study library'), findsOneWidget);
    expect(find.text('Study notes'), findsOneWidget);
  });

  test('the module directory no longer lists in-app study articles', () {
    final indices = moduleDirectoryIndices(L10n(const Locale('en')));
    expect(indices.toSet().length, indices.length);
    expect(indices, contains(1));
    expect(indices, isNot(contains(125)));
    expect(indices, isNot(contains(116)));
  });

  testWidgets('filters modules from the all-modules search field', (
    tester,
  ) async {
    await tester.binding.setSurfaceSize(const Size(1200, 1600));
    addTearDown(() => tester.binding.setSurfaceSize(null));
    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    await tester.tap(find.byIcon(Icons.menu_rounded).first);
    await tester.pumpAndSettle();
    await tester.tap(find.text('All modules'));
    await tester.pumpAndSettle();

    final search = find.byType(TextField).first;
    await tester.enterText(search, 'bessel');
    await tester.pumpAndSettle();

    final result = find.text('Bessel equations & functions');
    expect(result, findsOneWidget);
    expect(find.text('Derivative'), findsNothing);

    await tester.tap(result);
    await tester.pumpAndSettle();
    expect(find.text('Coming soon'), findsNothing);
    expect(find.text('Show the answer and steps'), findsOneWidget);
  });

  testWidgets('the header names the open page', (tester) async {
    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    await _drawerTap(tester, 'Wronskian');

    expect(find.text('Wronskian'), findsWidgets);
    // The hamburger stays available on an inner page, and the header offers a
    // way back to the Lab.
    expect(find.byIcon(Icons.menu_rounded), findsOneWidget);
    expect(find.byIcon(Icons.arrow_back_rounded), findsOneWidget);
  });

  testWidgets('shows the new sections in Persian', (tester) async {
    final settings = await _settings();
    await settings.setLocale(const Locale('fa'));
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    await tester.tap(find.byIcon(Icons.menu_rounded).first);
    await tester.pumpAndSettle();

    for (final label in const [
      'خانه',
      'همهٔ ماژول‌ها',
      'کتابخانهٔ آموزشی',
      'نشان‌شده‌ها',
      'تنظیمات',
      'درباره',
      'دسترسی سریع',
    ]) {
      expect(find.text(label), findsOneWidget, reason: label);
    }

    await _drawerTap(tester, 'تحلیل رفتار تابع');
    expect(find.text('تحلیل رفتار تابع'), findsWidgets);
  });

  testWidgets('opens the systems of ODEs workbench', (tester) async {
    await tester.binding.setSurfaceSize(const Size(1200, 2000));
    addTearDown(() => tester.binding.setSurfaceSize(null));
    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    await tester.tap(find.byIcon(Icons.menu_rounded).first);
    await tester.pumpAndSettle();
    await tester.tap(find.text('Differential equations').last);
    await tester.pumpAndSettle();
    await _drawerTap(tester, 'Nonlinear systems & stability');
    await _drawerTap(tester, 'Systems of ODEs');

    expect(find.text('Systems of ODEs'), findsWidgets);
    expect(find.text('Show the answer and steps'), findsOneWidget);
    expect(find.text('Coming soon'), findsNothing);
  });

  testWidgets('runs the matrix and eigenvalue workbench', (tester) async {
    await tester.binding.setSurfaceSize(const Size(1200, 2400));
    addTearDown(() => tester.binding.setSurfaceSize(null));
    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    await tester.tap(find.byIcon(Icons.menu_rounded).first);
    await tester.pumpAndSettle();
    await tester.tap(find.text('Differential equations').last);
    await tester.pumpAndSettle();
    await _drawerTap(tester, 'Nonlinear systems & stability');
    await _drawerTap(tester, 'Matrix & eigenvalue methods');

    expect(find.text('Matrix & eigenvalue methods'), findsWidgets);
    expect(find.text('Show the answer and steps'), findsOneWidget);
    expect(find.text('Coming soon'), findsNothing);

    final button = find.text('Show the answer and steps');
    await tester.ensureVisible(button);
    await tester.pumpAndSettle();
    await tester.tap(button);
    await _awaitEngine(tester, find.text('Find the eigenvalues'));
    await tester.pumpAndSettle();
    expect(find.text('Simplest answer'), findsOneWidget);
    expect(
      find.text('Characteristic polynomial vanishes at every eigenvalue'),
      findsOneWidget,
    );
    // The check sentence now carries inline math, so the plain string is
    // split into spans; match the prose part instead.
    expect(
      find.byWidgetPredicate(
        (w) =>
            w is Text &&
            (w.data ?? w.textSpan?.toPlainText() ?? '').contains(
              'Eigenvectors satisfy',
            ),
      ),
      findsOneWidget,
    );
  });

  testWidgets('runs the phase portrait workbench', (tester) async {
    await tester.binding.setSurfaceSize(const Size(1200, 2400));
    addTearDown(() => tester.binding.setSurfaceSize(null));
    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    await tester.tap(find.byIcon(Icons.menu_rounded).first);
    await tester.pumpAndSettle();
    await tester.tap(find.text('Differential equations').last);
    await tester.pumpAndSettle();
    await _drawerTap(tester, 'Nonlinear systems & stability');
    await _drawerTap(tester, 'Phase portraits');

    expect(find.text('Phase portraits'), findsWidgets);
    expect(find.text('Show the answer and steps'), findsOneWidget);
    expect(find.text('Coming soon'), findsNothing);

    final button = find.text('Show the answer and steps');
    await tester.ensureVisible(button);
    await tester.pumpAndSettle();
    await tester.tap(button);
    await _awaitEngine(tester, find.text('Find the eigenvalues'));
    await tester.pumpAndSettle();
    expect(find.text('Simplest answer'), findsOneWidget);
    expect(
      find.text('Eigenvalues satisfy the characteristic polynomial'),
      findsOneWidget,
    );
    expect(
      find.text('The portrait type matches the eigenvalues'),
      findsOneWidget,
    );
  });

  testWidgets('runs the critical points workbench', (tester) async {
    await tester.binding.setSurfaceSize(const Size(1200, 2600));
    addTearDown(() => tester.binding.setSurfaceSize(null));
    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    await tester.tap(find.byIcon(Icons.menu_rounded).first);
    await tester.pumpAndSettle();
    await tester.tap(find.text('Differential equations').last);
    await tester.pumpAndSettle();
    await _drawerTap(tester, 'Nonlinear systems & stability');
    await _drawerTap(tester, 'Critical points & stability');

    expect(find.text('Critical points & stability'), findsWidgets);
    expect(find.text('Coming soon'), findsNothing);

    final button = find.text('Show the answer and steps');
    await tester.ensureVisible(button);
    await tester.pumpAndSettle();
    await tester.tap(button);
    await _awaitEngine(tester, find.text('Find the critical points'));
    await tester.pumpAndSettle();

    // Steps start collapsed; the summary the test checks lives in step 3.
    final expandAll = find.text('Expand all');
    if (expandAll.evaluate().isNotEmpty) {
      await tester.ensureVisible(expandAll);
      await tester.pumpAndSettle();
      await tester.tap(expandAll);
      await tester.pumpAndSettle();
    }
    expect(
      find.text('3 critical point(s) were found in the given box.'),
      findsOneWidget,
    );
    expect(
      find.text('The Jacobian matches finite differences'),
      findsOneWidget,
    );
    expect(
      find.text('Every critical point satisfies the system'),
      findsOneWidget,
    );
  });

  testWidgets('runs the predator–prey workbench', (tester) async {
    await tester.binding.setSurfaceSize(const Size(1200, 2800));
    addTearDown(() => tester.binding.setSurfaceSize(null));
    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    await tester.tap(find.byIcon(Icons.menu_rounded).first);
    await tester.pumpAndSettle();
    await tester.tap(find.text('Differential equations').last);
    await tester.pumpAndSettle();
    await _drawerTap(tester, 'Nonlinear systems & stability');
    await _drawerTap(tester, 'Predator–prey models');

    expect(find.text('Predator–prey models'), findsWidgets);
    expect(find.text('Coming soon'), findsNothing);

    final button = find.text('Show the answer and steps');
    await tester.ensureVisible(button);
    await tester.pumpAndSettle();
    await tester.tap(button);
    await _awaitEngine(tester, find.text('Integrate the populations'));
    await tester.pumpAndSettle();
    expect(find.text('The conserved quantity is constant'), findsOneWidget);
    expect(find.text('The populations stay positive'), findsOneWidget);
    expect(
      find.text('The coexistence eigenvalues are purely imaginary'),
      findsOneWidget,
    );
  });

  testWidgets('localises the systems of ODEs workbench', (tester) async {
    await tester.binding.setSurfaceSize(const Size(1200, 2000));
    addTearDown(() => tester.binding.setSurfaceSize(null));
    final settings = await _settings();
    await settings.setLocale(const Locale('fa'));
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    await tester.tap(find.byIcon(Icons.menu_rounded).first);
    await tester.pumpAndSettle();
    await _drawerTap(
      tester,
      '\u0645\u0639\u0627\u062f\u0644\u0627\u062a \u062f\u06cc\u0641\u0631\u0627\u0646\u0633\u06cc\u0644',
    );
    await _drawerTap(
      tester,
      '\u062f\u0633\u062a\u06af\u0627\u0647\u200c\u0647\u0627\u06cc \u063a\u06cc\u0631\u062e\u0637\u06cc \u0648 \u067e\u0627\u06cc\u062f\u0627\u0631\u06cc',
    );
    await _drawerTap(
      tester,
      '\u062f\u0633\u062a\u06af\u0627\u0647\u200c\u0647\u0627\u06cc \u0645\u0639\u0627\u062f\u0644\u0627\u062a \u062f\u06cc\u0641\u0631\u0627\u0646\u0633\u06cc\u0644',
    );

    expect(
      find.text(
        '\u062f\u0633\u062a\u06af\u0627\u0647\u200c\u0647\u0627\u06cc \u0645\u0639\u0627\u062f\u0644\u0627\u062a \u062f\u06cc\u0641\u0631\u0627\u0646\u0633\u06cc\u0644',
      ),
      findsWidgets,
    );
    expect(
      find.text(
        '\u0646\u0645\u0627\u06cc\u0634 \u062c\u0648\u0627\u0628 \u0648 \u0645\u0631\u0627\u062d\u0644',
      ),
      findsOneWidget,
    );
  });

  testWidgets('analyses function behaviour and draws the plot', (tester) async {
    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    await tester.tap(find.byIcon(Icons.menu_rounded).first);
    await tester.pumpAndSettle();
    await _drawerTap(tester, 'Differential & integral');
    await _drawerTap(tester, 'Differentiation & applications');
    await _drawerTap(tester, 'Applications of the derivative');
    await _drawerTap(tester, 'Function behaviour');
    expect(find.text('Function behaviour'), findsWidgets);

    final button = find.text('Analyse the function');
    await tester.ensureVisible(button);
    await tester.pumpAndSettle();
    await tester.tap(button);
    await _awaitEngine(tester, find.text('Solution path'));
    await tester.pumpAndSettle();

    // The answer section, the solution path and the CustomPainter plot all appear.
    expect(find.byType(CustomPaint), findsWidgets);
    expect(find.textContaining('Critical point'), findsWidgets);
  });

  testWidgets('computes the tangent and normal lines', (tester) async {
    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    await tester.tap(find.byIcon(Icons.menu_rounded).first);
    await tester.pumpAndSettle();
    await _drawerTap(tester, 'Differential & integral');
    await _drawerTap(tester, 'Differentiation & applications');
    await _drawerTap(tester, 'Applications of the derivative');
    await _drawerTap(tester, 'Tangent & normal');

    final button = find.text('Find the two lines');
    await tester.ensureVisible(button);
    await tester.pumpAndSettle();
    await tester.tap(button);
    await _awaitEngine(tester, find.text('Solution path'));
    await tester.pumpAndSettle();

    // The equations render through Math.tex, so assert on the labels rather
    // than on the TeX source.
    expect(find.text('Tangent line'), findsWidgets);
    expect(find.text('Normal line'), findsWidgets);
  });

  testWidgets('verifies the mean value theorem', (tester) async {
    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    await tester.tap(find.byIcon(Icons.menu_rounded).first);
    await tester.pumpAndSettle();
    await _drawerTap(tester, 'Differential & integral');
    await _drawerTap(tester, 'Differentiation & applications');
    await _drawerTap(tester, 'Applications of the derivative');
    await _drawerTap(tester, 'Important theorems');
    await _drawerTap(tester, 'Mean value theorem');

    final button = find.text('Check the theorem');
    await tester.ensureVisible(button);
    await tester.pumpAndSettle();
    await tester.tap(button);
    await _awaitEngine(tester, find.text('Solution path'));
    await tester.pumpAndSettle();

    // The verdict also lands in the result card, which is on screen after the
    // page scrolls to it.
    expect(find.textContaining('Continuity on [a, b]'), findsWidgets);

    // Scroll back to the top so the page-level theorem check builds.
    await tester.drag(find.byType(Scrollable).first, const Offset(0, 2400));
    await tester.pumpAndSettle();
    expect(find.text('Theorem check'), findsOneWidget);
    expect(find.text('Continuity on [a, b]'), findsWidgets);
    expect(find.text('Differentiability on (a, b)'), findsWidgets);
    expect(find.text('Promised point c'), findsOneWidget);
  });

  testWidgets('reaches Cauchy\'s theorem from the mean value theorem', (
    tester,
  ) async {
    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    await tester.tap(find.byIcon(Icons.menu_rounded).first);
    await tester.pumpAndSettle();
    await _drawerTap(tester, 'Differential & integral');
    await _drawerTap(tester, 'Differentiation & applications');
    await _drawerTap(tester, 'Applications of the derivative');
    await _drawerTap(tester, 'Important theorems');
    await _drawerTap(tester, 'Mean value theorem');

    final link = find.text("Cauchy's theorem");
    expect(link, findsOneWidget);
    await tester.ensureVisible(link);
    await tester.pumpAndSettle();
    await tester.tap(link);
    await tester.pumpAndSettle();

    expect(find.text('second function g'), findsOneWidget);
    expect(find.text("Cauchy's Mean Value Theorem"), findsOneWidget);
  });

  testWidgets('renders the complete theorem catalogue', (tester) async {
    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    await tester.tap(find.byIcon(Icons.menu_rounded).first);
    await tester.pumpAndSettle();
    await _drawerTap(tester, 'Differential & integral');
    await _drawerTap(tester, 'Differentiation & applications');
    await _drawerTap(tester, 'Applications of the derivative');
    await _drawerTap(tester, 'Important theorems');
    await _drawerTap(tester, 'Derivative theorems, complete');

    expect(find.text('Theorems of the derivative'), findsOneWidget);
    expect(find.text("Fermat's theorem"), findsOneWidget);
    expect(
      find.text('Taylor\'s theorem with Lagrange remainder'),
      findsOneWidget,
    );
  });

  testWidgets('computes an integral from the drawer module', (tester) async {
    await tester.binding.setSurfaceSize(const Size(1200, 1700));
    addTearDown(() => tester.binding.setSurfaceSize(null));
    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    await tester.tap(find.byIcon(Icons.menu_rounded).first);
    await tester.pumpAndSettle();
    await _drawerTap(tester, 'Differential & integral');
    await tester.pumpAndSettle();
    await _drawerTap(tester, 'Integral');

    await tester.enterText(find.byType(TextField).first, '2*x*cos(x^2)');
    await tester.tap(find.text('Compute integral'));
    await _awaitEngine(tester, find.text('Substitution'));

    // Steps is the default segment: the method and the plan are in it.
    expect(find.text('Substitution'), findsOneWidget);
    expect(find.text('How this is solved'), findsOneWidget);
    expect(find.text('Standard form'), findsOneWidget);
    expect(find.textContaining('Differentiate the result'), findsOneWidget);
    expect(find.byType(Math), findsWidgets);

    // The graph is one tap away and paints once the engine sends curves.
    await _openGraphTab(tester);
    await _awaitEngine(tester, find.byKey(const ValueKey('multi-curve-ready')));
    expect(find.byKey(const ValueKey('multi-curve-ready')), findsOneWidget);
  });

  testWidgets('offers the second derivative after the first', (tester) async {
    await tester.binding.setSurfaceSize(const Size(1200, 2000));
    addTearDown(() => tester.binding.setSurfaceSize(null));
    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    await tester.tap(find.byIcon(Icons.menu_rounded).first);
    await tester.pumpAndSettle();
    await _drawerTap(tester, 'Differential & integral');
    await tester.pumpAndSettle();
    await _drawerTap(tester, 'Derivative');

    await tester.tap(find.text('Compute first derivative'));
    await _awaitEngine(tester, find.text('Compute second derivative'));
    await _openGraphTab(tester);
    await _awaitEngine(tester, find.byKey(const ValueKey('multi-curve-ready')));
    expect(find.text('Compute second derivative'), findsOneWidget);

    await tester.ensureVisible(find.text('Compute second derivative'));
    await tester.pumpAndSettle();
    await tester.tap(find.text('Compute second derivative'));
    await _awaitEngine(tester, find.text('Second derivative'));
    expect(find.text('Second derivative'), findsWidgets);
  });

  testWidgets('a solved workbench sends its problem to the notebook', (
    tester,
  ) async {
    await tester.binding.setSurfaceSize(const Size(1200, 2200));
    addTearDown(() => tester.binding.setSurfaceSize(null));
    final settings = await _settings();
    final store = NotebookStore.memory();
    await tester.pumpWidget(
      InfinitApp(settings: settings, notebookStore: store),
    );
    await tester.pump(const Duration(milliseconds: 300));

    await tester.tap(find.byIcon(Icons.menu_rounded).first);
    await tester.pumpAndSettle();
    await _drawerTap(tester, 'Differential & integral');
    await tester.pumpAndSettle();
    await _drawerTap(tester, 'Integral');

    await tester.enterText(find.byType(TextField).first, 'x^3');
    await tester.tap(find.text('Compute integral'));
    await _awaitEngine(tester, find.text('Send to notebook'));
    await tester.ensureVisible(find.text('Send to notebook'));
    await tester.tap(find.text('Send to notebook'));
    await _awaitEngine(tester, find.byKey(const ValueKey('notebook')));
    await _awaitEngine(tester, find.text('Out [1]'));

    final sources = tester
        .widgetList<TextField>(find.byType(TextField))
        .map((field) => field.controller?.text)
        .toList();
    expect(sources, contains('x^3'));
    expect(find.text('Out [1]'), findsOneWidget);
  });

  testWidgets('honours the solution and graph visibility settings', (
    tester,
  ) async {
    await tester.binding.setSurfaceSize(const Size(1200, 1700));
    addTearDown(() => tester.binding.setSurfaceSize(null));
    final settings = await _settings();
    await settings.setShowSteps(false);
    await settings.setShowChecks(false);
    await settings.setShowGraphs(false);
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    await tester.tap(find.byIcon(Icons.menu_rounded).first);
    await tester.pumpAndSettle();
    await _drawerTap(tester, 'Differential & integral');
    await tester.pumpAndSettle();
    await _drawerTap(tester, 'Derivative');

    await tester.tap(find.text('Compute first derivative'));
    await _awaitEngine(tester, find.text('Compute second derivative'));
    await tester.pumpAndSettle();

    expect(find.text('Solution path'), findsNothing);
    expect(find.byKey(const ValueKey('multi-curve-ready')), findsNothing);

    await settings.setShowGraphs(true);
    await tester.pump();
    expect(find.text('Function and derivative'), findsOneWidget);
    await _awaitEngine(tester, find.byKey(const ValueKey('multi-curve-ready')));
  });

  testWidgets('settings uses the palette instead of a theme switch', (
    tester,
  ) async {
    await tester.binding.setSurfaceSize(const Size(1000, 1400));
    addTearDown(() => tester.binding.setSurfaceSize(null));
    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    await tester.tap(find.byIcon(Icons.menu_rounded).first);
    await tester.pumpAndSettle();
    final drawer = find.byType(Drawer);
    expect(drawer, findsOneWidget);
    for (final retired in const ['System', 'Light', 'Dark']) {
      expect(
        find.descendant(of: drawer, matching: find.text(retired)),
        findsNothing,
      );
    }
    final settingsItem = find.descendant(
      of: drawer,
      matching: find.text('Settings'),
    );
    await tester.ensureVisible(settingsItem);
    await tester.pumpAndSettle();
    await tester.tap(settingsItem);
    await tester.pumpAndSettle();

    expect(find.text('Settings'), findsWidgets);
    expect(find.text('Appearance'), findsWidgets);
    expect(find.text('Language'), findsOneWidget);
    for (final retired in const ['System mode', 'Light mode', 'Dark mode']) {
      expect(find.text(retired), findsNothing);
    }

    final dropdown = find.byKey(const ValueKey('palette-indigo'));
    await tester.ensureVisible(dropdown);
    await tester.pumpAndSettle();
    await tester.tap(dropdown);
    await tester.pumpAndSettle();
    await tester.tap(find.byKey(const ValueKey('palette-option-frost')).last);
    await tester.pumpAndSettle();
    expect(settings.palette, 'frost');
    expect(settings.isDark, isFalse);
  });

  test('desktop mode is stored with the other preferences', () async {
    final store = MemorySettingsPersistence();
    final first = AppSettings(persistence: store);
    await first.load();
    expect(first.desktopMode, isFalse);

    await first.setDesktopMode(true);
    final second = AppSettings(persistence: store);
    await second.load();
    expect(second.desktopMode, isTrue);
  });

  double viewportScale(WidgetTester tester) {
    final transform = tester.widget<Transform>(
      find.byKey(const ValueKey('desktop-viewport-transform')),
    );
    return transform.transform.entry(0, 0);
  }

  testWidgets('desktop mode renders a scaled desktop window', (tester) async {
    addTearDown(() => tester.binding.setSurfaceSize(null));
    final settings = await _settings();

    Future<void> pumpAt(double width, double height) async {
      await tester.binding.setSurfaceSize(Size(width, height));
      await tester.pumpWidget(InfinitApp(settings: settings));
      await tester.pump(const Duration(milliseconds: 300));
    }

    await pumpAt(1400, 1600);
    // Navigation is drawer-only, so no width brings a permanent rail back.
    expect(find.byKey(const ValueKey('nav-side')), findsNothing);
    expect(find.byKey(const ValueKey('desktop-zoom-bar')), findsNothing);
    expect(viewportScale(tester), 1);

    await pumpAt(800, 1600);
    expect(find.byKey(const ValueKey('nav-side')), findsNothing);

    await settings.setDesktopMode(true);
    await pumpAt(800, 1600);
    expect(find.byKey(const ValueKey('nav-side')), findsNothing);
    expect(find.byKey(const ValueKey('desktop-zoom-bar')), findsOneWidget);
    expect(viewportScale(tester), closeTo(800 / 1100, 1e-6));

    await pumpAt(360, 2400);
    expect(find.byKey(const ValueKey('nav-side')), findsNothing);
    expect(viewportScale(tester), closeTo(360 / 1100, 1e-6));

    // Wider than the design width: keep the real window instead of stretching.
    await pumpAt(1200, 1600);
    expect(viewportScale(tester), 1);
  });

  testWidgets('pinch and buttons zoom the desktop window', (tester) async {
    addTearDown(() => tester.binding.setSurfaceSize(null));
    await tester.binding.setSurfaceSize(const Size(400, 900));
    final settings = await _settings();
    await settings.setDesktopMode(true);
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    final fit = 400 / 1100;
    expect(viewportScale(tester), closeTo(fit, 1e-6));
    expect(find.text('100%'), findsOneWidget);

    final first = await tester.startGesture(const Offset(120, 300));
    final second = await tester.startGesture(const Offset(280, 300));
    await tester.pump();
    await first.moveTo(const Offset(40, 300));
    await second.moveTo(const Offset(360, 300));
    await tester.pump();
    await first.up();
    await second.up();
    await tester.pumpAndSettle();

    expect(viewportScale(tester), closeTo(fit * 2, 0.001));
    expect(find.text('200%'), findsOneWidget);

    final bar = find.byKey(const ValueKey('desktop-zoom-bar'));
    await tester.tap(
      find.descendant(of: bar, matching: find.byIcon(Icons.remove_rounded)),
    );
    await tester.pumpAndSettle();
    expect(find.text('160%'), findsOneWidget);
    expect(viewportScale(tester), closeTo(fit * 1.6, 0.001));

    await tester.tap(
      find.descendant(of: bar, matching: find.byIcon(Icons.fit_screen_rounded)),
    );
    await tester.pumpAndSettle();
    expect(find.text('100%'), findsOneWidget);
    expect(viewportScale(tester), closeTo(fit, 1e-6));
  });

  testWidgets('one finger pans the zoomed desktop window', (tester) async {
    addTearDown(() => tester.binding.setSurfaceSize(null));
    await tester.binding.setSurfaceSize(const Size(400, 900));
    final settings = await _settings();
    await settings.setDesktopMode(true);
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    final bar = find.byKey(const ValueKey('desktop-zoom-bar'));
    await tester.tap(
      find.descendant(of: bar, matching: find.byIcon(Icons.add_rounded)),
    );
    await tester.pumpAndSettle();
    final before = tester
        .widget<Transform>(
          find.byKey(const ValueKey('desktop-viewport-transform')),
        )
        .transform
        .entry(0, 3);
    expect(before, lessThan(0));

    await tester.dragFrom(const Offset(200, 300), const Offset(120, 0));
    await tester.pumpAndSettle();

    final after = tester
        .widget<Transform>(
          find.byKey(const ValueKey('desktop-viewport-transform')),
        )
        .transform
        .entry(0, 3);
    expect(after, greaterThan(before));
    expect(after, lessThanOrEqualTo(0));
  });

  testWidgets('vertical scrolling still works while zoomed', (tester) async {
    addTearDown(() => tester.binding.setSurfaceSize(null));
    await tester.binding.setSurfaceSize(const Size(400, 600));
    final settings = await _settings();
    await settings.setDesktopMode(true);
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    final bar = find.byKey(const ValueKey('desktop-zoom-bar'));
    // Several steps: the entry page has no example list any more, so it can
    // fit the virtual window until zoomed far enough for the drag below to
    // have somewhere to scroll.
    for (var i = 0; i < 4; i++) {
      await tester.tap(
        find.descendant(of: bar, matching: find.byIcon(Icons.add_rounded)),
      );
      await tester.pumpAndSettle();
    }

    final list = find.byKey(const ValueKey('home-scroll'));
    final controller = tester.widget<ScrollView>(list).controller!;
    controller.jumpTo(0);
    await tester.pumpAndSettle();
    expect(controller.offset, 0);

    await tester.drag(list, const Offset(0, -300));
    await tester.pumpAndSettle();
    expect(controller.offset, greaterThan(0));
  });

  testWidgets('desktop toolbar opens search and settings', (tester) async {
    addTearDown(() => tester.binding.setSurfaceSize(null));
    await tester.binding.setSurfaceSize(const Size(400, 900));
    final settings = await _settings();
    await settings.setDesktopMode(true);
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    final bar = find.byKey(const ValueKey('desktop-zoom-bar'));
    await tester.tap(
      find.descendant(of: bar, matching: find.byIcon(Icons.search_rounded)),
    );
    await tester.pumpAndSettle();
    expect(find.byType(Dialog), findsOneWidget);

    await tester.tapAt(const Offset(6, 6));
    await tester.pumpAndSettle();
    expect(find.byType(Dialog), findsNothing);

    await tester.tap(
      find.descendant(of: bar, matching: find.byIcon(Icons.settings_rounded)),
    );
    await tester.pumpAndSettle();
    // The phone shell also labels its bottom-bar destination "Settings".
    expect(find.text('Settings'), findsWidgets);
  });

  testWidgets('desktop mode hides the Android status bar', (tester) async {
    final calls = <MethodCall>[];
    final messenger =
        TestDefaultBinaryMessengerBinding.instance.defaultBinaryMessenger;
    const channel = MethodChannel('ir.infinit/settings');
    messenger.setMockMethodCallHandler(channel, (call) async {
      calls.add(call);
      return null;
    });
    addTearDown(() => messenger.setMockMethodCallHandler(channel, null));
    addTearDown(() => tester.binding.setSurfaceSize(null));
    await tester.binding.setSurfaceSize(const Size(400, 900));
    final settings = await _settings();
    await settings.setDesktopMode(true);
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    List<Object?> bars() => calls
        .where((call) => call.method == 'set_desktop_mode')
        .map((call) => call.arguments)
        .toList();
    expect(bars(), contains(true));

    await settings.setDesktopMode(false);
    await tester.pumpAndSettle();
    expect(bars().last, isFalse);
  });

  testWidgets('one finger still scrolls inside the desktop window', (
    tester,
  ) async {
    addTearDown(() => tester.binding.setSurfaceSize(null));
    await tester.binding.setSurfaceSize(const Size(400, 300));
    final settings = await _settings();
    await settings.setDesktopMode(true);
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    final list = find.byKey(const ValueKey('home-scroll'));
    final controller = tester.widget<ScrollView>(list).controller!;
    controller.jumpTo(0);
    await tester.pumpAndSettle();
    expect(controller.offset, 0);

    await tester.dragFrom(const Offset(200, 150), const Offset(0, -120));
    await tester.pumpAndSettle();
    expect(controller.offset, greaterThan(0));
  });

  testWidgets('enables desktop mode from settings', (tester) async {
    await tester.binding.setSurfaceSize(const Size(900, 1800));
    addTearDown(() => tester.binding.setSurfaceSize(null));
    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    await tester.tap(find.byIcon(Icons.settings_rounded).first);
    await tester.pumpAndSettle();
    expect(find.text('Desktop mode'), findsOneWidget);

    final row = find
        .ancestor(of: find.text('Desktop mode'), matching: find.byType(Row))
        .first;
    final toggle = find.descendant(of: row, matching: find.byType(Switch));
    await tester.ensureVisible(toggle);
    await tester.pumpAndSettle();
    await tester.tap(toggle);
    await tester.pumpAndSettle();

    expect(settings.desktopMode, isTrue);
    expect(find.byKey(const ValueKey('nav-side')), findsNothing);
    expect(find.byKey(const ValueKey('desktop-zoom-bar')), findsOneWidget);
    // The settings page stays open while the layout switches.
    expect(find.text('Desktop mode'), findsOneWidget);
  });

  testWidgets('narrow Persian home fits the desktop window', (tester) async {
    await tester.binding.setSurfaceSize(const Size(360, 2400));
    addTearDown(() => tester.binding.setSurfaceSize(null));
    final settings = await _settings();
    await settings.setDesktopMode(true);
    await settings.setLocale(const Locale('fa'));
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    expect(find.text('Type here…'), findsNothing);
    expect(find.byKey(const ValueKey('home-notebook')), findsOneWidget);
    expect(find.text('شاخه‌ها'), findsOneWidget);
    expect(find.byKey(const ValueKey('nav-side')), findsNothing);
    expect(tester.takeException(), isNull);
  });

  testWidgets('Persian keeps the home notebook cell editor left to right', (
    tester,
  ) async {
    await tester.binding.setSurfaceSize(const Size(1200, 1800));
    addTearDown(() => tester.binding.setSurfaceSize(null));
    final settings = await _settings();
    await settings.setLocale(const Locale('fa'));
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    expect(find.text('Type here…'), findsNothing);
    expect(
      tester.widget<TextField>(find.byType(TextField).first).textDirection,
      TextDirection.ltr,
    );
  });

  testWidgets('quick language chips are gone from the settings header', (
    tester,
  ) async {
    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    await tester.tap(find.byIcon(Icons.settings_rounded).first);
    await tester.pumpAndSettle();

    expect(find.text('English'), findsNothing);
    expect(find.text('\u0641\u0627\u0631\u0633\u06cc'), findsNothing);
  });

  testWidgets('selects another language from the locale dropdown', (
    tester,
  ) async {
    await tester.binding.setSurfaceSize(const Size(1000, 1500));
    addTearDown(() => tester.binding.setSurfaceSize(null));
    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    await tester.tap(find.byIcon(Icons.settings_rounded).first);
    await tester.pumpAndSettle();

    final dropdown = find.byKey(const ValueKey('locale-en'));
    await tester.ensureVisible(dropdown);
    await tester.pumpAndSettle();
    await tester.tap(dropdown);
    await tester.pumpAndSettle();
    await tester.tap(find.text('Español  ·  Spanish').last);
    await tester.pumpAndSettle();

    expect(settings.locale.languageCode, 'es');
    expect(find.text('Ajustes'), findsWidgets);
  });

  testWidgets('settings lives in the header and the drawer', (tester) async {
    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    await tester.tap(find.byIcon(Icons.menu_rounded).first);
    await tester.pumpAndSettle();
    expect(
      find.descendant(of: find.byType(Drawer), matching: find.text('Settings')),
      findsOneWidget,
    );
  });

  testWidgets('solves y\u2032 = y through the native engine', (tester) async {
    await tester.binding.setSurfaceSize(const Size(1200, 1700));
    addTearDown(() => tester.binding.setSurfaceSize(null));
    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    await _drawerTap(tester, 'Solve an equation');

    await tester.enterText(find.byType(TextField).first, "y' = y");
    await tester.tap(find.text('Solve equation'));
    await _awaitEngine(tester, find.text('Explicit solution'));
    await _openGraphTab(tester);
    await _awaitEngine(tester, find.byKey(const ValueKey('field-ready')));

    expect(find.text('Explicit solution'), findsOneWidget);
    expect(find.byType(Math), findsWidgets);
    await _selectResultTab(tester, 'Steps');
    expect(find.text('Solution path'), findsOneWidget);
    expect(find.text('Check by substitution'), findsOneWidget);
  });

  testWidgets('puts Steps, Graph and Families behind one control', (
    tester,
  ) async {
    await tester.binding.setSurfaceSize(const Size(1200, 4000));
    addTearDown(() => tester.binding.setSurfaceSize(null));
    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    await _drawerTap(tester, 'Solve an equation');

    await tester.enterText(find.byType(TextField).first, "y' + y/x = x^2");
    await tester.tap(find.text('Solve equation'));
    await _awaitEngine(tester, find.text('Solution path'));

    // Steps is the default: the plan card tells the reader which method was
    // used, the standard form and the substitution.
    expect(find.text('How this is solved'), findsOneWidget);
    expect(find.text('Standard form'), findsOneWidget);
    expect(find.text('Substitution'), findsOneWidget);
    expect(find.text('Key formulas'), findsOneWidget);
    expect(find.textContaining('First-order linear'), findsWidgets);

    // The plot is one segment away and is built only when selected.
    expect(find.byKey(const ValueKey('field-ready')), findsNothing);
    await _openGraphTab(tester);
    await _awaitEngine(tester, find.byKey(const ValueKey('field-ready')));
    expect(find.text('Direction field & solution family'), findsOneWidget);
    expect(find.text('Solution path'), findsNothing);

    // Families only exists when the engine names another form, so this
    // equation (one method only) has no third segment.
    expect(find.text('Families'), findsNothing);

    // y' = y/x is separable, linear and homogeneous at once: the Families
    // segment lists the other readings.
    await _selectResultTab(tester, 'Steps');
    await tester.enterText(find.byType(TextField).first, "y' = y/x");
    await tester.tap(find.text('Solve equation'));
    await _awaitEngine(tester, find.text('Solution path'));
    await _selectResultTab(tester, 'Families');
    expect(find.text('Families'), findsWidgets);
    expect(find.text('Homogeneous'), findsWidgets);
    expect(find.text('Solution path'), findsNothing);
  });

  testWidgets('copies the ODE answer as plain text, not LaTeX', (tester) async {
    await tester.binding.setSurfaceSize(const Size(1200, 1700));
    addTearDown(() => tester.binding.setSurfaceSize(null));
    String? copied;
    tester.binding.defaultBinaryMessenger.setMockMethodCallHandler(
      SystemChannels.platform,
      (call) async {
        if (call.method == 'Clipboard.setData') {
          copied = (call.arguments as Map)['text'] as String?;
        }
        return null;
      },
    );
    addTearDown(
      () => tester.binding.defaultBinaryMessenger.setMockMethodCallHandler(
        SystemChannels.platform,
        null,
      ),
    );

    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    await _drawerTap(tester, 'Solve an equation');

    await tester.enterText(find.byType(TextField).first, "y' = y");
    await tester.tap(find.text('Solve equation'));
    await _awaitEngine(tester, find.text('Explicit solution'));

    final copyButton = find.byIcon(Icons.copy_rounded).first;
    await tester.ensureVisible(copyButton);
    await tester.pumpAndSettle();
    await tester.tap(copyButton);
    await tester.pump();

    expect(copied, isNotNull);
    expect(copied, isNot(contains(r'\')));
    expect(copied, contains('y ='));
    expect(copied, contains('e^x'));
    expect(copied, isNot(contains('exp(')));
  });

  testWidgets('copies a derivative as plain text, not LaTeX', (tester) async {
    await tester.binding.setSurfaceSize(const Size(1200, 2000));
    addTearDown(() => tester.binding.setSurfaceSize(null));
    String? copied;
    tester.binding.defaultBinaryMessenger.setMockMethodCallHandler(
      SystemChannels.platform,
      (call) async {
        if (call.method == 'Clipboard.setData') {
          copied = (call.arguments as Map)['text'] as String?;
        }
        return null;
      },
    );
    addTearDown(
      () => tester.binding.defaultBinaryMessenger.setMockMethodCallHandler(
        SystemChannels.platform,
        null,
      ),
    );

    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    await tester.tap(find.byIcon(Icons.menu_rounded).first);
    await tester.pumpAndSettle();
    await _drawerTap(tester, 'Differential & integral');
    await tester.pumpAndSettle();
    await _drawerTap(tester, 'Derivative');

    await tester.enterText(find.byType(TextField).first, 'x^3');
    await tester.tap(find.text('Compute first derivative'));
    await _awaitEngine(tester, find.text('Compute second derivative'));

    final copyButton = find.byIcon(Icons.copy_rounded).first;
    await tester.ensureVisible(copyButton);
    await tester.pumpAndSettle();
    await tester.tap(copyButton);
    await tester.pump();

    expect(copied, isNotNull);
    expect(copied, isNot(contains(r'\')));
    expect(copied, contains('3*x^2'));
  });

  testWidgets('plots the direction field for an exact differential form', (
    tester,
  ) async {
    await tester.binding.setSurfaceSize(const Size(1200, 1700));
    addTearDown(() => tester.binding.setSurfaceSize(null));
    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    await _drawerTap(tester, 'Solve an equation');

    // This is the equation from the bug report: the solver always answered it,
    // but the direction field used to be skipped because the slope extractor
    // only understood y' and not the M dx + N dy form.
    await tester.enterText(
      find.byType(TextField).first,
      '(x+y)dx + (x+2y)dy = 0',
    );
    await tester.tap(find.text('Solve equation'));
    await _awaitEngine(tester, find.text('Solution path'));
    await _openGraphTab(tester);
    await _awaitEngine(tester, find.byKey(const ValueKey('field-ready')));

    // The chart painted itself, which only happens when slopes and RK4 curves
    // came back from the engine.
    expect(find.byKey(const ValueKey('field-ready')), findsOneWidget);
    expect(find.text('Direction field & solution family'), findsOneWidget);
    await _selectResultTab(tester, 'Steps');
    expect(find.text('Solution path'), findsOneWidget);
    expect(find.text('Exactness test'), findsOneWidget);
  });

  testWidgets('finds domain and range and plots the function', (tester) async {
    await tester.binding.setSurfaceSize(const Size(1200, 2200));
    addTearDown(() => tester.binding.setSurfaceSize(null));
    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    await _drawerTap(tester, 'Domain & range');

    expect(find.text('Domain & range'), findsWidgets);
    await tester.enterText(find.byType(TextField).first, 'sqrt(4-x^2)');
    await tester.ensureVisible(find.text('Find domain and range'));
    await tester.tap(find.text('Find domain and range'));
    await _awaitEngine(tester, find.text('Range'));

    expect(find.textContaining('[−2, 2]'), findsWidgets);
    expect(find.textContaining('[0, 2]'), findsWidgets);
    expect(find.byKey(const ValueKey('domain-chart')), findsOneWidget);
  });

  test('an unknown stored palette falls back to indigo', () async {
    final settings = AppSettings(
      persistence: MemorySettingsPersistence({'palette': 'unknown'}),
    );
    await settings.load();
    expect(settings.palette, 'indigo');
  });

  testWidgets('the default accent is the Indigo palette', (tester) async {
    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    final context = tester.element(find.text('Areas'));
    expect(context.colors.accent, OdePalette.indigo.darkAccent);
  });

  testWidgets('changes the colour palette from settings', (tester) async {
    await tester.binding.setSurfaceSize(const Size(1000, 1400));
    addTearDown(() => tester.binding.setSurfaceSize(null));
    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    await tester.tap(find.byIcon(Icons.settings_rounded).first);
    await tester.pumpAndSettle();
    expect(find.text('Color palette'), findsOneWidget);
    expect(find.text('Indigo'), findsOneWidget);
    expect(settings.palette, 'indigo');
    expect(settings.isDark, isTrue);

    final dropdown = find.byKey(const ValueKey('palette-indigo'));
    await tester.ensureVisible(dropdown);
    await tester.pumpAndSettle();
    await tester.tap(dropdown);
    await tester.pumpAndSettle();

    // All six choices are present in the dropdown menu. The button keeps its
    // own hidden copy of every item, so the open menu holds a second copy.
    for (final id in const [
      'indigo',
      'rose',
      'catppuccin',
      'emerald',
      'paper',
      'frost',
    ]) {
      expect(
        find.byKey(ValueKey('palette-option-$id')),
        findsWidgets,
        reason: id,
      );
    }

    await tester.tap(find.byKey(const ValueKey('palette-option-frost')).last);
    await tester.pumpAndSettle();
    expect(settings.palette, 'frost');
    expect(settings.isDark, isFalse);
    expect(find.text('Frost'), findsOneWidget);

    // A dark palette returns the app to dark surfaces.
    await tester.tap(find.byKey(const ValueKey('palette-frost')));
    await tester.pumpAndSettle();
    await tester.tap(find.byKey(const ValueKey('palette-option-emerald')).last);
    await tester.pumpAndSettle();
    expect(settings.palette, 'emerald');
    expect(settings.isDark, isTrue);
  });

  testWidgets('searches modules from the command palette', (tester) async {
    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    await tester.tap(find.byIcon(Icons.search_rounded).first);
    await tester.pumpAndSettle();
    expect(find.byType(Dialog), findsOneWidget);

    await tester.enterText(find.byType(TextField).last, 'Wronskian');
    await tester.pumpAndSettle();
    final result = find.descendant(
      of: find.byType(Dialog),
      matching: find.text('Wronskian'),
    );
    expect(result, findsNWidgets(2));
    await tester.tap(result.last);
    await tester.pumpAndSettle();
    expect(find.text('Wronskian & linear independence'), findsOneWidget);
  });

  testWidgets('builds a Taylor polynomial with its remainder', (tester) async {
    await tester.binding.setSurfaceSize(const Size(1200, 2000));
    addTearDown(() => tester.binding.setSurfaceSize(null));
    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    await tester.tap(find.byIcon(Icons.menu_rounded).first);
    await tester.pumpAndSettle();
    await _drawerTap(tester, 'Differential & integral');
    await _drawerTap(tester, 'Taylor & Maclaurin');

    final button = find.text('Build the polynomial');
    await tester.ensureVisible(button);
    await tester.pumpAndSettle();
    await tester.tap(button);
    await _awaitEngine(tester, find.text('Solution path'));
    await tester.pumpAndSettle();

    expect(find.text('Lagrange remainder'), findsWidgets);
    expect(find.text('Coefficients'), findsWidgets);
  });

  testWidgets('computes the area between two curves', (tester) async {
    await tester.binding.setSurfaceSize(const Size(1200, 2000));
    addTearDown(() => tester.binding.setSurfaceSize(null));
    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    await tester.tap(find.byIcon(Icons.menu_rounded).first);
    await tester.pumpAndSettle();
    await _drawerTap(tester, 'Differential & integral');
    await _drawerTap(tester, 'Integral applications');

    final button = find.text('Set up and evaluate');
    await tester.ensureVisible(button);
    await tester.pumpAndSettle();
    await tester.tap(button);
    await _awaitEngine(tester, find.text('Solution path'));
    await tester.pumpAndSettle();

    expect(find.text('Area between curves'), findsWidgets);
    expect(find.text('Integrand'), findsWidgets);
  });

  testWidgets('reads the gradient and Laplacian at a point', (tester) async {
    await tester.binding.setSurfaceSize(const Size(1200, 2200));
    addTearDown(() => tester.binding.setSurfaceSize(null));
    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    await tester.tap(find.byIcon(Icons.menu_rounded).first);
    await tester.pumpAndSettle();
    await _drawerTap(tester, 'Differential & integral');
    await _drawerTap(tester, 'Partial derivatives');

    final button = find.text('Differentiate and evaluate');
    await tester.ensureVisible(button);
    await tester.pumpAndSettle();
    await tester.tap(button);
    await _awaitEngine(tester, find.text('Solution path'));
    await tester.pumpAndSettle();

    expect(find.text('Gradient'), findsWidgets);
    expect(find.text('Laplacian'), findsWidgets);
    expect(find.text('Directional derivative'), findsWidgets);
  });

  testWidgets('decides series convergence and shows the sum', (tester) async {
    await tester.binding.setSurfaceSize(const Size(1200, 2000));
    addTearDown(() => tester.binding.setSurfaceSize(null));
    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    await tester.tap(find.byIcon(Icons.menu_rounded).first);
    await tester.pumpAndSettle();
    await _drawerTap(tester, 'Differential & integral');
    await _drawerTap(tester, 'Series & convergence');

    final button = find.text('Test for convergence');
    await tester.ensureVisible(button);
    await tester.pumpAndSettle();
    await tester.tap(button);
    await _awaitEngine(tester, find.text('Solution path'));
    await tester.pumpAndSettle();

    expect(find.text('Converges'), findsWidgets);
    expect(find.text('Exact sum'), findsWidgets);
    expect(find.text('p-series'), findsWidgets);
  });

  testWidgets('handles a factorial term with the ratio test', (tester) async {
    await tester.binding.setSurfaceSize(const Size(1200, 2000));
    addTearDown(() => tester.binding.setSurfaceSize(null));
    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    await tester.tap(find.byIcon(Icons.menu_rounded).first);
    await tester.pumpAndSettle();
    await _drawerTap(tester, 'Differential & integral');
    await _drawerTap(tester, 'Series & convergence');

    await tester.enterText(find.byType(TextField).first, '1/n!');
    final button = find.text('Test for convergence');
    await tester.ensureVisible(button);
    await tester.pumpAndSettle();
    await tester.tap(button);
    await _awaitEngine(tester, find.text('Solution path'));
    await tester.pumpAndSettle();

    expect(find.text('Converges'), findsWidgets);
    expect(find.text('Ratio test'), findsWidgets);
    expect(find.textContaining('n!'), findsWidgets);
  });

  testWidgets('solves a linear algebra system through the workbench', (
    tester,
  ) async {
    await tester.binding.setSurfaceSize(const Size(1200, 2200));
    addTearDown(() => tester.binding.setSurfaceSize(null));
    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    await tester.tap(find.byIcon(Icons.menu_rounded).first);
    await tester.pumpAndSettle();
    await _drawerTap(tester, 'Section overview');

    // The section opens on its map, not on a single workbench.
    expect(find.text('Matrices and elimination'), findsOneWidget);
    expect(find.text('Rank & fundamental subspaces'), findsOneWidget);

    await tester.tap(find.text('Rank & fundamental subspaces'));
    await tester.pumpAndSettle();

    final button = find.text('Show the answer and steps');
    await tester.ensureVisible(button);
    await tester.pumpAndSettle();
    await tester.tap(button);
    await _awaitEngine(tester, find.text('Solution path'));
    await tester.pumpAndSettle();

    expect(find.text('Solution path'), findsOneWidget);
    expect(find.text('Simplest answer'), findsOneWidget);
    expect(find.byType(Math), findsWidgets);
    expect(find.textContaining('= C'), findsNothing);
  });

  testWidgets('solves a vector-space workbench', (tester) async {
    await tester.binding.setSurfaceSize(const Size(1200, 2200));
    addTearDown(() => tester.binding.setSurfaceSize(null));
    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    await tester.tap(find.byIcon(Icons.menu_rounded).first);
    await tester.pumpAndSettle();
    await _drawerTap(tester, 'Linear algebra');
    await _drawerTap(tester, 'Coordinates in a basis');

    final button = find.text('Show the answer and steps');
    await tester.ensureVisible(button);
    await tester.pumpAndSettle();
    await tester.tap(button);
    await _awaitEngine(tester, find.text('Solution path'));
    await tester.pumpAndSettle();

    expect(find.text('Solution path'), findsOneWidget);
    expect(find.text('Simplest answer'), findsOneWidget);
    expect(find.byType(Math), findsWidgets);
  });

  testWidgets('solves an application workbench', (tester) async {
    await tester.binding.setSurfaceSize(const Size(1200, 2200));
    addTearDown(() => tester.binding.setSurfaceSize(null));
    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    await tester.tap(find.byIcon(Icons.menu_rounded).first);
    await tester.pumpAndSettle();
    await _drawerTap(tester, 'Linear algebra');
    await _drawerTap(tester, 'QR decomposition');

    final button = find.text('Show the answer and steps');
    await tester.ensureVisible(button);
    await tester.pumpAndSettle();
    await tester.tap(button);
    await _awaitEngine(tester, find.text('Solution path'));
    await tester.pumpAndSettle();

    expect(find.text('Solution path'), findsOneWidget);
    expect(find.text('Simplest answer'), findsOneWidget);
    expect(find.byType(Math), findsWidgets);
  });

  testWidgets('solves a linear system by Gauss and by Cramer', (tester) async {
    await tester.binding.setSurfaceSize(const Size(1200, 2400));
    addTearDown(() => tester.binding.setSurfaceSize(null));
    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    await tester.tap(find.byIcon(Icons.menu_rounded).first);
    await tester.pumpAndSettle();
    await _drawerTap(tester, 'Linear algebra');
    await _drawerTap(tester, 'Matrices and elimination');
    await _drawerTap(tester, 'Linear systems (Gauss / Cramer)');

    // The method selector must offer both methods and start on Gauss.
    expect(find.text('Gauss'), findsOneWidget);
    expect(find.text('Cramer'), findsOneWidget);

    final button = find.text('Show the answer and steps');
    await tester.ensureVisible(button);
    await tester.pumpAndSettle();
    await tester.tap(button);
    await _awaitEngine(tester, find.text('Solution path'));
    await tester.pumpAndSettle();
    expect(find.text('Back substitution'), findsOneWidget);

    // Choosing Cramer must actually change the path, not just the label.
    await tester.ensureVisible(find.text('Cramer'));
    await tester.pumpAndSettle();
    await tester.tap(find.text('Cramer'));
    await tester.pumpAndSettle();
    final runAgain = find.text('Show the answer and steps');
    await tester.ensureVisible(runAgain);
    await tester.pumpAndSettle();
    await tester.tap(runAgain);
    await _awaitEngine(tester, find.text("Apply Cramer's rule"));
    await tester.pumpAndSettle();
    expect(find.text("Apply Cramer's rule"), findsOneWidget);
  });

  testWidgets('solves a growth and decay application', (tester) async {
    await tester.binding.setSurfaceSize(const Size(1200, 2200));
    addTearDown(() => tester.binding.setSurfaceSize(null));
    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    await tester.tap(find.byIcon(Icons.menu_rounded).first);
    await tester.pumpAndSettle();
    await _drawerTap(tester, 'Differential equations');
    await _drawerTap(tester, 'Applications');
    await _drawerTap(tester, 'Growth & decay');

    final button = find.text('Show the answer and steps');
    await tester.ensureVisible(button);
    await tester.pumpAndSettle();
    await tester.tap(button);
    await _awaitEngine(tester, find.text('Solution path'));
    await tester.pumpAndSettle();

    expect(find.text('Solution path'), findsOneWidget);
    expect(find.text('Simplest answer'), findsOneWidget);
    expect(find.textContaining('exp'), findsWidgets);
    // The answer is a finished expression, not an implicit ODE family.
    expect(find.textContaining('= C'), findsNothing);
  });

  testWidgets('runs the Laplace chapter workbenches', (tester) async {
    await tester.binding.setSurfaceSize(const Size(1200, 2400));
    addTearDown(() => tester.binding.setSurfaceSize(null));

    for (final title in [
      'Transform of derivatives',
      'Solving IVPs with Laplace',
      'Step functions',
      'Discontinuous forcing',
      'Impulse functions',
    ]) {
      final settings = await _settings();
      // A fresh key gives each chapter its own app state, so the scroll offset
      // of the previous workbench cannot hide the header on the next one.
      await tester.pumpWidget(
        InfinitApp(key: ValueKey<String>(title), settings: settings),
      );
      await tester.pump(const Duration(milliseconds: 300));

      await tester.tap(find.byIcon(Icons.menu_rounded).first);
      await tester.pumpAndSettle();
      await _drawerTap(tester, 'Differential equations');
      await _drawerTap(tester, 'Transforms');
      await _drawerTap(tester, title);

      final button = find.text('Show the answer and steps');
      await tester.ensureVisible(button);
      await tester.pumpAndSettle();
      await tester.tap(button);
      await _awaitEngine(tester, find.text('Solution path'));
      await tester.pumpAndSettle();

      expect(find.text('Solution path'), findsOneWidget, reason: title);
      expect(find.text('Simplest answer'), findsOneWidget, reason: title);
    }
  });

  testWidgets('settings no longer advertises the computation engine', (
    tester,
  ) async {
    await tester.binding.setSurfaceSize(const Size(1200, 2200));
    addTearDown(() => tester.binding.setSurfaceSize(null));
    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    await tester.tap(find.byIcon(Icons.settings_rounded).first);
    await tester.pumpAndSettle();

    expect(find.textContaining('Native engine'), findsNothing);
    expect(find.textContaining('Engine ready'), findsNothing);
  });

  testWidgets('routes the damped oscillator and Heun workbenches', (
    tester,
  ) async {
    await tester.binding.setSurfaceSize(const Size(1200, 2400));
    addTearDown(() => tester.binding.setSurfaceSize(null));
    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    await tester.tap(find.byIcon(Icons.menu_rounded).first);
    await tester.pumpAndSettle();
    await tester.tap(find.text('Differential equations').last);
    await tester.pumpAndSettle();
    await _drawerTap(tester, 'Applications');
    await _drawerTap(tester, 'Damped & forced oscillations');
    expect(find.text('Damped & forced oscillations'), findsWidgets);
    expect(find.text('Show the answer and steps'), findsOneWidget);

    await tester.tap(find.byIcon(Icons.menu_rounded).first);
    await tester.pumpAndSettle();
    await _drawerTap(tester, 'Numerical methods');
    await _drawerTap(tester, 'Improved Euler (Heun)');
    expect(find.text('Improved Euler (Heun)'), findsWidgets);
    expect(find.text('Show the answer and steps'), findsOneWidget);
  });

  testWidgets('runs the Adams–Bashforth workbench', (tester) async {
    await tester.binding.setSurfaceSize(const Size(1200, 2400));
    addTearDown(() => tester.binding.setSurfaceSize(null));
    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    await tester.tap(find.byIcon(Icons.menu_rounded).first);
    await tester.pumpAndSettle();
    await tester.tap(find.text('Differential equations').last);
    await tester.pumpAndSettle();
    await _drawerTap(tester, 'Numerical methods');
    await _drawerTap(tester, 'Adams–Bashforth multistep');
    expect(find.text('Adams–Bashforth multistep'), findsWidgets);

    final button = find.text('Show the answer and steps');
    await tester.ensureVisible(button);
    await tester.pumpAndSettle();
    await tester.tap(button);
    await _awaitEngine(tester, find.text('Write the multistep rule'));
    await tester.pumpAndSettle();
    expect(find.text('Simplest answer'), findsOneWidget);
    expect(find.text('Agreement with RK4'), findsOneWidget);
    expect(find.textContaining('= C'), findsNothing);
  });

  testWidgets('runs the error and convergence workbench', (tester) async {
    await tester.binding.setSurfaceSize(const Size(1200, 2400));
    addTearDown(() => tester.binding.setSurfaceSize(null));
    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    await tester.tap(find.byIcon(Icons.menu_rounded).first);
    await tester.pumpAndSettle();
    await tester.tap(find.text('Differential equations').last);
    await tester.pumpAndSettle();
    await _drawerTap(tester, 'Numerical methods');
    await _drawerTap(tester, 'Error & convergence');
    expect(find.text('Error & convergence'), findsWidgets);

    final button = find.text('Show the answer and steps');
    await tester.ensureVisible(button);
    await tester.pumpAndSettle();
    await tester.tap(button);
    await _awaitEngine(tester, find.text('Measure the convergence order'));
    await tester.pumpAndSettle();
    expect(find.text('Observed convergence order'), findsOneWidget);
    expect(find.text('Error shrinks when the step is halved'), findsOneWidget);
  });

  testWidgets('the drawer puts Notebook before the module search', (
    tester,
  ) async {
    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    await tester.tap(find.byIcon(Icons.menu_rounded).first);
    await tester.pumpAndSettle();

    final drawer = find.byType(Drawer);
    final search = tester.getTopLeft(
      find.descendant(of: drawer, matching: find.text('Search modules')),
    );
    final notebook = tester.getTopLeft(
      find.descendant(of: drawer, matching: find.text('Notebook')),
    );
    expect(notebook.dy, lessThan(search.dy));
  });

  testWidgets('a module bookmark is listed under favorites', (tester) async {
    await tester.binding.setSurfaceSize(const Size(1200, 1800));
    addTearDown(() => tester.binding.setSurfaceSize(null));
    final settings = await _settings();
    await settings.toggleModuleFavorite(kGeomTriangleSolverPage);
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    await tester.tap(find.byIcon(Icons.menu_rounded).first);
    await tester.pumpAndSettle();
    await tester.tap(
      find.descendant(
        of: find.byType(Drawer),
        matching: find.text('Favorites'),
      ),
    );
    await tester.pumpAndSettle();

    expect(find.text('Favorite modules'), findsOneWidget);
    expect(find.text('Triangle solver'), findsOneWidget);
    expect(find.text('Saved problems'), findsNothing);

    await tester.tap(find.byIcon(Icons.bookmark_remove_outlined));
    await tester.pumpAndSettle();
    expect(settings.moduleFavorites, isEmpty);
  });

  testWidgets('ctrl+k opens the command palette on a desktop window', (
    tester,
  ) async {
    await tester.binding.setSurfaceSize(const Size(1400, 1000));
    addTearDown(() => tester.binding.setSurfaceSize(null));
    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    await tester.sendKeyDownEvent(LogicalKeyboardKey.controlLeft);
    await tester.sendKeyEvent(LogicalKeyboardKey.keyK);
    await tester.sendKeyUpEvent(LogicalKeyboardKey.controlLeft);
    await tester.pumpAndSettle();

    expect(find.byType(Dialog), findsOneWidget);
    expect(
      find.descendant(
        of: find.byType(Dialog),
        matching: find.text('Search modules…'),
      ),
      findsWidgets,
    );
  });

  testWidgets('F1 shortcut sheet lists the wired sidebar and notebook keys', (
    tester,
  ) async {
    await tester.binding.setSurfaceSize(const Size(1400, 1000));
    addTearDown(() => tester.binding.setSurfaceSize(null));
    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    await tester.sendKeyEvent(LogicalKeyboardKey.f1);
    await tester.pumpAndSettle();

    final sheet = find.byType(Dialog);
    expect(sheet, findsOneWidget);
    for (final label in const [
      'Show or hide the sidebar',
      'Run the current cell',
      'Run the cell and move to the next one',
    ]) {
      expect(
        find.descendant(of: sheet, matching: find.text(label)),
        findsOneWidget,
        reason: label,
      );
    }
  });
}
