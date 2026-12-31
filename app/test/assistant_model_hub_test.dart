import 'dart:async';
import 'dart:convert';
import 'dart:io';

import 'package:crypto/crypto.dart';
import 'package:flutter/material.dart';
import 'package:flutter/services.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/features/assistant/catalog/model_catalog.dart';
import 'package:infinit/src/features/assistant/data/gguf_inspector.dart';
import 'package:infinit/src/features/assistant/data/llm_engine.dart';
import 'package:infinit/src/features/assistant/data/local_model_importer.dart';
import 'package:infinit/src/features/assistant/data/mock_llm_engine.dart';
import 'package:infinit/src/features/assistant/data/model_downloader.dart';
import 'package:infinit/src/features/assistant/data/model_registry.dart';
import 'package:infinit/src/features/assistant/data/resource_profile.dart';
import 'package:infinit/src/features/assistant/orchestrator/assistant_prompt.dart';
import 'package:infinit/src/features/assistant/orchestrator/chat_template.dart';
import 'package:infinit/src/features/assistant/orchestrator/math_orchestrator.dart';
import 'package:infinit/src/features/assistant/orchestrator/tool_dispatcher.dart';
import 'package:infinit/src/features/assistant/pages/assistant_page.dart';
import 'package:infinit/src/features/assistant/pages/model_manager_page.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/shared/i18n/l10n.dart';
import 'package:infinit/src/shared/ui/theme.dart';

const _validGguf = GgufInfo(
  valid: true,
  architecture: 'qwen3',
  quantization: 'Q4_K_M',
  contextLength: 4096,
  hasChatTemplate: true,
);

Future<GgufInfo> _acceptGguf(String path) async => _validGguf;

class _RecordingHttpHeaders implements HttpHeaders {
  final values = <String, Object?>{};

  @override
  void set(String name, Object value, {bool preserveHeaderCase = false}) {
    values[name.toLowerCase()] = value;
  }

  @override
  String? value(String name) => values[name.toLowerCase()]?.toString();

  @override
  dynamic noSuchMethod(Invocation invocation) => super.noSuchMethod(invocation);
}

class _FakeDownloadResponse extends Stream<List<int>>
    implements HttpClientResponse {
  _FakeDownloadResponse(this.body);

  final List<int> body;

  @override
  int get statusCode => HttpStatus.ok;

  @override
  StreamSubscription<List<int>> listen(
    void Function(List<int>)? onData, {
    Function? onError,
    void Function()? onDone,
    bool? cancelOnError,
  }) => Stream<List<int>>.value(body).listen(
    onData,
    onError: onError,
    onDone: onDone,
    cancelOnError: cancelOnError,
  );

  @override
  dynamic noSuchMethod(Invocation invocation) => super.noSuchMethod(invocation);
}

class _FakeDownloadRequest implements HttpClientRequest {
  _FakeDownloadRequest(this.response);

  final HttpClientResponse response;

  @override
  final headers = _RecordingHttpHeaders();

  @override
  Future<HttpClientResponse> close() async => response;

  @override
  dynamic noSuchMethod(Invocation invocation) => super.noSuchMethod(invocation);
}

class _FakeDownloadClient implements HttpClient {
  _FakeDownloadClient(this.body);

  final List<int> body;
  final requests = <_FakeDownloadRequest>[];

  @override
  Future<HttpClientRequest> getUrl(Uri url) async {
    final request = _FakeDownloadRequest(_FakeDownloadResponse(body));
    requests.add(request);
    return request;
  }

  @override
  void close({bool force = false}) {}

  @override
  dynamic noSuchMethod(Invocation invocation) => super.noSuchMethod(invocation);
}

class _NoopBridge implements MathCoreBridge {
  @override
  Future<Map<String, dynamic>> evaluateExpression({
    required String expression,
    required String action,
    String variable = 'x',
    String mode = 'strict_exact',
    Map<String, dynamic>? env,
  }) async => {'ok': false, 'error': 'not used in this test'};

  @override
  Future<Map<String, dynamic>> solveRequest(
    Map<String, dynamic> request,
  ) async => {'ok': false, 'error': 'not used in this test'};

  @override
  Future<void> dispose() async {}
}

class _GatePersistence implements ModelRegistryPersistence {
  final starts = <Completer<void>>[];
  final writes = <Object?>[];
  int active = 0;
  int maxActive = 0;

  @override
  Future<Object?> load() async => null;

  @override
  Future<void> save(Object? data) async {
    active++;
    if (active > maxActive) maxActive = active;
    final gate = Completer<void>();
    starts.add(gate);
    try {
      await gate.future;
      writes.add(data);
    } finally {
      active--;
    }
  }
}

class _RecordingEngine extends MockLlmEngine {
  String? loadedPath;
  LlmParams? loadedParams;

  @override
  Future<void> loadModel(String modelPath, LlmParams params) async {
    loadedPath = modelPath;
    loadedParams = params;
    await super.loadModel(modelPath, params);
  }
}

class _ControlledScanStorage extends ModelStorage {
  _ControlledScanStorage(super.root);

  int phase = 0;
  int phase2Calls = 0;
  Completer<void>? firstScanStarted;
  Completer<void>? firstScanGate;
  String? presentInSecondScan;

  @override
  Future<bool> isInstalled(String id) async {
    if (phase == 0) return super.isInstalled(id);
    if (phase == 1) {
      final started = firstScanStarted;
      if (started != null && !started.isCompleted) started.complete();
      final gate = firstScanGate;
      if (gate != null && !gate.isCompleted) await gate.future;
      return false;
    }
    phase2Calls++;
    return id == presentInSecondScan;
  }
}

class _InstantDownloader extends ModelDownloader {
  _InstantDownloader({required super.storage});

  @override
  Future<File> download(
    ModelSpec spec, {
    DeviceCaps? caps,
    DownloadProgress? onProgress,
    bool Function()? isCancelled,
  }) async {
    onProgress?.call(spec.sizeBytes, spec.sizeBytes);
    return storage.modelFile(spec.id);
  }
}

class _FakeHfDownloader extends HfModelDownloader {
  _FakeHfDownloader({required super.storage, super.registry});

  final fetchCalls = <(String, String?, String?)>[];
  final downloads = <String>[];

  @override
  Future<List<HfRepoFile>> fetchRepoFiles(
    String input, {
    String? hfHost,
    String? hfToken,
  }) async {
    fetchCalls.add((input, hfHost, hfToken));
    return [
      HfRepoFile(
        path: 'repo/model-Q4_K_M.gguf',
        downloadUrl: 'https://huggingface.co/owner/repo/resolve/main/repo/model-Q4_K_M.gguf',
        revision: 'main',
        repo: 'owner/repo',
        sizeBytes: 4,
        sha256: '',
      ),
    ];
  }

