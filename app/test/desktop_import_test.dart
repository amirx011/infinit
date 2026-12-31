import 'dart:io';

import 'package:flutter/services.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/features/scanner/capture/desktop_import.dart';

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();

  late Directory directory;

  setUp(() async {
    directory = await Directory.systemTemp.createTemp('infinit-import-test');
  });

  tearDown(() async {
    if (directory.existsSync()) await directory.delete(recursive: true);
  });

  File file(String name, [List<int> bytes = const [1, 2, 3]]) {
    return File('${directory.path}/$name')..writeAsBytesSync(bytes);
  }

  test('readPath returns the file bytes and keeps a user file', () async {
    final source = file('page.png');
    final import = DesktopImageImport(supported: true);

    final image = await import.readPath(source.path);

    expect(image, isNotNull);
    expect(image!.bytes, [1, 2, 3]);
    expect(image.name, 'page.png');
    expect(source.existsSync(), isTrue);
  });

  test('readPath keeps a user file whose name looks like a paste', () async {
    final source = file('infinit-paste-42.bmp');
    final import = DesktopImageImport(supported: true);

    final dropped = await import.readPath(source.path);
    expect(dropped, isNotNull);
    expect(source.existsSync(), isTrue);

    // Even the clipboard flow must not delete a file the user copied from a
    // file manager rather than one the runner generated.
    final pasted = await import.readPath(source.path, temporary: true);
    expect(pasted, isNotNull);
    expect(source.existsSync(), isTrue);
  });

  test('readPath removes the runner temporary paste image', () async {
    final dir = Directory(
      '${Directory.systemTemp.path}${Platform.pathSeparator}infinit-paste',
    );
    await dir.create(recursive: true);
    final source = File(
      '${dir.path}${Platform.pathSeparator}'
      'paste-${DateTime.now().microsecondsSinceEpoch}.png',
    )..writeAsBytesSync([1, 2, 3]);
    addTearDown(() {
      if (source.existsSync()) source.deleteSync();
    });
    final import = DesktopImageImport(supported: true);

    final image = await import.readPath(source.path, temporary: true);

    expect(image, isNotNull);
    expect(image!.bytes, [1, 2, 3]);
    expect(source.existsSync(), isFalse);
  });

  test('readPath rejects a missing or empty file', () async {
    final import = DesktopImageImport(supported: true);
    final empty = file('empty.png', const []);

    expect(await import.readPath('${directory.path}/missing.png'), isNull);
    expect(await import.readPath(empty.path), isNull);
  });

  test(
    'clipboardPath returns the native path and tolerates no channel',
    () async {
      const channel = MethodChannel('test/import-paste');
      final messenger =
          TestDefaultBinaryMessengerBinding.instance.defaultBinaryMessenger;
      final import = DesktopImageImport(channel: channel, supported: true);

      messenger.setMockMethodCallHandler(
        channel,
        (call) async => call.method == 'paste' ? '/tmp/paste.png' : null,
      );
      addTearDown(() => messenger.setMockMethodCallHandler(channel, null));

      expect(await import.clipboardPath(), '/tmp/paste.png');

      messenger.setMockMethodCallHandler(channel, null);
      expect(await import.clipboardPath(), isNull);
    },
  );

  test('the channel delivers a native drop to the listener', () async {
    const channel = MethodChannel('test/import-drop');
    final messenger =
        TestDefaultBinaryMessengerBinding.instance.defaultBinaryMessenger;
    final import = DesktopImageImport(channel: channel, supported: true);
    String? dropped;
    import.start((path) async => dropped = path);
    addTearDown(import.stop);

    await messenger.handlePlatformMessage(
      channel.name,
      const StandardMethodCodec().encodeMethodCall(
        const MethodCall('drop', '/tmp/page.png'),
      ),
      (_) {},
    );

    expect(dropped, '/tmp/page.png');
  });

  test('two listeners on the same channel both receive a drop', () async {
    const channel = MethodChannel('test/import-multi-drop');
    final messenger =
        TestDefaultBinaryMessengerBinding.instance.defaultBinaryMessenger;
    final scan = DesktopImageImport(channel: channel, supported: true);
    final models = DesktopImageImport(channel: channel, supported: true);
    final received = <String>[];
    scan.start((path) async => received.add('scan:$path'));
    models.start((path) async => received.add('models:$path'));
    addTearDown(scan.stop);
    addTearDown(models.stop);

    await messenger.handlePlatformMessage(
      channel.name,
      const StandardMethodCodec().encodeMethodCall(
        const MethodCall('drop', '/tmp/model.gguf'),
      ),
      (_) {},
    );
    expect(received, ['scan:/tmp/model.gguf', 'models:/tmp/model.gguf']);

    scan.stop();
    await messenger.handlePlatformMessage(
      channel.name,
      const StandardMethodCodec().encodeMethodCall(
        const MethodCall('drop', '/tmp/second.gguf'),
      ),
      (_) {},
    );
    expect(received, [
      'scan:/tmp/model.gguf',
      'models:/tmp/model.gguf',
      'models:/tmp/second.gguf',
    ]);
  });

  test('a non-desktop build never registers the channel', () async {
    const channel = MethodChannel('test/import-unsupported');
    final messenger =
        TestDefaultBinaryMessengerBinding.instance.defaultBinaryMessenger;
    final import = DesktopImageImport(channel: channel, supported: false);
    var called = false;
    import.start((path) async => called = true);

    await messenger.handlePlatformMessage(
      channel.name,
      const StandardMethodCodec().encodeMethodCall(
        const MethodCall('drop', '/tmp/page.png'),
      ),
      (_) {},
    );

    expect(called, isFalse);
  });
}
