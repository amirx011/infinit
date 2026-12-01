import 'dart:convert';
import 'dart:io';

import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/recognition/model_repository.dart';
import 'package:infinit/src/recognition/model_store.dart';

Future<Directory> _modelFolder(
  Directory parent,
  String name, {
  bool tokenizer = false,
}) async {
  final dir = Directory('${parent.path}/$name');
  await dir.create(recursive: true);
  await File('${dir.path}/encoder_model.onnx').writeAsBytes([1, 2, 3, 4]);
  await File('${dir.path}/decoder_model.onnx').writeAsBytes([5, 6, 7, 8]);
  if (tokenizer) {
    await File('${dir.path}/tokenizer.json').writeAsString(
      jsonEncode({
        'model': {
          'vocab': {'<pad>': 0, '<s>': 1, 'x': 2},
        },
      }),
    );
  } else {
    await File('${dir.path}/vocab.txt').writeAsString('0\t<pad>\n1\t<s>\n');
  }
  return dir;
}

void main() {
  late Directory root;
  late Directory source;
  late ModelStore store;

  setUp(() async {
    root = await Directory.systemTemp.createTemp('model-store-');
    source = await Directory.systemTemp.createTemp('model-source-');
    store = ModelStore.at(root);
  });

  tearDown(() async {
    for (final dir in [root, source]) {
      if (await dir.exists()) await dir.delete(recursive: true);
    }
  });

  test('an imported folder becomes an installed model and can be active', () async {
    final package = await _modelFolder(source, 'my-handwriting');

    final imported = await store.importPath(package.path);
    expect(imported.custom, isTrue);
    expect(imported.name, 'my-handwriting');

    final installed = await store.installed();
    expect(installed.map((entry) => entry.id), contains(imported.id));

    await store.setActive(imported.id);
    expect(await store.activeId(), imported.id);
    final active = await store.activeDirectory();
    expect(active?.path, endsWith('/${imported.id}'));
    expect(await File('${active!.path}/vocab.txt').readAsString(), contains('<pad>'));

    await store.remove(imported.id);
    expect(await store.installed(), isEmpty);
    expect(await store.activeId(), isNot(imported.id));
  });

  test('a tokenizer.json is converted to the vocab.txt the engine reads', () async {
    final package = await _modelFolder(source, 'tokenizer-only', tokenizer: true);

    final imported = await store.importPath(package.path);
    await store.setActive(imported.id);
    final active = await store.activeDirectory();
    final vocab = await File('${active!.path}/vocab.txt').readAsString();
    expect(vocab, '0\t<pad>\n1\t<s>\n2\tx\n');
  });

  test('a folder without the required files is rejected', () async {
    final empty = Directory('${source.path}/empty');
    await empty.create();
    await expectLater(
      store.importPath(empty.path),
      throwsA(
        isA<ModelStoreException>().having(
          (error) => error.messageKey,
          'messageKey',
          'ui.model_import_missing_files',
        ),
      ),
    );
  });

  test('the repository reports imported packages and removal honestly', () async {
    final package = await _modelFolder(source, 'imported-one');
    final repository = LocalModelRepository(store: store);

    final imported = await repository.importFromFile(package.path);
    expect(imported.status, ModelStatus.installed);

    final activated = await repository.activate(imported.id);
    expect(activated.status, ModelStatus.active);

    final removed = await repository.remove(imported.id);
    expect(removed.status, ModelStatus.available);
    expect(
      (await repository.list()).any((model) => model.id == imported.id),
      isFalse,
    );
  });

  test('the built-in scanner has no directory and cannot be removed', () async {
    await store.setActive(kBuiltinModelId);
    expect(await store.activeDirectory(), isNull);
    await expectLater(
      store.remove(kBuiltinModelId),
      throwsA(isA<ModelStoreException>()),
    );
  });
}
