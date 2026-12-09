// End-to-end check of the optional ONNX reader through the same FFI the app
// uses: Dart -> scanner_model_load -> ONNX Runtime -> converter -> ScanResult.
// It runs only where a native core built with ONNX Runtime and the INT8 weights
// are available (a developer machine), and skips everywhere else so CI's
// classical build still runs this file.
import 'dart:ffi';
import 'dart:io';

import 'package:ffi/ffi.dart';
import 'package:flutter/services.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/native_engine.dart';
import 'package:infinit/src/recognition/scan_router.dart';
import 'package:infinit/src/scanner/model_assets.dart';
import 'package:infinit/src/scanner_engine.dart';

typedef _InfoNative = Pointer<Utf8> Function();
typedef _InfoDart = Pointer<Utf8> Function();
typedef _FreeNative = Void Function(Pointer<Utf8>);
typedef _FreeDart = void Function(Pointer<Utf8>);

/// Serves both the template bank and the recognizer weights from the checkout,
/// so the test needs no generated Flutter asset bundle.
class _CheckoutBundle extends CachingAssetBundle {
  @override
  Future<ByteData> load(String key) async {
    final path = switch (key) {
      'assets/scanner/glyph_templates.bin' => '../scanner/data/glyph_templates.bin',
      'assets/scanner/model_v2/encoder_model.onnx' =>
        '../scanner/data/model_v2/encoder_model.onnx',
      'assets/scanner/model_v2/decoder_model.onnx' =>
        '../scanner/data/model_v2/decoder_model.onnx',
      'assets/scanner/model_v2/vocab.txt' =>
        '../scanner/data/model_v2/vocab.txt',
      _ => throw StateError('unexpected asset: $key'),
    };
    return ByteData.sublistView(await File(path).readAsBytes());
  }
}

Future<Uint8List> _sample(String name) =>
    File('../scanner/samples/$name').readAsBytes();

/// Why this file cannot run here, or null when it can.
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

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();

  test('the recognizer loads and reads an integral', () async {
    final engine = await ScannerEngine.load(bundle: _CheckoutBundle());
    final staging = await Directory.systemTemp.createTemp('infinit-neural-');
    addTearDown(() => staging.delete(recursive: true));

    final loaded = await engine.loadNeural(
      threads: 4,
      bundle: _CheckoutBundle(),
      stageRoot: staging.path,
    );
    expect(loaded, isTrue);
    final staged = File('${staging.path}/model_v2/encoder_model.onnx');
    expect(staged.existsSync(), isTrue);

    final result = await engine.readNeural(
      await _sample('integral.png'),
      topN: 3,
    );
    expect(result.engine, 'onnx');
    expect(result.status, 'ok');
    expect(result.parseValid, isTrue);
    expect(result.kind, 'integral');
    expect(result.expression, 'integral(x^2, x, 0, 1)');
    expect(result.parts['integrand'], 'x^2');
    expect(result.parts['variable'], 'x');
    expect(result.parts['upper'], '1');
    expect(result.confidence, greaterThan(0.5));
    // Every offered alternative is a complete reading; a branch the converter
    // cannot express still carries its LaTeX for the sheet to show.
    for (final alternative in result.alternatives) {
      expect(alternative.latex, isNotEmpty);
    }
  }, skip: _unavailable());

  test('review alternatives are a second request, not the reading', () async {
    final engine = await ScannerEngine.load(bundle: _CheckoutBundle());
    final staging = await Directory.systemTemp.createTemp('infinit-neural-');
    addTearDown(() => staging.delete(recursive: true));
    expect(
      await engine.loadNeural(bundle: _CheckoutBundle(), stageRoot: staging.path),
      isTrue,
    );
    final bytes = await _sample('integral.png');

    final greedy = await engine.read(bytes);
    expect(greedy.engine, 'onnx');
    final alternatives = await ScanRouter.readAlternatives(
      bytes,
      scanner: engine,
    );
    expect(
      alternatives,
      isNotEmpty,
      reason: 'the beam should offer at least one other reading',
    );
    for (final alternative in alternatives) {
      expect(alternative.latex, isNotEmpty);
    }
  }, skip: _unavailable());

  test('read() routes through the loader once the model is loaded', () async {
    final engine = await ScannerEngine.load(bundle: _CheckoutBundle());
    final staging = await Directory.systemTemp.createTemp('infinit-neural-');
    addTearDown(() => staging.delete(recursive: true));
    expect(
      await engine.loadNeural(bundle: _CheckoutBundle(), stageRoot: staging.path),
      isTrue,
    );

    final result = await engine.read(await _sample('integral.png'));
    expect(result.engine, 'onnx');
    expect(result.expression, 'integral(x^2, x, 0, 1)');
  }, skip: _unavailable());
}
