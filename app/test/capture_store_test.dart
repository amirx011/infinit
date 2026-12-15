// The handwriting corpus is the only training data this project may ship with,
// so its storage contract matters: opt-in, capped, exportable, deletable.
import 'dart:convert';

import 'package:flutter/services.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/features/scanner/capture/capture_store.dart';

class _FakeDevice {
  _FakeDevice() {
    TestDefaultBinaryMessengerBinding.instance.defaultBinaryMessenger
        .setMockMethodCallHandler(_channel, _handle);
  }

  static const _channel = MethodChannel('ir.infinit/settings');
  bool enabled = false;
  int count = 0;
  String? exportPath;

  Future<Object?> _handle(MethodCall call) async {
    switch (call.method) {
      case 'capture_enabled':
        return enabled;
      case 'set_capture_enabled':
        enabled = (call.arguments as Map)['value'] as bool;
        return null;
      case 'capture_count':
        return enabled ? count : 0;
      case 'capture_append':
        if (!enabled || count >= CaptureStore.maxSamples) return false;
        count++;
        return true;
      case 'capture_export':
        return count == 0 ? null : exportPath ?? '/tmp/samples.jsonl';
      case 'capture_clear':
        count = 0;
        return null;
    }
    return null;
  }

  void dispose() {
    TestDefaultBinaryMessengerBinding.instance.defaultBinaryMessenger
        .setMockMethodCallHandler(_channel, null);
  }
}

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();

  late _FakeDevice device;
  late CaptureStore store;

  setUp(() {
    device = _FakeDevice();
    store = CaptureStore(android: true);
  });

  tearDown(() => device.dispose());

  test('collection is off until the user turns it on', () async {
    expect(await store.isEnabled(), isFalse);
    expect(await store.count(), 0);
    expect(await store.append({'v': 1}), isFalse);
  });

  test('an accepted sample round-trips and the count follows', () async {
    await store.setEnabled(true);
    expect(await store.isEnabled(), isTrue);
    expect(await store.append({'v': 1, 'latex': 'x^2'}), isTrue);
    expect(await store.count(), 1);
    expect(await store.export(), '/tmp/samples.jsonl');

    await store.clear();
    expect(await store.count(), 0);
    expect(await store.export(), isNull);
  });

  test('boardSample keeps the geometry and drops a redundant reading', () {
    final sample = CaptureStore.boardSample(
      latex: 'x^{2}',
      expression: 'x^2',
      strokes: const [
        [
          [10.04, 20.06],
          [40.41, 60.44],
        ],
      ],
      typed: const [
        {'text': '+', 'x': 1.0, 'y': 2.0},
      ],
      canvas: const Size(360, 240),
      originalLatex: 'x^{2}',
    );
    expect(sample['latex'], 'x^{2}');
    expect(sample['canvas'], [360, 240]);
    expect(sample['typed'], [
      {'text': '+', 'x': 1.0, 'y': 2.0},
    ]);
    expect(sample.containsKey('original_latex'), isFalse);
    final strokes = sample['strokes'] as List;
    expect((strokes.single as List), [10.0, 20.1, 40.4, 60.4]);
    expect(jsonDecode(jsonEncode(sample))['v'], 1);
  });

  test('a corrected sample keeps the model reading beside the label', () {
    final sample = CaptureStore.boardSample(
      latex: 'x^{2}+1',
      expression: 'x^2 + 1',
      strokes: const [
        [
          [1, 1],
        ],
      ],
      typed: const [],
      canvas: const Size(100, 100),
      edited: true,
      originalLatex: 'x^{3}+1',
    );
    expect(sample['edited'], isTrue);
    expect(sample['original_latex'], 'x^{3}+1');
  });
}
