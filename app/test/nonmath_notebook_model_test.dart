// Non-mathematical checks of the notebook's data layer: document editing,
// templates, execution-session bookkeeping, serialization of cells/outputs,
// and the kernel result envelope parser. No math engine is invoked.
import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/features/notebook/data/notebook_templates.dart';
import 'package:infinit/src/features/notebook/model/kernel_result.dart';
import 'package:infinit/src/features/notebook/model/notebook_document.dart';
import 'package:infinit/src/features/notebook/model/notebook_session.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/shared/i18n/l10n.dart';
import 'support/locale_manifest.dart';

KernelResult _kernelResult({
  bool ok = true,
  String resultExpr = '',
  String resultLatex = '',
  List<String> finiteSolutions = const [],
  List<String> finiteSolutionsLatex = const [],
  String solutionSet = '',
  Object? resultIr,
  List<KernelStep> steps = const [],
}) => KernelResult(
  ok: ok,
  engine: 'calc_kernel/2',
  action: 'simplify',
  kind: 'simplify',
  variable: 'x',
  closedForm: true,
  numericOnly: false,
  resultExpr: resultExpr,
  resultLatex: resultLatex,
  resultIr: resultIr,
  finiteSolutions: finiteSolutions,
  finiteSolutionsLatex: finiteSolutionsLatex,
  solutionSet: solutionSet,
  diagnosticCode: '',
  error: ok ? '' : 'failed',
  nextActions: const [],
  steps: steps,
);

DefinitionCommit _var(String cell, String name, String body) =>
    DefinitionCommit(
      cellId: cell,
      name: name,
      kind: DefinitionKind.variable,
      body: body,
    );

