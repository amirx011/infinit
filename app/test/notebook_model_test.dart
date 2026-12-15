import 'dart:convert';

import 'package:flutter/widgets.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/features/notebook/controller/notebook_controller.dart';
import 'package:infinit/src/features/notebook/data/kernel_client.dart';
import 'package:infinit/src/features/notebook/model/kernel_result.dart';
import 'package:infinit/src/features/notebook/model/notebook_document.dart';
import 'package:infinit/src/features/notebook/model/notebook_session.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/shared/i18n/l10n.dart';

/// A client that records the environment each cell actually saw.
class _FakeKernel implements KernelClient {
  final List<({String expression, SessionEnvironment env})> calls = [];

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

const _l10n = L10n(Locale('en'));

NotebookController _controller(NotebookDocument document, _FakeKernel client) =>
    NotebookController(document: document, l10n: _l10n, client: client);

NotebookCell _add(NotebookDocument document, String source) =>
    document.addCell(source: source);

void main() {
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
        parameter: 'x',
      ),
    );
    expect(session.snapshot().variables, isEmpty);
    expect(session.snapshot().functions['a']?.body, 'x + 1');
  });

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
      // The environment changed and changed back, so the old answer needs a
      // re-run before it may call itself current again.
      expect(controller.isStale(use), isTrue);
    },
  );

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
