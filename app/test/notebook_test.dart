import 'dart:async';
import 'dart:convert';

import 'package:flutter/material.dart';
import 'package:flutter/services.dart';
import 'package:flutter_math_fork/flutter_math.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/shared/i18n/l10n.dart';
import 'package:infinit/src/engine/native_engine.dart';
import 'package:infinit/src/features/notebook/model/kernel_result.dart';
import 'package:infinit/src/features/notebook/controller/notebook_workspace.dart';
import 'package:infinit/src/features/notebook/data/notebook_store.dart';
import 'package:infinit/src/features/notebook/model/notebook_document.dart';
import 'package:infinit/src/features/notebook/pages/notebook_page.dart';
import 'package:infinit/src/features/notebook/widgets/notebook_markdown.dart';
import 'package:infinit/src/features/notebook/widgets/notebook_result_view.dart';
import 'package:infinit/src/shared/charts/charts.dart';
import 'package:infinit/src/shared/editor/math_editor_view.dart';
import 'package:infinit/src/shared/models/models.dart';
import 'package:infinit/src/shared/ui/theme.dart';
import 'package:infinit/src/shared/widgets/widgets.dart';

/// A notebook file whose writes can be held open, so a widget test can close
/// the dialog while a delete is still being persisted.
class _GateStorage implements NotebookStorage {
  _GateStorage(this.data);

  String? data;
  final gate = Completer<void>();

  @override
  Future<String?> read() async => data;

  @override
  Future<void> write(String value) async {
    await gate.future;
    data = value;
  }
}

/// Native calls run on a background isolate, so a widget test has to let the
/// real event loop deliver the answer before it pumps a frame.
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

Widget _page({
  NativeEngine? engine,
  Locale locale = const Locale('en'),
  bool accessibleNavigation = false,
  double textScale = 1,
}) {
  return MaterialApp(
    theme: buildOdeTheme(dark: false),
    locale: locale,
    home: Builder(
      builder: (context) => MediaQuery(
        data: MediaQuery.of(context).copyWith(
          accessibleNavigation: accessibleNavigation,
          textScaler: TextScaler.linear(textScale),
        ),
        child: Directionality(
          textDirection: locale.languageCode == 'fa'
              ? TextDirection.rtl
              : TextDirection.ltr,
          child: Scaffold(
            body: NotebookPage(engine: engine, l10n: L10n(locale)),
          ),
        ),
      ),
    ),
  );
}