DefinitionCommit _fn(
  String cell,
  String name,
  List<String> params,
  String body,
) => DefinitionCommit(
  cellId: cell,
  name: name,
  kind: DefinitionKind.function,
  body: body,
  parameters: params,
);

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();

  setUpAll(() async {
    I18n.instance = await I18n.load();
  });

  group('NotebookDocument', () {
    test('empty() starts with one code cell', () {
      final doc = NotebookDocument.empty();
      expect(doc.cells.length, 1);
      expect(doc.cells.first.id, 'c1');
      expect(doc.cells.first.kind, NotebookCellKind.code);
      expect(doc.cells.first.source, '');
    });
    test('empty() starts at revision one', () {
      expect(NotebookDocument.empty().revision, 1);
    });
    test('schema defaults to the notebook schema', () {
      expect(NotebookDocument.empty().schema, 'infinit.notebook/1');
    });
    test('a bare document has no cells and revision zero', () {
      final doc = NotebookDocument();
      expect(doc.cells, isEmpty);
      expect(doc.revision, 0);
      expect(doc.metadata, isEmpty);
    });
    test('addCell appends with a fresh sequential id', () {
      final doc = NotebookDocument.empty();
      final second = doc.addCell(source: 'x');
      expect(second.id, 'c2');
      expect(doc.cells.map((cell) => cell.id), ['c1', 'c2']);
    });
    test('addCell bumps the revision', () {
      final doc = NotebookDocument.empty();
      doc.addCell();
      expect(doc.revision, 2);
    });
    test('addCell records the revision as sourceRevision', () {
      final doc = NotebookDocument.empty();
      final cell = doc.addCell(source: 'x');
      expect(cell.sourceRevision, 1);
    });
    test('addCell with afterIndex inserts after that cell', () {
      final doc = NotebookDocument.empty();
      doc.addCell(source: 'b');
      doc.addCell(source: 'c');
      final inserted = doc.addCell(source: 'a', afterIndex: 0);
      expect(doc.cells.map((cell) => cell.source), ['', 'a', 'b', 'c']);
      expect(inserted.id, 'c4');
    });
    test('addCell clamps a negative afterIndex to the front', () {
      final doc = NotebookDocument.empty();
      doc.addCell(source: 'b');
      doc.addCell(source: 'a', afterIndex: -5);
      expect(doc.cells.first.source, 'a');
    });
    test('addCell clamps a huge afterIndex to the end', () {
      final doc = NotebookDocument.empty();
      doc.addCell(source: 'a', afterIndex: 999);
      expect(doc.cells.last.source, 'a');
    });
    test('addCell can create a markdown cell', () {
      final doc = NotebookDocument.empty();
      final cell = doc.addCell(
        source: '# title',
        kind: NotebookCellKind.markdown,
      );
      expect(cell.isMarkdown, isTrue);
      expect(cell.kind, NotebookCellKind.markdown);
    });
    test('insertCell inserts at an index and bumps the revision', () {
      final doc = NotebookDocument.empty();
      final cell = NotebookCell(id: 'custom', source: 'x');
      doc.insertCell(cell, 0);
      expect(doc.cells.first.id, 'custom');
      expect(doc.revision, 2);
    });
    test('insertCell clamps a large index to the end', () {
      final doc = NotebookDocument.empty();
      doc.insertCell(NotebookCell(id: 'z'), 50);
      expect(doc.cells.last.id, 'z');
    });
    test('insertCell remembers a numeric id so new ids do not collide', () {
      final doc = NotebookDocument.empty();
      doc.insertCell(NotebookCell(id: 'c9'), 0);
      expect(doc.addCell().id, 'c10');
    });
    test('removeCell removes the cell and bumps the revision', () {
      final doc = NotebookDocument.empty();
      final second = doc.addCell(source: 'b');
      final removed = doc.removeCell(second.id);
      expect(removed!.id, second.id);
      expect(doc.byId(second.id), isNull);
      expect(doc.revision, 3);
    });
    test('removeCell for an unknown id returns null without bumping', () {
      final doc = NotebookDocument.empty();
      expect(doc.removeCell('missing'), isNull);
      expect(doc.revision, 1);
    });
    test('byId finds cells and indexOf reports their position', () {
      final doc = NotebookDocument.empty();
      final second = doc.addCell(source: 'x');
      expect(doc.byId(second.id), same(second));
      expect(doc.indexOf(second.id), 1);
      expect(doc.indexOf('missing'), -1);
    });
    test('moveCell moves a cell down one slot', () {
      final doc = NotebookDocument.empty();
      doc.addCell(); // c2
      doc.addCell(); // c3
      expect(doc.moveCell('c1', 1), isTrue);
      expect(doc.cells.map((cell) => cell.id), ['c2', 'c1', 'c3']);
    });
    test('moveCell moves a cell up one slot', () {
      final doc = NotebookDocument.empty();
      doc.addCell(); // c2
      expect(doc.moveCell('c2', -1), isTrue);
      expect(doc.cells.map((cell) => cell.id), ['c2', 'c1']);
    });
    test('moveCell clamps at the top and returns false there', () {
      final doc = NotebookDocument.empty();
      doc.addCell();
      expect(doc.moveCell('c1', -1), isFalse);
    });
    test('moveCell clamps at the bottom and returns false there', () {
      final doc = NotebookDocument.empty();
      doc.addCell();
      expect(doc.moveCell('c2', 5), isFalse);
    });
    test('moveCell returns false for an unknown id', () {
      final doc = NotebookDocument.empty();
      doc.addCell();
      expect(doc.moveCell('missing', 1), isFalse);
    });
    test('moveCell returns false for delta zero', () {
      final doc = NotebookDocument.empty();
      doc.addCell();
      expect(doc.moveCell('c1', 0), isFalse);
    });
    test('moveCell returns false with a single cell', () {
      final doc = NotebookDocument.empty();
      expect(doc.moveCell('c1', 1), isFalse);
    });
    test('moveCell bumps the revision only when moving', () {
      final doc = NotebookDocument.empty();
      doc.addCell();
      final before = doc.revision;
      expect(doc.moveCell('c1', 0), isFalse);
      expect(doc.revision, before);
      expect(doc.moveCell('c1', 1), isTrue);
      expect(doc.revision, before + 1);
    });
    test('setSource returns true and bumps the revision when changed', () {
      final doc = NotebookDocument.empty();
      final cell = doc.cells.first;
      expect(doc.setSource(cell, 'a := 1'), isTrue);
      expect(cell.source, 'a := 1');
      expect(cell.sourceRevision, 2);
      expect(doc.revision, 2);
    });
    test('setSource returns false for identical text', () {
      final doc = NotebookDocument.empty();
      final cell = doc.cells.first;
      doc.setSource(cell, 'a');
      final before = doc.revision;
      expect(doc.setSource(cell, 'a'), isFalse);
      expect(doc.revision, before);
    });
    test('setKind switches a cell and bumps the revision', () {
      final doc = NotebookDocument.empty();
      final cell = doc.cells.first;
      expect(doc.setKind(cell, NotebookCellKind.markdown), isTrue);
      expect(cell.isMarkdown, isTrue);
      expect(doc.revision, 2);
    });
    test('setKind returns false for the same kind', () {
      final doc = NotebookDocument.empty();
      expect(doc.setKind(doc.cells.first, NotebookCellKind.code), isFalse);
      expect(doc.revision, 1);
    });
    test('toJson round-trips through fromJson', () {
      final doc = NotebookDocument.empty();
      final second = doc.addCell(source: 'b := 2');
      doc.setSource(doc.cells.first, 'a := 1');
      second.kind = NotebookCellKind.markdown;
      final restored = NotebookDocument.fromJson(doc.toJson());
      expect(restored.revision, doc.revision);
      expect(restored.cells.length, 2);
      expect(restored.cells.first.source, 'a := 1');
      expect(restored.cells.last.kind, NotebookCellKind.markdown);
    });
    test('fromJson restores metadata', () {
      final doc = NotebookDocument(metadata: {'author': 'reader', 'n': 2});
      final restored = NotebookDocument.fromJson(doc.toJson());
      expect(restored.metadata['author'], 'reader');
      expect(restored.metadata['n'], 2);
    });
    test('fromJson continues cell numbering after loaded cells', () {
      final restored = NotebookDocument.fromJson({
        'schema': 'infinit.notebook/1',
        'cells': [
          {'id': 'c7', 'source': 'a'},
        ],
      });
      expect(restored.addCell().id, 'c8');
    });
    test('fromJson treats a non-list cells field as empty', () {
      final restored = NotebookDocument.fromJson({'cells': 'nope'});
      expect(restored.cells, isEmpty);
    });
    test('fromJson skips non-map cell entries', () {
      final restored = NotebookDocument.fromJson({
        'cells': [
          'junk',
          {'id': 'c1', 'source': 'ok'},
        ],
      });
      expect(restored.cells.length, 1);
      expect(restored.cells.single.source, 'ok');
    });
    test('fromJson defaults an unknown cell kind to code', () {
      final restored = NotebookDocument.fromJson({
        'cells': [
          {'id': 'c1', 'cell_type': 'weird'},
        ],
      });
      expect(restored.cells.single.kind, NotebookCellKind.code);
    });
    test('fromJson defaults an unknown cell state to idle', () {
      final restored = NotebookDocument.fromJson({
        'cells': [
          {'id': 'c1', 'state': 'weird'},
        ],
      });
      expect(restored.cells.single.state, NotebookCellState.idle);
    });
    test('a fixed template builds one markdown header and body cells', () {
      final doc = buildNotebookTemplate(
        const L10n(Locale('en')),
        NotebookTemplate.calculus,
      );
      expect(doc.cells.first.kind, NotebookCellKind.markdown);
      expect(doc.cells.first.source.startsWith('# '), isTrue);
      expect(doc.cells.length, 4);
    });
    test('the blank template is one empty code cell', () {
      final doc = buildNotebookTemplate(
        const L10n(Locale('en')),
        NotebookTemplate.blank,
      );
      expect(doc.cells.length, 1);
      expect(doc.cells.single.source, '');
    });
    test('every template builds without throwing and has unique titles keys', () {
      final keys = <String>{};
      for (final template in NotebookTemplate.values) {
        keys.add(notebookTemplateTitleKey(template));
        final doc = buildNotebookTemplate(
          const L10n(Locale('en')),
          template,
        );
        expect(doc.cells, isNotEmpty);
      }
      expect(keys.length, NotebookTemplate.values.length);
    });
    test('template titles exist in all six locales', () {
      for (final template in NotebookTemplate.values) {
        final key = notebookTemplateTitleKey(template);
        for (final code in shippingLocaleCodes()) {
          final text = L10n(Locale(code)).t(key);
          expect(text, isNot(key), reason: '$code/$key');
        }
      }
    });
  });

  group('NotebookSession definitions', () {
    test('starts empty', () {
      final session = NotebookSession();
      expect(session.version, 0);
      expect(session.executionCounter, 0);
      expect(session.commitCount, 0);
      expect(session.snapshot().isEmpty, isTrue);
    });
    test('committing a variable bumps the version', () {
      final session = NotebookSession();
      session.commit(_var('c1', 'a', '2'));
      expect(session.version, 1);
      expect(session.commitCount, 1);
    });
    test('snapshot exposes committed variables', () {
      final session = NotebookSession();
      session.commit(_var('c1', 'a', '2'));
      expect(session.snapshot().variables, {'a': '2'});
      expect(session.snapshot().functions, isEmpty);
    });
    test('snapshot exposes committed functions with their parameters', () {
      final session = NotebookSession();
      session.commit(_fn('c1', 'f', ['x', 'y'], 'x + y'));
      final env = session.snapshot();
      expect(env.functions['f']!.parameters, ['x', 'y']);
      expect(env.functions['f']!.body, 'x + y');
    });
    test('a function without parameters defaults to x', () {
      final session = NotebookSession();
      session.commit(_fn('c1', 'f', [], 'x^2'));
      expect(session.snapshot().functions['f']!.parameters, ['x']);
    });
    test('a later variable replaces a same-name function', () {
      final session = NotebookSession();
      session.commit(_fn('c1', 'a', ['x'], 'x'));
      session.commit(_var('c2', 'a', '5'));
      expect(session.snapshot().variables['a'], '5');
      expect(session.snapshot().functions.containsKey('a'), isFalse);
    });
    test('a later function replaces a same-name variable', () {
      final session = NotebookSession();
      session.commit(_var('c1', 'a', '5'));
      session.commit(_fn('c2', 'a', ['x'], 'x + 1'));
      expect(session.snapshot().functions.containsKey('a'), isTrue);
      expect(session.snapshot().variables.containsKey('a'), isFalse);
    });
    test('re-committing a cell replaces its earlier commit', () {
      final session = NotebookSession();
      session.commit(_var('c1', 'a', '1'));
      session.commit(_var('c1', 'a', '2'));
      expect(session.commitCount, 1);
      expect(session.snapshot().variables['a'], '2');
    });
    test('two cells defining the same name keep the later one', () {
      final session = NotebookSession();
      session.commit(_var('c1', 'a', '1'));
      session.commit(_var('c2', 'a', '2'));
      expect(session.commitCount, 2);
      expect(session.snapshot().variables['a'], '2');
    });
    test('fingerprint reports the variable body', () {
      final session = NotebookSession();
      session.commit(_var('c1', 'a', '2'));
      expect(session.fingerprint('a'), 'v:2');
      expect(session.fingerprint('missing'), isNull);
    });
    test('fingerprint reports function parameters and body', () {
      final session = NotebookSession();
      session.commit(_fn('c1', 'f', ['x', 'y'], 'x + y'));
      expect(session.fingerprint('f'), 'f:x,y:x + y');
    });
    test('fingerprint defaults a parameterless function to x', () {
      final session = NotebookSession();
      session.commit(_fn('c1', 'f', [], 'x^2'));
      expect(session.fingerprint('f'), 'f:x:x^2');
    });
    test('fingerprint follows the latest commit for a name', () {
      final session = NotebookSession();
      session.commit(_var('c1', 'a', '2'));
      session.commit(_fn('c2', 'a', ['x'], 'x'));
      expect(session.fingerprint('a'), 'f:x:x');
    });
    test('numericVariables keeps only finite numeric definitions', () {
      final session = NotebookSession();
      session.commit(_var('c1', 'a', '2.5'));
      session.commit(_var('c2', 'b', ' 4 '));
      session.commit(_var('c3', 'c', 'x + 1'));
      session.commit(_var('c4', 'd', 'nan'));
      session.commit(_var('c5', 'e', 'inf'));
      expect(session.numericVariables(), {'a': 2.5, 'b': 4.0});
    });
    test('digest is stable and eight hex characters', () {
      final session = NotebookSession();
      session.commit(_var('c1', 'a', '2'));
      final digest = session.snapshot().digest;
      expect(digest.length, 8);
      expect(RegExp(r'^[0-9a-f]{8}$').hasMatch(digest), isTrue);
    });
    test('digest ignores commit order of independent names', () {
      final first = NotebookSession()
        ..commit(_var('c1', 'a', '1'))
        ..commit(_var('c2', 'b', '2'));
      final second = NotebookSession()
        ..commit(_var('c2', 'b', '2'))
        ..commit(_var('c1', 'a', '1'));
      expect(first.snapshot().digest, second.snapshot().digest);
    });
    test('digest changes when a value changes', () {
      final first = NotebookSession()..commit(_var('c1', 'a', '1'));
      final second = NotebookSession()..commit(_var('c1', 'a', '2'));
      expect(first.snapshot().digest, isNot(second.snapshot().digest));
    });
    test('empty environments share a deterministic digest', () {
      expect(
        SessionEnvironment.empty.digest,
        SessionEnvironment.empty.digest,
      );
    });
    test('stamp carries the session version and digest', () {
      final session = NotebookSession()..commit(_var('c1', 'a', '1'));
      final stamp = session.stamp();
      expect(stamp.version, 1);
      expect(stamp.digest, session.snapshot().digest);
    });
    test('stamps compare by value', () {
      const a = EnvironmentStamp(version: 2, digest: 'abcd');
      const b = EnvironmentStamp(version: 2, digest: 'abcd');
      const c = EnvironmentStamp(version: 3, digest: 'abcd');
      expect(a, b);
      expect(a.hashCode, b.hashCode);
      expect(a, isNot(c));
    });
    test('commitsForCell lists only that cell and a cell owns one commit', () {
      final session = NotebookSession();
      session.commit(_var('c1', 'a', '1'));
      session.commit(_fn('c2', 'f', ['x'], 'x'));
      session.commit(_var('c1', 'b', '2'));
      expect(session.commitsForCell('c1').length, 1);
      expect(session.commitsForCell('c1').single.name, 'b');
      expect(session.commitsForCell('c2').length, 1);
      expect(session.commitsForCell('nope'), isEmpty);
      expect(session.snapshot().variables, {'b': '2'});
    });
    test('commitIndexForCell mirrors the edit history', () {
      final session = NotebookSession();
      session.commit(_var('c1', 'a', '1'));
      session.commit(_var('c2', 'b', '2'));
      expect(session.commitIndexForCell('c1'), 0);
      expect(session.commitIndexForCell('c2'), 1);
      expect(session.commitIndexForCell('c3'), 2);
    });
    test('removeCell drops its commits and bumps the version', () {
      final session = NotebookSession()
        ..commit(_var('c1', 'a', '1'))
        ..commit(_var('c2', 'b', '2'));
      final removed = session.removeCell('c1');
      expect(removed.length, 1);
      expect(session.snapshot().variables.keys, ['b']);
      expect(session.version, 3);
    });
    test('removeCell for an empty cell does not bump the version', () {
      final session = NotebookSession();
      expect(session.removeCell('missing'), isEmpty);
      expect(session.version, 0);
    });
    test('restoreCell puts commits back at their index', () {
      final session = NotebookSession()
        ..commit(_var('c1', 'a', '1'))
        ..commit(_var('c3', 'c', '3'));
      session.commit(_var('c2', 'b', '2'));
      final removed = session.removeCell('c2');
      session.restoreCell(removed, index: 1);
      expect(session.commitCount, 3);
      expect(session.commitIndexForCell('c2'), 1);
    });
    test('restoreCell clamps an out-of-range index', () {
      final session = NotebookSession()..commit(_var('c1', 'a', '1'));
      session.restoreCell([_var('c2', 'b', '2')], index: 99);
      expect(session.commitIndexForCell('c2'), 1);
    });
    test('restoreCell with an empty list is a no-op', () {
      final session = NotebookSession();
      session.restoreCell(const []);
      expect(session.version, 0);
      expect(session.commitCount, 0);
    });
    test('definitions keep the latest body and insertion order', () {
      final session = NotebookSession()
        ..commit(_var('c1', 'a', '1'))
        ..commit(_var('c2', 'b', '2'))
        ..commit(_var('c3', 'a', '3'));
      final defs = session.definitions;
      expect(defs.map((d) => d.name), ['b', 'a']);
      expect(defs.last.body, '3');
    });
    test('CommittedDefinition display formats variables and functions', () {
      const variable = CommittedDefinition(
        cellId: 'c1',
        name: 'a',
        kind: DefinitionKind.variable,
        body: '2',
      );
      const fn = CommittedDefinition(
        cellId: 'c2',
        name: 'f',
        kind: DefinitionKind.function,
        body: 'x + 1',
        parameters: ['x', 'y'],
      );
      const defaultFn = CommittedDefinition(
        cellId: 'c3',
        name: 'g',
        kind: DefinitionKind.function,
        body: 'x',
      );
      expect(variable.display, 'a = 2');
      expect(fn.display, 'f(x, y) = x + 1');
      expect(defaultFn.display, 'g(x) = x');
    });
    test('DefinitionCommit display formats definitions', () {
      expect(_var('c1', 'a', '2').display, 'a := 2');
      expect(_fn('c1', 'f', ['x'], 'x^2').display, 'f(x) := x^2');
      expect(_fn('c1', 'g', [], '1').display, 'g(x) := 1');
    });
    test('allocateExecutionCount is monotonic', () {
      final session = NotebookSession();
      expect(session.allocateExecutionCount(), 1);
      expect(session.allocateExecutionCount(), 2);
      expect(session.executionCounter, 2);
    });
    test('record makes an entry available by execution count', () {
      final session = NotebookSession();
      const entry = NotebookHistoryEntry(
        executionCount: 3,
        cellId: 'c1',
        source: 'a := 1',
      );
      session.record(entry);
      expect(session.entryFor(3), same(entry));
      expect(session.history.length, 1);
    });
    test('entryFor returns null for an unknown count', () {
      expect(NotebookSession().entryFor(9), isNull);
    });
    test('history caps at 500 entries and evicts the oldest', () {
      final session = NotebookSession();
      for (var i = 1; i <= 505; i++) {
        session.record(
          NotebookHistoryEntry(executionCount: i, cellId: 'c1', source: '$i'),
        );
      }
      expect(session.history.length, NotebookSession.maxHistory);
      expect(session.entryFor(5), isNull);
      expect(session.entryFor(6), isNotNull);
      expect(session.entryFor(505), isNotNull);
    });
    test('history is exposed as an unmodifiable list', () {
      final session = NotebookSession();
      expect(
        () => session.history.add(
          const NotebookHistoryEntry(
            executionCount: 1,
            cellId: 'c1',
            source: 's',
          ),
        ),
        throwsUnsupportedError,
      );
    });
    test('reset clears commits, history and the counter', () {
      final session = NotebookSession()
        ..commit(_var('c1', 'a', '1'))
        ..record(
          const NotebookHistoryEntry(
            executionCount: 1,
            cellId: 'c1',
            source: 'a',
          ),
        )
        ..allocateExecutionCount();
      session.reset();
      expect(session.commitCount, 0);
      expect(session.history, isEmpty);
      expect(session.executionCounter, 0);
      expect(session.entryFor(1), isNull);
      expect(session.snapshot().isEmpty, isTrue);
    });
    test('reset bumps the version', () {
      final session = NotebookSession();
      session.reset();
      expect(session.version, 1);
    });
    test('SessionEnvironment toJson serializes variables and functions', () {
      final env = SessionEnvironment(
        variables: const {'a': '2'},
        functions: const {
          'f': FunctionDefinition(parameters: ['x'], body: 'x + 1'),
        },
      );
      final json = env.toJson();
      expect(json['variables'], {'a': '2'});
      expect((json['functions'] as Map)['f'], {
        'params': ['x'],
        'body': 'x + 1',
      });
    });
  });

  group('cell and output serialization', () {
    test('result output round-trips', () {
      final output = NotebookOutput.result(
        _kernelResult(resultExpr: 'x'),
        stamp: const EnvironmentStamp(version: 2, digest: 'abcd'),
      );
      final restored = NotebookOutput.fromJson(output.toJson());
      expect(restored.kind, NotebookOutputKind.result);
      expect(restored.result!.resultExpr, 'x');
      expect(restored.stamp!.version, 2);
      expect(restored.stamp!.digest, 'abcd');
    });
    test('definition output round-trips name, params and text', () {
      final output = NotebookOutput.definition(
        name: 'f',
        params: const ['x'],
        text: 'f(x) := x^2',
      );
      final restored = NotebookOutput.fromJson(output.toJson());
      expect(restored.kind, NotebookOutputKind.definition);
      expect(restored.name, 'f');
      expect(restored.params, ['x']);
      expect(restored.text, 'f(x) := x^2');
    });
    test('error output keeps the code and text', () {
      final output = NotebookOutput.error('bad', code: 'E_BAD');
      final restored = NotebookOutput.fromJson(output.toJson());
      expect(restored.kind, NotebookOutputKind.error);
      expect(restored.text, 'bad');
      expect(restored.code, 'E_BAD');
    });
    test('note output round-trips', () {
      final restored = NotebookOutput.fromJson(
        NotebookOutput.note('remember').toJson(),
      );
      expect(restored.kind, NotebookOutputKind.note);
      expect(restored.text, 'remember');
    });
    test('legacy ename maps to the error code', () {
      final restored = NotebookOutput.fromJson({
        'output_type': 'error',
        'text': 'oops',
        'ename': 'LegacyError',
      });
      expect(restored.code, 'LegacyError');
    });
    test('an unknown output type defaults to a note', () {
      final restored = NotebookOutput.fromJson({
        'output_type': 'future',
        'text': 'hi',
      });
      expect(restored.kind, NotebookOutputKind.note);
    });
    test('missing output fields default safely', () {
      final restored = NotebookOutput.fromJson(const {});
      expect(restored.kind, NotebookOutputKind.note);
      expect(restored.text, '');
      expect(restored.code, '');
      expect(restored.name, '');
      expect(restored.params, isEmpty);
      expect(restored.result, isNull);
      expect(restored.stamp, isNull);
    });
    test('a non-list params field becomes an empty list', () {
      final restored = NotebookOutput.fromJson({
        'output_type': 'definition',
        'params': 'x',
      });
      expect(restored.params, isEmpty);
    });
    test('cell round-trips all optional fields', () {
      final cell = NotebookCell(
        id: 'c4',
        kind: NotebookCellKind.markdown,
        source: '# heading',
        sourceRevision: 7,
        executionCount: 3,
        outputs: [NotebookOutput.note('n')],
        state: NotebookCellState.stale,
        producedUnder: const EnvironmentStamp(version: 2, digest: 'abcd'),
        dependencies: const {'a': 'v:1'},
        outDependencies: const {3: 'c2'},
      );
      final restored = NotebookCell.fromJson(cell.toJson());
      expect(restored.id, 'c4');
      expect(restored.kind, NotebookCellKind.markdown);
      expect(restored.source, '# heading');
      expect(restored.sourceRevision, 7);
      expect(restored.executionCount, 3);
      expect(restored.outputs.single.text, 'n');
      expect(restored.state, NotebookCellState.stale);
      expect(restored.producedUnder!.digest, 'abcd');
      expect(restored.dependencies, {'a': 'v:1'});
      expect(restored.outDependencies, {3: 'c2'});
    });
    test('unset optional cell fields are omitted from JSON', () {
      final json = NotebookCell(id: 'c1').toJson();
      expect(json.containsKey('stamp'), isFalse);
      expect(json.containsKey('dependencies'), isFalse);
      expect(json.containsKey('out_dependencies'), isFalse);
    });
    test('a null dependency map stays null after round-trip', () {
      final restored = NotebookCell.fromJson(NotebookCell(id: 'c1').toJson());
      expect(restored.dependencies, isNull);
      expect(restored.outDependencies, isNull);
      expect(restored.executionCount, isNull);
    });
    test('an empty dependency map stays empty and round-trips', () {
      final cell = NotebookCell(id: 'c1', dependencies: const {});
      final restored = NotebookCell.fromJson(cell.toJson());
      expect(restored.dependencies, isEmpty);
    });
    test('non-map output entries are skipped', () {
      final restored = NotebookCell.fromJson({
        'id': 'c1',
        'outputs': [
          'junk',
          {'output_type': 'note', 'text': 'kept'},
        ],
      });
      expect(restored.outputs.single.text, 'kept');
    });
    test('non-list outputs become an empty list', () {
      final restored = NotebookCell.fromJson({'id': 'c1', 'outputs': 'x'});
      expect(restored.outputs, isEmpty);
    });
    test('non-numeric out_dependencies entries are skipped', () {
      final restored = NotebookCell.fromJson({
        'id': 'c1',
        'out_dependencies': {'x': 'c2', '4': 'c3'},
      });
      expect(restored.outDependencies, {4: 'c3'});
    });
    test('a cell defaults sourceRevision and id when absent', () {
      final restored = NotebookCell.fromJson(const {});
      expect(restored.id, '');
      expect(restored.sourceRevision, 0);
      expect(restored.kind, NotebookCellKind.code);
      expect(restored.state, NotebookCellState.idle);
    });
    test('hasOutputs reflects the outputs list', () {
      expect(NotebookCell(id: 'c1').hasOutputs, isFalse);
      expect(
        NotebookCell(id: 'c1', outputs: [NotebookOutput.note('x')]).hasOutputs,
        isTrue,
      );
    });
  });

  group('KernelResult protocol', () {
    test('parse rejects invalid JSON with a protocol exception', () {
      expect(
        () => KernelResult.parse('{nope'),
        throwsA(isA<KernelProtocolException>()),
      );
    });
    test('parse rejects a non-object JSON payload', () {
      expect(
        () => KernelResult.parse('[1, 2]'),
        throwsA(isA<KernelProtocolException>()),
      );
    });
    test('parse rejects a JSON string payload', () {
      expect(
        () => KernelResult.parse('"text"'),
        throwsA(isA<KernelProtocolException>()),
      );
    });
    test('fromJson defaults every optional field safely', () {
      final result = KernelResult.fromJson(const {});
      expect(result.ok, isFalse);
      expect(result.engine, '');
      expect(result.action, '');
      expect(result.kind, '');
      expect(result.typeId, '');
      expect(result.variable, 'x');
      expect(result.closedForm, isTrue);
      expect(result.numericOnly, isFalse);
      expect(result.finiteSolutions, isEmpty);
      expect(result.solutionSet, '');
      expect(result.steps, isEmpty);
    });
    test('fromJson reads a complete envelope', () {
      final result = KernelResult.fromJson({
        'ok': true,
        'engine': 'calc_kernel/2',
        'action': 'solve',
        'kind': 'equation',
        'type_id': 'quadratic',
        'variable': 'y',
        'closed_form': false,
        'numeric_only': true,
        'result_expr': '1/2',
        'result_latex': r'\frac12',
        'result_ir': {'kind': 'number', 'value': '1/2'},
        'finite_solutions': ['1', null, 2],
        'finite_solutions_latex': [r'1'],
        'solution_set': '{1}',
        'diagnostic_code': 'D1',
        'error': '',
        'next_actions': ['simplify'],
      });
      expect(result.ok, isTrue);
      expect(result.typeId, 'quadratic');
      expect(result.variable, 'y');
      expect(result.closedForm, isFalse);
      expect(result.numericOnly, isTrue);
      expect(result.resultLatex, r'\frac12');
      expect(result.finiteSolutions, ['1', '2']);
      expect(result.solutionSet, '{1}');
      expect(result.nextActions, ['simplify']);
    });
    test('fromJson skips malformed step entries', () {
      final result = KernelResult.fromJson({
        'steps': [
          'junk',
          {'title': 't', 'latex': 'L', 'note': 'n', 'rule_id': 'r'},
        ],
      });
      expect(result.steps.length, 1);
      expect(result.steps.single.rule, 'r');
    });
    test('KernelStep falls back to the legacy rule field', () {
      final step = KernelStep.fromJson({'rule': 'legacy'});
      expect(step.rule, 'legacy');
      expect(step.title, '');
      expect(step.params, isEmpty);
    });
    test('KernelStep round-trips optional localized fields', () {
      const step = KernelStep(
        title: 'Title',
        latex: 'x',
        note: 'Note',
        rule: 'r1',
        titleKey: 't.key',
        noteKey: 'n.key',
        params: {'n': 2},
        noteMath: 'x^2',
      );
      final restored = KernelStep.fromJson(step.toJson());
      expect(restored.titleKey, 't.key');
      expect(restored.noteKey, 'n.key');
      expect(restored.params['n'], 2);
      expect(restored.noteMath, 'x^2');
    });
    test('KernelStep omits empty optional fields from JSON', () {
      const step = KernelStep(title: 't', latex: '', note: '', rule: 'r');
      final json = step.toJson();
      expect(json.containsKey('title_key'), isFalse);
      expect(json.containsKey('note_key'), isFalse);
      expect(json.containsKey('params'), isFalse);
      expect(json.containsKey('note_math'), isFalse);
    });
    test('toJson omits an empty type id', () {
      final json = _kernelResult(resultExpr: 'x').toJson();
      expect(json.containsKey('type_id'), isFalse);
    });
    test('result JSON round-trips', () {
      final original = _kernelResult(
        resultExpr: '1/2',
        resultLatex: r'\frac12',
        finiteSolutions: const ['1'],
        finiteSolutionsLatex: const [r'1'],
        solutionSet: '{1}',
        steps: const [
          KernelStep(title: 't', latex: 'x', note: 'n', rule: 'r'),
        ],
      );
      final restored = KernelResult.fromJson(original.toJson());
      expect(restored.resultExpr, '1/2');
      expect(restored.resultLatex, r'\frac12');
      expect(restored.finiteSolutions, ['1']);
      expect(restored.steps.single.rule, 'r');
    });
    test('answerMath prefers finite solutions', () {
      final math = _kernelResult(
        resultExpr: 'ignored',
        finiteSolutions: const ['1', '2'],
        finiteSolutionsLatex: const [r'1', r'2'],
      ).answerMath;
      expect(math!.plain, '1, 2');
      expect(math.latex, r'1,\quad 2');
    });
    test('answerMath falls back to the plain value when latex is absent', () {
      final math = _kernelResult(finiteSolutions: const ['1', '2']).answerMath;
      expect(math!.latex, r'1,\quad 2');
    });
    test('answerMath uses the result expression when no solutions exist', () {
      final math = _kernelResult(resultExpr: 'x^2').answerMath;
      expect(math!.plain, 'x^2');
      expect(math.latex, 'x^2');
    });
    test('answerMath uses result latex when available', () {
      final math = _kernelResult(
        resultExpr: 'x^2',
        resultLatex: r'x^{2}',
      ).answerMath;
      expect(math!.latex, r'x^{2}');
    });
    test('answerMath is null for an empty result', () {
      expect(_kernelResult().answerMath, isNull);
    });
    test('solutionSetMath is null when empty', () {
      expect(_kernelResult().solutionSetMath, isNull);
      final math = _kernelResult(solutionSet: '{0, 1}').solutionSetMath;
      expect(math!.plain, '{0, 1}');
    });
    test('matrixRows parses a 2x2 list-of-lists IR', () {
      final rows = _kernelResult(
        resultIr: {
          'kind': 'list',
          'args': [
            {
              'kind': 'list',
              'args': [
                {'kind': 'number', 'value': '1'},
                {'kind': 'symbol', 'name': 'x'},
              ],
            },
            {
              'kind': 'list',
              'args': [
                {'kind': 'number', 'value': '2'},
                {
                  'kind': 'list',
                  'args': [
                    {'kind': 'number', 'value': '3'},
                  ],
                },
              ],
            },
          ],
        },
      ).matrixRows;
      expect(rows, [
        ['1', 'x'],
        ['2', '[3]'],
      ]);
    });
    test('matrixRows rejects a non-map IR', () {
      expect(_kernelResult(resultIr: 'x').matrixRows, isNull);
    });
    test('matrixRows rejects a non-list IR kind', () {
      expect(
        _kernelResult(resultIr: {'kind': 'number', 'value': '1'}).matrixRows,
        isNull,
      );
    });
    test('matrixRows rejects an empty list IR', () {
      expect(
        _kernelResult(resultIr: {'kind': 'list', 'args': []}).matrixRows,
        isNull,
      );
    });
    test('matrixRows rejects a ragged row', () {
      expect(
        _kernelResult(
          resultIr: {
            'kind': 'list',
            'args': [
              {'kind': 'list', 'args': [{'kind': 'number', 'value': '1'}]},
              'junk',
            ],
          },
        ).matrixRows,
        isNull,
      );
    });
    test('matrixRows rejects a 1x1 list as a scalar', () {
      expect(
        _kernelResult(
          resultIr: {
            'kind': 'list',
            'args': [
              {
                'kind': 'list',
                'args': [
                  {'kind': 'number', 'value': '1'},
                ],
              },
            ],
          },
        ).matrixRows,
        isNull,
      );
    });
    test('actionExpression prefers the result expression', () {
      expect(
        _kernelResult(
          resultExpr: 'x^2',
          finiteSolutions: const ['1'],
        ).actionExpression,
        'x^2',
      );
    });
    test('actionExpression uses a single finite solution', () {
      expect(_kernelResult(finiteSolutions: const ['5']).actionExpression, '5');
    });
    test('actionExpression is empty without an expression', () {
      expect(_kernelResult().actionExpression, '');
    });
    test('KernelProtocolException includes its message', () {
      const error = KernelProtocolException('bad');
      expect(error.toString(), 'KernelProtocolException: bad');
    });
  });
}
