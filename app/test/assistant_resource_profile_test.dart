import 'dart:io';

import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/features/assistant/catalog/model_catalog.dart';
import 'package:infinit/src/features/assistant/data/assistant_engine_controller.dart';
import 'package:infinit/src/features/assistant/data/gguf_inspector.dart';
import 'package:infinit/src/features/assistant/data/llm_engine.dart';
import 'package:infinit/src/features/assistant/data/mock_llm_engine.dart';
import 'package:infinit/src/features/assistant/data/model_downloader.dart';
import 'package:infinit/src/features/assistant/data/resource_profile.dart';

class _RecordingEngine extends MockLlmEngine {
  LlmParams? lastParams;
  int loadModels = 0;

  @override
  Future<void> loadModel(String modelPath, LlmParams params) async {
    loadModels++;
    lastParams = params;
    await super.loadModel(modelPath, params);
  }
}

ModelSpec _spec(String id, {required int minRamMb}) => ModelSpec(
  id: id,
  name: 'Profile fixture',
  url: 'http://example.invalid/$id.gguf',
  sha256: 'abc',
  sizeBytes: 4,
  minRamMb: minRamMb,
  contextLength: 8192,
  quantization: 'Q4',
);

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();

  late Directory temp;
  late ModelStorage storage;

  setUp(() async {
    temp = await Directory.systemTemp.createTemp('infinit-profile-');
    storage = ModelStorage(Directory('${temp.path}/models'));
    storage.root.createSync(recursive: true);
  });

  tearDown(() async {
    if (await temp.exists()) await temp.delete(recursive: true);
  });

  group('ResourceProfile tiers', () {
    test('classifies low-memory and caps context, threads and load policy', () {
      final profile = ResourceProfile.fromStats(
        totalRamMb: 4096,
        availableRamMb: 1800,
        cpuCores: 8,
      );
      expect(profile.tier, ResourceTier.lowMemory);
      expect(profile.maxContextTokens, 2048);
      expect(profile.maxThreads, 2);
      expect(profile.defaultThreads, 2);
      expect(profile.loadPolicy, ModelLoadPolicy.conservative);
      expect(profile.requireConfirmation, isTrue);
      expect(profile.clampContext(8192), 2048);
      expect(profile.clampContext(1024), 1024);
      expect(profile.resolveThreads(0), 2);
      expect(profile.resolveThreads(16), 2);
      expect(profile.resolveThreads(1), 1);
    });

    test('classifies balanced and picks the middle budget', () {
      final profile = ResourceProfile.fromStats(
        totalRamMb: 8192,
        availableRamMb: 4096,
        cpuCores: 8,
      );
      expect(profile.tier, ResourceTier.balanced);
      expect(profile.maxContextTokens, 8192);
      expect(profile.maxThreads, 4);
      expect(profile.defaultThreads, 4);
      expect(profile.loadPolicy, ModelLoadPolicy.standard);
      expect(profile.requireConfirmation, isFalse);
      expect(profile.clampContext(32768), 8192);
      expect(profile.resolveThreads(6), 4);

      final small = ResourceProfile.fromStats(
        totalRamMb: 8192,
        availableRamMb: 2048,
        cpuCores: 4,
      );
      expect(small.tier, ResourceTier.balanced);
      expect(small.defaultThreads, 3);
    });

    test('estimates RAM from file size when min RAM is unknown', () {
      const mib = 1024 * 1024;
      expect(ResourceProfile.estimateMinRamMbForFileSize(0), 0);
      expect(ResourceProfile.estimateMinRamMbForFileSize(-1), 0);
      expect(ResourceProfile.estimateMinRamMbForFileSize(1), 1);
      expect(ResourceProfile.estimateMinRamMbForFileSize(4 * mib), 5);
      expect(ResourceProfile.estimateMinRamMbForFileSize(4 * mib + 1), 6);

      final profile = ResourceProfile.fromStats(
        totalRamMb: 8192,
        availableRamMb: 2048,
        cpuCores: 4,
      );
      expect(profile.maxModelRamMb, 1331);
      expect(profile.evaluateLoad(fileSizeBytes: mib).allowed, isTrue);
      final rejected = profile.evaluateLoad(fileSizeBytes: 2 * 1024 * mib);
      expect(rejected.allowed, isFalse);
      expect(rejected.code, 'OUT_OF_MEMORY');
      expect(
        profile.evaluateLoad(
          requiredRamMb: 64,
          fileSizeBytes: 2 * 1024 * mib,
        ).allowed,
        isTrue,
      );
    });

    test('classifies high-capability and allows a wider budget', () {
      final profile = ResourceProfile.fromStats(
        totalRamMb: 16384,
        availableRamMb: 8192,
        cpuCores: 8,
        vulkan: true,
      );
      expect(profile.tier, ResourceTier.highCapability);
      expect(profile.maxContextTokens, 16384);
      expect(profile.maxThreads, 8);
      expect(profile.defaultThreads, 6);
      expect(profile.loadPolicy, ModelLoadPolicy.generous);
      expect(profile.vulkan, isTrue);
      expect(profile.clampContext(32768), 16384);
      expect(profile.resolveThreads(16), 8);
      expect(profile.toJson()['tier'], 'high-capability');
    });

    test('treats unknown stats as balanced and caps low available RAM', () {
      expect(
        ResourceProfile.fromStats(
          totalRamMb: 0,
          availableRamMb: 0,
          cpuCores: 1,
        ).tier,
        ResourceTier.balanced,
      );
      expect(
        ResourceProfile.fromStats(
          totalRamMb: 8192,
          availableRamMb: 900,
          cpuCores: 8,
        ).tier,
        ResourceTier.lowMemory,
      );
      expect(
        ResourceProfile.fromStats(
          totalRamMb: 16384,
          availableRamMb: 8192,
          cpuCores: 4,
        ).tier,
        ResourceTier.balanced,
      );
    });
  });

  group('ResourceProfileDetector', () {
    test('parses Linux /proc/meminfo kB values into MiB', () {
      const raw = '''
MemTotal:       16384000 kB
MemFree:         1048576 kB
MemAvailable:    8388608 kB
Buffers:          204800 kB
''';
      final parsed = ResourceProfileDetector.parseMeminfo(raw);
      expect(parsed['total_ram_mb'], 16000);
      expect(parsed['avail_ram_mb'], 8192);
    });

    test('uses injected meminfo and CPU count for Linux detection', () async {
      final detector = ResourceProfileDetector(
        meminfoReader: () async => '''
MemTotal:        4096000 kB
MemAvailable:    1200000 kB
''',
        numberOfProcessors: 4,
      );
      final profile = await detector.detect();
      expect(profile.tier, ResourceTier.lowMemory);
      expect(profile.totalRamMb, 4000);
      expect(profile.availableRamMb, 1171);
      expect(profile.cpuCores, 4);
    });

    test('uses Android native memory info when provided', () async {
      final detector = ResourceProfileDetector(
        memoryInfoFetcher: () async => {
          'total_ram_mb': 12288,
          'avail_ram_mb': 6144,
          'cpu_cores': 8,
          'vulkan': true,
        },
        numberOfProcessors: 2,
      );
      final profile = await detector.detect();
      expect(profile.tier, ResourceTier.highCapability);
      expect(profile.totalRamMb, 12288);
      expect(profile.availableRamMb, 6144);
      expect(profile.cpuCores, 8);
      expect(profile.vulkan, isTrue);
    });


    test('falls back to engine device caps when OS probes are empty', () async {
      final detector = ResourceProfileDetector(
        meminfoReader: () async => null,
        numberOfProcessors: 0,
      );
      final profile = await detector.detect(
        engine: MockLlmEngine(
          caps: const DeviceCaps(
            totalRamMb: 16384,
            availRamMb: 8192,
            cpuCores: 8,
            vulkan: true,
          ),
        ),
      );
      expect(profile.tier, ResourceTier.highCapability);
      expect(profile.totalRamMb, 16384);
      expect(profile.availableRamMb, 8192);
      expect(profile.cpuCores, 8);
      expect(profile.vulkan, isTrue);
    });

    test('reads the real Linux /proc/meminfo when run on Linux', () async {
      if (!Platform.isLinux) return;
      final profile = await const ResourceProfileDetector().detect();
      expect(profile.totalRamMb, greaterThan(0));
      expect(profile.cpuCores, greaterThan(0));
      expect(profile.maxContextTokens, greaterThanOrEqualTo(2048));
    });

    test('controller detects profile and clamps context and threads', () async {
      final spec = _spec('clamped', minRamMb: 256);
      storage.modelFile(spec.id).writeAsBytesSync(const [1, 2, 3, 4]);
      final engine = _RecordingEngine();
      final controller = AssistantEngineController(
        engine: engine,
        storage: storage,
        catalog: [spec],
        ggufInspector: (_) async => const GgufInfo(valid: false),
      );
      addTearDown(controller.dispose);
      controller.configure(
        activeModelId: spec.id,
        storage: storage,
        catalog: [spec],
        llmThreads: 8,
        llmMaxCtx: 8192,
      );
      final profile = await controller.detectResourceProfile(
        detector: ResourceProfileDetector(
          meminfoReader: () async => '''
MemTotal:        4096000 kB
MemAvailable:    2048000 kB
''',
          numberOfProcessors: 4,
        ),
      );
      expect(profile.tier, ResourceTier.lowMemory);
      expect(controller.profileDetected, isTrue);
      expect(controller.effectiveContextWindow, 2048);
      expect(controller.effectiveThreads, 2);

      await controller.resolveSelection();
      await controller.loadActiveModel();
      expect(controller.isLoaded, isTrue);
      expect(engine.loadModels, 1);
      expect(engine.lastParams?.nCtx, 2048);
      expect(engine.lastParams?.nThreads, 2);
    });
  });

  group('ModelLoadDecision enforcement', () {
    test('rejects a model above the profile RAM budget without loading', () async {
      final spec = _spec('too-big', minRamMb: 4096);
      storage.modelFile(spec.id).writeAsBytesSync(const [1, 2, 3, 4]);
      final engine = _RecordingEngine();
      final controller = AssistantEngineController(
        engine: engine,
        storage: storage,
        catalog: [spec],
        ggufInspector: (_) async => const GgufInfo(valid: false),
      );
      addTearDown(controller.dispose);
      controller.configure(
        activeModelId: spec.id,
        storage: storage,
        catalog: [spec],
      );
      final profile = ResourceProfile.fromStats(
        totalRamMb: 4096,
        availableRamMb: 2048,
        cpuCores: 4,
      );
      final decision = profile.evaluateLoad(requiredRamMb: 4096);
      expect(decision.allowed, isFalse);
      expect(decision.code, 'OUT_OF_MEMORY');
      controller.setResourceProfile(profile);
      await controller.resolveSelection();
      await controller.loadActiveModel();
      expect(controller.state, AssistantEngineState.error);
      expect(controller.errorCode, LlmException.outOfMemory);
      expect(engine.loadModels, 0);
    });

    test('requires confirmation on low memory and loads only when confirmed', () async {
      final spec = _spec('needs-confirm', minRamMb: 800);
      storage.modelFile(spec.id).writeAsBytesSync(const [1, 2, 3, 4]);
      final engine = _RecordingEngine();
      final controller = AssistantEngineController(
        engine: engine,
        storage: storage,
        catalog: [spec],
        ggufInspector: (_) async => const GgufInfo(valid: false),
      );
      addTearDown(controller.dispose);
      controller.configure(
        activeModelId: spec.id,
        storage: storage,
        catalog: [spec],
      );
      controller.setResourceProfile(
        ResourceProfile.fromStats(
          totalRamMb: 4096,
          availableRamMb: 2048,
          cpuCores: 4,
        ),
      );
      await controller.resolveSelection();
      await controller.loadActiveModel();
      expect(controller.isLoaded, isFalse);
      expect(controller.loadConfirmationRequired, isTrue);
      expect(engine.loadModels, 0);

      await controller.loadActiveModel(confirm: true);
      expect(controller.isLoaded, isTrue);
      expect(controller.loadConfirmationRequired, isFalse);
      expect(engine.loadModels, 1);
    });
  });
}