void main() {
  setUpAll(() async {
    I18n.instance = await I18n.load();
  });

  testWidgets('a new notebook is empty and adds a cell', (tester) async {
    await tester.binding.setSurfaceSize(const Size(1000, 1600));
    addTearDown(() => tester.binding.setSurfaceSize(null));

    await tester.pumpWidget(_page());
    await tester.pumpAndSettle();

    // No example is preloaded: the first cell has no text at all.
    final fields = tester
        .widgetList<TextField>(find.byType(TextField))
        .map((field) => field.controller?.text)
        .toList();
    expect(fields, hasLength(1));
    expect(fields.single, isEmpty);
    expect(find.textContaining('Type one math expression'), findsNothing);
    expect(find.text('Run all'), findsOneWidget);
    expect(find.text('In [ ]'), findsOneWidget);
    // Secondary actions live in the overflow menu and stay one tap away.
    await tester.tap(find.byKey(const ValueKey('notebook-overflow')));
    await tester.pumpAndSettle();
    expect(find.text('Add a markdown cell'), findsOneWidget);
    expect(find.text('Undo'), findsOneWidget);
    expect(find.text('Clear outputs'), findsOneWidget);
    expect(find.text('History'), findsOneWidget);
    await tester.tap(find.text('Clear outputs'));
    await tester.pumpAndSettle();

    await tester.tap(find.text('Add a cell').first);
    await tester.pump();
    expect(find.byType(TextField), findsNWidgets(2));
  });

  testWidgets('the notebook drops the top hint and offers Markdown export', (
    tester,
  ) async {
    await tester.binding.setSurfaceSize(const Size(1000, 1600));
    addTearDown(() => tester.binding.setSurfaceSize(null));

    await tester.pumpWidget(_page());
    await tester.pumpAndSettle();

    expect(find.textContaining('One math expression per cell'), findsNothing);
    expect(find.textContaining('Run a cell with its button'), findsNothing);

    await tester.tap(find.byTooltip('Notebook file'));
    await tester.pumpAndSettle();
    expect(find.text('Export Markdown'), findsOneWidget);
    expect(find.text('Export LaTeX'), findsOneWidget);
    expect(find.text('Export HTML report'), findsOneWidget);
    await tester.tapAt(const Offset(5, 5));
    await tester.pumpAndSettle();
  });

  testWidgets('the cell menu offers Markdown, JSON and text downloads', (
    tester,
  ) async {
    await tester.binding.setSurfaceSize(const Size(1000, 1600));
    addTearDown(() => tester.binding.setSurfaceSize(null));

    await tester.pumpWidget(_page());
    await tester.pumpAndSettle();
    await tester.tap(find.byIcon(Icons.more_vert_rounded).first);
    await tester.pumpAndSettle();
    expect(find.text('Download as Markdown (.md)'), findsOneWidget);
    expect(find.text('Download as JSON (.json)'), findsOneWidget);
    expect(find.text('Download as text (.txt)'), findsOneWidget);

    // Without a registered file-save plugin the failure is reported instead of
    // escaping as an unhandled async error.
    await tester.tap(find.text('Download as JSON (.json)'));
    await tester.runAsync(
      () => Future<void>.delayed(const Duration(milliseconds: 100)),
    );
    await tester.pumpAndSettle();
    expect(find.text('The cell could not be downloaded.'), findsOneWidget);
  });

  testWidgets('the delete snackbar leaves after five seconds with TalkBack', (
    tester,
  ) async {
    await tester.binding.setSurfaceSize(const Size(1000, 1600));
    addTearDown(() => tester.binding.setSurfaceSize(null));

    await tester.pumpWidget(_page(accessibleNavigation: true));
    await tester.pumpAndSettle();
    await tester.tap(find.text('Add a cell').first);
    await tester.pumpAndSettle();
    await tester.tap(find.byIcon(Icons.more_vert_rounded).last);
    await tester.pumpAndSettle();
    await tester.tap(find.text('Delete'));
    await tester.pumpAndSettle();

    expect(find.text('Cell removed.'), findsOneWidget);
    expect(
      find.descendant(of: find.byType(SnackBar), matching: find.text('Undo')),
      findsOneWidget,
    );

    await tester.pump(const Duration(seconds: 4));
    expect(find.text('Cell removed.'), findsOneWidget);

    await tester.pump(const Duration(seconds: 1));
    await tester.pumpAndSettle();
    expect(find.text('Cell removed.'), findsNothing);
    expect(find.byType(SnackBar), findsNothing);
  });

  testWidgets('the file menu can start a notebook from a template', (
    tester,
  ) async {
    await tester.binding.setSurfaceSize(const Size(1000, 1600));
    addTearDown(() => tester.binding.setSurfaceSize(null));

    await tester.pumpWidget(_page());
    await tester.pumpAndSettle();

    await tester.tap(find.byTooltip('Notebook file'));
    await tester.pumpAndSettle();
    await tester.tap(find.text('Start from a template'));
    await tester.pumpAndSettle();
    expect(find.text('Blank notebook'), findsOneWidget);
    expect(find.text('Calculus exploration'), findsOneWidget);

    await tester.tap(find.text('Calculus exploration'));
    await tester.pumpAndSettle();
    final texts = tester
        .widgetList<TextField>(find.byType(TextField))
        .map((field) => field.controller?.text)
        .toList();
    expect(texts, contains('integral(x^2, x, 0, 1)'));
  });

  Future<void> shiftEnter(WidgetTester tester) async {
    await tester.sendKeyDownEvent(LogicalKeyboardKey.shiftLeft);
    await tester.sendKeyEvent(LogicalKeyboardKey.enter);
    await tester.sendKeyUpEvent(LogicalKeyboardKey.shiftLeft);
    await tester.pumpAndSettle();
  }

  testWidgets('desktop Variables opens a side rail instead of a dialog', (
    tester,
  ) async {
    tester.view.physicalSize = const Size(1300, 1600);
    tester.view.devicePixelRatio = 1.0;
    addTearDown(tester.view.resetPhysicalSize);
    addTearDown(tester.view.resetDevicePixelRatio);

    await tester.pumpWidget(_page(engine: NativeEngine.instance));
    await tester.pumpAndSettle();
    await tester.enterText(find.byType(TextField).first, 'a := 2');
    await tester.tap(find.byTooltip('Evaluate this cell'));
    await _awaitEngine(tester, find.text('Out [1]'));
    expect(find.text('Variables'), findsOneWidget);

    await tester.tap(find.text('Variables'));
    await tester.pump();
    expect(find.byType(AlertDialog), findsNothing);
    expect(find.text('a = 2'), findsWidgets);

    await tester.tap(find.byTooltip('Close'));
    await tester.pump();
    expect(find.byTooltip('Close'), findsNothing);
  });

  testWidgets('Shift+Enter runs a cell and focuses the next one', (
    tester,
  ) async {
    await tester.binding.setSurfaceSize(const Size(1000, 1600));
    addTearDown(() => tester.binding.setSurfaceSize(null));

    await tester.pumpWidget(_page());
    await tester.pumpAndSettle();
    await tester.tap(find.text('Add a cell').first);
    await tester.pumpAndSettle();

    final fields = find.byType(TextField);
    expect(fields, findsNWidgets(2));
    await tester.tap(fields.first);
    await tester.enterText(fields.first, '2*3');
    await tester.pump();
    expect(tester.widget<TextField>(fields.first).focusNode?.hasFocus, isTrue);

    await shiftEnter(tester);

    expect(find.byType(TextField), findsNWidgets(2));
    expect(tester.widget<TextField>(fields.at(1)).focusNode?.hasFocus, isTrue);
  });

  testWidgets('Shift+Enter on the last cell adds and focuses a new cell', (
    tester,
  ) async {
    await tester.binding.setSurfaceSize(const Size(1000, 1600));
    addTearDown(() => tester.binding.setSurfaceSize(null));

    await tester.pumpWidget(_page());
    await tester.pumpAndSettle();
    final field = find.byType(TextField);
    expect(field, findsOneWidget);
    await tester.tap(field);
    await tester.enterText(field, '1+1');
    await tester.pump();

    await shiftEnter(tester);

    final fields = find.byType(TextField);
    expect(fields, findsNWidgets(2));
    expect(tester.widget<TextField>(fields.at(1)).focusNode?.hasFocus, isTrue);
  });

  testWidgets('Shift+Enter previews a markdown cell and adds the next one', (
    tester,
  ) async {
    await tester.binding.setSurfaceSize(const Size(1000, 1600));
    addTearDown(() => tester.binding.setSurfaceSize(null));

    await tester.pumpWidget(_page());
    await tester.pumpAndSettle();
    await tester.tap(find.byKey(const ValueKey('notebook-overflow')));
    await tester.pumpAndSettle();
    await tester.tap(find.text('Add a markdown cell'));
    await tester.pumpAndSettle();

    final fields = find.byType(TextField);
    expect(fields, findsNWidgets(2));
    await tester.tap(fields.last);
    await tester.enterText(fields.last, '# Notes');
    await tester.pump();

    await shiftEnter(tester);

    // The markdown cell collapses to its preview; a fresh code cell follows.
    expect(find.text('Notes'), findsOneWidget);
    expect(find.byType(TextField), findsNWidgets(2));
    expect(
      tester.widget<TextField>(find.byType(TextField).last).focusNode?.hasFocus,
      isTrue,
    );
  });

  testWidgets('Run stale cells refreshes only the affected cell', (
    tester,
  ) async {
    await tester.binding.setSurfaceSize(const Size(1000, 1600));
    addTearDown(() => tester.binding.setSurfaceSize(null));

    await tester.pumpWidget(_page(engine: NativeEngine.instance));
    await tester.pumpAndSettle();

    await tester.enterText(find.byType(TextField).first, 'a := 2');
    await tester.tap(find.byTooltip('Evaluate this cell'));
    await _awaitEngine(tester, find.text('Out [1]'));

    await tester.tap(find.text('Add a cell').first);
    await tester.pump();
    await tester.enterText(find.byType(TextField).at(1), 'a + 1');
    await tester.tap(find.byTooltip('Evaluate this cell').last);
    await _awaitEngine(tester, find.text('Out [2]'));
    expect(find.text('Run stale cells'), findsNothing);

    await tester.enterText(find.byType(TextField).first, 'a := 3');
    await tester.tap(find.byTooltip('Evaluate this cell').first);
    await _awaitEngine(tester, find.text('Out [3]'));
    expect(find.text('Stale'), findsOneWidget);
    expect(find.text('Run stale cells'), findsOneWidget);

    await tester.ensureVisible(find.text('Run stale cells'));
    await tester.tap(find.text('Run stale cells'));
    await _awaitEngine(tester, find.text('Out [4]'));
    expect(find.text('Stale'), findsNothing);
    expect(find.text('Run stale cells'), findsNothing);
  });

  testWidgets('the cell menu moves a cell down and up', (tester) async {
    await tester.binding.setSurfaceSize(const Size(1000, 1600));
    addTearDown(() => tester.binding.setSurfaceSize(null));

    await tester.pumpWidget(_page());
    await tester.pumpAndSettle();
    await tester.tap(find.text('Add a cell').first);
    await tester.pumpAndSettle();

    final fields = find.byType(TextField);
    await tester.enterText(fields.at(0), 'a');
    await tester.enterText(fields.at(1), 'b');
    await tester.pump();

    List<String?> texts() => tester
        .widgetList<TextField>(find.byType(TextField))
        .map((field) => field.controller?.text)
        .toList();

    expect(texts(), ['a', 'b']);
    await tester.tap(find.byIcon(Icons.more_vert_rounded).first);
    await tester.pumpAndSettle();
    await tester.tap(find.text('Move cell down'));
    await tester.pumpAndSettle();
    expect(texts(), ['b', 'a']);

    await tester.tap(find.byIcon(Icons.more_vert_rounded).last);
    await tester.pumpAndSettle();
    await tester.tap(find.text('Move cell up'));
    await tester.pumpAndSettle();
    expect(texts(), ['a', 'b']);
  });

  testWidgets('Alt+Down and Alt+Up reorder the focused cell', (tester) async {
    await tester.binding.setSurfaceSize(const Size(1000, 1600));
    addTearDown(() => tester.binding.setSurfaceSize(null));

    await tester.pumpWidget(_page());
    await tester.pumpAndSettle();
    await tester.tap(find.text('Add a cell').first);
    await tester.pumpAndSettle();

    final fields = find.byType(TextField);
    await tester.enterText(fields.at(0), 'a');
    await tester.enterText(fields.at(1), 'b');
    await tester.tap(fields.first);
    await tester.pump();

    List<String?> texts() => tester
        .widgetList<TextField>(find.byType(TextField))
        .map((field) => field.controller?.text)
        .toList();

    await tester.sendKeyDownEvent(LogicalKeyboardKey.altLeft);
    await tester.sendKeyEvent(LogicalKeyboardKey.arrowDown);
    await tester.sendKeyUpEvent(LogicalKeyboardKey.altLeft);
    await tester.pumpAndSettle();
    expect(texts(), ['b', 'a']);

    await tester.sendKeyDownEvent(LogicalKeyboardKey.altLeft);
    await tester.sendKeyEvent(LogicalKeyboardKey.arrowUp);
    await tester.sendKeyUpEvent(LogicalKeyboardKey.altLeft);
    await tester.pumpAndSettle();
    expect(texts(), ['a', 'b']);
  });

  testWidgets('the undo button reverts a cell move', (tester) async {
    await tester.binding.setSurfaceSize(const Size(1000, 1600));
    addTearDown(() => tester.binding.setSurfaceSize(null));

    await tester.pumpWidget(_page());
    await tester.pumpAndSettle();
    await tester.tap(find.text('Add a cell').first);
    await tester.pumpAndSettle();

    final fields = find.byType(TextField);
    await tester.enterText(fields.at(0), 'a');
    await tester.enterText(fields.at(1), 'b');
    await tester.pump();

    List<String?> texts() => tester
        .widgetList<TextField>(find.byType(TextField))
        .map((field) => field.controller?.text)
        .toList();

    await tester.tap(find.byIcon(Icons.more_vert_rounded).first);
    await tester.pumpAndSettle();
    await tester.tap(find.text('Move cell down'));
    await tester.pumpAndSettle();
    expect(texts(), ['b', 'a']);

    await tester.tap(find.byKey(const ValueKey('notebook-overflow')));
    await tester.pumpAndSettle();
    await tester.tap(find.text('Undo'));
    await tester.pumpAndSettle();
    expect(texts(), ['a', 'b']);
  });

  testWidgets('quick-insert chips add a definition, Out[], and an ODE', (
    tester,
  ) async {
    await tester.binding.setSurfaceSize(const Size(1000, 1600));
    addTearDown(() => tester.binding.setSurfaceSize(null));

    await tester.pumpWidget(_page());
    await tester.pumpAndSettle();

    final field = find.byType(TextField).first;
    await tester.tap(field);
    await tester.pumpAndSettle();
    await tester.tap(find.widgetWithText(ActionChip, 'f(x) :='));
    await tester.pump();
    expect(tester.widget<TextField>(field).controller?.text, 'f(x) := ');

    await tester.enterText(field, 'a + ');
    await tester.pump();
    await tester.tap(find.widgetWithText(ActionChip, 'Out[]'));
    await tester.pump();
    expect(tester.widget<TextField>(field).controller?.text, 'a + Out[]');

    await tester.enterText(field, '');
    await tester.pump();
    await tester.tap(find.widgetWithText(ActionChip, "y' ="));
    await tester.pump();
    expect(tester.widget<TextField>(field).controller?.text, "y' = ");
  });

  testWidgets('a markdown cell renders text and never asks the kernel', (
    tester,
  ) async {
    await tester.binding.setSurfaceSize(const Size(1000, 1600));
    addTearDown(() => tester.binding.setSurfaceSize(null));

    await tester.pumpWidget(_page());
    await tester.pumpAndSettle();

    await tester.tap(find.byKey(const ValueKey('notebook-overflow')));
    await tester.pumpAndSettle();
    await tester.tap(find.text('Add a markdown cell'));
    await tester.pump();

    expect(find.text('MD'), findsOneWidget);
    // An empty markdown cell still shows its editor so the reader can type.
    await tester.enterText(
      find.byType(TextField).last,
      '# Notes\n\nUse \$x^2\$ here.',
    );
    await tester.tap(find.byTooltip('Preview markdown'));
    await tester.pumpAndSettle();

    expect(find.text('Notes'), findsOneWidget);
    expect(find.text('In [ ]'), findsOneWidget);
  });

  testWidgets('markdown preview treats # lines without a space as text', (
    tester,
  ) async {
    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false),
        home: const Scaffold(
          body: SingleChildScrollView(
            child: NotebookMarkdown('#hashtag\n\n#\n\nplain text'),
          ),
        ),
      ),
    );
    await tester.pump();
    expect(find.textContaining('#hashtag'), findsOneWidget);
    expect(find.textContaining('plain text'), findsOneWidget);
  });

  testWidgets('Persian markdown cells follow RTL while code cells stay LTR', (
    tester,
  ) async {
    await tester.binding.setSurfaceSize(const Size(1000, 1600));
    addTearDown(() => tester.binding.setSurfaceSize(null));

    await tester.pumpWidget(_page(locale: const Locale('fa')));
    await tester.pumpAndSettle();

    final codeField = tester.widget<TextField>(find.byType(TextField).first);
    expect(codeField.textDirection, TextDirection.ltr);
    expect(codeField.textAlign, TextAlign.left);

    await tester.tap(find.byKey(const ValueKey('notebook-overflow')));
    await tester.pumpAndSettle();
    await tester.tap(find.text('افزودن سلول مارک‌داون'));
    await tester.pump();

    final markdownField = tester.widget<TextField>(find.byType(TextField).last);
    expect(markdownField.textDirection, TextDirection.rtl);
    expect(markdownField.textAlign, TextAlign.right);
  });

  testWidgets('a handled result without an answer shows its diagnostic', (
    tester,
  ) async {
    const result = KernelResult(
      ok: true,
      engine: 'calc_kernel/2',
      action: 'dsolve',
      kind: 'ode',
      variable: 'x',
      closedForm: false,
      numericOnly: false,
      resultExpr: '',
      resultLatex: '',
      resultIr: null,
      finiteSolutions: [],
      finiteSolutionsLatex: [],
      solutionSet: '',
      diagnosticCode: 'ode.unsupported',
      error: '',
      nextActions: [],
      steps: [],
    );
    final l10n = L10n(const Locale('en'));
    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false),
        home: Scaffold(
          body: NotebookResultView(
            result: result,
            l10n: l10n,
            variable: 'x',
            source: 'dsolve(x^2)',
            onAction: (_) {},
          ),
        ),
      ),
    );

    expect(find.byIcon(Icons.error_outline_rounded), findsOneWidget);
    expect(find.text('ode.unsupported'), findsWidgets);
  });

  testWidgets('every result card shows whether the answer is exact', (
    tester,
  ) async {
    const exact = KernelResult(
      ok: true,
      engine: 'calc_kernel/2',
      action: 'simplify',
      kind: 'simplify',
      variable: 'x',
      closedForm: true,
      numericOnly: false,
      resultExpr: 'x^2',
      resultLatex: 'x^2',
      resultIr: null,
      finiteSolutions: [],
      finiteSolutionsLatex: [],
      solutionSet: '',
      diagnosticCode: '',
      error: '',
      nextActions: [],
      steps: [],
    );
    const approximate = KernelResult(
      ok: true,
      engine: 'calc_kernel/2',
      action: 'integrate',
      kind: 'integral',
      variable: 'x',
      closedForm: true,
      numericOnly: true,
      resultExpr: '1.41421356',
      resultLatex: '1.41421356',
      resultIr: null,
      finiteSolutions: [],
      finiteSolutionsLatex: [],
      solutionSet: '',
      diagnosticCode: '',
      error: '',
      nextActions: [],
      steps: [],
    );
    final l10n = L10n(const Locale('en'));

    Future<void> pump(KernelResult result) => tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false),
        home: Scaffold(
          body: NotebookResultView(
            result: result,
            l10n: l10n,
            variable: 'x',
            source: 'sqrt(2)',
            onAction: (_) {},
          ),
        ),
      ),
    );

    await pump(exact);
    expect(find.text('Exact'), findsOneWidget);
    expect(find.text('Approximate'), findsNothing);

    await pump(approximate);
    expect(find.text('Approximate'), findsOneWidget);
    expect(find.text('Exact'), findsNothing);
  });

  testWidgets(
    'the inline plot resamples an edited domain and rejects an empty one',
    (tester) async {
      await tester.binding.setSurfaceSize(const Size(900, 1200));
      addTearDown(() => tester.binding.setSurfaceSize(null));
      final calls = <({double xmin, double xmax})>[];
      Future<SampleResult?> onSample(
        String expression, {
        double xmin = -10,
        double xmax = 10,
      }) async {
        calls.add((xmin: xmin, xmax: xmax));
        return SampleResult(
          ok: true,
          error: '',
          xs: [xmin, (xmin + xmax) / 2, xmax],
          ys: [0, 1, 0],
        );
      }

      const result = KernelResult(
        ok: true,
        engine: 'calc_kernel/2',
        action: 'simplify',
        kind: 'simplify',
        variable: 'x',
        closedForm: true,
        numericOnly: false,
        resultExpr: 'sin(x)',
        resultLatex: 'sin(x)',
        resultIr: null,
        finiteSolutions: [],
        finiteSolutionsLatex: [],
        solutionSet: '',
        diagnosticCode: '',
        error: '',
        nextActions: [],
        steps: [],
      );
      const l10n = L10n(Locale('en'));
      await tester.pumpWidget(
        MaterialApp(
          theme: buildOdeTheme(dark: false),
          home: Scaffold(
            body: SingleChildScrollView(
              child: NotebookResultView(
                result: result,
                l10n: l10n,
                variable: 'x',
                source: 'sin(x)',
                onAction: (_) {},
                onSample: onSample,
              ),
            ),
          ),
        ),
      );

      await tester.tap(find.text('Plot'));
      await tester.pumpAndSettle();
      expect(calls, hasLength(1));
      expect(calls.single.xmin, -10);
      expect(calls.single.xmax, 10);
      expect(find.byType(MathPlot), findsOneWidget);

      final xminField = find.byWidgetPredicate(
        (widget) =>
            widget is TextField && widget.decoration?.labelText == 'x min',
      );
      final xmaxField = find.byWidgetPredicate(
        (widget) =>
            widget is TextField && widget.decoration?.labelText == 'x max',
      );
      expect(xminField, findsOneWidget);
      expect(xmaxField, findsOneWidget);
      await tester.enterText(xminField, '-2');
      await tester.enterText(xmaxField, '5');
      await tester.tap(find.byTooltip('Plot'));
      await tester.pumpAndSettle();
      expect(calls, hasLength(2));
      expect(calls.last.xmin, -2);
      expect(calls.last.xmax, 5);
      final plot = tester.widget<MathPlot>(find.byType(MathPlot));
      expect(plot.spec.xMin, -2);
      expect(plot.spec.xMax, 5);

      await tester.enterText(xminField, '5');
      await tester.enterText(xmaxField, '-2');
      await tester.tap(find.byTooltip('Plot'));
      await tester.pumpAndSettle();
      expect(calls, hasLength(2));
      expect(
        find.text('The bounds must be finite numbers in increasing order.'),
        findsOneWidget,
      );
    },
  );

  testWidgets('reopening the inline plot after editing its bounds resamples', (
    tester,
  ) async {
    await tester.binding.setSurfaceSize(const Size(900, 1200));
    addTearDown(() => tester.binding.setSurfaceSize(null));
    final calls = <({double xmin, double xmax})>[];
    Future<SampleResult?> onSample(
      String expression, {
      double xmin = -10,
      double xmax = 10,
    }) async {
      calls.add((xmin: xmin, xmax: xmax));
      return SampleResult(
        ok: true,
        error: '',
        xs: [xmin, (xmin + xmax) / 2, xmax],
        ys: [0, 1, 0],
      );
    }

    const result = KernelResult(
      ok: true,
      engine: 'calc_kernel/2',
      action: 'simplify',
      kind: 'simplify',
      variable: 'x',
      closedForm: true,
      numericOnly: false,
      resultExpr: 'sin(x)',
      resultLatex: 'sin(x)',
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
          body: SingleChildScrollView(
            child: NotebookResultView(
              result: result,
              l10n: const L10n(Locale('en')),
              variable: 'x',
              source: 'sin(x)',
              onAction: (_) {},
              onSample: onSample,
            ),
          ),
        ),
      ),
    );

    await tester.tap(find.text('Plot'));
    await tester.pumpAndSettle();
    expect(calls, hasLength(1));

    final xminField = find.byWidgetPredicate(
      (widget) => widget is TextField && widget.decoration?.labelText == 'x min',
    );
    await tester.enterText(xminField, '-2');
    await tester.tap(find.text('Hide plot'));
    await tester.pumpAndSettle();
    await tester.tap(find.text('Plot'));
    await tester.pumpAndSettle();

    expect(calls, hasLength(2));
    expect(calls.last.xmin, -2);
    expect(calls.last.xmax, 10);
    final plot = tester.widget<MathPlot>(find.byType(MathPlot));
    expect(plot.spec.xMin, -2);
    expect(plot.spec.xMax, 10);
  });

  testWidgets('a plot cell draws every argument as its own curve', (
    tester,
  ) async {
    await tester.binding.setSurfaceSize(const Size(900, 1400));
    addTearDown(() => tester.binding.setSurfaceSize(null));
    final calls = <String>[];
    Future<SampleResult?> onSample(
      String expression, {
      double xmin = -10,
      double xmax = 10,
    }) async {
      calls.add(expression);
      return SampleResult(
        ok: true,
        error: '',
        xs: [xmin, (xmin + xmax) / 2, xmax],
        ys: [0, expression.length.toDouble(), 0],
      );
    }

    const result = KernelResult(
      ok: true,
      engine: 'notebook/plot',
      action: 'plot',
      kind: 'plot',
      variable: 'x',
      closedForm: true,
      numericOnly: false,
      resultExpr: '',
      resultLatex: '',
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
          body: SingleChildScrollView(
            child: NotebookResultView(
              result: result,
              l10n: const L10n(Locale('en')),
              variable: 'x',
              source: 'plot(sin(x), cos(x))',
              onAction: (_) {},
              onSample: onSample,
            ),
          ),
        ),
      ),
    );
    await tester.pump();
    await tester.pumpAndSettle();

    expect(calls, ['sin(x)', 'cos(x)']);
    final plot = tester.widget<MathPlot>(find.byType(MathPlot));
    expect(plot.spec.series, hasLength(2));
    expect(plot.spec.series[0].label, 'sin(x)');
    expect(plot.spec.series[1].label, 'cos(x)');
    expect(plot.spec.series[0].color, isNot(plot.spec.series[1].color));

    final xminField = find.byWidgetPredicate(
      (widget) =>
          widget is TextField && widget.decoration?.labelText == 'x min',
    );
    await tester.enterText(xminField, '-2');
    await tester.tap(find.byTooltip('Plot'));
    await tester.pumpAndSettle();
    expect(calls, ['sin(x)', 'cos(x)', 'sin(x)', 'cos(x)']);
  });

  testWidgets('a notebook plot cell runs in the exact engine', (tester) async {
    await tester.binding.setSurfaceSize(const Size(1000, 1800));
    addTearDown(() => tester.binding.setSurfaceSize(null));

    await tester.pumpWidget(_page(engine: NativeEngine.instance));
    await tester.pumpAndSettle();

    await tester.enterText(
      find.byType(TextField).first,
      'plot(sin(x), cos(x))',
    );
    await tester.pump();
    await tester.tap(find.byTooltip('Evaluate this cell'));
    await _awaitEngine(tester, find.byType(MathPlot));
    final plot = tester.widget<MathPlot>(find.byType(MathPlot));
    expect(plot.spec.series, hasLength(2));
    expect(find.text('Out [1]'), findsOneWidget);
  });

  testWidgets('a code cell toggles to the 2D math editor and back', (
    tester,
  ) async {
    await tester.binding.setSurfaceSize(const Size(1000, 1800));
    addTearDown(() => tester.binding.setSurfaceSize(null));

    await tester.pumpWidget(_page(engine: NativeEngine.instance));
    await tester.pumpAndSettle();

    await tester.enterText(find.byType(TextField).first, 'x^2');
    await tester.pump();

    await tester.tap(find.byTooltip('2D editor'));
    await tester.pumpAndSettle();
    expect(find.byType(MathEditorView), findsOneWidget);
    expect(find.byTooltip('Text input'), findsOneWidget);

    // Viewing the tree without editing keeps the typed text untouched.
    await tester.tap(find.byTooltip('Text input'));
    await tester.pumpAndSettle();
    expect(find.byType(MathEditorView), findsNothing);
    expect(
      tester.widget<TextField>(find.byType(TextField).first).controller?.text,
      'x^2',
    );

    // Editing in the 2D palette writes canonical text back to the cell source.
    await tester.tap(find.byTooltip('2D editor'));
    await tester.pumpAndSettle();
    await tester.tap(find.text('+'));
    await tester.pump();
    await tester.tap(find.text('1'));
    await tester.pump();
    await tester.tap(find.byTooltip('Text input'));
    await tester.pumpAndSettle();
    final text = tester
        .widget<TextField>(find.byType(TextField).first)
        .controller
        ?.text;
    expect(text, isNotNull);
    expect(text, contains('+1'));
    expect(text, isNot('x^2'));

    // A cell kept in 2D mode still runs through the exact kernel.
    await tester.enterText(find.byType(TextField).first, '2+2');
    await tester.pump();
    await tester.tap(find.byTooltip('2D editor'));
    await tester.pumpAndSettle();
    await tester.tap(find.byTooltip('Evaluate this cell'));
    await _awaitEngine(tester, find.text('Out [1]'));
    expect(find.text('Out [1]'), findsOneWidget);
  });

  testWidgets('a typed derivative runs in its cell', (tester) async {
    await tester.binding.setSurfaceSize(const Size(1000, 1600));
    addTearDown(() => tester.binding.setSurfaceSize(null));

    await tester.pumpWidget(_page(engine: NativeEngine.instance));
    await tester.pumpAndSettle();

    await tester.enterText(find.byType(TextField).first, 'diff(x^2)');
    await tester.tap(find.byTooltip('Evaluate this cell'));
    await _awaitEngine(tester, find.text('Out [1]'));

    expect(find.text('Out [1]'), findsOneWidget);
    expect(find.byType(Math), findsWidgets);
  });

  testWidgets('tapping the Out badge collapses and restores the output', (
    tester,
  ) async {
    await tester.binding.setSurfaceSize(const Size(1000, 1600));
    addTearDown(() => tester.binding.setSurfaceSize(null));

    await tester.pumpWidget(_page(engine: NativeEngine.instance));
    await tester.pumpAndSettle();

    await tester.enterText(find.byType(TextField).first, 'diff(x^2)');
    await tester.tap(find.byTooltip('Evaluate this cell'));
    await _awaitEngine(tester, find.text('Out [1]'));
    expect(find.byType(Math), findsWidgets);

    await tester.tap(find.text('Out [1]'));
    await tester.pump();
    expect(find.text('Out [1]'), findsOneWidget);
    expect(find.byType(Math), findsNothing);

    await tester.tap(find.text('Out [1]'));
    await tester.pump();
    expect(find.byType(Math), findsWidgets);
  });

  testWidgets('a trailing differential is accepted in a cell', (tester) async {
    await tester.binding.setSurfaceSize(const Size(1000, 1600));
    addTearDown(() => tester.binding.setSurfaceSize(null));

    await tester.pumpWidget(_page(engine: NativeEngine.instance));
    await tester.pumpAndSettle();

    await tester.enterText(
      find.byType(TextField).first,
      'integral(x^5 + x^2*y)dx',
    );
    await tester.tap(find.byTooltip('Evaluate this cell'));
    await _awaitEngine(tester, find.text('Out [1]'));

    expect(find.text('Out [1]'), findsOneWidget);
    expect(find.byType(Math), findsWidgets);
  });

  testWidgets('matrix, probability and dsolve run through the kernel', (
    tester,
  ) async {
    await tester.binding.setSurfaceSize(const Size(1000, 1600));
    addTearDown(() => tester.binding.setSurfaceSize(null));

    await tester.pumpWidget(_page(engine: NativeEngine.instance));
    await tester.pumpAndSettle();

    await tester.enterText(
      find.byType(TextField).first,
      'det([[1, 2], [3, 4]])',
    );
    await tester.tap(find.text('Add a cell').first);
    await tester.pump();
    await tester.enterText(
      find.byType(TextField).at(1),
      'binom_pmf(10, 5, 1/2)',
    );
    await tester.tap(find.text('Add a cell').first);
    await tester.pump();
    await tester.enterText(find.byType(TextField).at(2), "dsolve(y' = x*y)");

    await tester.ensureVisible(find.text('Run all'));
    await tester.tap(find.text('Run all'));
    await _awaitEngine(tester, find.text('Out [3]'));

    expect(find.text('In [1]'), findsOneWidget);
    expect(find.text('In [2]'), findsOneWidget);
    expect(find.text('In [3]'), findsOneWidget);
    expect(find.text('Out [1]'), findsOneWidget);
    expect(find.text('Out [2]'), findsOneWidget);
    expect(find.text('Out [3]'), findsOneWidget);
    expect(find.byType(Math), findsWidgets);
  });

  testWidgets('a long notebook virtualizes its cells and pins the toolbar', (
    tester,
  ) async {
    await tester.binding.setSurfaceSize(const Size(600, 900));
    addTearDown(() => tester.binding.setSurfaceSize(null));
    final document = NotebookDocument.empty();
    document.setSource(document.cells.first, 'cell 0');
    for (var i = 1; i < 60; i++) {
      document.addCell(source: 'cell $i');
    }

    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false),
        home: Scaffold(
          body: NotebookPage(
            engine: null,
            l10n: const L10n(Locale('en')),
            document: document,
          ),
        ),
      ),
    );
    await tester.pumpAndSettle();

    // Only the viewport and a small cache are built, not all 60 cards.
    final built = tester.widgetList<TextField>(find.byType(TextField)).length;
    expect(built, lessThan(15));
    expect(find.text('cell 0'), findsOneWidget);
    expect(find.text('cell 59'), findsNothing);
    final beforeY = tester.getTopLeft(find.text('Run all')).dy;

    final scroll = tester
        .widget<CustomScrollView>(find.byType(CustomScrollView))
        .controller!;
    scroll.jumpTo(scroll.position.maxScrollExtent);
    await tester.pumpAndSettle();

    expect(find.text('cell 0'), findsNothing);
    expect(find.text('cell 59'), findsOneWidget);
    expect(
      tester.widgetList<TextField>(find.byType(TextField)).length,
      lessThan(15),
    );
    // The action bar stayed in place while the title scrolled away.
    expect(find.text('Run all'), findsOneWidget);
    final afterY = tester.getTopLeft(find.text('Run all')).dy;
    expect(afterY, lessThan(beforeY));
    expect(afterY, greaterThanOrEqualTo(0));
  });

  testWidgets('a stored default notebook name follows the active language', (
    tester,
  ) async {
    await tester.binding.setSurfaceSize(const Size(1000, 1600));
    addTearDown(() => tester.binding.setSurfaceSize(null));
    final faName = I18n.instance.value('fa', 'ui.notebook_untitled')!;
    final workspace = NotebookWorkspace(
      l10n: const L10n(Locale('en')),
      document: NotebookDocument.empty(),
    );
    addTearDown(workspace.dispose);
    workspace.replaceDocument(
      NotebookDocument.empty(),
      changeSaved: true,
      savedName: faName,
    );

    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false),
        home: Scaffold(
          body: NotebookPage(
            engine: null,
            l10n: const L10n(Locale('en')),
            workspace: workspace,
          ),
        ),
      ),
    );
    await tester.pumpAndSettle();

    expect(find.text('Notebook'), findsWidgets);
    expect(find.text('Untitled notebook'), findsOneWidget);
    expect(find.text(faName), findsNothing);
  });

  testWidgets('a legacy Persian default follows the active language', (
    tester,
  ) async {
    await tester.binding.setSurfaceSize(const Size(1000, 1600));
    addTearDown(() => tester.binding.setSurfaceSize(null));
    final workspace = NotebookWorkspace(
      l10n: const L10n(Locale('en')),
      document: NotebookDocument.empty(),
    );
    addTearDown(workspace.dispose);
    workspace.replaceDocument(
      NotebookDocument.empty(),
      changeSaved: true,
      savedName: 'دفتر بی‌نام',
    );

    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false),
        home: Scaffold(
          body: NotebookPage(
            engine: null,
            l10n: const L10n(Locale('en')),
            workspace: workspace,
          ),
        ),
      ),
    );
    await tester.pumpAndSettle();

    expect(find.text('Untitled notebook'), findsOneWidget);
    expect(find.text('دفتر بی‌نام'), findsNothing);
  });

  testWidgets('saving the default title stores a language-neutral name', (
    tester,
  ) async {
    await tester.binding.setSurfaceSize(const Size(1000, 1600));
    addTearDown(() => tester.binding.setSurfaceSize(null));
    final storage = MemoryNotebookStorage();
    final store = NotebookStore(storage);
    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false),
        home: Scaffold(
          body: NotebookPage(
            engine: null,
            l10n: const L10n(Locale('en')),
            store: store,
          ),
        ),
      ),
    );
    await tester.pumpAndSettle();

    await tester.tap(find.byTooltip('Notebook file'));
    await tester.pumpAndSettle();
    await tester.tap(find.text('Save as'));
    await tester.pumpAndSettle();
    await tester.tap(find.widgetWithText(FilledButton, 'Save'));
    await tester.pumpAndSettle();

    final stored = jsonDecode(storage.data!) as Map<String, dynamic>;
    expect((stored['saved'] as List).single['name'], '');
    expect(stored['autosave_name'], '');
    expect(find.text('Untitled notebook'), findsOneWidget);
  });
  testWidgets('narrow Persian notebook menus and dialogs fit at 200%', (
    tester,
  ) async {
    tester.view.physicalSize = const Size(320, 568);
    tester.view.devicePixelRatio = 1;
    addTearDown(tester.view.resetPhysicalSize);
    addTearDown(tester.view.resetDevicePixelRatio);

    final l10n = const L10n(Locale('fa'));
    final errors = <String>[];
    final previous = FlutterError.onError;
    FlutterError.onError = (details) => errors.add(details.exceptionAsString());
    try {
      await tester.pumpWidget(
        _page(locale: const Locale('fa'), textScale: 2),
      );
      await tester.pumpAndSettle();

      final overflow = find.byKey(const ValueKey('notebook-overflow'));
      await tester.ensureVisible(overflow);
      await tester.pumpAndSettle();
      await tester.tap(overflow);
      await tester.pumpAndSettle();
      final history = find.text(l10n.t('ui.notebook_history'));
      await tester.ensureVisible(history);
      await tester.pumpAndSettle();
      await tester.tap(history);
      await tester.pumpAndSettle();
      expect(find.byType(AlertDialog), findsOneWidget);
      await tester.tap(find.text(l10n.t('ui.close')));
      await tester.pumpAndSettle();

      final fileMenu = find.byTooltip(l10n.t('ui.notebook_file'));
      await tester.ensureVisible(fileMenu);
      await tester.pumpAndSettle();
      await tester.tap(fileMenu);
      await tester.pumpAndSettle();
      final templates = find.text(l10n.t('ui.notebook_templates'));
      await tester.ensureVisible(templates);
      await tester.pumpAndSettle();
      await tester.tap(templates);
      await tester.pumpAndSettle();
      expect(find.byType(AlertDialog), findsOneWidget);
      await tester.tap(find.text(l10n.t('ui.cancel')));
      await tester.pumpAndSettle();

      final variables = find.byTooltip(l10n.t('ui.notebook_variables'));
      await tester.ensureVisible(variables);
      await tester.pumpAndSettle();
      await tester.tap(variables);
      await tester.pumpAndSettle();
      expect(find.byType(AlertDialog), findsOneWidget);
      await tester.tap(find.text(l10n.t('ui.close')));
      await tester.pumpAndSettle();
    } finally {
      FlutterError.onError = previous;
    }
    expect(errors, isEmpty, reason: errors.join('\n'));
  });

  testWidgets('mobile Variables is a plain icon control without the pill', (
    tester,
  ) async {
    tester.view.physicalSize = const Size(360, 780);
    tester.view.devicePixelRatio = 1;
    addTearDown(tester.view.resetPhysicalSize);
    addTearDown(tester.view.resetDevicePixelRatio);

    await tester.pumpWidget(_page());
    await tester.pumpAndSettle();

    final variables = find.byKey(const ValueKey('notebook-variables'));
    expect(variables, findsOneWidget);
    expect(tester.widget(variables), isA<IconButton>());
    expect(
      find.ancestor(of: variables, matching: find.byType(OdeTapSurface)),
      findsNothing,
    );
    expect(find.text('Variables'), findsNothing);
    expect(find.byTooltip('Variables'), findsOneWidget);

    await tester.ensureVisible(variables);
    await tester.tap(variables);
    await tester.pumpAndSettle();
    expect(find.byType(AlertDialog), findsOneWidget);
  });

  testWidgets('desktop Variables keeps the labelled pill', (tester) async {
    await tester.binding.setSurfaceSize(const Size(1000, 1600));
    addTearDown(() => tester.binding.setSurfaceSize(null));

    await tester.pumpWidget(_page());
    await tester.pumpAndSettle();

    final variables = find.byKey(const ValueKey('notebook-variables'));
    expect(
      find.ancestor(of: variables, matching: find.byType(OdeTapSurface)),
      findsOneWidget,
    );
    expect(find.text('Variables'), findsOneWidget);
  });

  testWidgets('toolbar Open action opens saved notebooks directly', (
    tester,
  ) async {
    await tester.binding.setSurfaceSize(const Size(1000, 1600));
    addTearDown(() => tester.binding.setSurfaceSize(null));

    final storage = MemoryNotebookStorage(
      jsonEncode({
        'schema': NotebookStore.storageSchema,
        'saved': <dynamic>[],
        'autosave': NotebookDocument.empty().toJson(),
        'autosave_name': '',
        'autosave_id': '',
      }),
    );
    final store = NotebookStore(storage);
    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false),
        home: Scaffold(
          body: NotebookPage(
            engine: null,
            l10n: const L10n(Locale('en')),
            store: store,
          ),
        ),
      ),
    );
    await tester.pumpAndSettle();

    final open = find.byKey(const ValueKey('notebook-open'));
    expect(open, findsOneWidget);
    expect(find.byTooltip('Open'), findsOneWidget);
    await tester.tap(open);
    await tester.pumpAndSettle();
    expect(find.text('Saved notebooks'), findsOneWidget);
    expect(find.text('No saved notebooks yet.'), findsOneWidget);
  });

  testWidgets('deleting a saved notebook after closing the dialog is safe', (
    tester,
  ) async {
    await tester.binding.setSurfaceSize(const Size(1000, 1600));
    addTearDown(() => tester.binding.setSurfaceSize(null));

    final document = NotebookDocument.empty();
    document.setSource(document.cells.first, '1 + 1');
    final initial = jsonEncode({
      'schema': NotebookStore.storageSchema,
      'saved': [
        {
          'id': 'saved-1',
          'name': 'Saved work',
          'updated_at': DateTime.now().toIso8601String(),
          'document': document.toJson(),
        },
      ],
    });
    final storage = _GateStorage(initial);
    final store = NotebookStore(storage);
    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false),
        home: Scaffold(
          body: NotebookPage(
            engine: null,
            l10n: const L10n(Locale('en')),
            store: store,
          ),
        ),
      ),
    );
    await tester.pumpAndSettle();

    await tester.tap(find.byTooltip('Notebook file'));
    await tester.pumpAndSettle();
    await tester.tap(find.text('Open'));
    await tester.pumpAndSettle();
    expect(find.text('Saved work'), findsOneWidget);

    await tester.tap(find.byIcon(Icons.delete_outline_rounded));
    await tester.pump();
    // The delete is waiting on the slow write; close the dialog meanwhile.
    await tester.tap(find.widgetWithText(TextButton, 'Cancel'));
    await tester.pumpAndSettle();
    expect(find.text('Saved work'), findsNothing);

    storage.gate.complete();
    await tester.pump();
    await tester.pump();
    expect(tester.takeException(), isNull);
  });
}
