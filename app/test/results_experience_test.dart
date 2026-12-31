import 'package:flutter/material.dart';
import 'package:flutter/services.dart';
import 'package:flutter_math_fork/flutter_math.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/main.dart';
import 'package:infinit/app/shell/app_state.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/shared/i18n/l10n.dart';
import 'package:infinit/src/shared/models/models.dart';
import 'package:infinit/src/features/settings/settings_store.dart';
import 'package:infinit/src/shared/ui/theme.dart';
import 'package:infinit/src/shared/widgets/widgets.dart';

/// Opens a module through the command palette, the one search that reaches
/// every leaf now that the drawer carries destinations only.
Future<void> _openFromPalette(WidgetTester tester, String label) async {
  await tester.tap(find.byIcon(Icons.search_rounded).first);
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
  expect(tile, isNotNull, reason: 'no palette result for "$label"');
  await tester.tap(tile!.first);
  await tester.pumpAndSettle();
}

Future<void> _openSideDestination(WidgetTester tester, String label) async {
  final side = find.byKey(const ValueKey('nav-side'));
  expect(side, findsOneWidget);
  await tester.tap(find.descendant(of: side, matching: find.text(label)).first);
  await tester.pumpAndSettle();
}

Future<AppSettings> _settings() async {
  final settings = AppSettings(persistence: MemorySettingsPersistence());
  await settings.load();
  return settings;
}

Future<void> _awaitEngine(WidgetTester tester, Finder done) async {
  for (var attempt = 0; attempt < 60; attempt++) {
    await tester.runAsync(
      () => Future<void>.delayed(const Duration(milliseconds: 100)),
    );
    await tester.pump();
    if (done.evaluate().isNotEmpty) return;
  }
  fail('The native engine did not finish within six seconds.');
}

/// Opens the ODE workbench and solves a constant-coefficient equation, which
/// the engine answers with the undetermined-coefficients branch.
Future<AppSettings> _solveUndetermined(WidgetTester tester) async {
  tester.view.physicalSize = const Size(1200, 3000);
  tester.view.devicePixelRatio = 1;
  addTearDown(tester.view.resetPhysicalSize);
  addTearDown(tester.view.resetDevicePixelRatio);

  final settings = await _settings();
  await tester.pumpWidget(InfinitApp(settings: settings));
  await tester.pump(const Duration(milliseconds: 300));

  await _openFromPalette(tester, 'Solve an equation');

  await tester.enterText(
    find.byType(TextField).first,
    "y'' - 3y' + 2y = exp(x)",
  );
  await tester.tap(find.text('Solve equation'));
  await _awaitEngine(tester, find.text('Undetermined coefficients'));
  await tester.pumpAndSettle();
  return settings;
}

Future<void> _openResultMenu(WidgetTester tester) async {
  final menu = find.byKey(const ValueKey('result-more-actions'));
  await tester.ensureVisible(menu);
  await tester.pumpAndSettle();
  await tester.tap(menu);
  await tester.pumpAndSettle();
}

class _Clip {
  String? text;
}

