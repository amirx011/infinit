// Non-mathematical checks of notebook persistence and export: the saved
// notebook store, the file/Android storage adapters, markdown/text/JSON/LaTeX
// and HTML serialization for cells and documents.
import 'dart:convert';
import 'dart:io';

import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/features/notebook/data/notebook_export.dart';
import 'package:infinit/src/features/notebook/data/notebook_store.dart';
import 'package:infinit/src/features/notebook/model/kernel_result.dart';
import 'package:infinit/src/features/notebook/model/notebook_document.dart';

KernelResult _result({
  bool ok = true,
  String resultExpr = '',
  String resultLatex = '',
  String solutionSet = '',
  List<String> finiteSolutionsLatex = const [],
  String error = '',
  List<KernelStep> steps = const [],
}) => KernelResult(
  ok: ok,
  engine: 'calc_kernel/2',
  action: 'solve',
  kind: 'equation',
  variable: 'x',
  closedForm: true,
  numericOnly: false,
  resultExpr: resultExpr,
  resultLatex: resultLatex,
  resultIr: null,
  finiteSolutions: const [],
  finiteSolutionsLatex: finiteSolutionsLatex,
  solutionSet: solutionSet,
  diagnosticCode: '',
  error: error,
  nextActions: const [],
  steps: steps,
);

