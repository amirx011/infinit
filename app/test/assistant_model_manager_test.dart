import 'dart:async';
import 'dart:io';
import 'dart:typed_data';

import 'package:crypto/crypto.dart';
import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/features/assistant/catalog/model_catalog.dart';
import 'package:infinit/src/features/assistant/data/llm_engine.dart';
import 'package:infinit/src/features/assistant/data/model_downloader.dart';
import 'package:infinit/src/features/assistant/pages/model_manager_page.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/shared/i18n/l10n.dart';
import 'package:infinit/src/shared/ui/theme.dart';

String _sha(Uint8List bytes) => sha256.convert(bytes).toString();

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
    final downloader = ModelDownloader(storage: storage);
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

    final file = await ModelDownloader(storage: storage).download(spec);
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
      ModelDownloader(storage: storage).download(spec),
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

  testWidgets('model manager warns on low RAM and downloads when confirmed', (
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
    await tester.tap(find.byIcon(Icons.download_rounded));
    await tester.pumpAndSettle();
    expect(find.byType(AlertDialog), findsOneWidget);
    // Cancel must not start the transfer.
    await tester.tap(find.text('Cancel'));
    await tester.pumpAndSettle();
    expect(find.byType(AlertDialog), findsNothing);
    expect(calls, isEmpty);
    expect(
      await tester.runAsync(() => storage.modelFile(spec.id).exists()),
      isFalse,
    );

    // With enough RAM the download runs and the model becomes usable.
    await pump(
      const DeviceCaps(
        totalRamMb: 16384,
        availRamMb: 9000,
        cpuCores: 8,
        vulkan: false,
      ),
    );
    await tester.tap(find.byIcon(Icons.download_rounded));
    await tester.pump();
    await tester.pump(const Duration(milliseconds: 100));
    expect(
      await tester.runAsync(() => storage.modelFile(spec.id).exists()),
      isTrue,
    );
    expect(find.byIcon(Icons.offline_bolt_outlined), findsOneWidget);
    expect(calls, [spec.id]);
  });
}