_Clip _mockClipboard(WidgetTester tester) {
  final clip = _Clip();
  tester.binding.defaultBinaryMessenger.setMockMethodCallHandler(
    SystemChannels.platform,
    (call) async {
      if (call.method == 'Clipboard.setData') {
        clip.text = (call.arguments as Map)['text'] as String?;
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
  return clip;
}

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();
  setUpAll(() async => I18n.instance = await I18n.load());

  testWidgets('the empty result panel explains itself before the first solve', (
    tester,
  ) async {
    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    await _openFromPalette(tester, 'Solve an equation');

    expect(find.text('The answer appears here'), findsOneWidget);
    expect(find.text('Type an equation and press Solve.'), findsOneWidget);
  });

  testWidgets('the result names the method and says why it was chosen', (
    tester,
  ) async {
    await _solveUndetermined(tester);

    expect(find.text('Undetermined coefficients'), findsOneWidget);
    expect(
      find.textContaining(
        'The coefficients are constant and the forcing is a polynomial',
      ),
      findsOneWidget,
    );
    // The type pill stays only when it adds information.
    expect(find.text('Constant coefficients'), findsOneWidget);
  });

  testWidgets('steps open one at a time and all together', (tester) async {
    await _solveUndetermined(tester);

    // The verification node is a StepCard too, but it is never collapsible;
    // the numbered solution steps are the ones with a `step-N` key.
    Iterable<StepCard> cards() => tester
        .widgetList<StepCard>(find.byType(StepCard))
        .where(
          (card) =>
              card.key is ValueKey<String> &&
              (card.key! as ValueKey<String>).value.startsWith('step-'),
        );
    expect(cards().length, greaterThan(2));
    expect(cards().where((card) => card.expanded).length, 1);

    // Collapsed cards keep their titles visible; only the body is hidden.
    expect(find.text('Collapse all'), findsNothing);
    await tester.ensureVisible(find.text('Expand all'));
    await tester.tap(find.text('Expand all'));
    await tester.pumpAndSettle();
    expect(cards().every((card) => card.expanded), isTrue);
    expect(find.text('Collapse all'), findsOneWidget);

    await tester.tap(find.text('Collapse all'));
    await tester.pumpAndSettle();
    expect(cards().any((card) => card.expanded), isFalse);
  });

  testWidgets('the answer can be copied as text and as LaTeX', (tester) async {
    final clip = _mockClipboard(tester);
    await _solveUndetermined(tester);

    await _openResultMenu(tester);
    await tester.tap(find.text('Copy answer'));
    await tester.pumpAndSettle();
    expect(clip.text, isNotNull);
    expect(clip.text, isNotEmpty);
    expect(clip.text!.contains(r'\'), isFalse, reason: 'plain text, not LaTeX');

    await _openResultMenu(tester);
    await tester.tap(find.text('Copy LaTeX'));
    await tester.pumpAndSettle();
    expect(clip.text, contains(r'\'));
  });

  testWidgets('save puts the problem in the local favorites', (tester) async {
    final settings = await _solveUndetermined(tester);
    expect(settings.favorites, isEmpty);

    final bookmark = find.byKey(const ValueKey('result-bookmark'));
    await tester.ensureVisible(bookmark);
    await tester.tap(bookmark);
    await tester.pumpAndSettle();

    expect(settings.favorites, hasLength(1));
    expect(settings.favorites.single.input, "y'' - 3y' + 2y = exp(x)");
    expect(find.byTooltip('Saved'), findsOneWidget);

    await tester.tap(bookmark);
    await tester.pumpAndSettle();
    expect(settings.favorites, isEmpty);
    expect(find.byTooltip('Save'), findsOneWidget);
  });

  testWidgets('edit input returns focus to the expression field', (
    tester,
  ) async {
    await _solveUndetermined(tester);

    await _openResultMenu(tester);
    await tester.tap(find.text('Edit input'));
    await tester.pumpAndSettle();

    final field = tester.widget<TextField>(find.byType(TextField).first);
    expect(field.focusNode?.hasFocus, isTrue);
  });

  testWidgets('a failed solve says what went wrong and what to change', (
    tester,
  ) async {
    var edited = false;
    final result = SolveResult.fromJson({
      'ok': false,
      'mode': 'integral',
      'error_code': 'integration_failed',
      'error': 'integration failed',
    });

    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false, palette: OdePalette.indigo),
        home: Scaffold(
          body: SingleChildScrollView(
            child: ResultView(
              result: result,
              l10n: const L10n(Locale('en')),
              onEditInput: () => edited = true,
            ),
          ),
        ),
      ),
    );

    expect(find.text('Not solved'), findsOneWidget);
    expect(find.byType(ErrorBanner), findsOneWidget);
    expect(
      find.textContaining('Try simplifying the expression'),
      findsOneWidget,
    );
    await tester.tap(find.text('Edit input'));
    expect(edited, isTrue);
  });

  testWidgets('higher-order derivative plain formula keeps the denominator power', (
    tester,
  ) async {
    final result = SolveResult.fromJson({
      'ok': true,
      'mode': 'derivative',
      'order': 2,
      'variable': 'x',
      'normalized': {'plain': 'x^3', 'pretty': 'x^3', 'latex': 'x^3'},
      'solution': {'plain': '6*x', 'pretty': '6 x', 'latex': '6x'},
    });
    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false, palette: OdePalette.indigo),
        home: Scaffold(
          body: SingleChildScrollView(
            child: ResultView(result: result, l10n: const L10n(Locale('en'))),
          ),
        ),
      ),
    );

    final blocks = tester.widgetList<MathBlock>(find.byType(MathBlock));
    final formula = blocks.firstWhere((block) => block.accent);
    expect(formula.math.plain, 'd^2/dx^2 [x^3] = 6*x');
    expect(formula.math.pretty, 'd^2/dx^2 [x^3] = 6 x');
  });

  testWidgets('kernel diagnostic codes resolve through the catalogue', (
    tester,
  ) async {
    final result = SolveResult.fromJson({
      'ok': false,
      'mode': 'solve',
      'error_code': 'calc.unsupported_form',
      'error': 'unsupported form',
    });

    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false, palette: OdePalette.indigo),
        home: Scaffold(
          body: SingleChildScrollView(
            child: ResultView(result: result, l10n: const L10n(Locale('en'))),
          ),
        ),
      ),
    );

    expect(
      find.text('This form is not in the supported tables yet.'),
      findsOneWidget,
    );
    expect(find.textContaining('calc.unsupported_form'), findsNothing);
    expect(
      find.textContaining('This family has no exact solver yet'),
      findsOneWidget,
    );
  });

  testWidgets('a numeric-only calculator answer reads as an approximation', (
    tester,
  ) async {
    final clip = _mockClipboard(tester);
    // The shape the kernel bridge builds for `norm_cdf(1)`: no closed form, a
    // value, and a LaTeX form that marks it as approximate.
    final result = SolveResult.fromJson({
      'ok': true,
      'mode': 'solve',
      'type_id': 'norm_cdf',
      'closed_form': false,
      'has_numeric': true,
      'numeric_value': 0.8413447461,
      'solution': {
        'plain': '0.8413447461',
        'pretty': '0.8413447461',
        'latex': r'\approx 0.8413447461',
      },
    });

    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false, palette: OdePalette.indigo),
        home: Scaffold(
          body: SingleChildScrollView(
            child: ResultView(
              result: result,
              l10n: const L10n(Locale('en')),
              onEditInput: () {},
            ),
          ),
        ),
      ),
    );

    final block = tester
        .widgetList<MathBlock>(find.byType(MathBlock))
        .firstWhere((b) => b.math.latex.startsWith(r'\approx'));
    expect(block.math.plain, '0.8413447461');
    expect(block.math.latex, contains(r'\approx'));

    await tester.tap(
      find.descendant(
        of: find.byWidget(block),
        matching: find.byIcon(Icons.copy_rounded),
      ),
    );
    await tester.pumpAndSettle();
    expect(
      clip.text,
      '0.8413447461',
      reason: 'copy keeps the number usable in another tool',
    );
  });

  testWidgets('the notebook answer offers a canonical next step', (
    tester,
  ) async {
    tester.view.physicalSize = const Size(1200, 3000);
    tester.view.devicePixelRatio = 1;
    addTearDown(tester.view.resetPhysicalSize);
    addTearDown(tester.view.resetDevicePixelRatio);

    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    await _openSideDestination(tester, 'Notebook');
    await tester.enterText(find.byType(TextField).first, '(x + 1)^2');
    await tester.tap(find.byTooltip('Evaluate this cell'));
    await _awaitEngine(tester, find.text('Expand'));

    expect(find.text('Factor'), findsOneWidget);
    expect(find.text('Derivative'), findsOneWidget);
    expect(find.text('Solve = 0'), findsOneWidget);

    await tester.tap(find.text('Expand'));
    await _awaitEngine(tester, find.text('Out [2]'));
    expect(
      tester.widget<TextField>(find.byType(TextField).last).controller?.text,
      'expand((x + 1)^2)',
    );
  });

  testWidgets('a root call followed by an ODE stays on the ODE path', (
    tester,
  ) async {
    tester.view.physicalSize = const Size(1200, 3000);
    tester.view.devicePixelRatio = 1;
    addTearDown(tester.view.resetPhysicalSize);
    addTearDown(tester.view.resetDevicePixelRatio);

    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    await _openSideDestination(tester, 'Notebook');
    await tester.enterText(find.byType(TextField).first, "sqrt(x) + y' = 0");
    await tester.tap(find.byTooltip('Evaluate this cell'));
    await _awaitEngine(tester, find.text('First-order linear'));
    expect(find.text('Not solved'), findsNothing);
  });

  testWidgets('a limit typed on the page reaches the exact kernel', (
    tester,
  ) async {
    tester.view.physicalSize = const Size(1200, 3000);
    tester.view.devicePixelRatio = 1;
    addTearDown(tester.view.resetPhysicalSize);
    addTearDown(tester.view.resetDevicePixelRatio);

    final settings = await _settings();
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 300));

    await _openSideDestination(tester, 'Notebook');
    await tester.enterText(find.byType(TextField).first, 'lim(sin(x)/x, x->0)');
    await tester.tap(find.byTooltip('Evaluate this cell'));
    await _awaitEngine(tester, find.text('Out [1]'));
    expect(find.text('Not solved'), findsNothing);
    expect(find.byType(Math), findsWidgets);
  });
}
