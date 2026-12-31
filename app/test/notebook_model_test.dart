import 'dart:async';
import 'dart:convert';
import 'dart:io';

import 'package:flutter/widgets.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/features/notebook/controller/notebook_controller.dart';
import 'package:infinit/src/features/notebook/controller/notebook_workspace.dart';
import 'package:infinit/src/features/notebook/data/kernel_client.dart';
import 'package:infinit/src/features/notebook/data/notebook_export.dart';
import 'package:infinit/src/features/notebook/data/notebook_templates.dart';
import 'package:infinit/src/features/notebook/data/notebook_store.dart';
import 'package:infinit/src/features/notebook/model/kernel_result.dart';
import 'package:infinit/src/features/notebook/model/notebook_document.dart';
import 'package:infinit/src/features/notebook/model/notebook_session.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/shared/i18n/l10n.dart';
import 'package:infinit/src/shared/models/models.dart';

/// A client that records the environment each cell actually saw.
class _FakeKernel implements KernelClient {
  final List<({String expression, SessionEnvironment env})> calls = [];
  final List<
    ({
      String expression,
      String variable,
      double xmin,
      double xmax,
      Map<String, double> constants,
    })
  >
  sampleCalls = [];

  @override
  Future<KernelResult> evaluate(
    String expression, {
    String variable = 'x',
    String lang = 'en',
    SessionEnvironment env = SessionEnvironment.empty,
  }) async {
    calls.add((expression: expression, env: env));
    return _result(expression);
  }

  @override
  Map<String, dynamic>? parseHuman(
    String expression, {
    SessionEnvironment env = SessionEnvironment.empty,
  }) => {'ok': true, 'canonical_expr': expression};

  @override
  Set<String> knownActions() => const {'simplify', 'solve'};

  @override
  Future<String?> formatLatex(String expression, {String lang = 'en'}) async =>
      expression;

  @override
  Future<SampleResult?> sample(
    String expression, {
    String variable = 'x',
    double xmin = -10,
    double xmax = 10,
    Map<String, double> constants = const {},
  }) async {
    sampleCalls.add((
      expression: expression,
      variable: variable,
      xmin: xmin,
      xmax: xmax,
      constants: Map.of(constants),
    ));
    return SampleResult(
      ok: true,
      error: '',
      xs: [xmin, (xmin + xmax) / 2, xmax],
      ys: [0, 1, 0],
    );
  }

  KernelResult _result(String expression) => KernelResult(
    ok: true,
    engine: 'calc_kernel/2',
    action: 'simplify',
    kind: 'simplify',
    variable: 'x',
    closedForm: true,
    numericOnly: false,
    resultExpr: expression,
    resultLatex: expression,
    resultIr: null,
    finiteSolutions: const [],
    finiteSolutionsLatex: const [],
    solutionSet: '',
    diagnosticCode: '',
    error: '',
    nextActions: const [],
    steps: const [],
  );
}

/// A kernel whose answer is released explicitly, so a test can edit the cell
/// while its run is still in flight.
class _DeferredKernel extends _FakeKernel {
  final _answer = Completer<KernelResult>();

  void complete(String expression) => _answer.complete(_result(expression));

  @override
  Future<KernelResult> evaluate(
    String expression, {
    String variable = 'x',
    String lang = 'en',
    SessionEnvironment env = SessionEnvironment.empty,
  }) {
    calls.add((expression: expression, env: env));
    return _answer.future;
  }
}

const _l10n = L10n(Locale('en'));

/// A storage whose first [failuresLeft] writes throw.
class _FlakyNotebookStorage implements NotebookStorage {
  _FlakyNotebookStorage({this.failuresLeft = 0});

  String? data;
  int failuresLeft;
  int writes = 0;

  @override
  Future<String?> read() async => data;

  @override
  Future<void> write(String value) async {
    writes++;
    if (failuresLeft > 0) {
      failuresLeft--;
      throw StateError('disk full');
    }
    data = value;
  }
}

NotebookController _controller(NotebookDocument document, _FakeKernel client) =>
    NotebookController(document: document, l10n: _l10n, client: client);

