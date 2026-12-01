import 'dart:io';
import 'dart:typed_data';

import 'package:flutter/foundation.dart';
import 'package:flutter/services.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/recognition/model_provisioner.dart';

/// Serves the three model assets from memory so the test never needs the
/// 31 MB files themselves.
class _MemoryBundle extends AssetBundle {
  _MemoryBundle(this.files);

  final Map<String, List<int>> files;

  @override
  Future<ByteData> load(String key) async {
    final bytes = files[key];
    if (bytes == null) {
      throw FlutterError('missing asset $key');
    }
    return ByteData.sublistView(Uint8List.fromList(bytes));
  }
}

Map<String, List<int>> _assets() => {
  for (final name in ModelProvisioner.files)
    '${ModelProvisioner.assetDir}/$name': [1, 2, 3, name.length],
};

void main() {
  late Directory root;

  setUp(() async {
    root = await Directory.systemTemp.createTemp('model-provisioner-');
  });

  tearDown(() async {
    if (await root.exists()) await root.delete(recursive: true);
  });

  test('extracts the model once and reuses the copy', () async {
    final first = await ModelProvisioner.provision(
      bundle: _MemoryBundle(_assets()),
      base: root,
    );
    expect(first, isNotNull);
    final extracted = first!;
    for (final name in ModelProvisioner.files) {
      final file = File('${extracted.path}/$name');
      expect(await file.exists(), isTrue, reason: name);
      expect(await file.length(), greaterThan(0), reason: name);
    }

    final second = await ModelProvisioner.provision(
      bundle: _MemoryBundle(const {}),
      base: root,
    );
    expect(second!.path, extracted.path);
  });

  test('re-copies when a file disappears', () async {
    final dir = (await ModelProvisioner.provision(
      bundle: _MemoryBundle(_assets()),
      base: root,
    ))!;
    await File('${dir.path}/vocab.txt').delete();

    final again = await ModelProvisioner.provision(
      bundle: _MemoryBundle(_assets()),
      base: root,
    );
    expect(await File('${again!.path}/vocab.txt').exists(), isTrue);
  });

  test('a missing asset leaves no half-copied model behind', () async {
    final broken = _assets()..remove('${ModelProvisioner.assetDir}/vocab.txt');
    await expectLater(
      ModelProvisioner.provision(bundle: _MemoryBundle(broken), base: root),
      throwsA(isA<FlutterError>()),
    );
    final target = Directory('${root.path}/models/${ModelProvisioner.folderName}');
    expect(await target.exists(), isFalse);
    final leftovers = root.listSync().whereType<Directory>().where(
      (d) => d.path.contains('.model-'),
    );
    expect(leftovers, isEmpty);
  });
}
