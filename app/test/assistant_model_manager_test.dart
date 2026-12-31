import 'dart:async';
import 'dart:io';
import 'dart:typed_data';

import 'package:crypto/crypto.dart';
import 'package:flutter/material.dart';
import 'package:flutter/services.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/features/assistant/catalog/model_catalog.dart';
import 'package:infinit/src/features/assistant/data/gguf_inspector.dart';
import 'package:infinit/src/features/assistant/data/llm_engine.dart';
import 'package:infinit/src/features/assistant/data/local_model_importer.dart';
import 'package:infinit/src/features/assistant/data/model_downloader.dart';
import 'package:infinit/src/features/assistant/data/model_registry.dart';
import 'package:infinit/src/features/assistant/pages/model_manager_page.dart';
import 'package:infinit/src/features/scanner/capture/desktop_import.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/shared/i18n/l10n.dart';
import 'package:infinit/src/shared/ui/theme.dart';

String _sha(Uint8List bytes) => sha256.convert(bytes).toString();

const _validGguf = GgufInfo(
  valid: true,
  architecture: 'qwen3',
  quantization: 'Q4_K_M',
  contextLength: 4096,
  hasChatTemplate: true,
);

Future<GgufInfo> _acceptGguf(String path) async => _validGguf;

/// Serves [body] on a loopback port, recording every Range header and honoring
/// it with a 206 when present.
Future<(HttpServer, List<String?>)> _serve(Uint8List body) async {
  final server = await HttpServer.bind(InternetAddress.loopbackIPv4, 0);
  final ranges = <String?>[];
  unawaited(
    server.forEach((request) async {
      final range = request.headers.value(HttpHeaders.rangeHeader);
      ranges.add(range);
      var start = 0;
      if (range != null && range.startsWith('bytes=')) {
        final spec = range.substring('bytes='.length);
        final dash = spec.indexOf('-');
        if (dash > 0) start = int.tryParse(spec.substring(0, dash)) ?? 0;
      }
      final slice = start >= body.length
          ? Uint8List(0)
          : Uint8List.sublistView(body, start);
      request.response.statusCode = range == null
          ? HttpStatus.ok
          : HttpStatus.partialContent;
      if (range != null) {
        request.response.headers.set(
          HttpHeaders.contentRangeHeader,
          'bytes $start-${body.length - 1}/${body.length}',
        );
      }
      request.response.headers.contentLength = slice.length;
      request.response.add(slice);
      await request.response.close();
    }),
  );
  return (server, ranges);
}

class _FakeDownloader extends ModelDownloader {
  _FakeDownloader({
    required super.storage,
    required this.bytes,
    required this.calls,
  });

  final Uint8List bytes;
  final List<String> calls;

