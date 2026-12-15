// The weights only exist inside the APK as assets, while ONNX Runtime reads
// files, so ScannerModelAssets copies them once per install.  These tests pin
// where it copies them, how a partial asset set fails, and that a changed
// weight replaces the stale copy -- the rules the Android first scan depends on.
import 'dart:convert';
import 'dart:io';

import 'package:flutter/services.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/features/scanner/model/model_assets.dart';

class _FakeBundle extends CachingAssetBundle {
  _FakeBundle({this.drop = '', this.padding = ''});

  /// Key whose load throws, standing in for a recognizer-free build with no model.
  final String drop;

  /// Appended to every payload, so a second staging can differ in length.
  final String padding;

  @override
  Future<ByteData> load(String key) async {
    if (key == drop) throw StateError('missing $key');
    final bytes = Uint8List.fromList(utf8.encode('bytes:$key$padding'));
    return ByteData.sublistView(bytes);
  }
}

Future<Directory> _temp() async {
  final dir = await Directory.systemTemp.createTemp('infinit-stage-');
  addTearDown(() => dir.delete(recursive: true));
  return dir;
}

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();

  test('stages every weight under model_v2 in the chosen directory', () async {
    final temp = await _temp();
    final dir = await ScannerModelAssets.stage(
      bundle: _FakeBundle(),
      root: temp.path,
    );
    expect(dir, '${temp.path}${Platform.pathSeparator}model_v2');
    for (final name in ScannerModelAssets.files) {
      final file = File('$dir${Platform.pathSeparator}$name');
      expect(file.existsSync(), isTrue);
      expect(
        await file.readAsString(),
        'bytes:${ScannerModelAssets.assetPrefix}$name',
      );
    }
  });

  test('a missing weight leaves no partial model behind', () async {
    final temp = await _temp();
    final dir = await ScannerModelAssets.stage(
      bundle: _FakeBundle(
        drop: '${ScannerModelAssets.assetPrefix}decoder_model.onnx',
      ),
      root: temp.path,
    );
    expect(dir, isNull);
    expect(
      Directory('${temp.path}${Platform.pathSeparator}model_v2').existsSync(),
      isFalse,
    );
  });

  test('a weight with a different length replaces the staged copy', () async {
    final temp = await _temp();
    final first = await ScannerModelAssets.stage(
      bundle: _FakeBundle(),
      root: temp.path,
    );
    expect(first, isNotNull);
    final second = await ScannerModelAssets.stage(
      bundle: _FakeBundle(padding: ' longer'),
      root: temp.path,
    );
    expect(second, first);
    final file = File(
      '$second${Platform.pathSeparator}${ScannerModelAssets.files.first}',
    );
    expect(
      await file.readAsString(),
      'bytes:${ScannerModelAssets.assetPrefix}${ScannerModelAssets.files.first} longer',
    );
  });

  test('successful staging leaves no staging folder or stamp behind', () async {
    final temp = await _temp();
    final dir = await ScannerModelAssets.stage(
      bundle: _FakeBundle(),
      root: temp.path,
    );
    expect(dir, isNotNull);
    final sep = Platform.pathSeparator;
    expect(Directory('$dir.staging').existsSync(), isFalse);
    // A stamp is only written by the production (rootBundle) fast path.
    expect(File('$dir$sep.stamp').existsSync(), isFalse);
    for (final name in ScannerModelAssets.files) {
      expect(File('$dir$sep$name').existsSync(), isTrue);
    }
  });

  test('a failed staging cleans its temporary directory', () async {
    final temp = await _temp();
    final sep = Platform.pathSeparator;
    final dir = await ScannerModelAssets.stage(
      bundle: _FakeBundle(
        drop: '${ScannerModelAssets.assetPrefix}encoder_model.onnx',
      ),
      root: temp.path,
    );
    expect(dir, isNull);
    final model = Directory('${temp.path}${sep}model_v2');
    expect(model.existsSync(), isFalse);
    expect(Directory('${model.path}.staging').existsSync(), isFalse);
  });
}
