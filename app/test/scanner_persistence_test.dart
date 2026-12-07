// The Android side of the two persistence stores is a method channel. These
// tests pin the method names: the Dart and Kotlin sides used to disagree, and
// the store swallowed the MissingPluginException, so the board and the personal
// ink bank silently never survived a restart on Android.
import 'package:flutter/services.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/scanner/board_store.dart';
import 'package:infinit/src/scanner/prototype_store.dart';

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();

  const channel = MethodChannel('ir.infinit/settings');
  final messenger =
      TestDefaultBinaryMessengerBinding.instance.defaultBinaryMessenger;

  late List<MethodCall> calls;
  late Map<String, String> stored;

  setUp(() {
    calls = [];
    stored = {};
    // load_/save_/clear_ act on one slot, so the mock keys by the suffix.
    String slot(String method) =>
        method.replaceFirst(RegExp('^(load|save|clear)_'), '');
    messenger.setMockMethodCallHandler(channel, (call) async {
      calls.add(call);
      final key = slot(call.method);
      switch (call.method) {
        case 'load_board':
        case 'load_samples':
        case 'load_ink_samples':
          return stored[key];
        case 'save_board':
        case 'save_samples':
        case 'save_ink_samples':
          final args = call.arguments as Map<Object?, Object?>;
          stored[key] = args['data'] as String;
          return null;
        case 'clear_board':
        case 'clear_samples':
        case 'clear_ink_samples':
          stored.remove(key);
          return null;
      }
      return null;
    });
  });

  tearDown(() => messenger.setMockMethodCallHandler(channel, null));

  List<String> methods() => [for (final call in calls) call.method];

  test('the Android board store uses the native board methods', () async {
    final store = BoardStore(channel: channel, android: true);

    await store.save({'width': 1200.0, 'strokes': <dynamic>[]});
    expect(methods(), contains('save_board'));

    final loaded = await store.load();
    expect(loaded, isNotNull);
    expect(loaded!['width'], 1200.0);

    await store.clear();
    expect(methods(), contains('clear_board'));
    expect(stored, isEmpty);
  });

  test('the Android ink bank uses the dedicated ink methods', () async {
    final store = PrototypeStore(channel: channel, android: true);

    await store.saveInk(Uint8List.fromList([1, 2, 3, 4]));
    expect(methods(), contains('save_ink_samples'));

    final ink = await store.loadInk();
    expect(ink, [1, 2, 3, 4]);

    await store.clearInk();
    expect(methods(), contains('clear_ink_samples'));
    expect(stored, isEmpty);
  });

  test('the Android raster bank keeps its own methods', () async {
    final store = PrototypeStore(channel: channel, android: true);

    await store.save(Uint8List.fromList([9, 8]));
    expect(methods(), contains('save_samples'));

    final raster = await store.load();
    expect(raster, [9, 8]);

    await store.clear();
    expect(methods(), contains('clear_samples'));
  });
}