  @override
  Future<File> download(
    ModelSpec spec, {
    DeviceCaps? caps,
    DownloadProgress? onProgress,
    bool Function()? isCancelled,
  }) async {
    downloads.add(spec.id);
    storage.root.createSync(recursive: true);
    final file = storage.modelFile(spec.id);
    file.writeAsBytesSync(const [1, 2, 3, 4], flush: true);
    onProgress?.call(4, 4);
    return file;
  }
}

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();
  setUpAll(() async {
    HttpOverrides.global = null;
    I18n.instance = await I18n.load();
  });

  late Directory temp;
  late ModelStorage storage;

  setUp(() async {
    temp = await Directory.systemTemp.createTemp('infinit-model-hub-');
    storage = ModelStorage(Directory('${temp.path}/models'));
  });

  tearDown(() async {
    if (await temp.exists()) await temp.delete(recursive: true);
  });

  group('model catalogue asset', () {
    test('shipped JSON parses and matches the const catalog mirror', () {
      final source = File('assets/assistant/model_catalog.json')
          .readAsStringSync();
      final decoded = jsonDecode(source) as Map<String, dynamic>;
      expect(decoded['schema_version'], 1);
      expect(decoded['default_hf_host'], 'huggingface.co');
      final parsed = parseModelCatalogJson(source);
      expect(parsed, hasLength(21));
      expect(
        parsed.map((spec) => spec.toJson()).toList(),
        kModelCatalog.map((spec) => spec.toJson()).toList(),
      );
      for (final spec in parsed) {
        expect(spec.repo, contains('/'));
        expect(spec.filename, endsWith('.gguf'));
        expect(spec.contextLength, 4096);
        expect(spec.license, isNotEmpty);
        expect(spec.revision, matches(RegExp(r'^[0-9a-f]{40}$')));
        expect(spec.sha256, matches(RegExp(r'^[0-9a-f]{64}$')));
      }
    });

    test('classifies model licences and derives upstream terms links', () {
      const permissive = ModelSpec(
        id: 'apache',
        name: 'Apache',
        url: 'https://hf-mirror.com/owner/repo/resolve/main/a.gguf',
        sha256: '',
        sizeBytes: 0,
        minRamMb: 0,
        contextLength: 4096,
        quantization: '',
        repo: 'owner/repo',
        license: 'Apache-2.0',
      );
      expect(permissive.licenseNeedsNotice, isFalse);
      expect(permissive.licenseTermsUrl, 'https://hf-mirror.com/owner/repo');

      const custom = ModelSpec(
        id: 'custom',
        name: 'Custom',
        url: 'https://huggingface.co/owner/custom/resolve/main/c.gguf',
        sha256: '',
        sizeBytes: 0,
        minRamMb: 0,
        contextLength: 4096,
        quantization: '',
        repo: 'owner/custom',
        license: 'Gemma',
      );
      expect(custom.licenseNeedsNotice, isTrue);
      expect(custom.licenseTermsUrl, 'https://huggingface.co/owner/custom');

      final withoutNotice = kModelCatalog.where(
        (spec) => !spec.licenseNeedsNotice,
      );
      final withNotice = kModelCatalog.where((spec) => spec.licenseNeedsNotice);
      expect(withoutNotice, isNotEmpty);
      expect(withNotice, isNotEmpty);
      expect(
        withNotice.every((spec) => (spec.licenseTermsUrl ?? '').isNotEmpty),
        isTrue,
      );
    });

    test('parser rejects malformed documents and skips invalid entries', () {
      expect(() => parseModelCatalogJson('{}'), throwsFormatException);
      expect(() => parseModelCatalogJson('[]'), throwsFormatException);
      expect(
        () => parseModelCatalogJson('{"models":"nope"}'),
        throwsFormatException,
      );
      final models = parseModelCatalogJson(
        jsonEncode({
          'models': [
            {'id': 'a', 'name': 'A'},
            {'id': 'a', 'name': 'Duplicate'},
            {'name': 'Missing id'},
            'junk',
            {'id': 'b', 'name': 'B'},
          ],
        }),
      );
      expect(models.map((spec) => spec.id), ['a', 'b']);
    });
  });

  group('ModelRegistryStore', () {
    test(
      'persists active model, paths and overrides across restarts',
      () async {
        final persistence = MemoryModelRegistryPersistence();
        final store = ModelRegistryStore(persistence);
        await store.load();
        final file = File('${temp.path}/linked.gguf')..writeAsBytesSync([1, 2]);
        await store.register(
          ModelRegistryEntry(
            id: 'local-linked',
            name: 'Linked',
            localPath: file.path,
            source: ModelSource.local,
            filename: 'linked.gguf',
            sizeBytes: 2,
          ),
          makeActive: true,
        );
        await store.updateOverrides(
          'local-linked',
          const ModelOverrides(
            chatTemplateMode: 'gemma',
            enableToolCalling: false,
            enableThinking: true,
            nCtx: 8192,
          ),
        );

        final second = ModelRegistryStore(persistence);
        await second.load();
        expect(second.loaded, isTrue);
        expect(second.activeModelId, 'local-linked');
        final entry = second.entry('local-linked')!;
        expect(entry.source, ModelSource.local);
        expect(entry.localPath, file.path);
        expect(entry.overrides.chatTemplateMode, 'gemma');
        expect(entry.overrides.enableToolCalling, isFalse);
        expect(entry.overrides.enableThinking, isTrue);
        expect(entry.overrides.nCtx, 8192);
      },
    );

    test('serializes saves and propagates persistence failures', () async {
      final persistence = _GatePersistence();
      final store = ModelRegistryStore(persistence);
      await store.load();
      final first = store.register(
        const ModelRegistryEntry(
          id: 'first',
          name: 'First',
          localPath: '/first.gguf',
          source: ModelSource.local,
        ),
      );
      await Future<void>.delayed(Duration.zero);
      expect(persistence.starts, hasLength(1));
      final second = store.register(
        const ModelRegistryEntry(
          id: 'second',
          name: 'Second',
          localPath: '/second.gguf',
          source: ModelSource.local,
        ),
      );
      await Future<void>.delayed(Duration.zero);
      expect(persistence.starts, hasLength(1));
      persistence.starts[0].complete();
      await first;
      await Future<void>.delayed(Duration.zero);
      expect(persistence.starts, hasLength(2));
      persistence.starts[1].complete();
      await second;
      expect(persistence.maxActive, 1);
      expect((persistence.writes.last as Map)['entries'], hasLength(2));

      final target = Directory('${temp.path}/registry-is-directory');
      await target.create(recursive: true);
      final failing = FileModelRegistryPersistence(File(target.path));
      await expectLater(
        failing.save({'schema_version': 1, 'entries': []}),
        throwsA(isA<FileSystemException>()),
      );
    });

    test('reports missing files and repairs the path on relocation', () async {
      final store = ModelRegistryStore.memory();
      await store.load();
      await store.register(
        const ModelRegistryEntry(
          id: 'local-missing',
          name: 'Missing',
          localPath: '/definitely/not/here.gguf',
          source: ModelSource.local,
        ),
      );
      expect(store.entry('local-missing')!.exists, isFalse);
      expect(store.missingEntries.map((entry) => entry.id), ['local-missing']);
      final moved = File('${temp.path}/found.gguf')..writeAsBytesSync([3]);
      await store.updatePath('local-missing', moved.path);
      expect(store.entry('local-missing')!.exists, isTrue);
      expect(store.missingEntries, isEmpty);
      await store.remove('local-missing');
      expect(store.entry('local-missing'), isNull);
      await store.setActive('local-missing');
      expect(store.activeModelId, isNull);
    });

    test('skips corrupt records and clamps malformed overrides', () {
      final data = ModelRegistryData.fromJson({
        'schema_version': 1,
        'active_model_id': 'a',
        'entries': [
          'junk',
          {'name': 'No id'},
          {
            'id': 'a',
            'name': 'A',
            'local_path': '/a.gguf',
            'overrides': {
              'chat_template_mode': 'unknown',
              'n_ctx': 999999,
              'enable_tool_calling': false,
            },
          },
        ],
      });
      expect(data.entries, hasLength(1));
      expect(data.entries.single.overrides.chatTemplateMode, 'auto_from_gguf');
      expect(data.entries.single.overrides.nCtx, 32768);
      expect(data.entries.single.overrides.enableToolCalling, isFalse);
      expect(data.entries.single.overrides.enableThinking, isFalse);
    });
  });

  group('Hugging Face downloader', () {
    String sha(Uint8List bytes) => sha256.convert(bytes).toString();

    test('swaps known HF hosts for the mirror and leaves custom URLs alone', () {
      const spec = ModelSpec(
        id: 'm',
        name: 'M',
        url: 'https://huggingface.co/owner/repo/resolve/main/model-Q4_K_M.gguf',
        sha256: '',
        sizeBytes: 1,
        minRamMb: 1,
        contextLength: 4096,
        quantization: 'Q4_K_M',
      );
      final downloader = ModelDownloader(
        storage: storage,
        hfHost: 'hf-mirror.com',
      );
      expect(
        downloader.resolveUrl(spec),
        'https://hf-mirror.com/owner/repo/resolve/main/model-Q4_K_M.gguf',
      );
      expect(
        downloader.resolveUrl(
          spec.copyWith(url: 'https://hf.co/owner/repo/resolve/main/m.gguf'),
        ),
        'https://hf-mirror.com/owner/repo/resolve/main/m.gguf',
      );
      expect(
        downloader.resolveUrl(
          spec.copyWith(
            url: 'https://cdn.example.org/custom/model-Q4_K_M.gguf',
          ),
        ),
        'https://cdn.example.org/custom/model-Q4_K_M.gguf',
      );
      expect(normalizeHfHost('https://hf-mirror.com/path'), 'hf-mirror.com');
      expect(normalizeHfHost('  '), isNull);
      expect(
        buildHfDownloadUrl(
          repo: 'owner/repo',
          filename: 'file.gguf',
          revision: 'main',
          host: 'huggingface.co',
        ),
        'https://huggingface.co/owner/repo/resolve/main/file.gguf',
      );
    });

    test('preserves an explicit port and scheme on a custom mirror host', () {
      const spec = ModelSpec(
        id: 'm',
        name: 'M',
        url: 'https://huggingface.co/owner/repo/resolve/main/m.gguf',
        sha256: '',
        sizeBytes: 1,
        minRamMb: 1,
        contextLength: 4096,
        quantization: 'Q4_K_M',
      );
      expect(
        normalizeHfHost('http://127.0.0.1:8080/path'),
        '127.0.0.1:8080',
      );
      final downloader = ModelDownloader(
        storage: storage,
        hfHost: 'http://127.0.0.1:8080',
      );
      expect(
        downloader.resolveUrl(spec),
        'http://127.0.0.1:8080/owner/repo/resolve/main/m.gguf',
      );
      expect(
        buildHfDownloadUrl(
          repo: 'owner/repo',
          filename: 'file.gguf',
          revision: 'main',
          host: '127.0.0.1:8080',
        ),
        'https://127.0.0.1:8080/owner/repo/resolve/main/file.gguf',
      );
    });

    test(
      'rejects an invalid GGUF header and deletes the partial file',
      () async {
        final body = Uint8List.fromList(List.generate(2048, (i) => i % 13));
        final server = await HttpServer.bind(InternetAddress.loopbackIPv4, 0);
        addTearDown(() => server.close(force: true));
        unawaited(
          server.forEach((request) async {
            request.response.headers.contentLength = body.length;
            request.response.add(body);
            await request.response.close();
          }),
        );
        final spec = ModelSpec(
          id: 'fixture-invalid-gguf',
          name: 'Invalid GGUF',
          url: 'http://${server.address.address}:${server.port}/bad.gguf',
          sha256: sha(body),
          sizeBytes: body.length,
          minRamMb: 128,
          contextLength: 2048,
          quantization: 'Q4_K_M',
        );
        final downloader = ModelDownloader(
          storage: storage,
          inspector: (_) async =>
              const GgufInfo(valid: false, error: 'bad_magic'),
        );
        await expectLater(
          downloader.download(spec),
          throwsA(
            isA<ModelDownloadException>().having(
              (error) => error.code,
              'code',
              ModelDownloadException.invalidGguf,
            ),
          ),
        );
        expect(await storage.partFile(spec.id).exists(), isFalse);
        expect(await storage.modelFile(spec.id).exists(), isFalse);
      },
    );

    test('does not send the bearer token to a direct non-HF URL', () async {
      final body = Uint8List.fromList(List.generate(512, (i) => i % 19));
      final server = await HttpServer.bind(InternetAddress.loopbackIPv4, 0);
      addTearDown(() => server.close(force: true));
      String? authorization;
      String? query;
      unawaited(
        server.forEach((request) async {
          authorization = request.headers.value(
            HttpHeaders.authorizationHeader,
          );
          query = request.uri.query;
          request.response.headers.contentLength = body.length;
          request.response.add(body);
          await request.response.close();
        }),
      );
      final spec = ModelSpec(
        id: 'fixture-token',
        name: 'Token',
        url: 'http://${server.address.address}:${server.port}/m.gguf',
        sha256: sha(body),
        sizeBytes: body.length,
        minRamMb: 128,
        contextLength: 2048,
        quantization: 'Q4_K_M',
      );
      final registry = ModelRegistryStore.memory();
      await registry.load();
      final downloader = ModelDownloader(
        storage: storage,
        inspector: _acceptGguf,
        hfToken: 'hf_secret_token',
        registry: registry,
      );
      final file = await downloader.download(spec);
      expect(await file.exists(), isTrue);
      expect(authorization, isNull);
      expect(query, isEmpty);
      final entry = registry.entry(spec.id)!;
      expect(entry.source, ModelSource.catalog);
      expect(entry.localPath, file.path);
    });

    test(
      'sends the bearer token only to Hugging Face or a configured HTTPS mirror',
      () async {
        final body = Uint8List.fromList(List.generate(512, (i) => i % 17));
        var counter = 0;
        Future<_FakeDownloadClient> run({
          required String url,
          String? hfHost,
        }) async {
          final client = _FakeDownloadClient(body);
          final spec = ModelSpec(
            id: 'fixture-token-scope-${counter++}',
            name: 'Token Scope',
            url: url,
            sha256: sha(body),
            sizeBytes: body.length,
            minRamMb: 128,
            contextLength: 2048,
            quantization: 'Q4_K_M',
          );
          await ModelDownloader(
            storage: storage,
            clientFactory: () => client,
            inspector: _acceptGguf,
            hfHost: hfHost,
            hfToken: 'hf_secret_token',
          ).download(spec);
          return client;
        }

        Future<String?> authFor({
          required String url,
          String? hfHost,
        }) async {
          final client = await run(url: url, hfHost: hfHost);
          return client.requests.single.headers.value(
            HttpHeaders.authorizationHeader,
          );
        }

        expect(
          await authFor(
            url: 'https://huggingface.co/owner/repo/resolve/main/m.gguf',
          ),
          'Bearer hf_secret_token',
        );
        expect(
          await authFor(
            url: 'https://huggingface.co/owner/repo/resolve/main/m.gguf',
            hfHost: 'https://mirror.example',
          ),
          'Bearer hf_secret_token',
        );
        expect(
          await authFor(url: 'https://cdn.example.org/m.gguf'),
          isNull,
        );
        expect(
          await authFor(url: 'http://huggingface.co/m.gguf'),
          isNull,
        );
      },
    );

    test(
      'fetches repository GGUF files from the tree API, filtering mmproj',
      () async {
        final server = await HttpServer.bind(InternetAddress.loopbackIPv4, 0);
        addTearDown(() => server.close(force: true));
        String? path;
        String? authorization;
        final oid = 'a' * 64;
        unawaited(
          server.forEach((request) async {
            path = request.uri.path;
            authorization = request.headers.value(
              HttpHeaders.authorizationHeader,
            );
            request.response.headers.contentType = ContentType.json;
            request.response.write(
              jsonEncode([
                {
                  'path': 'model-Q4_K_M.gguf',
                  'size': 100,
                  'lfs': {'size': 1234, 'oid': 'sha256:$oid'},
                },
                {'path': 'mmproj-f16.gguf', 'size': 99},
                {'path': 'README.md', 'size': 10},
                {'path': 'sub/model-Q8_0.gguf', 'size': 2048},
              ]),
            );
            await request.response.close();
          }),
        );
        final hf = HfModelDownloader(
          storage: storage,
          treeBaseUrl: Uri.parse('http://127.0.0.1:${server.port}'),
          hfToken: 'hf_tree_token',
        );
        final files = await hf.fetchRepoFiles('owner/repo');
        expect(path, '/api/models/owner/repo/tree/main');
        expect(authorization, 'Bearer hf_tree_token');
        expect(files.map((file) => file.path).toList(), [
          'model-Q4_K_M.gguf',
          'sub/model-Q8_0.gguf',
        ]);
        expect(files.first.sizeBytes, 1234);
        expect(files.first.sha256, oid);
        expect(
          files.first.downloadUrl,
          'https://huggingface.co/owner/repo/resolve/main/model-Q4_K_M.gguf',
        );
        expect(files.first.id, 'hf-repo-model-q4_k_m');
      },
    );

    test(
      'accepts a direct GGUF URL and rejects malformed repo input',
      () async {
        final hf = HfModelDownloader(storage: storage);
        final direct = await hf.fetchRepoFiles(
          'https://huggingface.co/owner/repo/resolve/main/model-Q4_K_M.gguf',
        );
        expect(direct, hasLength(1));
        expect(direct.single.name, 'model-Q4_K_M.gguf');
        expect(direct.single.id, 'hf-model-q4_k_m');
        await expectLater(
          hf.fetchRepoFiles('not-a-repo'),
          throwsA(isA<ModelDownloadException>()),
        );
        await expectLater(
          hf.fetchRepoFiles('https://example.org/not/a/model.zip'),
          throwsA(isA<ModelDownloadException>()),
        );
      },
    );

    test(
      'keeps a direct custom GGUF URL when a Hugging Face host is configured',
      () async {
        final hf = HfModelDownloader(storage: storage, hfHost: 'hf-mirror.com');
        final files = await hf.fetchRepoFiles(
          'https://cdn.example.org/custom/model-Q4_K_M.gguf',
        );
        expect(files, hasLength(1));
        expect(
          files.single.toModelSpec(host: 'hf-mirror.com').url,
          'https://cdn.example.org/custom/model-Q4_K_M.gguf',
        );
        const hosted = HfRepoFile(
          path: 'model-Q4_K_M.gguf',
          downloadUrl:
              'https://huggingface.co/owner/repo/resolve/main/model-Q4_K_M.gguf',
          revision: 'main',
          repo: 'owner/repo',
        );
        expect(
          hosted.toModelSpec(host: 'hf-mirror.com').url,
          'https://hf-mirror.com/owner/repo/resolve/main/model-Q4_K_M.gguf',
        );
      },
    );

    test('surfaces a tree API HTTP error as httpError', () async {
      final server = await HttpServer.bind(InternetAddress.loopbackIPv4, 0);
      addTearDown(() => server.close(force: true));
      unawaited(
        server.forEach((request) async {
          request.response.statusCode = HttpStatus.notFound;
          await request.response.close();
        }),
      );
      final hf = HfModelDownloader(
        storage: storage,
        treeBaseUrl: Uri.parse('http://127.0.0.1:${server.port}'),
      );
      await expectLater(
        hf.fetchRepoFiles('owner/missing'),
        throwsA(
          isA<ModelDownloadException>().having(
            (error) => error.code,
            'code',
            ModelDownloadException.httpError,
          ),
        ),
      );
    });
  });

  group('LocalModelImporter', () {
    test('links a desktop file in place without copying it', () async {
      final registry = ModelRegistryStore.memory();
      await registry.load();
      final source = File('${temp.path}/linked.gguf')
        ..writeAsBytesSync(const [1, 2, 3, 4]);
      final importer = LocalModelImporter(
        storage: storage,
        registry: registry,
        inspector: _acceptGguf,
        android: false,
        filePicker: () async => PickedModelFile(
          path: source.path,
          name: 'linked.gguf',
          sizeBytes: 4,
        ),
      );
      final entry = await importer.pickAndImport();
      expect(entry, isNotNull);
      expect(entry!.source, ModelSource.local);
      expect(entry.localPath, source.absolute.path);
      expect(entry.overrides.chatTemplateMode, 'auto_from_gguf');
      expect(entry.overrides.enableToolCalling, isTrue);
      expect(await storage.modelFile(entry.id).exists(), isFalse);
      expect(registry.entry(entry.id), isNotNull);
    });

    test(
      'copies a desktop file through .part and validates before rename',
      () async {
        final registry = ModelRegistryStore.memory();
        await registry.load();
        final source = File('${temp.path}/copied.gguf')
          ..writeAsBytesSync(const [5, 6, 7, 8]);
        final progress = <int>[];
        final importer = LocalModelImporter(
          storage: storage,
          registry: registry,
          inspector: _acceptGguf,
          android: false,
          filePicker: () async => PickedModelFile(
            path: source.path,
            name: 'copied.gguf',
            sizeBytes: 4,
          ),
        );
        final entry = await importer.pickAndImport(
          copy: true,
          onProgress: (received, total) => progress.add(received),
        );
        expect(entry, isNotNull);
        expect(entry!.localPath, storage.modelFile(entry.id).path);
        expect(await storage.modelFile(entry.id).readAsBytes(), const [
          5,
          6,
          7,
          8,
        ]);
        expect(await storage.partFile(entry.id).exists(), isFalse);
        expect(await source.exists(), isTrue);
        expect(progress.last, 4);
      },
    );

    test('rejects an invalid GGUF file without registering it', () async {
      final registry = ModelRegistryStore.memory();
      await registry.load();
      final source = File('${temp.path}/invalid.gguf')
        ..writeAsBytesSync(const [9, 9, 9, 9]);
      final importer = LocalModelImporter(
        storage: storage,
        registry: registry,
        inspector: (_) async =>
            const GgufInfo(valid: false, error: 'invalid_magic'),
        android: false,
        filePicker: () async => PickedModelFile(
          path: source.path,
          name: 'invalid.gguf',
          sizeBytes: 4,
        ),
      );
      await expectLater(
        importer.pickAndImport(copy: true),
        throwsA(
          isA<ModelDownloadException>().having(
            (error) => error.code,
            'code',
            ModelDownloadException.invalidGguf,
          ),
        ),
      );
      expect(registry.entries, isEmpty);
    });

    test('relocates a missing linked file after re-picking it', () async {
      final registry = ModelRegistryStore.memory();
      await registry.load();
      const entry = ModelRegistryEntry(
        id: 'local-moved',
        name: 'Moved',
        localPath: '/old/missing.gguf',
        source: ModelSource.local,
      );
      await registry.register(entry);
      final moved = File('${temp.path}/moved.gguf')
        ..writeAsBytesSync(const [1]);
      final importer = LocalModelImporter(
        storage: storage,
        registry: registry,
        inspector: _acceptGguf,
        android: false,
        filePicker: () async =>
            PickedModelFile(path: moved.path, name: 'moved.gguf', sizeBytes: 1),
      );
      final updated = await importer.relocateEntry(entry);
      expect(updated!.localPath, moved.absolute.path);
      expect(registry.entry('local-moved')!.localPath, moved.absolute.path);
    });

    test('serializes concurrent copies with the same filename', () async {
      final registry = ModelRegistryStore.memory();
      await registry.load();
      final firstSource = File('${temp.path}/a/same.gguf')
        ..createSync(recursive: true)
        ..writeAsBytesSync(const [1, 1, 1, 1]);
      final secondSource = File('${temp.path}/b/same.gguf')
        ..createSync(recursive: true)
        ..writeAsBytesSync(const [2, 2, 2, 2]);
      final importer = LocalModelImporter(
        storage: storage,
        registry: registry,
        inspector: _acceptGguf,
        android: false,
      );
      final results = await Future.wait([
        importer.importPicked(
          PickedModelFile(path: firstSource.path, name: 'same.gguf', sizeBytes: 4),
          copy: true,
        ),
        importer.importPicked(
          PickedModelFile(path: secondSource.path, name: 'same.gguf', sizeBytes: 4),
          copy: true,
        ),
      ]);
      expect(results.map((entry) => entry.id).toSet(), {
        'local-same',
        'local-same-2',
      });
      expect(registry.entries, hasLength(2));
      expect(
        await File(results[0].localPath).readAsBytes(),
        [1, 1, 1, 1],
      );
      expect(
        await File(results[1].localPath).readAsBytes(),
        [2, 2, 2, 2],
      );
    });

    test('uses Android SAF picker + content URI copy flow', () async {
      final registry = ModelRegistryStore.memory();
      await registry.load();
      const channel = MethodChannel('ir.infinit/model_import');
      final messenger =
          TestDefaultBinaryMessengerBinding.instance.defaultBinaryMessenger;
      messenger.setMockMethodCallHandler(channel, (call) async {
        if (call.method == 'pickGguf') {
          return {
            'uri': 'content://docs/model.gguf',
            'name': 'Android Model.gguf',
            'size': 4,
          };
        }
        return null;
      });
      addTearDown(() => messenger.setMockMethodCallHandler(channel, null));
      final copied = <String>[];
      final importer = LocalModelImporter(
        storage: storage,
        registry: registry,
        inspector: _acceptGguf,
        android: true,
        channel: channel,
        uriCopier: (file, destPath, onProgress) async {
          copied.add(destPath);
          final target = File(destPath);
          await target.parent.create(recursive: true);
          await target.writeAsBytes(const [1, 2, 3, 4], flush: true);
          onProgress(4, 4);
        },
      );
      expect(importer.usesContentUris, isTrue);
      final entry = await importer.pickAndImport();
      expect(entry, isNotNull);
      expect(entry!.name, 'Android Model.gguf');
      expect(copied, [storage.partFile(entry.id).path]);
      expect(await File(entry.localPath).readAsBytes(), const [1, 2, 3, 4]);
      expect(registry.entry(entry.id), isNotNull);
    });

    test(
      'Android relocate validates .part before replacing and updates metadata',
      () async {
        final registry = ModelRegistryStore.memory();
        await registry.load();
        final finalFile = storage.modelFile('local-android');
        await finalFile.parent.create(recursive: true);
        await finalFile.writeAsBytes(const [9, 9, 9, 9], flush: true);
        final entry = ModelRegistryEntry(
          id: 'local-android',
          name: 'Android.gguf',
          localPath: finalFile.path,
          source: ModelSource.local,
          filename: 'Android.gguf',
          sizeBytes: 4,
          minRamMb: 0,
        );
        await registry.register(entry);

        var valid = false;
        const updatedBytes = [1, 2, 3, 4, 5, 6, 7, 8];
        const updatedSize = 5000000;
        final copiedDestinations = <String>[];
        final importer = LocalModelImporter(
          storage: storage,
          registry: registry,
          android: true,
          filePicker: () async => const PickedModelFile(
            path: 'content://docs/Android.gguf',
            name: 'Android.gguf',
            sizeBytes: updatedSize,
            isContentUri: true,
          ),
          inspector: (path) async => valid
              ? const GgufInfo(
                  valid: true,
                  architecture: 'qwen3',
                  quantization: 'Q8_0',
                  contextLength: 4096,
                  fileSizeBytes: updatedSize,
                )
              : const GgufInfo(valid: false, error: 'invalid_magic'),
          uriCopier: (file, destPath, onProgress) async {
            copiedDestinations.add(destPath);
            final target = File(destPath);
            await target.parent.create(recursive: true);
            await target.writeAsBytes(
              valid ? updatedBytes : const [0, 0, 0, 0],
              flush: true,
            );
            onProgress(updatedBytes.length, updatedSize);
          },
        );

        await expectLater(
          importer.relocateEntry(entry),
          throwsA(
            isA<ModelDownloadException>().having(
              (error) => error.code,
              'code',
              ModelDownloadException.invalidGguf,
            ),
          ),
        );
        expect(copiedDestinations, [storage.partFile(entry.id).path]);
        expect(await finalFile.readAsBytes(), const [9, 9, 9, 9]);
        expect(await storage.partFile(entry.id).exists(), isFalse);
        expect(await File('${finalFile.path}.bak').exists(), isFalse);
        final unchanged = registry.entry(entry.id)!;
        expect(unchanged.localPath, finalFile.path);
        expect(unchanged.sizeBytes, 4);
        expect(unchanged.minRamMb, 0);

        valid = true;
        final updated = await importer.relocateEntry(entry);
        expect(copiedDestinations, [
          storage.partFile(entry.id).path,
          storage.partFile(entry.id).path,
        ]);
        expect(await finalFile.readAsBytes(), updatedBytes);
        expect(await storage.partFile(entry.id).exists(), isFalse);
        expect(await File('${finalFile.path}.bak').exists(), isFalse);
        final stored = registry.entry(entry.id)!;
        expect(stored.localPath, finalFile.path);
        expect(stored.sizeBytes, updatedSize);
        expect(
          stored.minRamMb,
          ResourceProfile.estimateMinRamMbForFileSize(updatedSize),
        );
        expect(updated!.sizeBytes, updatedSize);
        expect(updated.minRamMb, stored.minRamMb);
      },
    );

    test('Android rejects a non-GGUF display name before copying', () async {
      final registry = ModelRegistryStore.memory();
      await registry.load();
      final importer = LocalModelImporter(
        storage: storage,
        registry: registry,
        inspector: _acceptGguf,
        android: true,
        filePicker: () async => const PickedModelFile(
          path: 'content://docs/model.bin',
          name: 'model.bin',
          sizeBytes: 10,
          isContentUri: true,
        ),
        uriCopier: (file, destPath, onProgress) async {
          fail('copy must not run for a non-GGUF pick');
        },
      );
      await expectLater(
        importer.pickAndImport(),
        throwsA(
          isA<ModelDownloadException>().having(
            (error) => error.code,
            'code',
            ModelDownloadException.invalidGguf,
          ),
        ),
      );
    });
  });

  group('ModelManagerPage tabs and settings', () {
    Future<void> pumpPage(WidgetTester tester, Widget child) async {
      tester.view.physicalSize = const Size(1200, 2400);
      tester.view.devicePixelRatio = 1;
      addTearDown(tester.view.resetPhysicalSize);
      addTearDown(tester.view.resetDevicePixelRatio);
      await tester.pumpWidget(
        MaterialApp(
          theme: buildOdeTheme(dark: false, palette: OdePalette.indigo),
          home: Scaffold(body: SingleChildScrollView(child: child)),
        ),
      );
      await tester.runAsync(
        () => Future<void>.delayed(const Duration(milliseconds: 40)),
      );
      await tester.pumpAndSettle();
    }

    testWidgets('shows three tabs and imports a linked GGUF file', (
      tester,
    ) async {
      final registry = ModelRegistryStore.memory();
      await registry.load();
      final source = File('${temp.path}/linked-ui.gguf')
        ..writeAsBytesSync(const [1, 2, 3, 4]);
      final importer = LocalModelImporter(
        storage: storage,
        registry: registry,
        inspector: _acceptGguf,
        android: false,
        filePicker: () async => PickedModelFile(
          path: source.path,
          name: 'linked-ui.gguf',
          sizeBytes: 4,
        ),
      );
      await pumpPage(
        tester,
        ModelManagerPage(
          l10n: const L10n(Locale('en')),
          catalog: const [],
          storage: storage,
          registry: registry,
          importer: importer,
          caps: const DeviceCaps(
            totalRamMb: 8192,
            availRamMb: 4096,
            cpuCores: 4,
            vulkan: false,
          ),
        ),
      );
      expect(find.byKey(const ValueKey('model-tab-catalog')), findsOneWidget);
      expect(find.byKey(const ValueKey('model-tab-hf')), findsOneWidget);
      expect(find.byKey(const ValueKey('model-tab-installed')), findsOneWidget);
      await tester.tap(find.byKey(const ValueKey('model-tab-installed')));
      await tester.pumpAndSettle();
      await tester.tap(find.byKey(const ValueKey('import-link')));
      for (var i = 0; i < 30 && registry.entries.isEmpty; i++) {
        await tester.runAsync(
          () => Future<void>.delayed(const Duration(milliseconds: 20)),
        );
        await tester.pump();
      }
      await tester.pump();
      expect(registry.entries, hasLength(1));
      expect(find.text('linked-ui.gguf'), findsWidgets);
    });

    testWidgets('shows a missing-file badge and re-locates the file', (
      tester,
    ) async {
      final registry = ModelRegistryStore.memory();
      await registry.load();
      final moved = File('${temp.path}/restored.gguf')
        ..writeAsBytesSync(const [1]);
      await registry.register(
        const ModelRegistryEntry(
          id: 'local-missing-ui',
          name: 'Missing Model',
          localPath: '/old/location/missing.gguf',
          source: ModelSource.local,
        ),
      );
      final importer = LocalModelImporter(
        storage: storage,
        registry: registry,
        inspector: _acceptGguf,
        android: false,
        filePicker: () async => PickedModelFile(
          path: moved.path,
          name: 'restored.gguf',
          sizeBytes: 1,
        ),
      );
      await pumpPage(
        tester,
        ModelManagerPage(
          l10n: const L10n(Locale('en')),
          catalog: const [],
          storage: storage,
          registry: registry,
          importer: importer,
          caps: const DeviceCaps(
            totalRamMb: 8192,
            availRamMb: 4096,
            cpuCores: 4,
            vulkan: false,
          ),
        ),
      );
      await tester.tap(find.byKey(const ValueKey('model-tab-installed')));
      await tester.pumpAndSettle();
      expect(find.text('Missing file'), findsOneWidget);
      await tester.tap(find.byKey(const ValueKey('relocate-local-missing-ui')));
      await tester.runAsync(
        () => Future<void>.delayed(const Duration(milliseconds: 50)),
      );
      await tester.pumpAndSettle();
      expect(
        registry.entry('local-missing-ui')!.localPath,
        moved.absolute.path,
      );
      expect(find.text('Missing file'), findsNothing);
    });

    testWidgets('per-model settings sheet saves overrides', (tester) async {
      final registry = ModelRegistryStore.memory();
      await registry.load();
      final file = File('${temp.path}/settings-ui.gguf')
        ..writeAsBytesSync(const [1]);
      await registry.register(
        ModelRegistryEntry(
          id: 'local-settings-ui',
          name: 'Settings Model',
          localPath: file.path,
          source: ModelSource.local,
          filename: 'settings-ui.gguf',
        ),
      );
      await pumpPage(
        tester,
        ModelManagerPage(
          l10n: const L10n(Locale('en')),
          catalog: const [],
          storage: storage,
          registry: registry,
          caps: const DeviceCaps(
            totalRamMb: 8192,
            availRamMb: 4096,
            cpuCores: 4,
            vulkan: false,
          ),
        ),
      );
      await tester.tap(find.byKey(const ValueKey('model-tab-installed')));
      await tester.pumpAndSettle();
      await tester.tap(
        find.byKey(const ValueKey('model-settings-local-settings-ui')),
      );
      await tester.pumpAndSettle();
      expect(find.text('Model settings'), findsOneWidget);
      await tester.tap(find.byKey(const ValueKey('model-template-mode')));
      await tester.pumpAndSettle();
      await tester.tap(find.text('Gemma').last);
      await tester.pumpAndSettle();
      await tester.tap(find.byKey(const ValueKey('model-tool-calling')));
      await tester.pumpAndSettle();
      await tester.tap(find.byKey(const ValueKey('model-thinking')));
      await tester.pumpAndSettle();
      await tester.tap(find.byKey(const ValueKey('model-nctx-4096')));
      await tester.pumpAndSettle();
      await tester.tap(find.text('8192').last);
      await tester.pumpAndSettle();
      await tester.tap(find.byKey(const ValueKey('model-settings-save')));
      await tester.pumpAndSettle();
      final overrides = registry.entry('local-settings-ui')!.overrides;
      expect(overrides.chatTemplateMode, 'gemma');
      expect(overrides.enableToolCalling, isFalse);
      expect(overrides.enableThinking, isTrue);
      expect(overrides.nCtx, 8192);
    });

    testWidgets('Hugging Face tab fetches files and downloads the pick', (
      tester,
    ) async {
      final registry = ModelRegistryStore.memory();
      await registry.load();
      final hf = _FakeHfDownloader(storage: storage, registry: registry);
      final hosts = <String>[];
      final tokens = <String>[];
      await pumpPage(
        tester,
        ModelManagerPage(
          l10n: const L10n(Locale('en')),
          catalog: const [],
          storage: storage,
          registry: registry,
          hfDownloader: hf,
          hfHost: 'hf-mirror.com',
          hfToken: 'token-1',
          onHfHostChanged: (value) async => hosts.add(value),
          onHfTokenChanged: (value) async => tokens.add(value),
          caps: const DeviceCaps(
            totalRamMb: 8192,
            availRamMb: 4096,
            cpuCores: 4,
            vulkan: false,
          ),
        ),
      );
      await tester.tap(find.byKey(const ValueKey('model-tab-hf')));
      await tester.pumpAndSettle();
      expect(find.byKey(const ValueKey('hf-host-input')), findsOneWidget);
      await tester.enterText(
        find.byKey(const ValueKey('hf-repo-input')),
        'owner/repo',
      );
      await tester.tap(find.byKey(const ValueKey('hf-fetch')));
      await tester.runAsync(
        () => Future<void>.delayed(const Duration(milliseconds: 50)),
      );
      await tester.pumpAndSettle();
      expect(hf.fetchCalls.single.$1, 'owner/repo');
      expect(hf.fetchCalls.single.$2, 'hf-mirror.com');
      expect(hf.fetchCalls.single.$3, 'token-1');
      expect(find.text('model-Q4_K_M.gguf'), findsOneWidget);
      await tester.tap(
        find.byKey(const ValueKey('hf-download-repo/model-Q4_K_M.gguf')),
      );
      await tester.runAsync(
        () => Future<void>.delayed(const Duration(milliseconds: 50)),
      );
      await tester.pumpAndSettle();
      expect(hf.downloads, hasLength(1));
    });

    testWidgets(
      'ignores a second Hugging Face fetch while settings commit is pending',
      (tester) async {
        final registry = ModelRegistryStore.memory();
        await registry.load();
        final hf = _FakeHfDownloader(storage: storage, registry: registry);
        final hostSaved = Completer<void>();
        await pumpPage(
          tester,
          ModelManagerPage(
            l10n: const L10n(Locale('en')),
            catalog: const [],
            storage: storage,
            registry: registry,
            hfDownloader: hf,
            hfHost: 'huggingface.co',
            onHfHostChanged: (value) async {
              await hostSaved.future;
            },
            caps: const DeviceCaps(
              totalRamMb: 8192,
              availRamMb: 4096,
              cpuCores: 4,
              vulkan: false,
            ),
          ),
        );
        await tester.tap(find.byKey(const ValueKey('model-tab-hf')));
        await tester.pumpAndSettle();
        await tester.enterText(
          find.byKey(const ValueKey('hf-host-input')),
          'hf-mirror.com',
        );
        await tester.enterText(
          find.byKey(const ValueKey('hf-repo-input')),
          'owner/repo',
        );
        await tester.pump();
        await tester.tap(find.byKey(const ValueKey('hf-fetch')));
        await tester.pump();
        expect(find.byType(LinearProgressIndicator), findsOneWidget);
        await tester.tap(
          find.byKey(const ValueKey('hf-fetch')),
          warnIfMissed: false,
        );
        await tester.pump();
        expect(hf.fetchCalls, isEmpty);

        hostSaved.complete();
        for (var i = 0; i < 50 && hf.fetchCalls.isEmpty; i++) {
          await tester.runAsync(
            () => Future<void>.delayed(const Duration(milliseconds: 20)),
          );
          await tester.pump();
        }
        await tester.pumpAndSettle();
        expect(hf.fetchCalls, hasLength(1));
        expect(hf.fetchCalls.single.$1, 'owner/repo');
        expect(hf.fetchCalls.single.$2, 'hf-mirror.com');
        expect(find.text('model-Q4_K_M.gguf'), findsOneWidget);
      },
    );

    testWidgets('ignores a stale installed-model scan that finishes last', (
      tester,
    ) async {
      final registry = ModelRegistryStore.memory();
      await registry.load();
      final controlled = _ControlledScanStorage(storage.root);
      const specA = ModelSpec(
        id: 'scan-a',
        name: 'Scan A',
        url: 'http://example.invalid/scan-a.gguf',
        sha256: '',
        sizeBytes: 4,
        minRamMb: 128,
        contextLength: 2048,
        quantization: 'Q4_K_M',
      );
      const specB = ModelSpec(
        id: 'scan-b',
        name: 'Scan B',
        url: 'http://example.invalid/scan-b.gguf',
        sha256: '',
        sizeBytes: 4,
        minRamMb: 128,
        contextLength: 2048,
        quantization: 'Q4_K_M',
      );
      await pumpPage(
        tester,
        ModelManagerPage(
          l10n: const L10n(Locale('en')),
          catalog: const [specA, specB],
          storage: controlled,
          registry: registry,
          downloader: _InstantDownloader(storage: controlled),
          caps: const DeviceCaps(
            totalRamMb: 8192,
            availRamMb: 4096,
            cpuCores: 4,
            vulkan: false,
          ),
        ),
      );
      expect(find.byKey(const ValueKey('download-scan-a')), findsOneWidget);
      expect(find.byKey(const ValueKey('download-scan-b')), findsOneWidget);

      final scanStarted = Completer<void>();
      final scanGate = Completer<void>();
      controlled
        ..phase = 1
        ..firstScanStarted = scanStarted
        ..firstScanGate = scanGate
        ..presentInSecondScan = 'scan-a';
      await tester.tap(find.byKey(const ValueKey('download-scan-a')));
      for (var i = 0; i < 50 && !scanStarted.isCompleted; i++) {
        await tester.runAsync(
          () => Future<void>.delayed(const Duration(milliseconds: 20)),
        );
        await tester.pump();
      }
      expect(scanStarted.isCompleted, isTrue);
      await tester.pumpAndSettle();
      expect(find.byKey(const ValueKey('download-scan-a')), findsNothing);
      expect(find.byKey(const ValueKey('delete-scan-a')), findsOneWidget);

      controlled.phase = 2;
      await tester.tap(find.byKey(const ValueKey('download-scan-b')));
      for (var i = 0; i < 50 && controlled.phase2Calls < 2; i++) {
        await tester.runAsync(
          () => Future<void>.delayed(const Duration(milliseconds: 20)),
        );
        await tester.pump();
      }
      expect(controlled.phase2Calls, greaterThanOrEqualTo(2));
      await tester.pumpAndSettle();
      expect(find.byKey(const ValueKey('download-scan-b')), findsOneWidget);
      expect(find.byKey(const ValueKey('download-scan-a')), findsNothing);

      scanGate.complete();
      for (var i = 0; i < 10; i++) {
        await tester.runAsync(
          () => Future<void>.delayed(const Duration(milliseconds: 20)),
        );
        await tester.pump();
      }
      await tester.pumpAndSettle();
      expect(find.byKey(const ValueKey('download-scan-a')), findsNothing);
      expect(find.byKey(const ValueKey('delete-scan-a')), findsOneWidget);
    });
  });

  group('AssistantPage registry integration', () {
    testWidgets('loads the linked registry path and applies overrides', (
      tester,
    ) async {
      storage.root.createSync(recursive: true);
      final linked = File('${temp.path}/linked-math.gguf')
        ..writeAsBytesSync(const [1, 2, 3, 4]);
      final registry = ModelRegistryStore.file(storage.registryFile());
      await tester.runAsync(() async {
        await registry.load();
        await registry.register(
          ModelRegistryEntry(
            id: 'local-math',
            name: 'Linked Math',
            localPath: linked.path,
            source: ModelSource.local,
            overrides: const ModelOverrides(
              chatTemplateMode: 'chatml',
              nCtx: 8192,
              enableToolCalling: false,
              enableThinking: true,
            ),
          ),
          makeActive: true,
        );
      });
      final engine = _RecordingEngine();
      await tester.pumpWidget(
        MaterialApp(
          theme: buildOdeTheme(dark: false, palette: OdePalette.indigo),
          home: Scaffold(
            body: SingleChildScrollView(
              child: AssistantPage(
                l10n: const L10n(Locale('en')),
                catalog: const [
                  ModelSpec(
                    id: 'local-math',
                    name: 'Linked Math',
                    url: '',
                    sha256: '',
                    sizeBytes: 0,
                    minRamMb: 0,
                    contextLength: 4096,
                    quantization: '',
                    supportsToolCalling: false,
                    thinkingMode: kThinkingModeHybridQwen,
                  ),
                ],
                storage: storage,
                engine: engine,
                activeModelId: 'local-math',
                knowledgeRetrieverLoader: () async => null,
                ggufInspector: (_) async => const GgufInfo(
                  valid: true,
                  architecture: 'qwen3',
                  hasChatTemplate: true,
                  chatTemplate: '<|im_start|>system ... <|im_start|>user',
                ),
              ),
            ),
          ),
        ),
      );
      for (var i = 0;
          i < 30 &&
              find
                  .byKey(const ValueKey('assistant-load-model'))
                  .evaluate()
                  .isEmpty;
          i++) {
        await tester.runAsync(
          () => Future<void>.delayed(const Duration(milliseconds: 20)),
        );
        await tester.pump();
      }
      expect(engine.loadCount, 0);
      await tester.tap(find.byKey(const ValueKey('assistant-load-model')));
      await tester.pump();
      for (var i = 0; i < 30 && engine.loadedPath == null; i++) {
        await tester.runAsync(
          () => Future<void>.delayed(const Duration(milliseconds: 20)),
        );
        await tester.pump();
      }
      await tester.pump();
      expect(engine.loadedPath, linked.path);
      expect(engine.loadedParams!.nCtx, 8192);
      expect(find.text('No math model installed'), findsNothing);

      await tester.ensureVisible(
        find.byKey(const ValueKey('assistant-input')),
      );
      await tester.pumpAndSettle();
      await tester.enterText(
        find.byKey(const ValueKey('assistant-input')),
        'explain 2+2',
      );
      await tester.ensureVisible(find.byKey(const ValueKey('assistant-send')));
      await tester.pumpAndSettle();
      await tester.tap(find.byKey(const ValueKey('assistant-send')));
      for (var i = 0; i < 100 && engine.generateCalls.isEmpty; i++) {
        await tester.runAsync(
          () => Future<void>.delayed(const Duration(milliseconds: 20)),
        );
        await tester.pump();
      }
      expect(engine.generateCalls, isNotEmpty);
      expect(engine.systemPrefix, startsWith('<|im_start|>system\n'));
      final prompt = engine.generateCalls.single['prompt'] as String;
      expect(prompt, startsWith('<|im_start|>user\n'));
      expect(prompt, contains('/think'));
      expect(engine.generateCalls.single['stops'], ['<|im_end|>']);
    });

    test(
      'disabled tool calling streams directly without a GBNF grammar',
      () async {
        final engine = MockLlmEngine(
          responder: (prompt, grammar, stops) => const ['standalone answer'],
        );
        final orchestrator = MathOrchestrator(
          engine: engine,
          dispatcher: ToolDispatcher(bridge: _NoopBridge()),
          enableToolCalling: false,
          enableThinking: true,
        );
        final events = await orchestrator
            .runTurn(userMessage: 'explain 2+2')
            .toList();
        expect(
          engine.systemPrefix,
          AssistantPrompt.systemPromptFor(
            templateMode: kChatTemplateChatml,
            enableToolCalling: false,
          ),
        );
        expect(engine.generateCalls, hasLength(1));
        expect(engine.generateCalls.single['grammar'], isNull);
        expect(
          events.whereType<TokenDeltaEvent>().map((e) => e.text).join(),
          'standalone answer',
        );
        expect(events.whereType<DoneEvent>(), hasLength(1));
      },
    );
  });
}
