import 'dart:io';

import 'package:flutter/services.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/recognition/model_provisioner.dart';
import 'package:infinit/src/recognition/model_store.dart';
import 'package:infinit/src/recognition/scan_router.dart';
import 'package:infinit/src/recognizer_engine.dart';

/// End-to-end check on the machine that builds the bundle: the native library,
/// the ONNX Runtime it links against, the bundled model assets and the router
/// all have to agree.
///
/// The build tree is not part of the repository, so a machine without a built
/// recogniser skips instead of failing; CI builds it before the tests run.
bool _libraryPresent() {
  for (final path in <String>[
    '../recognizer/build/libmathrecog.so',
    '../recognizer/build/lib/libmathrecog.so',
    '../recognizer/build/mathrecog.dll',
  ]) {
    if (File(path).existsSync()) return true;
  }
  return Platform.environment['INFINIT_RECOG_LIB'] != null;
}

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();

  test('the bundled model reads the printed benchmark', () async {
    final dir = await ModelProvisioner.ensure();
    expect(dir, isNotNull, reason: 'the model assets are not in the bundle');
    expect(File('${dir!.path}/vocab.txt').existsSync(), isTrue);

    final data = await rootBundle.load('assets/models/benchmark.png');
    final bytes = data.buffer.asUint8List(
      data.offsetInBytes,
      data.lengthInBytes,
    );
    final engine = await RecognizerEngine.load();
    final reading = await engine.recognizeBytes(bytes, modelDir: dir.path);

    expect(reading.best, isNotNull, reason: 'the model returned no candidate');
    expect(reading.best!.text.trim(), isNotEmpty);
  }, skip: !_libraryPresent(), timeout: const Timeout(Duration(minutes: 3)));

  test('the router returns a reading with its engine named', () async {
    final data = await rootBundle.load('assets/models/benchmark.png');
    final bytes = data.buffer.asUint8List(
      data.offsetInBytes,
      data.lengthInBytes,
    );
    final result = await ScanRouter.readImage(bytes, width: 640, height: 200);

    expect(result.expression.trim(), isNotEmpty);
    expect(result.engine, anyOf('classical', 'neural'));
    expect(await ModelStore.instance.activeId(), isNotEmpty);
  }, skip: !_libraryPresent(), timeout: const Timeout(Duration(minutes: 3)));
}
