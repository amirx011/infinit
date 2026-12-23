// End-to-end check of the optional ONNX reader through the same FFI the app
// uses: Dart -> scanner_model_load -> ONNX Runtime -> converter -> ScanResult.
// It runs only where a native core built with ONNX Runtime and the INT8 weights
// are available (a developer machine), and skips everywhere else so CI's
// recognizer-free build still runs this file.
import 'dart:ffi';
import 'dart:io';

import 'package:ffi/ffi.dart';
import 'package:flutter/services.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/engine/native_engine.dart';
import 'package:infinit/src/features/scanner/recognition/scan_router.dart';
import 'package:infinit/src/features/scanner/model/model_assets.dart';
import 'package:infinit/src/features/scanner/engine/scanner_engine.dart';

typedef _InfoNative = Pointer<Utf8> Function();
typedef _InfoDart = Pointer<Utf8> Function();
typedef _FreeNative = Void Function(Pointer<Utf8>);
typedef _FreeDart = void Function(Pointer<Utf8>);

/// Serves the recognizer weights from the checkout, so the test needs no
/// generated Flutter asset bundle.
class _CheckoutBundle extends CachingAssetBundle {
  @override
  Future<ByteData> load(String key) async {
    final path = switch (key) {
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

late Directory _stageRoot;

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();

  setUpAll(() async {
    _stageRoot = await Directory.systemTemp.createTemp('infinit-scanner-');
  });
  tearDownAll(() {
    if (_stageRoot.existsSync()) _stageRoot.deleteSync(recursive: true);
  });

  test('the recognizer loads and reads an integral', () async {
    final engine = await ScannerEngine.load(
      bundle: _CheckoutBundle(),
      stageRoot: _stageRoot.path,
    );
    expect(
      await engine.loadNeural(threads: 4, bundle: _CheckoutBundle()),
      isTrue,
    );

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
    final engine = await ScannerEngine.load(
      bundle: _CheckoutBundle(),
      stageRoot: _stageRoot.path,
    );
    final staging = await Directory.systemTemp.createTemp('infinit-neural-');
    addTearDown(() => staging.delete(recursive: true));
    expect(
      await engine.loadNeural(
        bundle: _CheckoutBundle(),
        stageRoot: staging.path,
      ),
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

  test(
    'every bundled sample reads and converts as before',
    () async {
      final engine = await ScannerEngine.load(
        bundle: _CheckoutBundle(),
        stageRoot: _stageRoot.path,
      );
      final staging = await Directory.systemTemp.createTemp('infinit-neural-');
      addTearDown(() => staging.delete(recursive: true));
      expect(
        await engine.loadNeural(
          bundle: _CheckoutBundle(),
          stageRoot: staging.path,
        ),
        isTrue,
      );

      // The corpus is the measured reference for the whole path: decode, ONNX,
      // LaTeX, conversion.  A change here means a sample was lost, not merely
      // spelled differently: the comparison is the expression the app hands on.
      const expected = <String, (String, String)>{
        'derivative': ('expression', '(dy)/(dx)=3x^2-2x'),
        'fraction': ('expression', '(x+1)/(x-3)=2'),
        'integral': ('integral', 'integral(x^2, x, 0, 1)'),
        'limit': ('limit', 'lim(sin(x)/x, x->0)'),
        'linear': ('expression', '3x+5=2x-7'),
        'log': ('expression', 'ln(x+1)+ln(x-1)=0'),
        'matrix': ('matrix', '[[1,2],[3,4]]'),
        'mixed': ('expression', 'fx=(x^2-1)/(x+2)'),
        'nested_fraction': ('expression', '(1/x+1)/(x^2-4)'),
        'plain_frac_like': ('expression', 'x+1=2(x-3)'),
        'plain_linear': ('expression', '3x+5=2x-7'),
        'plain_trig': ('expression', 'sin(2x)=cos(x)'),
        'power': ('expression', '2^(x+1)=8'),
        'quadratic': ('expression', 'x^2-5x+6=0'),
        'root': ('expression', 'sqrt(x^2+9)=x-1'),
        'sum': ('sum', 'sum(1/(n^2), n=1, inf)'),
        'system': ('system', '2x+y=5,x-y=1'),
        'trig': ('expression', 'sin(2x)=cos(x)'),
      };
      final samples =
          Directory('../scanner/samples')
              .listSync()
              .whereType<File>()
              .where((file) => file.path.endsWith('.png'))
              .toList()
            ..sort((a, b) => a.path.compareTo(b.path));
      expect(samples, hasLength(expected.length * 2), reason: 'png + photo');

      for (final file in samples) {
        final name = file.uri.pathSegments.last;
        final stem = name.replaceFirst('.png', '').replaceFirst('_photo', '');
        final want = expected[stem];
        expect(want, isNotNull, reason: name);
        final result = await engine.readNeural(file.readAsBytesSync());
        expect(result.status, 'ok', reason: name);
        expect(result.engine, 'onnx', reason: name);
        expect(result.kind, want!.$1, reason: name);
        expect(result.expression, want.$2, reason: name);
        expect(result.latex, isNotEmpty, reason: name);
      }
    },
    skip: _unavailable(),
    timeout: const Timeout(Duration(minutes: 5)),
  );

  test(
    'rootBundle stages the weights the release declares',
    () async {
      final staging = await Directory.systemTemp.createTemp('infinit-roots-');
      addTearDown(() => staging.delete(recursive: true));
      final dir = await ScannerModelAssets.stage(root: staging.path);
      expect(dir, isNotNull);
      for (final name in ScannerModelAssets.files) {
        final staged = File('$dir${Platform.pathSeparator}$name');
        expect(staged.existsSync(), isTrue, reason: name);
        expect(
          staged.lengthSync(),
          File('../scanner/data/model_v2/$name').lengthSync(),
          reason: name,
        );
      }
    },
    skip: File('assets/scanner/model_v2/encoder_model.onnx').existsSync()
        ? null
        : 'run INFINIT_RECOGNIZER=1 scripts/common/stage_scanner_model.sh first',
  );

  test('read() routes through the loader once the model is loaded', () async {
    final engine = await ScannerEngine.load(
      bundle: _CheckoutBundle(),
      stageRoot: _stageRoot.path,
    );
    final staging = await Directory.systemTemp.createTemp('infinit-neural-');
    addTearDown(() => staging.delete(recursive: true));
    expect(
      await engine.loadNeural(
        bundle: _CheckoutBundle(),
        stageRoot: staging.path,
      ),
      isTrue,
    );

    final result = await engine.read(await _sample('integral.png'));
    expect(result.engine, 'onnx');
    expect(result.expression, 'integral(x^2, x, 0, 1)');
  }, skip: _unavailable());
}