NotebookCell _add(NotebookDocument document, String source) =>
    document.addCell(source: source);

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();

  setUpAll(() async {
    I18n.instance = await I18n.load();
  });

  test('the document round-trips sources, outputs and stamps', () {
    final document = NotebookDocument.empty();
    final first = document.cells.first;
    document.setSource(first, 'a := 2');
    first.executionCount = 4;
    first.outputs = [
      NotebookOutput.definition(
        name: 'a',
        params: const [],
        text: 'a := 2',
        stamp: const EnvironmentStamp(version: 3, digest: 'abc'),
      ),
    ];
    first.producedUnder = const EnvironmentStamp(version: 3, digest: 'abc');
    _add(document, 'a + 1');

    final copy = NotebookDocument.fromJson(
      jsonDecode(jsonEncode(document.toJson())) as Map<String, dynamic>,
    );

    expect(copy.cells, hasLength(2));
    expect(copy.cells.first.source, 'a := 2');
    expect(copy.cells.first.executionCount, 4);
    expect(copy.cells.first.outputs.single.name, 'a');
    expect(copy.cells.first.producedUnder?.digest, 'abc');
    expect(copy.cells.last.source, 'a + 1');
    // A new cell may not reuse an id that the file already carries.
    final fresh = copy.addCell(source: 'x');
    expect(copy.cells.where((cell) => cell.id == fresh.id), hasLength(1));
  });

  test('cells reorder in place and clamp at the ends', () {
    final document = NotebookDocument.empty();
    final a = document.cells.first;
    final b = _add(document, 'b');
    final c = _add(document, 'c');

    expect(document.moveCell(c.id, -10), isTrue);
    expect(document.cells.map((cell) => cell.id), [c.id, a.id, b.id]);
    expect(document.moveCell(c.id, -1), isFalse);
    expect(document.moveCell(a.id, 1), isTrue);
    expect(document.cells.map((cell) => cell.id), [c.id, b.id, a.id]);
    expect(document.moveCell(a.id, 99), isFalse);
  });

  test('the session keeps the last definition of a name', () {
    final session = NotebookSession();
    session.commit(
      const DefinitionCommit(
        cellId: 'c1',
        name: 'a',
        kind: DefinitionKind.variable,
        body: '2',
      ),
    );
    session.commit(
      const DefinitionCommit(
        cellId: 'c2',
        name: 'a',
        kind: DefinitionKind.variable,
        body: '5',
      ),
    );
    expect(session.snapshot().variables, {'a': '5'});

    session.commit(
      const DefinitionCommit(
        cellId: 'c3',
        name: 'a',
        kind: DefinitionKind.function,
        body: 'x + 1',
        parameters: ['x'],
      ),
    );
    expect(session.snapshot().variables, isEmpty);
    expect(session.snapshot().functions['a']?.body, 'x + 1');
  });

  test(
    'multi-parameter functions parse, commit and reach the kernel env',
    () async {
      final document = NotebookDocument.empty();
      final definition = document.cells.first;
      document.setSource(definition, 'f(x, y) := x^2 + y');
      final call = _add(document, 'f(3, 4)');
      final client = _FakeKernel();
      final controller = _controller(document, client);

      await controller.runCell(definition.id);
      expect(definition.state, NotebookCellState.ok);
      expect(definition.outputs.single.params, ['x', 'y']);
      expect(definition.outputs.single.text, 'f(x, y) := x^2 + y');
      final env = controller.session.snapshot();
      expect(env.functions['f']?.parameters, ['x', 'y']);
      expect(env.toJson()['functions'], {
        'f': {
          'params': ['x', 'y'],
          'body': 'x^2 + y',
        },
      });

      await controller.runCell(call.id);
      expect(client.calls.last.env.functions['f']?.parameters, ['x', 'y']);

      final duplicate = _add(document, 'g(x, x) := x + 1');
      await controller.runCell(duplicate.id);
      expect(duplicate.state, NotebookCellState.error);
      expect(controller.session.snapshot().functions.containsKey('g'), isFalse);
    },
  );

  test('a deleted definition leaves the session and restores in place', () {
    final session = NotebookSession();
    session.commit(
      const DefinitionCommit(
        cellId: 'c1',
        name: 'a',
        kind: DefinitionKind.variable,
        body: '2',
      ),
    );
    session.commit(
      const DefinitionCommit(
        cellId: 'c2',
        name: 'b',
        kind: DefinitionKind.variable,
        body: 'a + 3',
      ),
    );
    session.commit(
      const DefinitionCommit(
        cellId: 'c3',
        name: 'a',
        kind: DefinitionKind.variable,
        body: '9',
      ),
    );

    final index = session.commitIndexForCell('c1');
    final removed = session.removeCell('c1');
    expect(removed, hasLength(1));
    // The later definition of `a` still wins.
    expect(session.snapshot().variables['a'], '9');

    session.restoreCell(removed, index: index);
    expect(session.snapshot().variables['a'], '9');
    expect(session.snapshot().variables['b'], 'a + 3');
  });

  test('cells execute in execution order, not document order', () async {
    final document = NotebookDocument.empty();
    final a = document.cells.first;
    document.setSource(a, 'a := 2');
    final later = _add(document, 'a + 1');
    final b = _add(document, 'b := a + 3');
    final client = _FakeKernel();
    final controller = _controller(document, client);

    await controller.runCell(a.id);
    await controller.runCell(b.id);
    await controller.runCell(later.id);

    // The expression ran after `b` was defined, so it sees `b` even though
    // `b` sits below it on the page.
    expect(client.calls.last.expression, 'a + 1');
    expect(client.calls.last.env.variables['a'], '2');
    expect(client.calls.last.env.variables['b'], 'a + 3');
    expect(later.executionCount, 3);
  });

  test('re-running a definition marks later answers stale', () async {
    final document = NotebookDocument.empty();
    final definition = document.cells.first;
    document.setSource(definition, 'a := 2');
    final use = _add(document, 'a + 1');
    final client = _FakeKernel();
    final controller = _controller(document, client);

    await controller.runCell(definition.id);
    await controller.runCell(use.id);
    expect(controller.isStale(use), isFalse);

    controller.updateSource(definition.id, 'a := 5');
    await controller.runCell(definition.id);

    expect(controller.isStale(use), isTrue);
    expect(controller.session.snapshot().variables['a'], '5');

    await controller.runCell(use.id);
    expect(controller.isStale(use), isFalse);
    expect(client.calls.last.env.variables['a'], '5');
  });

  test(
    'deleting a definition cell invalidates its dependants; undo restores',
    () async {
      final document = NotebookDocument.empty();
      final definition = document.cells.first;
      document.setSource(definition, 'a := 2');
      final use = _add(document, 'a + 1');
      final client = _FakeKernel();
      final controller = _controller(document, client);

      await controller.runCell(definition.id);
      await controller.runCell(use.id);

      await controller.removeCell(definition.id);
      expect(controller.session.snapshot().variables, isEmpty);
      expect(controller.isStale(use), isTrue);
      expect(controller.hasUndo, isTrue);

      controller.undoRemove();
      expect(controller.session.snapshot().variables, {'a': '2'});
      expect(controller.document.cells.first.source, 'a := 2');
      // The model tracks the value the answer actually read, and undo restored
      // exactly that value, so the answer is current again without a re-run.
      expect(controller.isStale(use), isFalse);
    },
  );

  test('undo reverts several deletions in reverse order', () async {
    final document = NotebookDocument.empty();
    final first = document.cells.first;
    final second = _add(document, 'b');
    final third = _add(document, 'c');
    final controller = _controller(document, _FakeKernel());

    await controller.removeCell(second.id);
    await controller.removeCell(third.id);
    expect(controller.cells.map((cell) => cell.source), ['']);
    expect(controller.hasUndo, isTrue);

    controller.undo();
    expect(controller.cells.map((cell) => cell.source), ['', 'c']);
    controller.undo();
    expect(controller.cells.map((cell) => cell.source), ['', 'b', 'c']);
    expect(controller.cells.first.id, first.id);
    expect(controller.cells.last.id, third.id);
    expect(controller.hasUndo, isFalse);
  });

  test('undo reverts moves and the stack stops at twenty entries', () {
    final document = NotebookDocument.empty();
    final first = document.cells.first;
    final second = _add(document, 'b');
    final controller = _controller(document, _FakeKernel());

    for (var i = 0; i < 25; i++) {
      controller.moveCell(controller.cells.first.id, 1);
    }
    expect(controller.cells.first.id, second.id);
    expect(controller.hasUndo, isTrue);

    for (var i = 0; i < 25; i++) {
      controller.undo();
    }
    // Twenty entries were reverted; the first five moves remain applied.
    expect(controller.cells.first.id, second.id);
    expect(controller.cells.last.id, first.id);
    expect(controller.hasUndo, isFalse);
  });

  test('undo restores a kind switch with its definitions', () async {
    final document = NotebookDocument.empty();
    final cell = document.cells.first;
    document.setSource(cell, 'a := 2');
    final controller = _controller(document, _FakeKernel());

    await controller.runCell(cell.id);
    expect(controller.session.snapshot().variables, {'a': '2'});
    expect(cell.outputs, isNotEmpty);

    controller.setKind(cell.id, NotebookCellKind.markdown);
    expect(cell.isMarkdown, isTrue);
    expect(cell.outputs, isEmpty);
    expect(controller.session.snapshot().variables, isEmpty);

    controller.undo();
    expect(cell.isMarkdown, isFalse);
    expect(cell.outputs, isNotEmpty);
    expect(controller.session.snapshot().variables, {'a': '2'});
    expect(controller.hasUndo, isFalse);
  });

  test('Run all restarts the session and follows document order', () async {
    final document = NotebookDocument.empty();
    final first = document.cells.first;
    document.setSource(first, 'a + 1');
    final definition = _add(document, 'a := 2');
    final last = _add(document, 'a + 3');
    final client = _FakeKernel();
    final controller = _controller(document, client);

    // State from an earlier ad-hoc run must not leak into Run all.
    await controller.runCell(first.id);
    expect(controller.session.executionCounter, 1);

    await controller.runAll();

    expect(client.calls.last.env.variables, {'a': '2'});
    expect(client.calls.skip(1).map((call) => call.expression).toList(), [
      'a + 1',
      'a + 3',
    ]);
    expect(first.executionCount, 1);
    // A definition is an execution too: the counter is monotonic.
    expect(definition.executionCount, 2);
    expect(last.executionCount, 3);
    expect(controller.session.executionCounter, 3);
  });

  test('a kernel error is an output, not a silent blank cell', () async {
    final document = NotebookDocument.empty();
    final cell = document.cells.first;
    document.setSource(cell, '1 +');
    final client = _ErrorKernel();
    final controller = _controller(document, client);

    await controller.runCell(cell.id);

    expect(cell.state, NotebookCellState.error);
    // The failed response stays a result so its diagnostic and steps survive;
    // the cell state, not the output kind, is what marks the failure.
    expect(cell.outputs.single.kind, NotebookOutputKind.result);
    expect(cell.outputs.single.result?.ok, isFalse);
    expect(cell.outputs.single.result?.error, 'unexpected token');
    expect(cell.outputs.single.result?.diagnosticCode, 'calc.bad_expression');
    expect(cell.executionCount, 1);
  });

  test('a markdown cell never executes and leaves the session', () async {
    final document = NotebookDocument.empty();
    final definition = document.cells.first;
    document.setSource(definition, 'a := 2');
    final note = _add(document, '# Notes\n\nUse \$a + 1\$ here.');
    final client = _FakeKernel();
    final controller = _controller(document, client);

    await controller.runCell(definition.id);
    expect(controller.session.snapshot().variables, {'a': '2'});

    controller.setKind(note.id, NotebookCellKind.markdown);
    expect(note.isMarkdown, isTrue);
    expect(note.outputs, isEmpty);
    expect(note.executionCount, isNull);

    await controller.runCell(note.id);
    // Definitions are committed locally; neither the definition nor the
    // markdown cell reaches the kernel.
    expect(client.calls, isEmpty);
    expect(note.outputs, isEmpty);
    expect(note.executionCount, isNull);
    expect(controller.session.snapshot().variables, {'a': '2'});

    // A markdown cell cannot define a name; the definition stays in the
    // session only while the cell is code.
    controller.updateSource(note.id, 'b := 4');
    controller.setKind(note.id, NotebookCellKind.code);
    await controller.runCell(note.id);
    expect(controller.session.snapshot().variables['b'], '4');
  });

  test('staleness follows only the names a cell actually read', () async {
    final document = NotebookDocument.empty();
    final a = document.cells.first;
    document.setSource(a, 'a := 2');
    final b = _add(document, 'b := 5');
    final use = _add(document, 'a + 1');
    final client = _FakeKernel();
    final controller = _controller(document, client);

    await controller.runCell(a.id);
    await controller.runCell(b.id);
    await controller.runCell(use.id);
    expect(controller.isStale(use), isFalse);

    // `use` never read `b`, so a new `b` must not invalidate it.
    controller.updateSource(b.id, 'b := 7');
    await controller.runCell(b.id);
    expect(controller.isStale(use), isFalse);

    controller.updateSource(a.id, 'a := 3');
    await controller.runCell(a.id);
    expect(controller.isStale(use), isTrue);

    // A variable body can read another name; the kernel expands the chain, so
    // a change at the end of the chain must reach the answer too.
    final indirect = _add(document, 'b + 1');
    await controller.runCell(indirect.id);
    controller.updateSource(b.id, 'b := 8');
    await controller.runCell(b.id);
    expect(controller.isStale(indirect), isTrue);

    // A call follows the function body, so `f` -> `a` is a dependency.
    final f = _add(document, 'f(x) := a*x');
    final call = _add(document, 'f(2)');
    await controller.runCell(f.id);
    await controller.runCell(call.id);
    expect(controller.isStale(call), isFalse);
    controller.updateSource(a.id, 'a := 9');
    await controller.runCell(a.id);
    expect(controller.isStale(call), isTrue);
  });

  test('Out[n] resolves against the execution history', () async {
    final document = NotebookDocument.empty();
    final first = document.cells.first;
    document.setSource(first, '1 + 1');
    final second = _add(document, 'Out[1] * 2');
    final missing = _add(document, 'Out[9] + 1');
    final client = _FakeKernel();
    final controller = _controller(document, client);

    await controller.runCell(first.id);
    await controller.runCell(second.id);
    expect(client.calls.last.expression, '(1 + 1) * 2');
    expect(second.outputs.single.result?.ok, isTrue);

    final before = client.calls.length;
    await controller.runCell(missing.id);
    expect(client.calls, hasLength(before));
    expect(missing.state, NotebookCellState.error);
    expect(missing.outputs.single.kind, NotebookOutputKind.error);
    expect(missing.outputs.single.code, 'notebook.out_reference');
  });

  test(
    'Out[n] dependencies go stale and run stale cells refreshes only them',
    () async {
      final document = NotebookDocument.empty();
      final first = document.cells.first;
      document.setSource(first, '1 + 1');
      final second = _add(document, 'Out[1] * 2');
      final independent = _add(document, '7 + 1');
      final client = _FakeKernel();
      final controller = _controller(document, client);

      await controller.runCell(first.id);
      await controller.runCell(second.id);
      await controller.runCell(independent.id);
      expect(controller.hasStaleCells, isFalse);
      expect(client.calls.last.expression, '7 + 1');

      controller.updateSource(first.id, '2 + 2');
      await controller.runCell(first.id);
      expect(controller.isStale(second), isTrue);
      expect(second.state, NotebookCellState.stale);
      expect(controller.isStale(independent), isFalse);
      expect(controller.hasStaleCells, isTrue);

      final beforeStale = client.calls.length;
      await controller.runStaleCells();
      final refreshed = client.calls.sublist(beforeStale);
      expect(refreshed.map((call) => call.expression), ['(2 + 2) * 2']);
      expect(second.state, NotebookCellState.ok);
      expect(controller.hasStaleCells, isFalse);

      final beforeNoop = client.calls.length;
      await controller.runStaleCells();
      expect(client.calls.length, beforeNoop);
    },
  );

  test('typing notifies the page only when a cell state changes', () async {
    final document = NotebookDocument.empty();
    final cell = document.cells.first;
    document.setSource(cell, '1 + 1');
    final controller = _controller(document, _FakeKernel());
    await controller.runCell(cell.id);

    var notifications = 0;
    var contentRevisions = 0;
    controller.addListener(() => notifications++);
    controller.contentRevision.addListener(() => contentRevisions++);

    // The first edit turns the output into "source changed" and must repaint.
    controller.updateSource(cell.id, '1 + 2');
    expect(notifications, 1);
    expect(cell.state, NotebookCellState.edited);
    expect(contentRevisions, 1);

    // Later keystrokes only change the cell text and stay local.
    controller.updateSource(cell.id, '1 + 3');
    controller.updateSource(cell.id, '1 + 4');
    expect(notifications, 1);
    expect(contentRevisions, 3);

    // A fresh cell only repaints when it stops being empty, then stays quiet.
    final next = controller.addCell();
    notifications = 0;
    controller.updateSource(next.id, 'x');
    expect(notifications, 1);
    controller.updateSource(next.id, 'x + 1');
    expect(notifications, 1);
    controller.updateSource(next.id, '');
    expect(notifications, 2);
    controller.dispose();
  });

  test('a document saved while a cell runs restores idle, not stuck busy', () async {
    final document = NotebookDocument.empty();
    final cell = document.cells.first;
    document.setSource(cell, '1 + 1');
    final kernel = _DeferredKernel();
    final controller = _controller(document, kernel);

    final run = controller.runCell(cell.id);
    expect(cell.state, NotebookCellState.running);
    final restored = NotebookDocument.fromJson(
      jsonDecode(jsonEncode(document.toJson())) as Map<String, dynamic>,
    );
    expect(restored.cells.single.state, NotebookCellState.idle);

    final reopened = _controller(restored, _FakeKernel());
    expect(reopened.busy, isFalse);
    expect(reopened.canRun, isTrue);
    reopened.dispose();

    // A document handed to replaceDocument with a transient state is also
    // normalised: the old execution was invalidated with the replacement.
    final replacement = NotebookDocument.empty();
    replacement.cells.first.state = NotebookCellState.running;
    controller.replaceDocument(replacement);
    expect(replacement.cells.first.state, NotebookCellState.idle);
    expect(controller.busy, isFalse);

    kernel.complete('1 + 1');
    await run;
    controller.dispose();
  });

  test('editing a running cell discards the superseded result', () async {
    final document = NotebookDocument.empty();
    final cell = document.cells.first;
    document.setSource(cell, '1 + 1');
    final kernel = _DeferredKernel();
    final controller = _controller(document, kernel);

    final run = controller.runCell(cell.id);
    expect(cell.state, NotebookCellState.running);
    expect(kernel.calls, hasLength(1));

    controller.updateSource(cell.id, '1 + 2');
    // The superseded run must stop showing as busy before the old answer lands.
    expect(cell.state, NotebookCellState.edited);
    expect(controller.busy, isFalse);

    kernel.complete('1 + 1');
    await run;
    expect(cell.source, '1 + 2');
    expect(cell.state, NotebookCellState.edited);
    expect(cell.outputs, isEmpty);
    expect(cell.executionCount, isNull);
    controller.dispose();
  });

  test('a plot cell is recognised without calling the kernel', () async {
    final document = NotebookDocument.empty();
    final first = document.cells.first;
    document.setSource(first, 'plot(sin(x), atan2(x, 1))');
    final client = _FakeKernel();
    final controller = _controller(document, client);

    await controller.runCell(first.id);
    expect(client.calls, isEmpty);
    expect(first.executionCount, 1);
    expect(first.state, NotebookCellState.ok);
    expect(first.outputs.single.result?.action, 'plot');
    expect(first.outputs.single.result?.resultExpr, isEmpty);
    expect(NotebookController.plotExpressions('plot(sin(x), atan2(x, 1))'), [
      'sin(x)',
      'atan2(x, 1)',
    ]);
    expect(NotebookController.plotExpressions('plot(x), 1'), isNull);
    expect(NotebookController.plotExpressions('plot(x, )'), isNull);
    expect(NotebookController.plotExpressions('sin(x)'), isNull);

    await controller.runCell(first.id);
    expect(first.executionCount, 2);
  });

  test('a plot cell goes stale when a variable it plots changes', () async {
    final document = NotebookDocument.empty();
    final definition = document.cells.first;
    document.setSource(definition, 'a := 2');
    final plot = _add(document, 'plot(a*x, 1)');
    final client = _FakeKernel();
    final controller = _controller(document, client);

    await controller.runCell(definition.id);
    await controller.runCell(plot.id);
    expect(plot.state, NotebookCellState.ok);
    expect(controller.hasStaleCells, isFalse);

    controller.updateSource(definition.id, 'a := 5');
    await controller.runCell(definition.id);
    expect(controller.isStale(plot), isTrue);
    expect(plot.state, NotebookCellState.stale);

    await controller.runStaleCells();
    expect(plot.state, NotebookCellState.ok);
    expect(plot.executionCount, 4);
  });

  test(
    'sample forwards an explicit plot domain and rejects an empty one',
    () async {
      final document = NotebookDocument.empty();
      final client = _FakeKernel();
      final controller = _controller(document, client);

      final sampled = await controller.sample('sin(x)', xmin: -2, xmax: 5);
      expect(sampled, isNotNull);
      expect(client.sampleCalls, hasLength(1));
      expect(client.sampleCalls.single.expression, 'sin(x)');
      expect(client.sampleCalls.single.xmin, -2);
      expect(client.sampleCalls.single.xmax, 5);

      expect(await controller.sample('sin(x)', xmin: 5, xmax: 5), isNull);
      expect(
        await controller.sample('sin(x)', xmin: double.infinity, xmax: 5),
        isNull,
      );
      expect(client.sampleCalls, hasLength(1));
    },
  );

  test('session history is capped and Out lookup stays constant-time', () {
    final session = NotebookSession();
    for (var i = 1; i <= 510; i++) {
      session.record(
        NotebookHistoryEntry(executionCount: i, cellId: 'c$i', source: '$i'),
      );
    }
    expect(session.history, hasLength(NotebookSession.maxHistory));
    expect(session.history.first.executionCount, 11);
    expect(session.entryFor(10), isNull);
    expect(session.entryFor(11)?.source, '11');
    expect(session.entryFor(510)?.cellId, 'c510');

    session.reset();
    expect(session.history, isEmpty);
    expect(session.entryFor(510), isNull);
  });

  test('Out dependencies survive a document round-trip', () {
    final document = NotebookDocument.empty();
    final cell = document.cells.first;
    cell.outDependencies = {4: 'producer'};
    final restored = NotebookDocument.fromJson(
      jsonDecode(jsonEncode(document.toJson())) as Map<String, dynamic>,
    );
    expect(restored.cells.first.outDependencies, {4: 'producer'});
  });

  test('a multi-line matrix literal keeps its row breaks', () {
    expect(
      NativeKernelClient.matrixLiteralPayload('[[1, 2],\n [3, 4]]'),
      '1, 2;3, 4',
    );
    expect(
      NativeKernelClient.matrixLiteralPayload('[[1, 2]\n[3, 4]]'),
      '1, 2;3, 4',
    );
    expect(
      NativeKernelClient.matrixLiteralPayload('1, 2\n3, 4'),
      '1, 2;3, 4',
    );
  });

  test('a matrix result becomes a table and a number does not', () {
    KernelResult parse(Object? ir) => KernelResult.parse(
      jsonEncode({
        'ok': true,
        'result_expr': '[[1, 2], [3, 4]]',
        'result_latex': '',
        'result_ir': ir,
      }),
    );

    final matrix = parse({
      'kind': 'list',
      'args': [
        {
          'kind': 'list',
          'args': [
            {'kind': 'number', 'value': 1},
            {'kind': 'number', 'value': 2},
          ],
        },
        {
          'kind': 'list',
          'args': [
            {'kind': 'number', 'value': 3},
            {'kind': 'number', 'value': 4},
          ],
        },
      ],
    });
    expect(matrix.matrixRows, [
      ['1', '2'],
      ['3', '4'],
    ]);

    expect(parse({'kind': 'number', 'value': 7}).matrixRows, isNull);
    expect(parse(null).matrixRows, isNull);
  });

  test('the store saves, autosaves and restores a notebook', () async {
    final storage = MemoryNotebookStorage();
    final store = NotebookStore(storage);
    final document = NotebookDocument.empty();
    document.setSource(document.cells.first, 'a := 2');
    _add(document, 'a + 1');

    final saved = await store.save(name: 'Algebra', document: document);
    expect(saved.name, 'Algebra');
    expect(store.saved, hasLength(1));

    // A second store over the same bytes is what a relaunch sees.
    final reading = NotebookStore(storage);
    await reading.load();
    expect(reading.saved, hasLength(1));
    expect(reading.saved.single.name, 'Algebra');
    expect(reading.saved.single.document.cells, hasLength(2));
    expect(reading.autosaveDocument?.cells.last.source, 'a + 1');
    expect(reading.autosaveId, saved.id);
    expect(reading.autosaveName, 'Algebra');

    await reading.delete(saved.id);
    expect(reading.saved, isEmpty);
  });

  group('Android notebook migration', () {
    late Directory temp;

    setUp(() async {
      temp = await Directory.systemTemp.createTemp('infinit-notebook-test-');
    });

    tearDown(() async {
      if (await temp.exists()) await temp.delete(recursive: true);
    });

    test('migrates the legacy preference into filesDir once', () async {
      final file = File('${temp.path}/notebooks.json');
      final legacy = jsonEncode({
        'schema': NotebookStore.storageSchema,
        'saved': <Object>[],
        'autosave': NotebookDocument.empty().toJson(),
      });
      var legacyReads = 0;
      var cleared = 0;
      final storage = AndroidNotebookStorage(
        file: file,
        readLegacy: () async {
          legacyReads++;
          return legacy;
        },
        clearLegacy: () async {
          cleared++;
        },
      );

      expect(await storage.read(), legacy);
      expect(await file.readAsString(), legacy);
      expect(legacyReads, 1);
      expect(cleared, 1);

      final reading = NotebookStore(storage);
      await reading.load();
      expect(reading.autosaveDocument, isNotNull);

      final restarted = AndroidNotebookStorage(
        file: file,
        readLegacy: () async {
          legacyReads++;
          return '{"schema":"other"}';
        },
        clearLegacy: () async {},
      );
      expect(await restarted.read(), legacy);
      expect(legacyReads, 1);
    });

    test('keeps the legacy preference when the file write fails', () async {
      final blocker = File('${temp.path}/blocker');
      await blocker.writeAsString('not a directory');
      final file = File('${blocker.path}/notebooks.json');
      const legacy = '{"schema":"infinit.notebook-store/1","saved":[]}';
      var cleared = false;
      final storage = AndroidNotebookStorage(
        file: file,
        readLegacy: () async => legacy,
        clearLegacy: () async {
          cleared = true;
        },
      );

      expect(await storage.read(), legacy);
      expect(cleared, isFalse);
      expect(await file.exists(), isFalse);
    });

    test('an existing file is not overwritten by the legacy blob', () async {
      final file = File('${temp.path}/notebooks.json');
      const existing = '{"schema":"infinit.notebook-store/1","saved":[]}';
      await file.writeAsString(existing);
      var legacyReads = 0;
      final storage = AndroidNotebookStorage(
        file: file,
        readLegacy: () async {
          legacyReads++;
          return '{"schema":"other"}';
        },
        clearLegacy: () async {},
      );

      expect(await storage.read(), existing);
      expect(await file.readAsString(), existing);
      expect(legacyReads, 0);
    });
  });

  test(
    'workspace restores the autosave and appends a seed beside it',
    () async {
      final storage = MemoryNotebookStorage();
      final store = NotebookStore(storage);
      final original = NotebookDocument.empty();
      original.setSource(original.cells.first, 'a := 2');
      _add(original, 'a + 1');
      final saved = await store.save(name: 'Algebra', document: original);

      final client = _FakeKernel();
      final workspace = NotebookWorkspace(
        l10n: _l10n,
        store: NotebookStore(storage),
        client: client,
      );

      // A seed can arrive before the store finishes loading; it must wait for
      // the restore and append instead of replacing the saved cells.
      await workspace.appendSeed('x^2');
      expect(workspace.controller.cells.map((cell) => cell.source).toList(), [
        'a := 2',
        'a + 1',
        'x^2',
      ]);
      expect(workspace.savedId, saved.id);
      expect(workspace.savedName, 'Algebra');
      expect(client.calls.single.expression, 'x^2');

      workspace.dispose();
      await Future<void>.delayed(Duration.zero);
      final reading = NotebookStore(storage);
      await reading.load();
      expect(
        reading.autosaveDocument!.cells.map((cell) => cell.source).toList(),
        ['a := 2', 'a + 1', 'x^2'],
      );
      expect(reading.autosaveId, saved.id);
      expect(reading.autosaveName, 'Algebra');
    },
  );

  test('workspace reuses the blank cell for its first seed', () async {
    final workspace = NotebookWorkspace(
      l10n: _l10n,
      store: NotebookStore.memory(),
      client: _FakeKernel(),
    );

    await workspace.appendSeed('sin(x)');
    expect(workspace.controller.cells, hasLength(1));
    expect(workspace.controller.cells.single.source, 'sin(x)');
    workspace.dispose();
  });

  test(
    'workspace autosaves source edits even when the page stays quiet',
    () async {
      final storage = MemoryNotebookStorage();
      final workspace = NotebookWorkspace(
        l10n: _l10n,
        store: NotebookStore(storage),
        client: _FakeKernel(),
      );
      await workspace.ensureLoaded();
      final first = workspace.controller.cells.first.id;
      workspace.controller.updateSource(first, 'x');
      await Future<void>.delayed(const Duration(milliseconds: 1000));
      var pageNotifications = 0;
      workspace.addListener(() => pageNotifications++);

      workspace.controller.updateSource(first, 'x + 1');
      expect(pageNotifications, 0);

      await Future<void>.delayed(const Duration(milliseconds: 1100));
      final reading = NotebookStore(storage);
      await reading.load();
      expect(reading.autosaveDocument?.cells.first.source, 'x + 1');
      workspace.dispose();
    },
  );

  test('export and import round-trip the documented schema', () async {
    final store = NotebookStore.memory();
    final document = NotebookDocument.empty();
    document.setSource(document.cells.first, r'$x^2$ is the note');
    document.setKind(document.cells.first, NotebookCellKind.markdown);

    final raw = store.export(document);
    final copy = store.import(raw);
    expect(copy.cells.single.isMarkdown, isTrue);
    expect(copy.cells.single.source, r'$x^2$ is the note');

    expect(
      () => store.import('{"schema":"other/1","cells":[{"id":"c1"}]}'),
      throwsA(isA<NotebookFormatException>()),
    );
    expect(
      () => store.import('not json'),
      throwsA(isA<NotebookFormatException>()),
    );
    expect(
      () => store.import('{"schema":"infinit.notebook/1","cells":[]}'),
      throwsA(isA<NotebookFormatException>()),
    );
  });

  test('import rejects malformed cells instead of throwing type errors', () {
    final store = NotebookStore.memory();
    String doc(List<Map<String, Object?>> cells) => jsonEncode({
      'schema': NotebookDocument.schemaVersion,
      'cells': cells,
    });

    expect(
      () => store.import(doc([{'cell_type': 'code', 'source': 'x'}])),
      throwsA(isA<NotebookFormatException>()),
    );
    expect(
      () => store.import(
        doc([
          {'id': '', 'cell_type': 'code', 'source': 'x'},
        ]),
      ),
      throwsA(isA<NotebookFormatException>()),
    );
    expect(
      () => store.import(
        doc([
          {'id': 'c1', 'cell_type': 'code', 'source': 'x'},
          {'id': 'c1', 'cell_type': 'code', 'source': 'y'},
        ]),
      ),
      throwsA(isA<NotebookFormatException>()),
    );
    expect(
      () => store.import(
        doc([
          {'id': 'c1', 'source_revision': 'bad'},
        ]),
      ),
      throwsA(isA<NotebookFormatException>()),
    );
    expect(
      () => store.import(
        doc([
          {
            'id': 'c1',
            'execution_count': 'bad',
          },
        ]),
      ),
      throwsA(isA<NotebookFormatException>()),
    );
    expect(
      () => store.import(
        doc([
          {
            'id': 'c1',
            'stamp': {'version': 'bad', 'digest': 'x'},
          },
        ]),
      ),
      throwsA(isA<NotebookFormatException>()),
    );
    expect(
      () => store.import(
        doc([
          {
            'id': 'c1',
            'outputs': [
              {
                'output_type': 'note',
                'stamp': {'version': 'bad'},
              },
            ],
          },
        ]),
      ),
      throwsA(isA<NotebookFormatException>()),
    );
  });

  test('a loaded document repairs missing and duplicate cell ids', () {
    final document = NotebookDocument.fromJson({
      'schema': NotebookDocument.schemaVersion,
      'revision': 'bad',
      'cells': [
        {
          'id': '',
          'cell_type': 'code',
          'source': 'a',
          'source_revision': 'bad',
          'execution_count': 'bad',
          'stamp': {'version': 'bad', 'digest': 1},
        },
        {'id': 'c1', 'source': 'b'},
        {'id': 'c1', 'source': 'c'},
      ],
    });
    expect(document.cells, hasLength(3));
    final ids = document.cells.map((cell) => cell.id).toList();
    expect(ids.every((id) => id.isNotEmpty), isTrue);
    expect(ids.toSet(), hasLength(3));
    expect(document.revision, 0);
    expect(document.cells.first.sourceRevision, 0);
    expect(document.cells.first.executionCount, isNull);
    expect(document.cells.first.producedUnder?.version, 0);
  });

  test('an explicit save keeps edits typed during the write dirty', () async {
    final storage = MemoryNotebookStorage();
    final store = NotebookStore(storage);
    final workspace = NotebookWorkspace(
      l10n: _l10n,
      store: store,
      client: _FakeKernel(),
    );
    addTearDown(workspace.dispose);
    await workspace.ensureLoaded();
    final cellId = workspace.controller.cells.first.id;
    workspace.controller.updateSource(cellId, 'x');
    final epoch = workspace.documentEpoch;
    final saved = await store.save(
      name: 'Algebra',
      document: workspace.controller.document,
    );
    // The reader keeps typing while the explicit save is in flight.
    workspace.controller.updateSource(cellId, 'x + 1');
    workspace.markSaved(saved, epoch: epoch);

    await Future<void>.delayed(const Duration(milliseconds: 1100));
    final reading = NotebookStore(storage);
    await reading.load();
    expect(reading.autosaveDocument?.cells.first.source, 'x + 1');
    expect(reading.autosaveId, saved.id);
  });

  test('a save finishing after New does not rebind the new notebook', () async {
    final storage = MemoryNotebookStorage();
    final store = NotebookStore(storage);
    final workspace = NotebookWorkspace(
      l10n: _l10n,
      store: store,
      client: _FakeKernel(),
    );
    addTearDown(workspace.dispose);
    await workspace.ensureLoaded();
    workspace.controller.updateSource(
      workspace.controller.cells.first.id,
      'old expression',
    );
    final epoch = workspace.documentEpoch;
    final saved = await store.save(
      name: 'Old',
      document: workspace.controller.document,
    );

    workspace.replaceDocument(NotebookDocument.empty());
    workspace.markSaved(saved, epoch: epoch);

    expect(workspace.savedId, isNull);
    expect(workspace.savedName, isNull);
  });

  test('a failed autosave is swallowed and retried on the next edit', () async {
    final storage = _FlakyNotebookStorage(failuresLeft: 1);
    final workspace = NotebookWorkspace(
      l10n: _l10n,
      store: NotebookStore(storage),
      client: _FakeKernel(),
    );
    addTearDown(workspace.dispose);
    await workspace.ensureLoaded();
    final cellId = workspace.controller.cells.first.id;
    workspace.controller.updateSource(cellId, 'x');
    await Future<void>.delayed(const Duration(milliseconds: 1000));
    expect(storage.writes, 1);
    expect(storage.data, isNull);

    workspace.controller.updateSource(cellId, 'x + 1');
    await Future<void>.delayed(const Duration(milliseconds: 1000));
    expect(storage.writes, 2);
    final reading = NotebookStore(storage);
    await reading.load();
    expect(reading.autosaveDocument?.cells.first.source, 'x + 1');
  });

  test('the HTML export escapes text and keeps formulas', () {
    final document = NotebookDocument.empty();
    final note = document.cells.first;
    document.setSource(note, '# Title\n\nA <b>tag</b> and \$x^2\$.');
    document.setKind(note, NotebookCellKind.markdown);
    final code = _add(document, 'a + 1');
    code.executionCount = 4;
    code.outputs = [
      NotebookOutput.result(
        KernelResult.parse(
          jsonEncode({
            'ok': true,
            'result_expr': 'a + 1',
            'result_latex': 'a + 1',
          }),
        ),
      ),
    ];

    final html = notebookToHtml(document, title: 'My <notes>', language: 'en');
    expect(html, contains('<title>My &lt;notes&gt;</title>'));
    expect(html, contains('<h1>Title</h1>'));
    expect(html, contains('&lt;b&gt;tag&lt;/b&gt;'));
    expect(html, contains('<pre class="source">a + 1</pre>'));
    expect(html, contains(r'$$a + 1$$'));
    expect(html, contains('In [4]'));
    expect(html, contains('dir="ltr"'));
  });

  test('starter templates build editable offline cells', () {
    final l10n = L10n(const Locale('en'));
    final blank = buildNotebookTemplate(l10n, NotebookTemplate.blank);
    expect(blank.cells, hasLength(1));
    expect(blank.cells.first.source, isEmpty);

    final calculus = buildNotebookTemplate(l10n, NotebookTemplate.calculus);
    expect(calculus.cells.first.isMarkdown, isTrue);
    expect(calculus.cells.first.source, '# Calculus exploration');
    expect(
      calculus.cells.skip(1).map((cell) => cell.source),
      contains('integral(x^2, x, 0, 1)'),
    );

    final ode = buildNotebookTemplate(l10n, NotebookTemplate.ode);
    expect(ode.cells.last.source, "y' + 2*y = exp(x)");
    final linalg = buildNotebookTemplate(l10n, NotebookTemplate.linalg);
    expect(linalg.cells.last.source, '[[1, 2], [3, 4]]');
    final probability = buildNotebookTemplate(
      l10n,
      NotebookTemplate.probability,
    );
    expect(probability.cells.last.source, 'norm_cdf(1)');
  });

  test('the LaTeX export escapes notes and keeps code and answers', () {
    final document = NotebookDocument.empty();
    final note = document.cells.first;
    document.setSource(note, '# Notes\n\nUse \$x^2\$ & 50%_rate.');
    document.setKind(note, NotebookCellKind.markdown);
    final code = _add(document, 'a + 1');
    code.executionCount = 4;
    code.outputs = [
      NotebookOutput.result(
        KernelResult.parse(
          jsonEncode({
            'ok': true,
            'result_expr': 'a + 1',
            'result_latex': 'a + 1',
            'steps': [
              {
                'title': 'Simplify',
                'latex': 'a + 1 = 1 + a',
                'note': 'Commutativity',
                'rule_id': 'r1',
              },
            ],
          }),
        ),
      ),
    ];

    final tex = notebookToLatex(document, title: 'My notes');
    expect(tex, contains(r'\documentclass{article}'));
    expect(tex, contains(r'\title{My notes}'));
    expect(tex, isNot(contains('xepersian')));
    expect(tex, contains(r'\section*{Notes}'));
    expect(tex, contains(r'Use $x^2$ \& 50\%\_rate.'));
    expect(tex, contains('\\begin{verbatim}\na + 1\n\\end{verbatim}'));
    expect(tex, contains(r'\textbf{Out [4]}'));
    expect(tex, contains(r'\['));
    expect(tex, contains('a + 1 = 1 + a'));

    final fa = notebookToLatex(document, title: 'یادداشت', rightToLeft: true);
    expect(fa, contains(r'\usepackage{xepersian}'));
    expect(fa, contains(r'\settextfont{Vazirmatn}'));
  });

  test('error recovery suggests definitions and ODE examples', () {
    expect(NotebookController.nearbyExample('a := 1 +'), 'a := 5');
    expect(
      NotebookController.nearbyExample('g(x) := x^2 +'),
      'g(x) := x^2 + 1',
    );
    expect(
      NotebookController.nearbyExample("y' + 2*y = "),
      "y' + 2*y = exp(x)",
    );
    expect(
      NotebookController.nearbyExample('dsolve(x^2)'),
      "y' + 2*y = exp(x)",
    );
    expect(NotebookController.nearbyExample('diff(x^2'), 'diff(x^3*sin(x), x)');
  });

  test('the Markdown export keeps notes, code, and answers', () {
    final document = NotebookDocument.empty();
    final note = document.cells.first;
    document.setSource(note, '# Notes\n\nUse \$x^2\$.');
    document.setKind(note, NotebookCellKind.markdown);
    final code = _add(document, 'a + 1');
    code.executionCount = 4;
    code.outputs = [
      NotebookOutput.result(
        KernelResult.parse(
          jsonEncode({
            'ok': true,
            'result_expr': 'a + 1',
            'result_latex': 'a + 1',
          }),
        ),
      ),
    ];

    final markdown = notebookToMarkdown(document, title: 'My notes');
    expect(markdown, startsWith('# My notes\n'));
    expect(markdown, contains('# Notes\n\nUse \$x^2\$.'));
    expect(markdown, contains('```infinit\na + 1\n```'));
    expect(markdown, contains('**Out [4]**'));
    expect(markdown, contains('> a + 1'));
  });

  test('single-cell Markdown, JSON and text exports stay self-contained', () {
    final document = NotebookDocument.empty();
    final note = document.cells.first;
    document.setSource(note, '# Notes\n\nUse \$x^2\$.');
    document.setKind(note, NotebookCellKind.markdown);
    expect(notebookCellToMarkdown(note), '# Notes\n\nUse \$x^2\$.\n');
    expect(notebookCellToText(note), '# Notes\n\nUse \$x^2\$.\n');
    expect(notebookCellToJson(note), contains('"cell_type": "markdown"'));

    final code = _add(document, 'a + 1');
    code.executionCount = 4;
    code.outputs = [
      NotebookOutput.result(
        KernelResult.parse(
          jsonEncode({
            'ok': true,
            'result_expr': 'a + 1',
            'result_latex': 'a + 1',
            'steps': [
              {
                'title': 'Simplify',
                'latex': 'a + 1 = 1 + a',
                'note': 'Commutativity',
                'rule_id': 'r1',
              },
            ],
          }),
        ),
      ),
    ];
    final markdown = notebookCellToMarkdown(code);
    expect(markdown, contains('```infinit\na + 1\n```'));
    expect(markdown, contains('**Out [4]**'));
    expect(markdown, contains('> a + 1'));

    final text = notebookCellToText(code);
    expect(text, contains('a + 1'));
    expect(text, contains('Out [4]:'));
    expect(text, contains('a + 1 = 1 + a — Commutativity'));
    expect(text, isNot(contains('```')));

    final json = jsonDecode(notebookCellToJson(code)) as Map<String, dynamic>;
    expect(json['cell_type'], 'code');
    expect(json['source'], 'a + 1');
    expect(json['execution_count'], 4);
    expect(json['outputs'], hasLength(1));
  });

  test('a kernel result keeps set, roots and rule ids', () {
    final result = KernelResult.parse(
      jsonEncode({
        'ok': true,
        'engine': 'calc_kernel/2',
        'action': 'solve',
        'kind': 'solve',
        'variable': 'x',
        'closed_form': true,
        'numeric_only': false,
        'result_expr': '\\{-2,\\ 2\\}',
        'result_latex': '\\{-2,\\ 2\\}',
        'finite_solutions': ['-2', '2'],
        'finite_solutions_latex': ['-2', '2'],
        'solution_set': '\\{-2,\\ 2\\}',
        'next_actions': ['factor'],
        'steps': [
          {
            'title': 'Solve exactly',
            'latex': 'x',
            'note': '',
            'rule_id': 'solveset.exact',
          },
        ],
      }),
    );

    expect(result.finiteSolutions, ['-2', '2']);
    expect(result.solutionSet, '\\{-2,\\ 2\\}');
    expect(result.answerMath?.latex, r'-2,\quad 2');
    expect(result.steps.single.rule, 'solveset.exact');
  });

  test('an error envelope still parses', () {
    final result = KernelResult.parse(
      '{"ok":false,"diagnostic_code":"calc.bad_expression",'
      '"error":"unexpected token"}',
    );
    expect(result.ok, isFalse);
    expect(result.diagnosticCode, 'calc.bad_expression');
    expect(result.error, 'unexpected token');
    expect(result.answerMath, isNull);
  });
}

class _ErrorKernel extends _FakeKernel {
  @override
  Future<KernelResult> evaluate(
    String expression, {
    String variable = 'x',
    String lang = 'en',
    SessionEnvironment env = SessionEnvironment.empty,
  }) async => const KernelResult(
    ok: false,
    engine: 'calc_kernel/2',
    action: 'simplify',
    kind: 'simplify',
    variable: 'x',
    closedForm: false,
    numericOnly: false,
    resultExpr: '',
    resultLatex: '',
    resultIr: null,
    finiteSolutions: [],
    finiteSolutionsLatex: [],
    solutionSet: '',
    diagnosticCode: 'calc.bad_expression',
    error: 'unexpected token',
    nextActions: [],
    steps: [],
  );
}