NotebookDocument _docWithMarkdown() {
  final doc = NotebookDocument.empty();
  doc.setSource(doc.cells.first, 'a := 1');
  doc.addCell(source: '# Heading\n\nSome **bold** text.', kind: NotebookCellKind.markdown);
  return doc;
}

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();

  group('NotebookStore load', () {
    test('memory store starts empty', () async {
      final store = NotebookStore.memory();
      await store.load();
      expect(store.saved, isEmpty);
      expect(store.autosaveDocument, isNull);
      expect(store.autosaveId, isNull);
      expect(store.autosaveName, isNull);
      expect(store.loaded, isTrue);
    });
    test('an empty stored blob keeps the store empty', () async {
      final store = NotebookStore.memory('   ');
      await store.load();
      expect(store.saved, isEmpty);
    });
    test('corrupt JSON keeps the store empty', () async {
      final store = NotebookStore.memory('{nope');
      await store.load();
      expect(store.saved, isEmpty);
    });
    test('a JSON array instead of an object is ignored', () async {
      final store = NotebookStore.memory('[]');
      await store.load();
      expect(store.saved, isEmpty);
    });
    test('a wrong storage schema is ignored', () async {
      final store = NotebookStore.memory(
        jsonEncode({
          'schema': 'other/9',
          'saved': [
            {
              'id': 'n1',
              'name': 'One',
              'document': NotebookDocument.empty().toJson(),
            },
          ],
        }),
      );
      await store.load();
      expect(store.saved, isEmpty);
    });
    test('load is idempotent and does not reread storage', () async {
      final storage = MemoryNotebookStorage();
      final store = NotebookStore(storage);
      await store.load();
      storage.data = jsonEncode({
        'schema': NotebookStore.storageSchema,
        'saved': [
          {
            'id': 'n1',
            'name': 'Later',
            'document': NotebookDocument.empty().toJson(),
          },
        ],
      });
      await store.load();
      expect(store.saved, isEmpty);
    });
    test('a saved record is restored with id, name and cells', () async {
      final doc = NotebookDocument.empty();
      doc.setSource(doc.cells.first, 'x := 4');
      final raw = jsonEncode({
        'schema': NotebookStore.storageSchema,
        'saved': [
          {
            'id': 'n1',
            'name': 'Work',
            'updated_at': '2024-05-01T10:20:30.000',
            'document': doc.toJson(),
          },
        ],
      });
      final store = NotebookStore.memory(raw);
      await store.load();
      expect(store.saved.single.id, 'n1');
      expect(store.saved.single.name, 'Work');
      expect(store.saved.single.document.cells.single.source, 'x := 4');
      expect(store.saved.single.updatedAt.year, 2024);
    });
    test('an unparseable updated_at becomes the epoch', () async {
      final raw = jsonEncode({
        'schema': NotebookStore.storageSchema,
        'saved': [
          {
            'id': 'n1',
            'name': 'Work',
            'updated_at': 'not-a-date',
            'document': NotebookDocument.empty().toJson(),
          },
        ],
      });
      final store = NotebookStore.memory(raw);
      await store.load();
      expect(store.saved.single.updatedAt.millisecondsSinceEpoch, 0);
    });
    test('records without id or name are skipped', () async {
      final raw = jsonEncode({
        'schema': NotebookStore.storageSchema,
        'saved': [
          {'name': 'No id', 'document': NotebookDocument.empty().toJson()},
          {'id': 'n2', 'document': NotebookDocument.empty().toJson()},
          {
            'id': 'n4',
            'name': null,
            'document': NotebookDocument.empty().toJson(),
          },
          {
            'id': 'n3',
            'name': 'Good',
            'document': NotebookDocument.empty().toJson(),
          },
        ],
      });
      final store = NotebookStore.memory(raw);
      await store.load();
      expect(store.saved.map((entry) => entry.id), ['n3']);
    });
    test('an empty stored name is the language-neutral untitled default', () async {
      final raw = jsonEncode({
        'schema': NotebookStore.storageSchema,
        'autosave_name': '',
        'saved': [
          {
            'id': 'n1',
            'name': '',
            'document': NotebookDocument.empty().toJson(),
          },
        ],
      });
      final store = NotebookStore.memory(raw);
      await store.load();
      expect(store.saved.single.name, isEmpty);
      expect(store.autosaveName, isEmpty);
    });
    test('records with a non-map document are skipped', () async {
      final raw = jsonEncode({
        'schema': NotebookStore.storageSchema,
        'saved': [
          {'id': 'n1', 'name': 'Bad', 'document': 'x'},
          {
            'id': 'n2',
            'name': 'Good',
            'document': NotebookDocument.empty().toJson(),
          },
        ],
      });
      final store = NotebookStore.memory(raw);
      await store.load();
      expect(store.saved.map((entry) => entry.id), ['n2']);
    });
    test('non-map list entries are skipped', () async {
      final raw = jsonEncode({
        'schema': NotebookStore.storageSchema,
        'saved': [
          'junk',
          7,
          {
            'id': 'n1',
            'name': 'Good',
            'document': NotebookDocument.empty().toJson(),
          },
        ],
      });
      final store = NotebookStore.memory(raw);
      await store.load();
      expect(store.saved.length, 1);
    });
    test('a non-list saved field is ignored', () async {
      final store = NotebookStore.memory(
        jsonEncode({'schema': NotebookStore.storageSchema, 'saved': {}}),
      );
      await store.load();
      expect(store.saved, isEmpty);
    });
    test('autosave document and identity are restored', () async {
      final doc = NotebookDocument.empty();
      doc.setSource(doc.cells.first, 'y := 2');
      final raw = jsonEncode({
        'schema': NotebookStore.storageSchema,
        'autosave': doc.toJson(),
        'autosave_id': 'n7',
        'autosave_name': 'Draft',
        'saved': const [],
      });
      final store = NotebookStore.memory(raw);
      await store.load();
      expect(store.autosaveDocument!.cells.single.source, 'y := 2');
      expect(store.autosaveId, 'n7');
      expect(store.autosaveName, 'Draft');
    });
    test('a non-map autosave is ignored', () async {
      final store = NotebookStore.memory(
        jsonEncode({
          'schema': NotebookStore.storageSchema,
          'autosave': 'draft',
          'autosave_id': 'n1',
        }),
      );
      await store.load();
      expect(store.autosaveDocument, isNull);
      expect(store.autosaveId, 'n1');
    });
    test('saved list is unmodifiable', () async {
      final store = NotebookStore.memory();
      await store.load();
      expect(
        () => store.saved.add(
          SavedNotebook(
            id: 'x',
            name: 'x',
            updatedAt: DateTime(2024),
            document: NotebookDocument.empty(),
          ),
        ),
        throwsUnsupportedError,
      );
    });
  });

  group('NotebookStore save/autosave/delete', () {
    test('save assigns an id starting with n', () async {
      final store = NotebookStore.memory();
      await store.load();
      final saved = await store.save(
        name: ' First ',
        document: NotebookDocument.empty(),
      );
      expect(saved.id, startsWith('n'));
      expect(saved.name, 'First');
      expect(store.saved.single.id, saved.id);
    });
    test('save replaces an existing record in place', () async {
      final store = NotebookStore.memory();
      await store.load();
      final first = await store.save(
        name: 'A',
        document: NotebookDocument.empty(),
      );
      await store.save(
        name: 'B',
        document: NotebookDocument.empty(),
      );
      final updated = await store.save(
        id: first.id,
        name: 'A2',
        document: NotebookDocument.empty(),
      );
      expect(updated.id, first.id);
      expect(store.saved.length, 2);
      expect(store.saved.firstWhere((entry) => entry.id == first.id).name, 'A2');
    });
    test('save copies the document into the record and autosave', () async {
      final store = NotebookStore.memory();
      await store.load();
      final doc = NotebookDocument.empty();
      doc.setSource(doc.cells.first, 'z := 9');
      final saved = await store.save(name: 'Z', document: doc);
      doc.setSource(doc.cells.first, 'z := 10');
      expect(saved.document.cells.single.source, 'z := 9');
      expect(store.autosaveDocument!.cells.single.source, 'z := 9');
    });
    test('save sets autosave identity to the record', () async {
      final store = NotebookStore.memory();
      await store.load();
      final saved = await store.save(
        name: 'Draft',
        document: NotebookDocument.empty(),
      );
      expect(store.autosaveId, saved.id);
      expect(store.autosaveName, 'Draft');
    });
    test('two saves get distinct ids', () async {
      final store = NotebookStore.memory();
      await store.load();
      final a = await store.save(name: 'A', document: NotebookDocument.empty());
      final b = await store.save(name: 'B', document: NotebookDocument.empty());
      expect(a.id, isNot(b.id));
    });
    test('records persist and reload in order', () async {
      final storage = MemoryNotebookStorage();
      final store = NotebookStore(storage);
      await store.load();
      await store.save(name: 'A', document: NotebookDocument.empty());
      await store.save(name: 'B', document: NotebookDocument.empty());
      final second = NotebookStore(storage);
      await second.load();
      expect(second.saved.map((entry) => entry.name), ['B', 'A']);
    });
    test('autosave without a saved id persists the working document', () async {
      final storage = MemoryNotebookStorage();
      final store = NotebookStore(storage);
      await store.load();
      final doc = NotebookDocument.empty();
      doc.setSource(doc.cells.first, 'w := 1');
      await store.autosave(doc, name: 'Untitled');
      final second = NotebookStore(storage);
      await second.load();
      expect(second.autosaveDocument!.cells.single.source, 'w := 1');
      expect(second.autosaveId, isNull);
      expect(second.autosaveName, 'Untitled');
    });
    test('autosave with a saved id updates the record in place', () async {
      final store = NotebookStore.memory();
      await store.load();
      final saved = await store.save(
        name: 'A',
        document: NotebookDocument.empty(),
      );
      final doc = NotebookDocument.empty();
      doc.setSource(doc.cells.first, 'updated := 2');
      await store.autosave(doc, savedId: saved.id, name: ' Renamed ');
      expect(store.saved.single.name, 'Renamed');
      expect(store.saved.single.document.cells.single.source, 'updated := 2');
      expect(store.autosaveId, saved.id);
      expect(store.autosaveName, ' Renamed ');
    });
    test('autosave with an unknown saved id keeps the saved list', () async {
      final store = NotebookStore.memory();
      await store.load();
      await store.save(name: 'A', document: NotebookDocument.empty());
      final doc = NotebookDocument.empty();
      doc.setSource(doc.cells.first, 'draft');
      await store.autosave(doc, savedId: 'missing');
      expect(store.saved.length, 1);
      expect(store.autosaveDocument!.cells.single.source, 'draft');
    });
    test('delete removes the record', () async {
      final store = NotebookStore.memory();
      await store.load();
      final saved = await store.save(
        name: 'A',
        document: NotebookDocument.empty(),
      );
      await store.delete(saved.id);
      expect(store.saved, isEmpty);
    });
    test('delete clears autosave identity for the deleted record', () async {
      final store = NotebookStore.memory();
      await store.load();
      final saved = await store.save(
        name: 'A',
        document: NotebookDocument.empty(),
      );
      await store.delete(saved.id);
      expect(store.autosaveId, isNull);
      expect(store.autosaveName, isNull);
      expect(store.autosaveDocument, isNotNull);
    });
    test('delete of another record keeps autosave identity', () async {
      final store = NotebookStore.memory();
      await store.load();
      final a = await store.save(name: 'A', document: NotebookDocument.empty());
      final b = await store.save(name: 'B', document: NotebookDocument.empty());
      await store.delete(a.id);
      expect(store.autosaveId, b.id);
    });
    test('delete persists the removal', () async {
      final storage = MemoryNotebookStorage();
      final store = NotebookStore(storage);
      await store.load();
      final saved = await store.save(
        name: 'A',
        document: NotebookDocument.empty(),
      );
      await store.delete(saved.id);
      final second = NotebookStore(storage);
      await second.load();
      expect(second.saved, isEmpty);
    });
  });

  group('NotebookStore export/import', () {
    test('export pretty-prints the document JSON', () {
      final store = NotebookStore.memory();
      final text = store.export(_docWithMarkdown());
      expect(text, contains('\n'));
      expect(text, contains('"schema": "infinit.notebook/1"'));
      expect(jsonDecode(text)['schema'], 'infinit.notebook/1');
    });
    test('import round-trips an exported document', () {
      final store = NotebookStore.memory();
      final original = _docWithMarkdown();
      final imported = store.import(store.export(original));
      expect(imported.cells.length, original.cells.length);
      expect(imported.cells.last.source, original.cells.last.source);
      expect(imported.cells.last.kind, NotebookCellKind.markdown);
    });
    test('import rejects malformed JSON', () {
      final store = NotebookStore.memory();
      expect(
        () => store.import('{bad'),
        throwsA(isA<NotebookFormatException>()),
      );
    });
    test('import rejects a JSON array', () {
      final store = NotebookStore.memory();
      expect(
        () => store.import('[]'),
        throwsA(
          isA<NotebookFormatException>().having(
            (error) => error.message,
            'message',
            contains('not an object'),
          ),
        ),
      );
    });
    test('import rejects an unknown schema', () {
      final store = NotebookStore.memory();
      final raw = jsonEncode({
        'schema': 'future/2',
        'cells': [
          {'id': 'c1', 'source': 'x'},
        ],
      });
      expect(
        () => store.import(raw),
        throwsA(
          isA<NotebookFormatException>().having(
            (error) => error.message,
            'message',
            contains('unknown schema: future/2'),
          ),
        ),
      );
    });
    test('import rejects missing cells', () {
      final store = NotebookStore.memory();
      final raw = jsonEncode({'schema': 'infinit.notebook/1'});
      expect(
        () => store.import(raw),
        throwsA(
          isA<NotebookFormatException>().having(
            (error) => error.message,
            'message',
            'notebook has no cells',
          ),
        ),
      );
    });
    test('import rejects empty cells', () {
      final store = NotebookStore.memory();
      final raw = jsonEncode({
        'schema': 'infinit.notebook/1',
        'cells': const [],
      });
      expect(
        () => store.import(raw),
        throwsA(isA<NotebookFormatException>()),
      );
    });
    test('import rejects a non-list cells field', () {
      final store = NotebookStore.memory();
      final raw = jsonEncode({
        'schema': 'infinit.notebook/1',
        'cells': {},
      });
      expect(
        () => store.import(raw),
        throwsA(isA<NotebookFormatException>()),
      );
    });
    test('NotebookFormatException string includes its message', () {
      expect(
        const NotebookFormatException('bad').toString(),
        'NotebookFormatException: bad',
      );
    });
  });

  group('Notebook storage adapters', () {
    test('MemoryNotebookStorage returns null before any write', () async {
      final storage = MemoryNotebookStorage();
      expect(await storage.read(), isNull);
    });
    test('MemoryNotebookStorage write is visible to read', () async {
      final storage = MemoryNotebookStorage();
      await storage.write('data');
      expect(await storage.read(), 'data');
      expect(storage.data, 'data');
    });
    test('MemoryNotebookStorage accepts initial bytes', () async {
      final storage = MemoryNotebookStorage('initial');
      expect(await storage.read(), 'initial');
    });

    test('FileNotebookStorage reads null when the file is absent', () async {
      final dir = await Directory.systemTemp.createTemp('infinit_store_');
      addTearDown(() => dir.delete(recursive: true));
      final storage = FileNotebookStorage(
        file: File('${dir.path}${Platform.pathSeparator}missing.json'),
      );
      expect(await storage.read(), isNull);
    });
    test('FileNotebookStorage writes and reads back', () async {
      final dir = await Directory.systemTemp.createTemp('infinit_store_');
      addTearDown(() => dir.delete(recursive: true));
      final storage = FileNotebookStorage(
        file: File('${dir.path}${Platform.pathSeparator}notebooks.json'),
      );
      await storage.write('{"a":1}');
      expect(await storage.read(), '{"a":1}');
    });
    test('FileNotebookStorage creates missing parent directories', () async {
      final dir = await Directory.systemTemp.createTemp('infinit_store_');
      addTearDown(() => dir.delete(recursive: true));
      final file = File(
        '${dir.path}${Platform.pathSeparator}nested${Platform.pathSeparator}deeper${Platform.pathSeparator}notebooks.json',
      );
      final storage = FileNotebookStorage(file: file);
      await storage.write('nested');
      expect(await file.readAsString(), 'nested');
    });
    test('FileNotebookStorage overwrites existing content', () async {
      final dir = await Directory.systemTemp.createTemp('infinit_store_');
      addTearDown(() => dir.delete(recursive: true));
      final file = File('${dir.path}${Platform.pathSeparator}n.json');
      final storage = FileNotebookStorage(file: file);
      await storage.write('first');
      await storage.write('second');
      expect(await storage.read(), 'second');
    });
    test('FileNotebookStorage leaves no temporary files behind', () async {
      final dir = await Directory.systemTemp.createTemp('infinit_store_');
      addTearDown(() => dir.delete(recursive: true));
      final file = File('${dir.path}${Platform.pathSeparator}n.json');
      final storage = FileNotebookStorage(file: file);
      await storage.write('only');
      final names = await dir.list().map((item) => item.path).toList();
      expect(names.length, 1);
      expect(names.single, endsWith('n.json'));
    });
    test('FileNotebookStorage read failure returns null', () async {
      final dir = await Directory.systemTemp.createTemp('infinit_store_');
      addTearDown(() => dir.delete(recursive: true));
      final asDirectory = Directory(
        '${dir.path}${Platform.pathSeparator}folder.json',
      );
      await asDirectory.create();
      final storage = FileNotebookStorage(file: File(asDirectory.path));
      expect(await storage.read(), isNull);
    });

    test('Android storage prefers an existing file over legacy', () async {
      final dir = await Directory.systemTemp.createTemp('infinit_android_');
      addTearDown(() => dir.delete(recursive: true));
      final file = File('${dir.path}${Platform.pathSeparator}notebooks.json');
      await file.writeAsString('existing');
      var cleared = 0;
      final storage = AndroidNotebookStorage(
        file: file,
        readLegacy: () async => 'legacy',
        clearLegacy: () async {
          cleared++;
        },
      );
      expect(await storage.read(), 'existing');
      expect(cleared, 1);
    });
    test('Android storage migrates legacy bytes into the file', () async {
      final dir = await Directory.systemTemp.createTemp('infinit_android_');
      addTearDown(() => dir.delete(recursive: true));
      final file = File('${dir.path}${Platform.pathSeparator}notebooks.json');
      var cleared = 0;
      final storage = AndroidNotebookStorage(
        file: file,
        readLegacy: () async => 'legacy-bytes',
        clearLegacy: () async {
          cleared++;
        },
      );
      expect(await storage.read(), 'legacy-bytes');
      expect(await file.readAsString(), 'legacy-bytes');
      expect(cleared, 1);
    });
    test('Android storage with no legacy data leaves the file absent', () async {
      final dir = await Directory.systemTemp.createTemp('infinit_android_');
      addTearDown(() => dir.delete(recursive: true));
      final file = File('${dir.path}${Platform.pathSeparator}notebooks.json');
      final storage = AndroidNotebookStorage(
        file: file,
        readLegacy: () async => null,
        clearLegacy: () async {},
      );
      expect(await storage.read(), isNull);
      expect(await file.exists(), isFalse);
    });
    test('Android storage ignores whitespace-only legacy data', () async {
      final dir = await Directory.systemTemp.createTemp('infinit_android_');
      addTearDown(() => dir.delete(recursive: true));
      final file = File('${dir.path}${Platform.pathSeparator}notebooks.json');
      final storage = AndroidNotebookStorage(
        file: file,
        readLegacy: () async => '   ',
        clearLegacy: () async {},
      );
      expect(await storage.read(), isNull);
    });
    test('Android storage serves legacy bytes when the write fails', () async {
      final dir = await Directory.systemTemp.createTemp('infinit_android_');
      addTearDown(() => dir.delete(recursive: true));
      final blocker = File('${dir.path}${Platform.pathSeparator}blocker');
      await blocker.writeAsString('x');
      // The parent path is a regular file, so writing notebooks.json fails.
      final target = File(
        '${blocker.path}${Platform.pathSeparator}notebooks.json',
      );
      var cleared = 0;
      final storage = AndroidNotebookStorage(
        file: target,
        readLegacy: () async => 'legacy-fallback',
        clearLegacy: () async {
          cleared++;
        },
      );
      expect(await storage.read(), 'legacy-fallback');
      expect(cleared, 0);
    });
    test('Android storage legacy check runs only once', () async {
      final dir = await Directory.systemTemp.createTemp('infinit_android_');
      addTearDown(() => dir.delete(recursive: true));
      final file = File('${dir.path}${Platform.pathSeparator}notebooks.json');
      var reads = 0;
      final storage = AndroidNotebookStorage(
        file: file,
        readLegacy: () async {
          reads++;
          return 'legacy';
        },
        clearLegacy: () async {},
      );
      await storage.read();
      await storage.write('updated');
      await storage.read();
      expect(reads, 1);
      expect(await file.readAsString(), 'updated');
    });
    test('Android storage write creates the target file', () async {
      final dir = await Directory.systemTemp.createTemp('infinit_android_');
      addTearDown(() => dir.delete(recursive: true));
      final file = File('${dir.path}${Platform.pathSeparator}notebooks.json');
      final storage = AndroidNotebookStorage(
        file: file,
        readLegacy: () async => null,
        clearLegacy: () async {},
      );
      await storage.write('written');
      expect(await storage.read(), 'written');
    });
    test('Android storage tolerates a failing legacy cleanup', () async {
      final dir = await Directory.systemTemp.createTemp('infinit_android_');
      addTearDown(() => dir.delete(recursive: true));
      final file = File('${dir.path}${Platform.pathSeparator}notebooks.json');
      await file.writeAsString('existing');
      final storage = AndroidNotebookStorage(
        file: file,
        readLegacy: () async => null,
        clearLegacy: () async => throw StateError('channel down'),
      );
      expect(await storage.read(), 'existing');
    });
  });

  group('markdown export', () {
    test('empty document with empty title exports empty text', () {
      final doc = NotebookDocument();
      expect(notebookToMarkdown(doc, title: '  '), '');
    });
    test('title is rendered as a level-one heading', () {
      final doc = NotebookDocument();
      expect(notebookToMarkdown(doc, title: ' Notes '), '# Notes\n');
    });
    test('empty cells are skipped', () {
      final doc = NotebookDocument();
      doc.addCell(source: '   ');
      expect(notebookToMarkdown(doc, title: ''), '');
    });
    test('code cells become infinit fenced blocks', () {
      final doc = NotebookDocument.empty();
      doc.setSource(doc.cells.first, 'x^2');
      final text = notebookToMarkdown(doc, title: '');
      expect(text, '\n```infinit\nx^2\n```\n');
    });
    test('markdown cells stay unwrapped', () {
      final doc = NotebookDocument.empty();
      doc.setKind(doc.cells.first, NotebookCellKind.markdown);
      doc.setSource(doc.cells.first, '# Hi');
      expect(notebookToMarkdown(doc, title: ''), '\n# Hi\n');
    });
    test('outputs include the execution prompt', () {
      final cell = NotebookCell(
        id: 'c1',
        source: 'a',
        executionCount: 4,
        outputs: [NotebookOutput.note('hello')],
      );
      final text = notebookToMarkdown(NotebookDocument(cells: [cell]), title: '');
      expect(text, contains('**Out [4]**'));
      expect(text, contains('> hello'));
    });
    test('outputs without an execution count use a bare Out label', () {
      final cell = NotebookCell(
        id: 'c1',
        source: 'a',
        outputs: [NotebookOutput.note('hi')],
      );
      final text = notebookToMarkdown(NotebookDocument(cells: [cell]), title: '');
      expect(text, contains('**Out**'));
    });
    test('result output prefers the solution set', () {
      final cell = NotebookCell(
        id: 'c1',
        source: 'solve',
        outputs: [
          NotebookOutput.result(
            _result(
              resultExpr: 'x=1',
              solutionSet: '{1}',
              steps: const [
                KernelStep(title: 't', latex: 'x=1', note: 'since', rule: 'r'),
              ],
            ),
          ),
        ],
      );
      final text = notebookToMarkdown(NotebookDocument(cells: [cell]), title: '');
      expect(text, contains('> {1}'));
      expect(text, contains('> - x=1 — since'));
    });
    test('result output falls back to result latex then expression', () {
      final latexCell = NotebookCell(
        id: 'c1',
        source: 'x',
        outputs: [
          NotebookOutput.result(_result(resultExpr: 'x^2', resultLatex: 'x^{2}')),
        ],
      );
      expect(
        notebookToMarkdown(NotebookDocument(cells: [latexCell]), title: ''),
        contains('> x^{2}'),
      );
      final plainCell = NotebookCell(
        id: 'c1',
        source: 'x',
        outputs: [NotebookOutput.result(_result(resultExpr: 'x^2'))],
      );
      expect(
        notebookToMarkdown(NotebookDocument(cells: [plainCell]), title: ''),
        contains('> x^2'),
      );
    });
    test('failed result renders an error line', () {
      final cell = NotebookCell(
        id: 'c1',
        source: 'x',
        outputs: [NotebookOutput.result(_result(ok: false, error: 'boom'))],
      );
      expect(
        notebookToMarkdown(NotebookDocument(cells: [cell]), title: ''),
        contains('> **Error:** boom'),
      );
    });
    test('error output renders a blockquote error', () {
      final cell = NotebookCell(
        id: 'c1',
        source: 'x',
        outputs: [NotebookOutput.error('bad syntax')],
      );
      expect(
        notebookToMarkdown(NotebookDocument(cells: [cell]), title: ''),
        contains('> **Error:** bad syntax'),
      );
    });
    test('definition output renders a blockquote', () {
      final cell = NotebookCell(
        id: 'c1',
        source: 'x',
        outputs: [
          NotebookOutput.definition(name: 'f', params: const ['x'], text: 'f(x) := x'),
        ],
      );
      expect(
        notebookToMarkdown(NotebookDocument(cells: [cell]), title: ''),
        contains('> f(x) := x'),
      );
    });
    test('steps with only a note still render', () {
      final cell = NotebookCell(
        id: 'c1',
        source: 'x',
        outputs: [
          NotebookOutput.result(
            _result(
              resultExpr: '1',
              steps: const [
                KernelStep(title: 't', latex: '', note: 'only note', rule: 'r'),
              ],
            ),
          ),
        ],
      );
      expect(
        notebookToMarkdown(NotebookDocument(cells: [cell]), title: ''),
        contains('> - only note'),
      );
    });
    test('cells are separated by a blank line and end with one newline', () {
      final doc = _docWithMarkdown();
      final text = notebookToMarkdown(doc, title: 'T');
      expect(text, startsWith('# T\n\n```infinit'));
      expect(text.endsWith('\n'), isTrue);
      expect(text.endsWith('\n\n'), isFalse);
    });
  });

  group('single-cell exports', () {
    test('markdown for an empty cell is empty', () {
      expect(notebookCellToMarkdown(NotebookCell(id: 'c1')), '');
    });
    test('markdown for a markdown cell ends with a newline', () {
      final cell = NotebookCell(
        id: 'c1',
        kind: NotebookCellKind.markdown,
        source: '  * item  ',
      );
      expect(notebookCellToMarkdown(cell), '* item\n');
    });
    test('JSON export contains the pretty-printed cell fields', () {
      final json = notebookCellToJson(
        NotebookCell(id: 'c2', source: 'x + 1', kind: NotebookCellKind.code),
      );
      expect(json, contains('\n'));
      expect(jsonDecode(json)['id'], 'c2');
      expect(jsonDecode(json)['source'], 'x + 1');
    });
    test('text export for an empty cell is empty', () {
      expect(notebookCellToText(NotebookCell(id: 'c1')), '');
    });
    test('text export prints the source and result answer', () {
      final cell = NotebookCell(
        id: 'c1',
        source: 'solve(x=1)',
        executionCount: 2,
        outputs: [
          NotebookOutput.result(
            _result(
              resultExpr: 'x=1',
              solutionSet: '{1}',
              steps: const [
                KernelStep(title: 't', latex: 'x=1', note: 'by inspection', rule: 'r'),
              ],
            ),
          ),
        ],
      );
      final text = notebookCellToText(cell);
      expect(text, startsWith('solve(x=1)\n'));
      expect(text, contains('Out [2]:'));
      expect(text, contains('{1}'));
      expect(text, contains('x=1 — by inspection'));
    });
    test('text export prefers result latex then expression', () {
      final latexCell = NotebookCell(
        id: 'c1',
        source: 'a',
        outputs: [
          NotebookOutput.result(_result(resultExpr: 'x^2', resultLatex: 'x^{2}')),
        ],
      );
      expect(notebookCellToText(latexCell), contains('x^{2}'));
      final plainCell = NotebookCell(
        id: 'c1',
        source: 'a',
        outputs: [NotebookOutput.result(_result(resultExpr: 'x^2'))],
      );
      expect(notebookCellToText(plainCell), contains('x^2'));
    });
    test('text export reports a failed result', () {
      final cell = NotebookCell(
        id: 'c1',
        source: 'a',
        outputs: [NotebookOutput.result(_result(ok: false, error: 'nope'))],
      );
      expect(notebookCellToText(cell), contains('Error: nope'));
    });
    test('text export prints an error output', () {
      final cell = NotebookCell(
        id: 'c1',
        source: 'a',
        outputs: [NotebookOutput.error('broken')],
      );
      expect(notebookCellToText(cell), contains('Error: broken'));
    });
    test('text export prints definition and note outputs without fences', () {
      final cell = NotebookCell(
        id: 'c1',
        source: 'f(x) := x',
        outputs: [
          NotebookOutput.definition(name: 'f', params: const ['x'], text: 'f(x) := x'),
          NotebookOutput.note('remember this'),
        ],
      );
      final text = notebookCellToText(cell);
      expect(text, contains('f(x) := x'));
      expect(text, contains('remember this'));
      expect(text, isNot(contains('```')));
    });
    test('text export ignores step lines that are blank', () {
      final cell = NotebookCell(
        id: 'c1',
        source: 'a',
        outputs: [
          NotebookOutput.result(
            _result(
              resultExpr: '1',
              steps: const [
                KernelStep(title: 't', latex: ' ', note: '', rule: 'r'),
                KernelStep(title: 't2', latex: 'x=1', note: '', rule: 'r2'),
              ],
            ),
          ),
        ],
      );
      final text = notebookCellToText(cell);
      expect(text, contains('x=1'));
      expect(text.split('—').length, 1);
    });
    test('a null result output is skipped in text export', () {
      final cell = NotebookCell(
        id: 'c1',
        source: 'a',
        outputs: [
          NotebookOutput.result(_result()),
          NotebookOutput.note('n'),
        ],
      );
      expect(notebookCellToText(cell), contains('n'));
    });
  });

  group('LaTeX export', () {
    test('includes the document preamble and article class', () {
      final text = notebookToLatex(NotebookDocument(), title: 'T');
      expect(text, contains(r'\documentclass{article}'));
      expect(text, contains(r'\usepackage{amsmath,amssymb}'));
      expect(text, contains(r'\begin{document}'));
      expect(text, contains(r'\end{document}'));
    });
    test('title is escaped in the title command', () {
      final text = notebookToLatex(NotebookDocument(), title: r'a & b_c % 100');
      expect(text, contains(r'\title{a \& b\_c \% 100}'));
    });
    test('Persian titles enable the RTL preamble', () {
      final text = notebookToLatex(
        NotebookDocument(),
        title: 'عنوان',
        rightToLeft: true,
      );
      expect(text, contains(r'\usepackage{fontspec}'));
      expect(text, contains(r'\usepackage{xepersian}'));
      expect(text, contains(r'\settextfont{Vazirmatn}'));
    });
    test('LTR builds do not load xepersian', () {
      final text = notebookToLatex(NotebookDocument(), title: 'T');
      expect(text, isNot(contains('xepersian')));
    });
    test('code cells are wrapped in verbatim', () {
      final doc = NotebookDocument.empty();
      doc.setSource(doc.cells.first, 'x^2');
      final text = notebookToLatex(doc, title: '');
      expect(text, contains(r'\begin{verbatim}'));
      expect(text, contains('x^2'));
      expect(text, contains(r'\end{verbatim}'));
      expect(text, contains(r'\subsection*{In []}'));
    });
    test('execution count appears in the subsection label', () {
      final doc = NotebookDocument.empty();
      doc.setSource(doc.cells.first, 'x');
      doc.cells.first.executionCount = 5;
      final text = notebookToLatex(doc, title: '');
      expect(text, contains(r'\subsection*{In [5]}'));
    });
    test('markdown headings map to section levels', () {
      final doc = NotebookDocument.empty();
      doc.setKind(doc.cells.first, NotebookCellKind.markdown);
      doc.setSource(doc.cells.first, '# One\n## Two\n### Three');
      final text = notebookToLatex(doc, title: '');
      expect(text, contains(r'\section*{One}'));
      expect(text, contains(r'\subsection*{Two}'));
      expect(text, contains(r'\subsubsection*{Three}'));
    });
    test('markdown bullets become textbullet lines', () {
      final doc = NotebookDocument.empty();
      doc.setKind(doc.cells.first, NotebookCellKind.markdown);
      doc.setSource(doc.cells.first, '- first\n* second');
      final text = notebookToLatex(doc, title: '');
      expect(text, contains(r'\textbullet\ first'));
      expect(text, contains(r'\textbullet\ second'));
    });
    test('markdown fences become verbatim blocks', () {
      final doc = NotebookDocument.empty();
      doc.setKind(doc.cells.first, NotebookCellKind.markdown);
      doc.setSource(doc.cells.first, '```\ncode line\n```');
      final text = notebookToLatex(doc, title: '');
      expect(text, contains(r'\begin{verbatim}'));
      expect(text, contains('code line'));
    });
    test('markdown inline math stays literal', () {
      final doc = NotebookDocument.empty();
      doc.setKind(doc.cells.first, NotebookCellKind.markdown);
      doc.setSource(doc.cells.first, r'The value is $x^2$ here.');
      final text = notebookToLatex(doc, title: '');
      expect(text, contains(r'The value is $x^2$ here.'));
    });
    test('markdown blank lines become paragraphs', () {
      final doc = NotebookDocument.empty();
      doc.setKind(doc.cells.first, NotebookCellKind.markdown);
      doc.setSource(doc.cells.first, 'first\n\nsecond');
      final text = notebookToLatex(doc, title: '');
      expect(text, contains(r'\par'));
    });
    test('LaTeX special characters are escaped outside math', () {
      final doc = NotebookDocument.empty();
      doc.setKind(doc.cells.first, NotebookCellKind.markdown);
      doc.setSource(doc.cells.first, r'50% & #1 a_b {c} ~ ^ \ d$');
      final text = notebookToLatex(doc, title: '');
      expect(text, contains(r'50\% \& \#1 a\_b \{c\} \textasciitilde{} \textasciicircum{} \textbackslash{} d\$'));
    });
    test('result output with latex solutions becomes a display equation', () {
      final cell = NotebookCell(
        id: 'c1',
        source: 'solve',
        executionCount: 1,
        outputs: [
          NotebookOutput.result(
            _result(
              resultExpr: '1, 2',
              finiteSolutionsLatex: const ['1', '2'],
            ),
          ),
        ],
      );
      final text = notebookToLatex(NotebookDocument(cells: [cell]), title: '');
      expect(text, contains(r'\['));
      expect(text, contains(r'1,\quad 2'));
      expect(text, contains(r'\]'));
    });
    test('result output without LaTeX uses plain escaped text', () {
      final cell = NotebookCell(
        id: 'c1',
        source: 'solve',
        outputs: [NotebookOutput.result(_result(resultExpr: 'x & y'))],
      );
      final text = notebookToLatex(NotebookDocument(cells: [cell]), title: '');
      expect(text, contains(r'x \& y'));
    });
    test('failed result renders an escaped Error line', () {
      final cell = NotebookCell(
        id: 'c1',
        source: 'solve',
        outputs: [NotebookOutput.result(_result(ok: false, error: '50% bad'))],
      );
      final text = notebookToLatex(NotebookDocument(cells: [cell]), title: '');
      expect(text, contains(r'\textbf{Error:} 50\% bad'));
    });
    test('steps render as an itemize list', () {
      final cell = NotebookCell(
        id: 'c1',
        source: 'solve',
        outputs: [
          NotebookOutput.result(
            _result(
              resultExpr: '1',
              steps: const [
                KernelStep(title: 't', latex: 'x=1', note: 'because', rule: 'r'),
                KernelStep(title: 't', latex: '', note: 'just a note', rule: 'r2'),
                KernelStep(title: 't', latex: '', note: '', rule: 'r3'),
              ],
            ),
          ),
        ],
      );
      final text = notebookToLatex(NotebookDocument(cells: [cell]), title: '');
      expect(text, contains(r'\begin{itemize}'));
      expect(text, contains(r'\item \[x=1\] because'));
      expect(text, contains(r'\item just a note'));
      expect(text, contains(r'\end{itemize}'));
    });
    test('error output and definition output are escaped', () {
      final cell = NotebookCell(
        id: 'c1',
        source: 'a',
        outputs: [
          NotebookOutput.error('bad_%'),
          NotebookOutput.definition(name: 'f', params: const ['x'], text: 'f := x'),
          NotebookOutput.note('note'),
        ],
      );
      final text = notebookToLatex(NotebookDocument(cells: [cell]), title: '');
      expect(text, contains(r'\textbf{Error:} bad\_\%'));
      expect(text, contains('f := x'));
      expect(text, contains('note'));
    });
    test('empty cells are skipped', () {
      final doc = NotebookDocument();
      doc.addCell(source: '   ');
      final text = notebookToLatex(doc, title: 'T');
      expect(text, isNot(contains('verbatim')));
      expect(text, contains(r'\maketitle'));
    });
  });

  group('HTML export', () {
    String html(NotebookDocument doc, {String title = 'T', bool rtl = false}) =>
        notebookToHtml(doc, title: title, language: 'en', rightToLeft: rtl);

    test('starts with a doctype and lang/dir attributes', () {
      final text = html(NotebookDocument(), title: 'Doc', rtl: true);
      expect(text, startsWith('<!doctype html>'));
      expect(text, contains('<html lang="en" dir="rtl">'));
    });
    test('LTR is the default direction', () {
      expect(html(NotebookDocument()), contains('dir="ltr"'));
    });
    test('title and meta language are escaped and uppercased', () {
      final text = notebookToHtml(
        NotebookDocument(),
        title: '<A & B>',
        language: 'fa',
      );
      expect(text, contains('<title>&lt;A &amp; B&gt;</title>'));
      expect(text, contains('infinit · FA'));
    });
    test('markdown headings render as h1-h3 with h3 cap', () {
      final doc = NotebookDocument.empty();
      doc.setKind(doc.cells.first, NotebookCellKind.markdown);
      doc.setSource(doc.cells.first, '# A\n\n## B\n\n#### C');
      final text = html(doc);
      expect(text, contains('<h1>A</h1>'));
      expect(text, contains('<h2>B</h2>'));
      expect(text, contains('<h3>C</h3>'));
    });
    test('unordered list items render', () {
      final doc = NotebookDocument.empty();
      doc.setKind(doc.cells.first, NotebookCellKind.markdown);
      doc.setSource(doc.cells.first, '- one\n- two');
      final text = html(doc);
      expect(text, contains('<ul>'));
      expect(text, contains('<li>one</li>'));
      expect(text, contains('<li>two</li>'));
      expect(text, contains('</ul>'));
    });
    test('ordered list items render', () {
      final doc = NotebookDocument.empty();
      doc.setKind(doc.cells.first, NotebookCellKind.markdown);
      doc.setSource(doc.cells.first, '1. first\n2. second');
      final text = html(doc);
      expect(text, contains('<ol>'));
      expect(text, contains('<li>first</li>'));
      expect(text, contains('</ol>'));
    });
    test('quotes and horizontal rules render', () {
      final doc = NotebookDocument.empty();
      doc.setKind(doc.cells.first, NotebookCellKind.markdown);
      doc.setSource(doc.cells.first, '> quoted\n\n---');
      final text = html(doc);
      expect(text, contains('<blockquote>quoted</blockquote>'));
      expect(text, contains('<hr>'));
    });
    test('fenced code becomes a pre block', () {
      final doc = NotebookDocument.empty();
      doc.setKind(doc.cells.first, NotebookCellKind.markdown);
      doc.setSource(doc.cells.first, '```\nif (a < b) {}\n```');
      final text = html(doc);
      expect(text, contains('<pre>if (a &lt; b) {}</pre>'));
    });
    test('bold and inline code are emphasized', () {
      final doc = NotebookDocument.empty();
      doc.setKind(doc.cells.first, NotebookCellKind.markdown);
      doc.setSource(doc.cells.first, 'Some **bold** and `code`.');
      final text = html(doc);
      expect(text, contains('<strong>bold</strong>'));
      expect(text, contains('<code>code</code>'));
    });
    test('inline math is preserved verbatim', () {
      final doc = NotebookDocument.empty();
      doc.setKind(doc.cells.first, NotebookCellKind.markdown);
      doc.setSource(doc.cells.first, r'Value $x<y$ stays.');
      final text = html(doc);
      expect(text, contains(r'$x&lt;y$'));
    });
    test('code cell source is escaped in a pre block', () {
      final doc = NotebookDocument.empty();
      doc.setSource(doc.cells.first, 'a < b && c > d');
      final text = html(doc);
      expect(text, contains('<section class="cell code">'));
      expect(text, contains('<pre class="source">a &lt; b &amp;&amp; c &gt; d</pre>'));
    });
    test('code cell prompt shows the execution count', () {
      final doc = NotebookDocument.empty();
      doc.setSource(doc.cells.first, 'x');
      doc.cells.first.executionCount = 3;
      expect(html(doc), contains('<div class="prompt">In [3]</div>'));
      final uncounted = NotebookDocument.empty();
      uncounted.setSource(uncounted.cells.first, 'x');
      expect(html(uncounted), contains('<div class="prompt">In []</div>'));
    });
    test('result output renders latex and steps', () {
      final cell = NotebookCell(
        id: 'c1',
        source: 'solve',
        outputs: [
          NotebookOutput.result(
            _result(
              resultExpr: '1',
              finiteSolutionsLatex: const ['1', '2'],
              steps: const [
                KernelStep(title: 't', latex: 'x=1', note: 'why', rule: 'r'),
                KernelStep(title: 't', latex: '', note: '', rule: 'r2'),
              ],
            ),
          ),
        ],
      );
      final text = html(NotebookDocument(cells: [cell]));
      expect(text, contains('<div class="answer">\$\$1,\\quad 2\$\$</div>'));
      expect(text, contains('<li>\$\$x=1\$\$ — why</li>'));
      expect(text, contains('<ul class="steps">'));
    });
    test('result without latex renders a math-raw answer', () {
      final cell = NotebookCell(
        id: 'c1',
        source: 'x',
        outputs: [NotebookOutput.result(_result(resultExpr: 'a<b'))],
      );
      final text = html(NotebookDocument(cells: [cell]));
      expect(text, contains('<div class="answer math-raw">a&lt;b</div>'));
    });
    test('failed result renders an error paragraph', () {
      final cell = NotebookCell(
        id: 'c1',
        source: 'x',
        outputs: [NotebookOutput.result(_result(ok: false, error: 'bad'))],
      );
      expect(html(NotebookDocument(cells: [cell])), contains('<p class="error">bad</p>'));
    });
    test('error, definition and note outputs render with classes', () {
      final cell = NotebookCell(
        id: 'c1',
        source: 'x',
        outputs: [
          NotebookOutput.error('e'),
          NotebookOutput.definition(name: 'f', params: const ['x'], text: 'd'),
          NotebookOutput.note('n'),
        ],
      );
      final text = html(NotebookDocument(cells: [cell]));
      expect(text, contains('<p class="error">e</p>'));
      expect(text, contains('<p class="definition">d</p>'));
      expect(text, contains('<p class="note">n</p>'));
    });
    test('markdown cells render in a markdown section', () {
      final doc = NotebookDocument.empty();
      doc.setKind(doc.cells.first, NotebookCellKind.markdown);
      doc.setSource(doc.cells.first, 'Hello');
      expect(html(doc), contains('<section class="cell markdown">'));
    });
    test('empty cells are omitted from the HTML body', () {
      final text = html(NotebookDocument.empty());
      expect(text, isNot(contains('<section class="cell code">')));
      expect(text, contains('<main>'));
    });
    test('HTML embeds the print stylesheet and MathJax hook', () {
      final text = html(NotebookDocument());
      expect(text, contains('@media print'));
      expect(text, contains('window.MathJax'));
      expect(text, contains('</html>'));
    });
  });
}