  @override
  Future<File> download(
    ModelSpec spec, {
    DeviceCaps? caps,
    DownloadProgress? onProgress,
    bool Function()? isCancelled,
  }) async {
    calls.add(spec.id);
    onProgress?.call(bytes.length, bytes.length);
    storage.root.createSync(recursive: true);
    final file = storage.modelFile(spec.id);
    file.writeAsBytesSync(bytes, flush: true);
    return file;
  }
}

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();
  setUpAll(() async {
    // The widget binding replaces HttpClient with a 400 stub; these tests use
    // real loopback HTTP servers to exercise Range and SHA-256 behavior.
    HttpOverrides.global = null;
    I18n.instance = await I18n.load();
  });

  late Directory temp;
  late ModelStorage storage;

  setUp(() async {
    temp = await Directory.systemTemp.createTemp('infinit-models-test-');
    storage = ModelStorage(Directory('${temp.path}/models'));
  });

  tearDown(() async {
    if (await temp.exists()) await temp.delete(recursive: true);
  });

  test('resumes a partial download with an HTTP Range request', () async {
    final body = Uint8List.fromList(List.generate(4096, (i) => i % 251));
    final (server, ranges) = await _serve(body);
    addTearDown(() => server.close(force: true));
    final spec = ModelSpec(
      id: 'fixture-resume',
      name: 'Fixture Resume',
      url: 'http://${server.address.address}:${server.port}/fixture.gguf',
      sha256: _sha(body),
      sizeBytes: body.length,
      minRamMb: 512,
      contextLength: 2048,
      quantization: 'Q4',
    );
    await storage.root.create(recursive: true);
    final part = storage.partFile(spec.id);
    const prefix = 1000;
    await part.writeAsBytes(body.sublist(0, prefix), flush: true);

    final progress = <int>[];
    final downloader = ModelDownloader(
      storage: storage,
      inspector: _acceptGguf,
    );
    final file = await downloader.download(
      spec,
      onProgress: (received, total) => progress.add(received),
    );

    expect(ranges, ['bytes=$prefix-']);
    expect(await file.exists(), isTrue);
    expect(await file.readAsBytes(), body);
    expect(await part.exists(), isFalse);
    expect(progress.first, prefix);
    expect(progress.last, body.length);
  });

  test('rejects a mismatched 206 Content-Range without touching part', () async {
    final body = Uint8List.fromList(List.generate(1024, (i) => i % 19));
    final server = await HttpServer.bind(InternetAddress.loopbackIPv4, 0);
    addTearDown(() => server.close(force: true));
    unawaited(
      server.forEach((request) async {
        request.response.statusCode = HttpStatus.partialContent;
        request.response.headers.set(
          HttpHeaders.contentRangeHeader,
          'bytes 500-1023/1024',
        );
        request.response.headers.contentLength = 524;
        request.response.add(body.sublist(500));
        await request.response.close();
      }),
    );
    final spec = ModelSpec(
      id: 'fixture-bad-range',
      name: 'Bad Range',
      url: 'http://${server.address.address}:${server.port}/bad-range.gguf',
      sha256: _sha(body),
      sizeBytes: body.length,
      minRamMb: 128,
      contextLength: 1024,
      quantization: 'Q4',
    );
    await storage.root.create(recursive: true);
    final part = storage.partFile(spec.id);
    final prefix = body.sublist(0, 100);
    await part.writeAsBytes(prefix, flush: true);
    await expectLater(
      ModelDownloader(storage: storage, inspector: _acceptGguf).download(spec),
      throwsA(
        isA<ModelDownloadException>().having(
          (e) => e.code,
          'code',
          ModelDownloadException.httpError,
        ),
      ),
    );
    expect(await part.readAsBytes(), prefix);
    expect(await storage.modelFile(spec.id).exists(), isFalse);
  });

  test('rejects an incomplete part when a range request gets 416', () async {
    final body = Uint8List.fromList(List.generate(1024, (i) => i % 23));
    final server = await HttpServer.bind(InternetAddress.loopbackIPv4, 0);
    addTearDown(() => server.close(force: true));
    unawaited(
      server.forEach((request) async {
        request.response.statusCode =
            HttpStatus.requestedRangeNotSatisfiable;
        await request.response.close();
      }),
    );
    final spec = ModelSpec(
      id: 'fixture-short-part',
      name: 'Short Part',
      url: 'http://${server.address.address}:${server.port}/short.gguf',
      sha256: _sha(body),
      sizeBytes: body.length,
      minRamMb: 128,
      contextLength: 1024,
      quantization: 'Q4',
    );
    await storage.root.create(recursive: true);
    final part = storage.partFile(spec.id);
    await part.writeAsBytes(body.sublist(0, 200), flush: true);
    await expectLater(
      ModelDownloader(storage: storage, inspector: _acceptGguf).download(spec),
      throwsA(
        isA<ModelDownloadException>().having(
          (e) => e.code,
          'code',
          ModelDownloadException.httpError,
        ),
      ),
    );
    expect(await storage.modelFile(spec.id).exists(), isFalse);
    expect(await part.exists(), isFalse);
  });

  test('rejects a completed stream whose byte count mismatches the spec', () async {
    final body = Uint8List.fromList(List.generate(1024, (i) => i % 37));
    for (final (label, expectedSize) in [
      ('truncated', body.length + 512),
      ('oversized', body.length - 512),
    ]) {
      final (server, _) = await _serve(body);
      addTearDown(() => server.close(force: true));
      final spec = ModelSpec(
        id: 'fixture-size-$label',
        name: 'Size $label',
        url: 'http://${server.address.address}:${server.port}/size.gguf',
        sha256: '',
        sizeBytes: expectedSize,
        minRamMb: 128,
        contextLength: 1024,
        quantization: 'Q4',
      );
      await expectLater(
        ModelDownloader(storage: storage, inspector: _acceptGguf).download(spec),
        throwsA(
          isA<ModelDownloadException>().having(
            (e) => e.code,
            'code',
            ModelDownloadException.httpError,
          ),
        ),
      );
      expect(await storage.partFile(spec.id).exists(), isFalse);
      expect(await storage.modelFile(spec.id).exists(), isFalse);
    }
  });

  test('rejects a second concurrent download for the same model', () async {
    final body = Uint8List.fromList(List.generate(2048, (i) => i % 29));
    final server = await HttpServer.bind(InternetAddress.loopbackIPv4, 0);
    addTearDown(() => server.close(force: true));
    final release = Completer<void>();
    unawaited(
      server.forEach((request) async {
        request.response.statusCode = HttpStatus.ok;
        request.response.headers.contentLength = body.length;
        request.response.add(body.sublist(0, 512));
        await request.response.flush();
        await release.future;
        request.response.add(body.sublist(512));
        await request.response.close();
      }),
    );
    final spec = ModelSpec(
      id: 'fixture-concurrent',
      name: 'Concurrent',
      url: 'http://${server.address.address}:${server.port}/m.gguf',
      sha256: _sha(body),
      sizeBytes: body.length,
      minRamMb: 128,
      contextLength: 1024,
      quantization: 'Q4',
    );
    final downloader = ModelDownloader(
      storage: storage,
      inspector: _acceptGguf,
    );
    final progress = Completer<void>();
    final first = downloader.download(
      spec,
      onProgress: (received, total) {
        if (!progress.isCompleted) progress.complete();
      },
    );
    await progress.future.timeout(const Duration(seconds: 3));
    expect(downloader.isDownloading(spec.id), isTrue);
    await expectLater(
      downloader.download(spec),
      throwsA(isA<ModelDownloadException>()),
    );
    release.complete();
    final file = await first.timeout(const Duration(seconds: 3));
    expect(await file.readAsBytes(), body);
  });

  test('restarts from zero when the server ignores Range', () async {
    final body = Uint8List.fromList(List.generate(512, (i) => i % 17));
    final server = await HttpServer.bind(InternetAddress.loopbackIPv4, 0);
    addTearDown(() => server.close(force: true));
    final ranges = <String?>[];
    unawaited(
      server.forEach((request) async {
        ranges.add(request.headers.value(HttpHeaders.rangeHeader));
        request.response.headers.contentLength = body.length;
        request.response.add(body);
        await request.response.close();
      }),
    );
    final spec = ModelSpec(
      id: 'fixture-ignore-range',
      name: 'Fixture',
      url: 'http://${server.address.address}:${server.port}/m.gguf',
      sha256: _sha(body),
      sizeBytes: body.length,
      minRamMb: 128,
      contextLength: 1024,
      quantization: 'Q4',
    );
    await storage.root.create(recursive: true);
    await storage
        .partFile(spec.id)
        .writeAsBytes(Uint8List.fromList(List.filled(100, 7)));

    final file = await ModelDownloader(
      storage: storage,
      inspector: _acceptGguf,
    ).download(spec);
    expect(ranges, ['bytes=100-']);
    expect(await file.readAsBytes(), body);
  });

  test('rejects a SHA-256 mismatch and deletes the temporary file', () async {
    final body = Uint8List.fromList(List.generate(2048, (i) => i % 31));
    final (server, _) = await _serve(body);
    addTearDown(() => server.close(force: true));
    final spec = ModelSpec(
      id: 'fixture-bad-hash',
      name: 'Fixture Bad Hash',
      url: 'http://${server.address.address}:${server.port}/bad.gguf',
      sha256: '0' * 64,
      sizeBytes: body.length,
      minRamMb: 128,
      contextLength: 1024,
      quantization: 'Q4',
    );

    await expectLater(
      ModelDownloader(storage: storage, inspector: _acceptGguf).download(spec),
      throwsA(
        isA<ModelDownloadException>().having(
          (e) => e.code,
          'code',
          ModelDownloadException.sha256Mismatch,
        ),
      ),
    );
    expect(await storage.partFile(spec.id).exists(), isFalse);
    expect(await storage.modelFile(spec.id).exists(), isFalse);
  });

  test(
    'cancel stops an in-flight download and keeps the partial file',
    () async {
      final body = Uint8List.fromList(List.generate(4096, (i) => i % 251));
      final server = await HttpServer.bind(InternetAddress.loopbackIPv4, 0);
      addTearDown(() => server.close(force: true));
      final firstChunkSent = Completer<void>();
      unawaited(
        server.forEach((request) async {
          try {
            request.response.statusCode = HttpStatus.ok;
            request.response.headers.contentLength = body.length;
            request.response.add(body.sublist(0, 512));
            await request.response.flush();
            if (!firstChunkSent.isCompleted) firstChunkSent.complete();
            await Future<void>.delayed(const Duration(milliseconds: 500));
            request.response.add(body.sublist(512));
            await request.response.close();
          } catch (_) {
            // The client cancels and closes the connection mid-response.
          }
        }),
      );
      final spec = ModelSpec(
        id: 'fixture-cancel',
        name: 'Fixture Cancel',
        url: 'http://${server.address.address}:${server.port}/cancel.gguf',
        sha256: _sha(body),
        sizeBytes: body.length,
        minRamMb: 128,
        contextLength: 1024,
        quantization: 'Q4',
      );
      final downloader = ModelDownloader(
        storage: storage,
        inspector: _acceptGguf,
      );
      final gotBytes = Completer<void>();
      final future = downloader.download(
        spec,
        onProgress: (received, total) {
          if (received > 0 && !gotBytes.isCompleted) gotBytes.complete();
        },
      );
      await firstChunkSent.future.timeout(const Duration(seconds: 3));
      await gotBytes.future.timeout(const Duration(seconds: 3));
      expect(downloader.isDownloading(spec.id), isTrue);
      expect(downloader.cancelDownload(spec.id), isTrue);
      await expectLater(
        future,
        throwsA(
          isA<ModelDownloadException>().having(
            (e) => e.code,
            'code',
            ModelDownloadException.cancelled,
          ),
        ),
      );
      expect(downloader.isDownloading(spec.id), isFalse);
      expect(await storage.partFile(spec.id).exists(), isTrue);
      expect(await storage.partFile(spec.id).length(), greaterThan(0));
      expect(await storage.modelFile(spec.id).exists(), isFalse);
    },
  );

  test('RAM assessment warns only when measured headroom is insufficient', () {
    const spec = ModelSpec(
      id: 'fixture',
      name: 'Fixture',
      url: 'http://example.invalid/m.gguf',
      sha256: 'abc',
      sizeBytes: 100,
      minRamMb: 4096,
      contextLength: 4096,
      quantization: 'Q4',
    );
    final low = assessRam(
      spec,
      const DeviceCaps(
        totalRamMb: 6144,
        availRamMb: 1024,
        cpuCores: 8,
        vulkan: false,
      ),
    );
    expect(low.insufficient, isTrue);
    expect(low.deficitMb, 3072);

    final enough = assessRam(
      spec,
      const DeviceCaps(
        totalRamMb: 16384,
        availRamMb: 9000,
        cpuCores: 8,
        vulkan: false,
      ),
    );
    expect(enough.insufficient, isFalse);

    // Unknown capabilities (0 available) must not raise a false alarm.
    expect(assessRam(spec, DeviceCaps.unknown).insufficient, isFalse);
  });

  testWidgets('non-permissive model shows a licence notice before download', (
    tester,
  ) async {
    final opened = <String>[];
    const permissive = ModelSpec(
      id: 'apache-model',
      name: 'Apache Model',
      url: 'https://huggingface.co/owner/apache/resolve/main/a.gguf',
      sha256: 'abc',
      sizeBytes: 100,
      minRamMb: 1,
      contextLength: 4096,
      quantization: 'Q4_K_M',
      qualityRank: 1,
      repo: 'owner/apache',
      license: 'Apache-2.0',
    );
    const custom = ModelSpec(
      id: 'custom-model',
      name: 'Custom Model',
      url: 'https://huggingface.co/owner/custom/resolve/main/c.gguf',
      sha256: 'def',
      sizeBytes: 100,
      minRamMb: 1,
      contextLength: 4096,
      quantization: 'Q4_K_M',
      qualityRank: 2,
      repo: 'owner/custom',
      license: 'Gemma',
    );
    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false, palette: OdePalette.indigo),
        home: Scaffold(
          body: SingleChildScrollView(
            child: ModelManagerPage(
              l10n: const L10n(Locale('en')),
              catalog: const [permissive, custom],
              storage: storage,
              caps: const DeviceCaps(
                totalRamMb: 8192,
                availRamMb: 4096,
                cpuCores: 4,
                vulkan: false,
              ),
              openExternalUrl: (url) async {
                opened.add(url);
                return true;
              },
            ),
          ),
        ),
      ),
    );
    await tester.runAsync(
      () => Future<void>.delayed(const Duration(milliseconds: 50)),
    );
    await tester.pumpAndSettle();
    expect(
      find.byKey(const ValueKey('license-notice-apache-model')),
      findsNothing,
    );
    expect(
      find.byKey(const ValueKey('license-notice-custom-model')),
      findsOneWidget,
    );
    final terms = find.byKey(const ValueKey('license-terms-custom-model'));
    await tester.ensureVisible(terms);
    await tester.tap(terms);
    await tester.pumpAndSettle();
    expect(opened, ['https://huggingface.co/owner/custom']);
  });

  testWidgets('model manager shows the empty catalogue state', (tester) async {
    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false, palette: OdePalette.indigo),
        home: Scaffold(
          body: SingleChildScrollView(
            child: ModelManagerPage(
              l10n: const L10n(Locale('en')),
              catalog: const [],
              storage: storage,
            ),
          ),
        ),
      ),
    );
    await tester.pumpAndSettle();
    expect(find.byIcon(Icons.inventory_2_outlined), findsOneWidget);
    expect(find.byType(AlertDialog), findsNothing);
  });

  testWidgets('model manager shows a non-blocking low-RAM warning banner', (
    tester,
  ) async {
    final body = Uint8List.fromList(List.generate(1024, (i) => i % 23));
    final calls = <String>[];
    final downloader = _FakeDownloader(
      storage: storage,
      bytes: body,
      calls: calls,
    );
    final spec = ModelSpec(
      id: 'fixture-ui',
      name: 'Fixture UI',
      url: 'http://example.invalid/m.gguf',
      sha256: _sha(body),
      sizeBytes: body.length,
      minRamMb: 8192,
      contextLength: 4096,
      quantization: 'Q4',
    );

    Future<void> pump(DeviceCaps caps) async {
      await tester.pumpWidget(
        MaterialApp(
          theme: buildOdeTheme(dark: false, palette: OdePalette.indigo),
          home: Scaffold(
            body: SingleChildScrollView(
              key: ValueKey('${spec.id}-${caps.availRamMb}'),
              child: ModelManagerPage(
                l10n: const L10n(Locale('en')),
                catalog: [spec],
                storage: storage,
                downloader: downloader,
                caps: caps,
              ),
            ),
          ),
        ),
      );
      await tester.runAsync(
        () => Future<void>.delayed(const Duration(milliseconds: 50)),
      );
      await tester.pumpAndSettle();
    }

    await pump(
      const DeviceCaps(
        totalRamMb: 6144,
        availRamMb: 1024,
        cpuCores: 8,
        vulkan: false,
      ),
    );
    expect(find.text('Fixture UI'), findsOneWidget);
    expect(
      find.byKey(const ValueKey('ram-warning-fixture-ui')),
      findsOneWidget,
    );
    expect(find.text('Low memory'), findsOneWidget);
    expect(find.byType(AlertDialog), findsNothing);

    // The warning is a banner, not a modal gate: the download still starts.
    await tester.tap(find.byIcon(Icons.download_rounded));
    await tester.pump();
    await tester.runAsync(
      () => Future<void>.delayed(const Duration(milliseconds: 50)),
    );
    await tester.pumpAndSettle();
    expect(calls, [spec.id]);
    expect(
      await tester.runAsync(() => storage.modelFile(spec.id).exists()),
      isTrue,
    );
    expect(find.byType(AlertDialog), findsNothing);

    // With enough RAM the banner disappears.
    await pump(
      const DeviceCaps(
        totalRamMb: 16384,
        availRamMb: 9000,
        cpuCores: 8,
        vulkan: false,
      ),
    );
    expect(find.byKey(const ValueKey('ram-warning-fixture-ui')), findsNothing);
    expect(find.text('Low memory'), findsNothing);
    expect(calls, [spec.id]);
  });

  testWidgets('desktop drag-and-drop imports a dropped .gguf file', (
    tester,
  ) async {
    final source = File('${temp.path}/drop-test.gguf')
      ..writeAsBytesSync(const [1, 2, 3, 4]);
    final registry = ModelRegistryStore.memory();
    await tester.runAsync(() => registry.load());
    final importer = LocalModelImporter(
      storage: storage,
      registry: registry,
      inspector: _acceptGguf,
    );
    const channel = MethodChannel('test/model-drop');
    final drop = DesktopImageImport(channel: channel, supported: true);
    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false, palette: OdePalette.indigo),
        home: Scaffold(
          body: SingleChildScrollView(
            child: ModelManagerPage(
              l10n: const L10n(Locale('en')),
              catalog: const [],
              storage: storage,
              registry: registry,
              importer: importer,
              desktopDrop: drop,
              caps: DeviceCaps.unknown,
            ),
          ),
        ),
      ),
    );
    await tester.runAsync(
      () => Future<void>.delayed(const Duration(milliseconds: 50)),
    );
    await tester.pumpAndSettle();

    final messenger =
        TestDefaultBinaryMessengerBinding.instance.defaultBinaryMessenger;
    await tester.runAsync(() async {
      await messenger.handlePlatformMessage(
        channel.name,
        const StandardMethodCodec().encodeMethodCall(
          MethodCall('drop', source.path),
        ),
        (_) {},
      );
    });
    await tester.pumpAndSettle();

    final entry = registry.entry('local-drop-test');
    expect(entry, isNotNull);
    expect(entry!.source, ModelSource.local);
    expect(entry.localPath, source.absolute.path);
    expect(find.text('drop-test.gguf'), findsWidgets);

    // Non-GGUF drops stay with the scanner flow and are ignored here.
    final image = File('${temp.path}/page.png')..writeAsBytesSync([1]);
    await tester.runAsync(() async {
      await messenger.handlePlatformMessage(
        channel.name,
        const StandardMethodCodec().encodeMethodCall(
          MethodCall('drop', image.path),
        ),
        (_) {},
      );
    });
    await tester.pumpAndSettle();
    expect(registry.entries, hasLength(1));
  });

  test('parses Linux and Windows disk-space probe output', () {
    expect(
      parseDfAvailableBytes(
        'Filesystem 1024-blocks Used Available Capacity Mounted on\n'
        '/dev/sda1 1000 400 600 40% /\n',
      ),
      600 * 1024,
    );
    expect(parseDfAvailableBytes('not a table'), isNull);
    expect(parseDfAvailableBytes('h\nbad row'), isNull);
    expect(parseWindowsFreeBytes('123456\r\n'), 123456);
    expect(parseWindowsFreeBytes('nope'), isNull);
    expect(windowsDriveRoot(r'C:\Users\me\models'), 'C:\\');
    expect(windowsDriveRoot(r'\\server\share\models'), r'\\server\share');
    expect(windowsDriveRoot('/home/me/models'), isNull);
  });

  test('probes Windows free space through PowerShell DriveInfo', () async {
    String? seenCommand;
    final result = await probeWindowsDiskSpace(
      Directory(r'C:\Users\me\models'),
      runProcess: (executable, arguments) async {
        expect(executable, 'powershell');
        seenCommand = arguments.last;
        return ProcessResult(1, 0, '987654\n', '');
      },
    );
    expect(result, 987654);
    expect(seenCommand, contains("DriveInfo('C:\\')"));
  });

  test('probes Android free space through the settings channel', () async {
    const channel = MethodChannel('test/disk-space');
    final messenger =
        TestDefaultBinaryMessengerBinding.instance.defaultBinaryMessenger;
    messenger.setMockMethodCallHandler(channel, (call) async {
      expect(call.method, 'free_disk_space');
      expect((call.arguments as Map)['path'], '/data/user/0/models');
      return 123456789;
    });
    addTearDown(() => messenger.setMockMethodCallHandler(channel, null));
    expect(
      await probeAndroidDiskSpace(
        Directory('/data/user/0/models'),
        channel: channel,
      ),
      123456789,
    );
  });
}
