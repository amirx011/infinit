import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/app/shell/app_state.dart';
import 'package:infinit/main.dart';
import 'package:infinit/src/features/notebook/model/kernel_result.dart';
import 'package:infinit/src/features/notebook/pages/notebook_page.dart';
import 'package:infinit/src/features/notebook/widgets/notebook_result_view.dart';
import 'package:infinit/src/features/saved/pages/saved_page.dart';
import 'package:infinit/src/features/settings/settings_store.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/shared/i18n/l10n.dart';
import 'package:infinit/src/shared/models/library.dart';
import 'package:infinit/src/shared/ui/theme.dart';
import 'package:infinit/src/shared/widgets/widgets.dart';

Future<AppSettings> _settings() async {
  final settings = AppSettings(persistence: MemorySettingsPersistence());
  await settings.load();
  return settings;
}

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();
  setUpAll(() async {
    I18n.instance = await I18n.load();
  });

  testWidgets('desktop library lays saved problems in two columns', (
    tester,
  ) async {
    tester.view.physicalSize = const Size(1200, 1600);
    tester.view.devicePixelRatio = 1;
    addTearDown(tester.view.resetPhysicalSize);
    addTearDown(tester.view.resetDevicePixelRatio);

    final settings = await _settings();
    await settings.toggleFavorite(
      const LibraryEntry(page: 12, input: 'x^2', answer: '2x', at: 2),
    );
    await settings.toggleFavorite(
      const LibraryEntry(page: 12, input: 'y^2', answer: '2y', at: 1),
    );
    await tester.pumpWidget(InfinitApp(settings: settings));
    await tester.pump(const Duration(milliseconds: 350));

    await tester.tap(
      find.descendant(
        of: find.byKey(const ValueKey('nav-side')),
        matching: find.text('Library'),
      ),
    );
    await tester.pumpAndSettle();

    final saved = find.byType(SavedPage);
    expect(saved, findsOneWidget);
    final first = find.descendant(of: saved, matching: find.text('x^2'));
    final second = find.descendant(of: saved, matching: find.text('y^2'));
    expect(first, findsOneWidget);
    expect(second, findsOneWidget);
    final a = tester.getTopLeft(first);
    final b = tester.getTopLeft(second);
    expect(a.dy, closeTo(b.dy, 0.5));
    expect((a.dx - b.dx).abs(), greaterThan(150));
    expect(tester.takeException(), isNull);
  });

  testWidgets('notebook toolbar groups add actions and keeps variables pill', (
    tester,
  ) async {
    await tester.binding.setSurfaceSize(const Size(1000, 1600));
    addTearDown(() => tester.binding.setSurfaceSize(null));

    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false),
        home: Scaffold(
          body: NotebookPage(engine: null, l10n: const L10n(Locale('en'))),
        ),
      ),
    );
    await tester.pumpAndSettle();

    expect(find.byKey(const ValueKey('notebook-add-math')), findsOneWidget);
    expect(find.byKey(const ValueKey('notebook-add-note')), findsOneWidget);
    expect(find.byKey(const ValueKey('notebook-variables')), findsOneWidget);
    expect(find.text('Math'), findsOneWidget);
    expect(find.text('Note'), findsOneWidget);

    await tester.tap(find.byKey(const ValueKey('notebook-add-note')));
    await tester.pumpAndSettle();
    expect(find.byType(TextField), findsNWidgets(2));

    await tester.tap(find.byKey(const ValueKey('notebook-add-math')));
    await tester.pumpAndSettle();
    expect(find.byType(TextField), findsNWidgets(3));
    expect(tester.takeException(), isNull);
  });

  testWidgets('notebook result offers copy and explain quick actions', (
    tester,
  ) async {
    tester.view.physicalSize = const Size(900, 1400);
    tester.view.devicePixelRatio = 1;
    addTearDown(tester.view.resetPhysicalSize);
    addTearDown(tester.view.resetDevicePixelRatio);

    AssistantExplainRequest? requested;
    const result = KernelResult(
      ok: true,
      engine: 'calc_kernel/2',
      action: 'simplify',
      kind: 'simplify',
      variable: 'x',
      closedForm: true,
      numericOnly: false,
      resultExpr: '2*x',
      resultLatex: '2x',
      resultIr: null,
      finiteSolutions: [],
      finiteSolutionsLatex: [],
      solutionSet: '',
      diagnosticCode: '',
      error: '',
      nextActions: [],
      steps: [],
    );
    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false),
        home: Scaffold(
          body: AssistantActionsScope(
            onExplain: (request) => requested = request,
            child: const SingleChildScrollView(
              child: NotebookResultView(
                result: result,
                l10n: L10n(Locale('en')),
                variable: 'x',
                source: '2*x',
                onAction: _noop,
              ),
            ),
          ),
        ),
      ),
    );
    await tester.pumpAndSettle();

    expect(find.byKey(const ValueKey('notebook-result-copy')), findsOneWidget);
    expect(
      find.byKey(const ValueKey('notebook-result-explain')),
      findsOneWidget,
    );
    await tester.tap(find.byKey(const ValueKey('notebook-result-explain')));
    await tester.pump();
    expect(requested, isNotNull);
    expect(requested!.problem, '2*x');
    expect(requested!.result, '2*x');
    expect(tester.takeException(), isNull);
  });
}

void _noop(String _) {}
