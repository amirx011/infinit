// The scanner's public contract: one opaque context, one reader, and a clean
// failure for an empty page. The reading itself is exercised end to end in
// scanner_neural_read_test.dart; these tests pin the FFI surface and the
// behaviours the app calls without a model.
import 'dart:ffi';
import 'dart:io';

import 'package:ffi/ffi.dart';
import 'package:flutter/services.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/engine/native_engine.dart';
import 'package:infinit/src/features/scanner/model/model_assets.dart';
import 'package:infinit/src/features/scanner/engine/scanner_engine.dart';

/// Serves the recognizer weights from the checkout, so the test needs no
/// generated Flutter asset bundle.
class _CheckoutBundle extends CachingAssetBundle {
  @override
  Future<ByteData> load(String key) async {
    if (!key.startsWith(ScannerModelAssets.assetPrefix)) {
      throw StateError('unexpected asset: $key');
    }
    final name = key.substring(ScannerModelAssets.assetPrefix.length);
    final bytes = await File('../scanner/data/model_v2/$name').readAsBytes();
    return ByteData.sublistView(bytes);
  }
}

Future<Uint8List> _sample(String name) =>
    File('../scanner/samples/$name').readAsBytes();

typedef _InfoNative = Pointer<Utf8> Function();
typedef _InfoDart = Pointer<Utf8> Function();
typedef _FreeNative = Void Function(Pointer<Utf8>);
typedef _FreeDart = void Function(Pointer<Utf8>);

/// Why the end-to-end tests cannot run here, or null when they can.
String? _unavailable() {
  try {
    final library = DynamicLibrary.open(NativeEngine.instance.libraryPath);
    final info = library.lookupFunction<_InfoNative, _InfoDart>(
      'scanner_model_info',
    );
    final free = library.lookupFunction<_FreeNative, _FreeDart>('scanner_free');
    final out = info();
    final text = out.toDartString();
    free(out);
    if (text.contains('built without ONNX Runtime')) {
      return 'native core built without ONNX Runtime';
    }
  } catch (error) {
    return 'native core unavailable: $error';
  }
  for (final name in ScannerModelAssets.files) {
    if (!File('../scanner/data/model_v2/$name').existsSync()) {
      return 'model weights are not present';
    }
  }
  return null;
}

late Directory _stageRoot;

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();

  setUpAll(() async {
    _stageRoot = await Directory.systemTemp.createTemp('infinit-scanner-');
  });
  tearDownAll(() {
    if (_stageRoot.existsSync()) _stageRoot.deleteSync(recursive: true);
  });

  test('an opaque scanner context can be created and destroyed', () {
    final library = DynamicLibrary.open(NativeEngine.instance.libraryPath);
    final create = library
        .lookupFunction<Pointer<Void> Function(), Pointer<Void> Function()>(
          'scanner_create',
        );
    final destroy = library
        .lookupFunction<
          Void Function(Pointer<Void>),
          void Function(Pointer<Void>)
        >('scanner_destroy');
    final context = create();
    expect(context, isNot(nullptr));
    destroy(context);
    // A null handle is ignored rather than crashing a shutdown path.
    destroy(nullptr);
  });

  test('rejects an empty image', () async {
    final scanner = await ScannerEngine.load(
      bundle: _CheckoutBundle(),
      stageRoot: _stageRoot.path,
    );
    expect(
      () => scanner.read(Uint8List(0)),
      throwsA(isA<ScannerUnavailable>()),
    );
  }, skip: _unavailable());

  test('reads a printed equation end to end', () async {
    final scanner = await ScannerEngine.load(
      bundle: _CheckoutBundle(),
      stageRoot: _stageRoot.path,
    );
    final result = await scanner.read(await _sample('plain_linear.png'));
    expect(result.engine, 'onnx');
    expect(result.kind, 'expression');
    expect(result.expression, '3x+5=2x-7');
    expect(result.parts, isEmpty);
    expect(result.confidence, greaterThan(0.5));
  }, skip: _unavailable());

  test('a cancelled request does not poison the next read', () async {
    final scanner = await ScannerEngine.load(
      bundle: _CheckoutBundle(),
      stageRoot: _stageRoot.path,
    );
    scanner.cancel();
    final result = await scanner.read(await _sample('quadratic.png'));
    expect(result.status, 'ok');
    expect(result.expression, 'x^2-5x+6=0');
  }, skip: _unavailable());
}
