// Non-mathematical checks of the scanner reading contract, assistant
// configuration/prompt formatting, study article metadata and navigation
// tables. Nothing here calls the native math engine.
import 'dart:io';
import 'dart:ui' show Locale;

import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/app/shell/app_state.dart';
import 'package:infinit/app/shell/navigation/page_ids.dart';
import 'package:infinit/src/features/assistant/catalog/model_catalog.dart';
import 'package:infinit/src/features/assistant/data/llm_engine.dart';
import 'package:infinit/src/features/assistant/data/model_downloader.dart';
import 'package:infinit/src/features/assistant/orchestrator/assistant_grammar.dart';
import 'package:infinit/src/features/assistant/orchestrator/assistant_prompt.dart';
import 'package:infinit/src/features/scanner/engine/scanner_engine.dart';
import 'package:infinit/src/features/scanner/flow/scan_confirm.dart';
import 'package:infinit/src/features/study/data/curriculum_articles.dart';
import 'package:infinit/src/features/study/data/tool_links.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/shared/i18n/l10n.dart';
import 'support/locale_manifest.dart';

final _locales = shippingLocaleCodes();

ScanResult _reading({
  String expression = 'x + 1',
  String latex = 'x+1',
  String kind = 'expression',
  Map<String, String> parts = const {},
  double confidence = 0.9,
  String status = 'ok',
  bool? parseValid,
}) => ScanResult(
  expression: expression,
  latex: latex,
  kind: kind,
  parts: parts,
  confidence: confidence,
  width: 100,
  height: 80,
  lines: const ['x + 1'],
  status: status,
  parseValid: parseValid,
);

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();

  setUpAll(() async {
    I18n.instance = await I18n.load();
  });

  group('ScanResult parsing', () {
    test('fromJson fills safe defaults for an empty map', () {
      final result = ScanResult.fromJson(const {});
      expect(result.expression, '');
      expect(result.latex, '');
      expect(result.kind, 'expression');
      expect(result.parts, isEmpty);
      expect(result.confidence, 0.0);
      expect(result.width, 0);
      expect(result.height, 0);
      expect(result.lines, isEmpty);
      expect(result.status, 'ok');
      expect(result.parseValid, isNull);
      expect(result.timing, isEmpty);
      expect(result.warnings, isEmpty);
      expect(result.alternatives, isEmpty);
      expect(result.lineDetails, isEmpty);
      expect(result.engine, 'onnx');
    });
    test('fromJson reads all scalar reading fields', () {
      final result = ScanResult.fromJson({
        'expression': '2*x',
        'latex': '2x',
        'kind': 'system',
        'confidence': 0.75,
        'width': 640,
        'height': 480,
        'status': 'partial',
        'parse_valid': false,
        'engine': 'other',
      });
      expect(result.expression, '2*x');
      expect(result.latex, '2x');
      expect(result.kind, 'system');
      expect(result.confidence, 0.75);
      expect(result.width, 640);
      expect(result.height, 480);
      expect(result.status, 'partial');
      expect(result.parseValid, isFalse);
      expect(result.engine, 'other');
    });
    test('fromJson keeps numeric confidence as double', () {
      final result = ScanResult.fromJson({'confidence': 1});
      expect(result.confidence, 1.0);
    });
    test('fromJson stringifies parts entries', () {
      final result = ScanResult.fromJson({
        'parts': {'matrix': '1,2;3,4', 'rows': 2, 'columns': 2},
      });
      expect(result.parts['matrix'], '1,2;3,4');
      expect(result.parts['rows'], '2');
      expect(result.parts['columns'], '2');
      expect(result.matrix, '1,2;3,4');
      expect(result.rows, 2);
      expect(result.columns, 2);
    });
    test('matrix, rows and columns default when absent or malformed', () {
      final result = ScanResult.fromJson({
        'parts': {'rows': 'two'},
      });
      expect(result.matrix, '');
      expect(result.rows, 0);
      expect(result.columns, 0);
    });
    test('a non-map parts field is ignored', () {
      final result = ScanResult.fromJson({
        'parts': ['matrix'],
      });
      expect(result.parts, isEmpty);
    });
    test('fromJson keeps only numeric timing entries', () {
      final result = ScanResult.fromJson({
        'timing_ms': {'preprocess': 1.5, 'encode': 2, 'decode': 'slow'},
      });
      expect(result.timing, {'preprocess': 1.5, 'encode': 2.0});
    });
    test('fromJson stringifies lines and warnings', () {
      final result = ScanResult.fromJson({
        'lines': ['a', 2],
        'warnings': ['low confidence', 7],
      });
      expect(result.lines, ['a', '2']);
      expect(result.warnings, ['low confidence', '7']);
    });
    test('fromJson parses alternative readings', () {
      final result = ScanResult.fromJson({
        'alternatives': [
          {
            'infinit': 'x+1',
            'latex': 'x+1',
            'cost': 0.2,
            'valid': true,
            'kind': 'expression',
            'parts': {'a': 'b'},
          },
          {'expression': 'fallback', 'valid': false},
        ],
      });
      expect(result.alternatives.length, 2);
      expect(result.alternatives.first.expression, 'x+1');
      expect(result.alternatives.first.valid, isTrue);
      expect(result.alternatives.first.cost, 0.2);
      expect(result.alternatives.first.parts['a'], 'b');
      expect(result.alternatives.last.expression, 'fallback');
    });
    test('fromJson skips non-map alternatives', () {
      final result = ScanResult.fromJson({
        'alternatives': ['junk', 4],
      });
      expect(result.alternatives, isEmpty);
    });
    test('fromJson parses per-line details', () {
      final result = ScanResult.fromJson({
        'lineDetails': [
          {
            'infinit': 'y = x',
            'latex': 'y=x',
            'parse_valid': true,
            'confidence': 0.8,
            'warnings': ['w'],
          },
        ],
      });
      expect(result.lineDetails.single.expression, 'y = x');
      expect(result.lineDetails.single.parseValid, isTrue);
      expect(result.lineDetails.single.confidence, 0.8);
      expect(result.lineDetails.single.warnings, ['w']);
    });
    test('fromJson skips non-map line details', () {
      final result = ScanResult.fromJson({
        'lineDetails': [1, 'two'],
      });
      expect(result.lineDetails, isEmpty);
    });
    test('copyWith replaces only the requested fields', () {
      final original = _reading(
        expression: 'a',
        latex: 'b',
        kind: 'matrix',
        parts: const {'matrix': '1'},
        confidence: 0.8,
        parseValid: true,
      );
      final copy = original.copyWith(expression: 'c', confidence: 0.4);
      expect(copy.expression, 'c');
      expect(copy.confidence, 0.4);
      expect(copy.latex, 'b');
      expect(copy.kind, 'matrix');
      expect(copy.parts, {'matrix': '1'});
      expect(copy.width, original.width);
      expect(copy.height, original.height);
      expect(copy.parseValid, isTrue);
    });
    test('copyWith keeps status, timing, warnings and metadata', () {
      final original = ScanResult.fromJson({
        'expression': 'x',
        'status': 'partial',
        'timing_ms': {'encode': 3.0},
        'warnings': ['w'],
        'engine': 'onnx',
      });
      final copy = original.copyWith(latex: 'x');
      expect(copy.status, 'partial');
      expect(copy.timing, {'encode': 3.0});
      expect(copy.warnings, ['w']);
      expect(copy.engine, 'onnx');
    });
    test('copyWith can replace lines, alternatives and kind', () {
      final original = _reading();
      final copy = original.copyWith(
        lines: const ['first'],
        alternatives: const [
          ScanReading(expression: 'alt', latex: 'alt', cost: 1, valid: false),
        ],
        kind: 'sum',
      );
      expect(copy.lines, ['first']);
      expect(copy.alternatives.single.expression, 'alt');
      expect(copy.kind, 'sum');
    });
  });

  group('ScanReading and ScanLineReading', () {
    test('ScanReading.fromJson reads infinit as the expression', () {
      final reading = ScanReading.fromJson({
        'infinit': '2*x',
        'latex': '2x',
        'cost': 0.5,
        'valid': true,
      });
      expect(reading.expression, '2*x');
      expect(reading.cost, 0.5);
      expect(reading.valid, isTrue);
    });
    test('ScanReading.fromJson falls back to expression', () {
      final reading = ScanReading.fromJson({'expression': 'x'});
      expect(reading.expression, 'x');
    });
    test('ScanReading.fromJson defaults an empty map', () {
      final reading = ScanReading.fromJson(const {});
      expect(reading.expression, '');
      expect(reading.latex, '');
      expect(reading.cost, 0.0);
      expect(reading.valid, isFalse);
      expect(reading.kind, '');
      expect(reading.parts, isEmpty);
    });
    test('ScanReading.fromJson stringifies parts', () {
      final reading = ScanReading.fromJson({
        'parts': {'k': 1},
      });
      expect(reading.parts, {'k': '1'});
    });
    test('ScanLineReading.fromJson reads fields', () {
      final line = ScanLineReading.fromJson({
        'infinit': 'x=1',
        'latex': 'x=1',
        'parse_valid': false,
        'confidence': 0.25,
        'warnings': ['a', 'b'],
      });
      expect(line.expression, 'x=1');
      expect(line.parseValid, isFalse);
      expect(line.confidence, 0.25);
      expect(line.warnings, ['a', 'b']);
    });
    test('ScanLineReading.fromJson defaults an empty map', () {
      final line = ScanLineReading.fromJson(const {});
      expect(line.expression, '');
      expect(line.latex, '');
      expect(line.parseValid, isNull);
      expect(line.confidence, 0.0);
      expect(line.warnings, isEmpty);
    });
    test('ScannerUnavailable renders its message', () {
      expect(ScannerUnavailable('missing engine').toString(), 'missing engine');
    });
  });

  group('scan confirmation', () {
    test('a confident parsed reading is offered as sure', () {
      expect(isSureReading(_reading(parseValid: true)), isTrue);
    });
    test('a reading without a parser verdict can still be sure', () {
      expect(isSureReading(_reading()), isTrue);
    });
    test('a rejected parse is not sure', () {
      expect(isSureReading(_reading(parseValid: false)), isFalse);
    });
    test('a non-ok status is not sure', () {
      expect(isSureReading(_reading(status: 'partial')), isFalse);
      expect(isSureReading(_reading(status: 'failed')), isFalse);
    });
    test('an empty expression is not sure', () {
      expect(isSureReading(_reading(expression: '   ')), isFalse);
    });
    test('a low confidence score is not sure', () {
      expect(isSureReading(_reading(confidence: 0.54)), isFalse);
      expect(isSureReading(_reading(confidence: 0.55)), isTrue);
    });
    test('an unresolved question mark is not sure', () {
      expect(isSureReading(_reading(expression: 'x + ?')), isFalse);
    });
    test('readingText trims the expression', () {
      expect(readingText(_reading(expression: '  x+1  ')), 'x+1');
    });
    test('readingText prefers the matrix grid for matrix readings', () {
      final result = _reading(
        expression: 'ignored',
        kind: 'matrix',
        parts: const {'matrix': '1,2;3,4'},
      );
      expect(readingText(result), '1,2;3,4');
    });
    test('readingText uses the expression when matrix parts are empty', () {
      final result = _reading(expression: 'x', kind: 'matrix');
      expect(readingText(result), 'x');
    });
  });

  group('assistant engine types', () {
    test('DeviceCaps.unknown reports safe defaults', () {
      expect(DeviceCaps.unknown.totalRamMb, 0);
      expect(DeviceCaps.unknown.availRamMb, 0);
      expect(DeviceCaps.unknown.cpuCores, 1);
      expect(DeviceCaps.unknown.vulkan, isFalse);
    });
    test('DeviceCaps.fromJson parses numeric and string values', () {
      final caps = DeviceCaps.fromJson({
        'total_ram_mb': 8192,
        'avail_ram_mb': '4096',
        'cpu_cores': 8.0,
        'vulkan': true,
      });
      expect(caps.totalRamMb, 8192);
      expect(caps.availRamMb, 4096);
      expect(caps.cpuCores, 8);
      expect(caps.vulkan, isTrue);
    });
    test('DeviceCaps.fromJson defaults cores to one', () {
      final caps = DeviceCaps.fromJson({'cpu_cores': 'many'});
      expect(caps.cpuCores, 1);
      expect(caps.vulkan, isFalse);
    });
    test('DeviceCaps.toJson matches the wire keys', () {
      final json = const DeviceCaps(
        totalRamMb: 1024,
        availRamMb: 512,
        cpuCores: 4,
        vulkan: true,
      ).toJson();
      expect(json, {
        'total_ram_mb': 1024,
        'avail_ram_mb': 512,
        'cpu_cores': 4,
        'vulkan': true,
      });
    });
    test('LlmParams defaults match the documented sampler', () {
      const params = LlmParams();
      expect(params.nCtx, 4096);
      expect(params.nThreads, 0);
      expect(params.nGpuLayers, 0);
      expect(params.nBatch, 512);
      expect(params.temperature, 0.2);
      expect(params.topP, 0.9);
      expect(params.seed, -1);
    });
    test('LlmParams.toJson uses snake_case keys', () {
      final json = const LlmParams(
        nCtx: 8192,
        nThreads: 4,
        nGpuLayers: 2,
        nBatch: 64,
        temperature: 0.5,
        topP: 0.8,
        seed: 42,
      ).toJson();
      expect(json, {
        'n_ctx': 8192,
        'n_threads': 4,
        'n_gpu_layers': 2,
        'n_batch': 64,
        'temperature': 0.5,
        'top_p': 0.8,
        'seed': 42,
      });
    });
    test('LlmException maps status codes to catalogue keys', () {
      final expected = {
        1: LlmException.invalidArgs,
        2: LlmException.modelLoad,
        3: LlmException.notLoaded,
        4: LlmException.outOfMemory,
        5: LlmException.grammarInvalid,
        6: LlmException.contextFull,
        7: LlmException.cancelled,
        8: LlmException.internal,
        99: LlmException.internal,
      };
      expected.forEach((status, code) {
        final error = LlmException.fromStatus(status, message: 'm');
        expect(error.code, code, reason: 'status $status');
        expect(error.statusCode, status);
        expect(error.message, 'm');
      });
    });
    test('LlmException recognises cancellation', () {
      expect(const LlmException(LlmException.cancelled).isCancelled, isTrue);
      expect(const LlmException(LlmException.timeout).isCancelled, isFalse);
    });
    test('LlmException toString includes code and optional message', () {
      expect(const LlmException('code').toString(), 'LlmException(code)');
      expect(
        const LlmException('code', message: 'why').toString(),
        'LlmException(code: why)',
      );
    });
    test('every LlmException error code is localized in all locales', () {
      const codes = [
        LlmException.invalidArgs,
        LlmException.modelLoad,
        LlmException.notLoaded,
        LlmException.outOfMemory,
        LlmException.grammarInvalid,
        LlmException.contextFull,
        LlmException.cancelled,
        LlmException.internal,
        LlmException.library,
        LlmException.unavailable,
        LlmException.timeout,
      ];
      for (final code in _locales) {
        final l10n = L10n(Locale(code));
        for (final key in codes) {
          expect(l10n.t(key), isNot(key), reason: '$code/$key');
        }
      }
    });
  });

  group('models and downloads', () {
    test('ModelSpec parses complete JSON', () {
      final spec = ModelSpec.fromJson({
        'id': 'm1',
        'name': 'Model One',
        'url': 'https://example.invalid/m1.gguf',
        'sha256': 'abc',
        'size_bytes': '1000',
        'min_ram_mb': 2048,
        'context_length': 4096,
        'quantization': 'Q4_K_M',
        'description': 'test',
      });
      expect(spec.id, 'm1');
      expect(spec.name, 'Model One');
      expect(spec.url, 'https://example.invalid/m1.gguf');
      expect(spec.sha256, 'abc');
      expect(spec.sizeBytes, 1000);
      expect(spec.minRamMb, 2048);
      expect(spec.contextLength, 4096);
      expect(spec.quantization, 'Q4_K_M');
      expect(spec.description, 'test');
    });
    test('ModelSpec.fromJson defaults name to id and numbers to zero', () {
      final spec = ModelSpec.fromJson({'id': 'm2'});
      expect(spec.name, 'm2');
      expect(spec.sizeBytes, 0);
      expect(spec.minRamMb, 0);
      expect(spec.contextLength, 0);
      expect(spec.description, '');
      expect(spec.url, '');
      expect(spec.sha256, '');
    });
    test('ModelSpec file names derive from the id', () {
      final spec = ModelSpec.fromJson({'id': 'q4'});
      expect(spec.fileName, 'q4.gguf');
      expect(spec.partFileName, 'q4.gguf.part');
    });
    test('ModelSpec.toJson round-trips', () {
      final spec = ModelSpec.fromJson({
        'id': 'm1',
        'name': 'One',
        'url': 'u',
        'sha256': 's',
        'size_bytes': 10,
        'min_ram_mb': 20,
        'context_length': 30,
        'quantization': 'Q8_0',
        'description': 'd',
      });
      final again = ModelSpec.fromJson(spec.toJson());
      expect(again.toJson(), spec.toJson());
    });
    test('the built-in model catalogue ships the vetted models', () {
      expect(kModelCatalog, hasLength(21));
      expect(kModelCatalog.map((spec) => spec.id).toList(), [
        'qwen3-8b-q4km',
        'qwen3.5-4b-q4km',
        'gemma-4-e2b-it-q4km',
        'qwen3-4b-thinking-2507-q4km',
        'qwen3-4b-instruct-2507-q4km',
        'nemotron-3-nano-4b-q4km',
        'nemotron-3.5-bolt-e2b-q4km',
        'qwen3.5-4b-deepthought-stem-q4km',
        'qwen3-4b-grpo-openmath-q4km',
        'smollm3-3b-q4km',
        'phi-4-mini-reasoning-q4km',
        'qwen3.5-2b-q4km',
        'minicpm5-2b-q4km',
        'vibethinker-3b-q4km',
        'qwen3-1.7b-q4km',
        'openreasoning-nemotron-1.5b-q4km',
        'openmath-nemotron-1.5b-q4km',
        'vibethinker-1.5b-q4km',
        'deepscaler-1.5b-preview-q4km',
        'qwen2.5-math-1.5b-instruct-q4km',
        'qwen3-1.7b-gsm8k-q8',
      ]);
      final deep = kModelCatalog.firstWhere(
        (spec) => spec.id == 'deepscaler-1.5b-preview-q4km',
      );
      expect(deep.supportsToolCalling, isFalse);
      expect(deep.repo, contains('DeepScaleR'));
      expect(deep.filename, endsWith('.gguf'));
      expect(deep.sha256, matches(RegExp(r'^[0-9a-f]{64}$')));
      final qwen = kModelCatalog.firstWhere(
        (spec) => spec.id == 'qwen3-1.7b-q4km',
      );
      expect(qwen.repo, 'unsloth/Qwen3-1.7B-GGUF');
      expect(qwen.revision, 'd7f544eead698dbd1f15126ef60b45a1e1933222');
      expect(qwen.license, 'Apache-2.0');
      expect(qwen.contextLength, 4096);
      for (final spec in kModelCatalog) {
        expect(spec.revision, matches(RegExp(r'^[0-9a-f]{40}$')));
        expect(spec.sha256, matches(RegExp(r'^[0-9a-f]{64}$')));
        expect(spec.url, contains('/resolve/${spec.revision}/'));
      }
    });
    test('RamAssessment is sufficient when RAM is unknown', () {
      const assessment = RamAssessment(requiredMb: 4096, availableMb: 0);
      expect(assessment.insufficient, isFalse);
      expect(assessment.deficitMb, 0);
    });
    test('RamAssessment reports the deficit below the requirement', () {
      const assessment = RamAssessment(requiredMb: 4096, availableMb: 1024);
      expect(assessment.insufficient, isTrue);
      expect(assessment.deficitMb, 3072);
    });
    test('RamAssessment is sufficient at the exact requirement', () {
      const assessment = RamAssessment(requiredMb: 4096, availableMb: 4096);
      expect(assessment.insufficient, isFalse);
      expect(assessment.deficitMb, 0);
    });
    test('assessRam copies the spec requirement and available RAM', () {
      final spec = ModelSpec.fromJson({
        'id': 'm',
        'name': 'M',
        'min_ram_mb': 3000,
      });
      const caps = DeviceCaps(
        totalRamMb: 8000,
        availRamMb: 2000,
        cpuCores: 4,
        vulkan: false,
      );
      final assessment = assessRam(spec, caps);
      expect(assessment.requiredMb, 3000);
      expect(assessment.availableMb, 2000);
      expect(assessment.deficitMb, 1000);
    });
    test('ModelDownloadException renders code with and without message', () {
      expect(
        const ModelDownloadException('code').toString(),
        'ModelDownloadException(code)',
      );
      expect(
        const ModelDownloadException('code', message: 'm').toString(),
        'ModelDownloadException(code: m)',
      );
    });
    test('downloader error codes are localized keys in every locale', () {
      const keys = [
        ModelDownloadException.httpError,
        ModelDownloadException.networkError,
        ModelDownloadException.sha256Mismatch,
        ModelDownloadException.checksumMismatch,
        ModelDownloadException.invalidGguf,
        ModelDownloadException.insufficientDisk,
        ModelDownloadException.storageError,
      ];
      expect(
        ModelDownloadException.sha256Mismatch,
        ModelDownloadException.checksumMismatch,
      );
      for (final code in _locales) {
        final l10n = L10n(Locale(code));
        for (final key in keys) {
          expect(l10n.t(key), isNot(key), reason: '$code/$key');
        }
      }
    });
    test('ModelStorage builds model and part paths next to root', () {
      final storage = ModelStorage(Directory('/tmp/infinit-models'));
      expect(storage.modelFile('m1').path, endsWith('m1.gguf'));
      expect(storage.partFile('m1').path, endsWith('m1.gguf.part'));
    });
    test(
      'downloader rejects an empty URL before touching the network',
      () async {
        final downloader = ModelDownloader(
          storage: ModelStorage(Directory.systemTemp),
          clientFactory: () => throw StateError('network should not be used'),
        );
        final spec = ModelSpec.fromJson({
          'id': 'm1',
          'name': 'M',
          'sha256': 'abc',
        });
        await expectLater(
          downloader.download(spec),
          throwsA(
            isA<ModelDownloadException>().having(
              (error) => error.code,
              'code',
              ModelDownloadException.httpError,
            ),
          ),
        );
      },
    );
    test(
      'downloader rejects an empty id before touching the network',
      () async {
        final downloader = ModelDownloader(
          storage: ModelStorage(Directory.systemTemp),
          clientFactory: () => throw StateError('network should not be used'),
        );
        final spec = ModelSpec.fromJson({
          'name': 'M',
          'url': 'https://example.invalid/m.gguf',
          'sha256': 'abc',
        });
        await expectLater(
          downloader.download(spec),
          throwsA(isA<ModelDownloadException>()),
        );
      },
    );
    test('ModelSpec accepts a null catalog checksum', () {
      final spec = ModelSpec.fromJson({
        'id': 'm1',
        'name': 'M',
        'download_url': 'https://example.invalid/m.gguf',
        'sha256': null,
      });
      expect(spec.sha256, isEmpty);
      expect(spec.url, 'https://example.invalid/m.gguf');
    });
  });

  group('assistant prompt and grammar', () {
    test('system prompt names the two tools and protocol markers', () {
      expect(AssistantPrompt.systemPrompt, contains('calc_eval'));
      expect(AssistantPrompt.systemPrompt, contains('core_solve'));
      expect(AssistantPrompt.systemPrompt, contains('<tool_call>'));
    });
    test('formatUserTurn trims the message and adds markers', () {
      final turn = AssistantPrompt.formatUserTurn(userMessage: '  hello  ');
      expect(turn, startsWith('<|im_start|>user\nhello\n'));
      expect(turn, endsWith('<|im_start|>assistant\n'));
      expect(turn, isNot(contains('[notebook_env]')));
      expect(turn, isNot(contains('[workbench_context]')));
    });
    test('formatUserTurn includes a non-empty notebook environment', () {
      final turn = AssistantPrompt.formatUserTurn(
        userMessage: 'question',
        notebookEnv: const {'a': '2'},
      );
      expect(turn, contains('[notebook_env]'));
      expect(turn, contains('"a": "2"'));
    });
    test('formatUserTurn omits an empty notebook environment', () {
      final turn = AssistantPrompt.formatUserTurn(
        userMessage: 'question',
        notebookEnv: const {},
      );
      expect(turn, isNot(contains('[notebook_env]')));
    });
    test('formatUserTurn includes and omits workbench context', () {
      final withContext = AssistantPrompt.formatUserTurn(
        userMessage: 'q',
        context: const {'page': 2},
      );
      expect(withContext, contains('[workbench_context]'));
      expect(withContext, contains('"page": 2'));
      final withEmpty = AssistantPrompt.formatUserTurn(
        userMessage: 'q',
        context: const {},
      );
      expect(withEmpty, isNot(contains('[workbench_context]')));
    });
    test(
      'formatUserTurn falls back to toString for unserializable context',
      () {
        final turn = AssistantPrompt.formatUserTurn(
          userMessage: 'q',
          context: {'bad': Object()},
        );
        expect(turn, contains('[workbench_context]'));
        expect(turn, contains('Object'));
      },
    );
    test(
      'formatToolResult wraps a successful result without a policy note',
      () {
        final text = AssistantPrompt.formatToolResult('calc_eval', {
          'ok': true,
          'result_expr': '2',
        });
        expect(text, contains('${AssistantPrompt.toolMarker}\n'));
        expect(text, contains('"tool": "calc_eval"'));
        expect(text, contains('"result_expr": "2"'));
        expect(text, contains('${AssistantPrompt.exactPolicyMarker}\nnone\n'));
        expect(text, isNot(contains('"core_error"')));
      },
    );
    test('formatToolResult flags an error result', () {
      final text = AssistantPrompt.formatToolResult('core_solve', {
        'ok': false,
        'error': 'unsupported',
      });
      expect(text, contains('"core_error": true'));
      expect(text, contains(AssistantPrompt.exactPolicyNote));
    });
    test('formatToolResult flags closed_form false', () {
      final text = AssistantPrompt.formatToolResult('core_solve', {
        'ok': true,
        'closed_form': false,
      });
      expect(text, contains('"policy": "closed_form_unavailable"'));
      expect(text, contains(AssistantPrompt.exactPolicyNote));
    });
    test('formatToolResult flags diagnostic codes', () {
      final text = AssistantPrompt.formatToolResult('core_solve', {
        'ok': true,
        'diagnostic_code': 'D1',
      });
      expect(text, contains('"core_error": true'));
    });
    test('formatToolResult treats an empty error string as success', () {
      final text = AssistantPrompt.formatToolResult('calc_eval', {
        'ok': true,
        'error': '   ',
      });
      expect(text, isNot(contains('"core_error"')));
    });
    test('exact policy note forbids inventing answers', () {
      expect(AssistantPrompt.exactPolicyNote, contains('Do not invent'));
      expect(AssistantPrompt.exactPolicyNote, contains('closed-form'));
    });
    test('grammar allows the two math tools and both workbench groups', () {
      expect(AssistantGrammar.toolOrAnswer, contains('calc_eval'));
      expect(AssistantGrammar.toolOrAnswer, contains('core_solve'));
      expect(AssistantGrammar.toolOrAnswer, contains(r'\"ode\"'));
      expect(AssistantGrammar.toolOrAnswer, contains(r'\"stats\"'));
      expect(AssistantGrammar.toolOrAnswer, contains('<answer>'));
    });
  });

  group('curriculum articles', () {
    test('nineteen articles ship in reading order', () {
      expect(kCurriculumArticles.map((article) => article.index).toList(), [
        98,
        66,
        99,
        100,
        101,
        102,
        103,
        67,
        68,
        104,
        105,
        106,
        107,
        108,
        69,
        70,
        109,
        110,
        71,
      ]);
    });
    test('chapter getter maps early articles to chapter two', () {
      final byIndex = {
        for (final article in kCurriculumArticles) article.index: article,
      };
      expect(byIndex[98]!.chapter, 2);
      expect(byIndex[66]!.chapter, 2);
      expect(byIndex[67]!.chapter, 2);
      expect(byIndex[68]!.chapter, 2);
    });
    test('chapter getter maps articles 104-108 to chapter three', () {
      final byIndex = {
        for (final article in kCurriculumArticles) article.index: article,
      };
      for (final index in [104, 105, 106, 107, 108, 69]) {
        expect(byIndex[index]!.chapter, 3, reason: '$index');
      }
    });
    test('chapter getter maps articles 70, 71, 109, 110 to chapter four', () {
      final byIndex = {
        for (final article in kCurriculumArticles) article.index: article,
      };
      for (final index in [70, 71, 109, 110]) {
        expect(byIndex[index]!.chapter, 4, reason: '$index');
      }
    });
    test('article 98 links to the direction field', () {
      final article = kCurriculumArticles.firstWhere((a) => a.index == 98);
      expect(article.tool, CurriculumTool.directionField);
      expect(article.links.first.page, 2);
      expect(article.links.first.seed, "y' = y*(2-y)");
    });
    test('article 66 links to the classification workbench', () {
      final article = kCurriculumArticles.firstWhere((a) => a.index == 66);
      expect(article.tool, CurriculumTool.classification);
    });
    test('every article has a non-empty input seed', () {
      for (final article in kCurriculumArticles) {
        expect(article.input.trim(), isNotEmpty, reason: '${article.index}');
      }
    });
    test(
      'every article link points at a real page and has a localized label',
      () {
        final l10n = const L10n(Locale('en'));
        for (final article in kCurriculumArticles) {
          for (final link in article.links) {
            expect(link.page, greaterThan(0));
            expect(link.page, lessThanOrEqualTo(kLastPageIndex));
            expect(link.labelKey, isNotEmpty);
            expect(l10n.t(link.labelKey), isNot(link.labelKey));
          }
        }
      },
    );
    test('ToolLink keeps its seed optional', () {
      const link = ToolLink(labelKey: 'ui.x', page: 2);
      expect(link.seed, isNull);
      const seeded = ToolLink(labelKey: 'ui.x', page: 2, seed: 'x');
      expect(seeded.seed, 'x');
    });
    test('every article key and link label resolves in all six locales', () {
      for (final code in _locales) {
        final l10n = L10n(Locale(code));
        for (final article in kCurriculumArticles) {
          for (final key in [
            article.titleKey,
            article.subtitleKey,
            article.ideaKey,
            article.algorithmKey,
            article.exampleKey,
            article.answerKey,
            article.pitfallKey,
          ]) {
            expect(l10n.t(key), isNot(key), reason: '$code/$key');
          }
        }
      }
    });
    test('every article builds its rendered strings in Persian', () {
      const l10n = L10n(Locale('fa'));
      for (final article in kCurriculumArticles) {
        expect(article.title(l10n).trim(), isNotEmpty);
        expect(article.subtitle(l10n).trim(), isNotEmpty);
        expect(article.idea(l10n).trim(), isNotEmpty);
        expect(article.algorithm(l10n).trim(), isNotEmpty);
        expect(article.example(l10n).trim(), isNotEmpty);
        expect(article.answer(l10n).trim(), isNotEmpty);
        expect(article.pitfall(l10n).trim(), isNotEmpty);
      }
    });
    test('every article has at least one theory paragraph', () {
      const l10n = L10n(Locale('en'));
      for (final article in kCurriculumArticles) {
        expect(article.theory(l10n), isNotEmpty, reason: '${article.index}');
      }
    });
    test('chapter subtitles exist for chapters 2, 3 and 4', () {
      final l10n = const L10n(Locale('en'));
      for (final chapter in [2, 3, 4]) {
        final key = 'cur.ch$chapter.subtitle';
        expect(l10n.t(key), isNot(key));
      }
    });
  });

  group('navigation tables', () {
    test('the highest page index is the assistant', () {
      expect(kLastPageIndex, 303);
      expect(kAssistantPage, 303);
    });
    test('fixed destinations keep stable indices', () {
      expect(kSavedPage, 163);
      expect(kAboutPage, 164);
      expect(kUniversalSolverPage, 165);
      expect(kNotebookPage, 263);
    });
    test('linalg arithmetic range bounds are correct', () {
      expect(kLinalgArithmeticPage, 275);
      expect(kLinalgSparsePowerPage, 292);
      expect(kLinalgAdvancedFirstPage, 293);
      expect(kLinalgAdvancedLastPage, 302);
      expect(kLinalgLastPage, 302);
    });
    test('topic page keys are unique and inside the tree bounds', () {
      expect(kTopicPages.keys.toSet().length, kTopicPages.length);
      for (final page in kTopicPages.keys) {
        expect(page, greaterThan(0));
        expect(page, lessThanOrEqualTo(kLastPageIndex));
      }
    });
    test('topic page values are unique', () {
      expect(kTopicPages.values.toSet().length, kTopicPages.length);
    });
    test('spot-checked topic mappings are unchanged', () {
      expect(kTopicPages[27], 'linear_system');
      expect(kTopicPages[126], 'linear_solve');
      expect(kTopicPages[263], isNull);
      expect(kTopicPages[275], 'linalg_matrix_add');
      expect(kTopicPages[292], 'linalg_sparse_power');
      expect(kTopicPages[293], 'linalg_complex_hermitian');
      expect(kTopicPages[302], 'linalg_matrix_functions');
    });
    test('the notebook page is not in the topic map', () {
      expect(kTopicPages.containsKey(kNotebookPage), isFalse);
    });
    test('assistant and fixed destinations are not in the topic map', () {
      expect(kTopicPages.containsKey(kAssistantPage), isFalse);
      expect(kTopicPages.containsKey(kSavedPage), isFalse);
      expect(kTopicPages.containsKey(kAboutPage), isFalse);
    });
    test('every topic page value has a localized title in all locales', () {
      for (final code in _locales) {
        final i18n = I18n.instance;
        for (final value in kTopicPages.values) {
          final key = 'topic.$value.title';
          final text = i18n.text(code, key);
          expect(text, isNot(key), reason: '$code/$key');
          expect(text.trim(), isNotEmpty, reason: '$code/$key');
        }
      }
    });
    test('retired study pages are never topic pages', () {
      for (final page in kRetiredStudyPages) {
        expect(kTopicPages.containsKey(page), isFalse, reason: '$page');
      }
    });
    test('retired study pages are within the persisted index range', () {
      for (final page in kRetiredStudyPages) {
        expect(page, greaterThan(0));
        expect(page, lessThanOrEqualTo(kLastPageIndex));
      }
    });
    test('retired study pages include the documented library slots', () {
      for (final page in [19, 61, 62, 63, 64, 116, 207, 212]) {
        expect(kRetiredStudyPages.contains(page), isTrue, reason: '$page');
      }
    });
    test('the coming-soon set is empty', () {
      expect(kComingSoonIndices, isEmpty);
    });
  });
}
