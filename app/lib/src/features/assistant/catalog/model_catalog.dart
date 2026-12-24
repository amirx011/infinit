import 'dart:convert';

import 'package:flutter/services.dart';

const String kThinkingModeNone = 'none';
const String kThinkingModeHybridQwen = 'hybrid_qwen';
const String kThinkingModeAlwaysThink = 'always_think';
const String kThinkingModeGemmaThought = 'gemma_thought';
const List<String> kThinkingModes = [
  kThinkingModeNone,
  kThinkingModeHybridQwen,
  kThinkingModeAlwaysThink,
  kThinkingModeGemmaThought,
];

/// Curated downloadable GGUF models for the local math assistant.
///
/// The JSON asset `assets/assistant/model_catalog.json` is the published
/// catalogue; [kModelCatalog] mirrors it as a compile-time constant so default
/// widget constructors stay const.  A unit test keeps the two in lock-step.
class ModelSpec {
  const ModelSpec({
    required this.id,
    required this.name,
    required this.url,
    required this.sha256,
    required this.sizeBytes,
    required this.minRamMb,
    required this.contextLength,
    required this.quantization,
    this.qualityRank = 0,
    this.description = '',
    this.tier = '',
    this.repo = '',
    this.filename = '',
    this.revision = 'main',
    this.supportsToolCalling = true,
    this.thinkingMode = kThinkingModeNone,
    this.languages = const [],
    this.license = '',
    this.source = 'catalog',
  });

  final String id;
  final String name;
  final String url;
  final String sha256;
  final int sizeBytes;
  final int minRamMb;
  final int contextLength;
  final String quantization;

  /// Curated quality order for the in-app math assistant: 1 is the best
  /// overall choice, higher numbers are progressively weaker.  Zero means the
  /// entry is not curated (for example a file added from a custom repository).
  final int qualityRank;
  final String description;
  final String tier;
  final String repo;
  final String filename;
  final String revision;
  final bool supportsToolCalling;

  /// Reasoning mode: [kThinkingModeNone], [kThinkingModeHybridQwen],
  /// [kThinkingModeAlwaysThink] or [kThinkingModeGemmaThought].
  final String thinkingMode;

  bool get supportsThinkingToggle => thinkingMode != kThinkingModeNone;
  bool get isImplicitThinking => thinkingMode == kThinkingModeAlwaysThink;
  final List<String> languages;
  final String license;
  final String source;

  static const Set<String> _permissiveLicenses = {
    'Apache-2.0',
    'MIT',
    'BSD-3-Clause',
  };

  /// True for attribution and custom open-weight licences that must surface
  /// their name and upstream terms before the user downloads the model.
  bool get licenseNeedsNotice {
    final value = license.trim();
    return value.isNotEmpty && !_permissiveLicenses.contains(value);
  }

  /// Repository page on the configured host, where upstream licence terms live.
  String? get licenseTermsUrl {
    final repoValue = repo.trim();
    if (repoValue.isEmpty) return null;
    final uri = Uri.tryParse(url);
    final host = uri != null && uri.host.isNotEmpty
        ? uri.host
        : 'huggingface.co';
    return 'https://$host/$repoValue';
  }

  String get fileName => filename.isNotEmpty ? filename : '$id.gguf';

  String get partFileName => '$id.gguf.part';

  int get approxSizeMb =>
      sizeBytes > 0 ? (sizeBytes / (1024 * 1024)).round() : 0;

  factory ModelSpec.fromJson(Map<String, dynamic> json) {
    final rawSize = _asInt(json['size_bytes']);
    final approxMb = _asInt(json['approx_size_mb']);
    final sizeBytes = rawSize > 0
        ? rawSize
        : approxMb > 0
        ? approxMb * 1024 * 1024
        : 0;
    final rawSha = json['sha256'];
    return ModelSpec(
      id: '${json['id'] ?? ''}',
      name: '${json['name'] ?? json['id'] ?? ''}',
      url: '${json['download_url'] ?? json['url'] ?? ''}',
      sha256: rawSha == null ? '' : '$rawSha',
      sizeBytes: sizeBytes,
      minRamMb: _asInt(json['min_ram_mb']),
      contextLength: _asInt(json['context_length'] ?? json['recommended_ctx']),
      quantization: _resolveQuantization(json),
      qualityRank: _asInt(json['quality_rank']),
      description: '${json['description'] ?? ''}',
      tier: '${json['tier'] ?? ''}',
      repo: '${json['repo'] ?? ''}',
      filename: '${json['filename'] ?? ''}',
      revision: _nonEmpty(json['revision']) ?? 'main',
      supportsToolCalling: json['supports_tool_calling'] != false,
      thinkingMode: _thinkingModeFromJson(json),
      languages: _stringList(json['languages']),
      license: '${json['license'] ?? ''}',
      source: _nonEmpty(json['source']) ?? 'catalog',
    );
  }

  Map<String, dynamic> toJson() => {
    'id': id,
    'name': name,
    'url': url,
    'download_url': url,
    'sha256': sha256.isEmpty ? null : sha256,
    'size_bytes': sizeBytes,
    'approx_size_mb': approxSizeMb,
    'min_ram_mb': minRamMb,
    'context_length': contextLength,
    'recommended_ctx': contextLength,
    'quantization': quantization,
    'quality_rank': qualityRank,
    'description': description,
    'tier': tier,
    'repo': repo,
    'filename': filename,
    'revision': revision,
    'supports_tool_calling': supportsToolCalling,
    'thinking_mode': thinkingMode,
    'languages': languages,
    'license': license,
    'source': source,
  };

  ModelSpec copyWith({
    String? id,
    String? name,
    String? url,
    String? sha256,
    int? sizeBytes,
    int? minRamMb,
    int? contextLength,
    String? quantization,
    int? qualityRank,
    String? description,
    String? tier,
    String? repo,
    String? filename,
    String? revision,
    bool? supportsToolCalling,
    String? thinkingMode,
    List<String>? languages,
    String? license,
    String? source,
  }) => ModelSpec(
    id: id ?? this.id,
    name: name ?? this.name,
    url: url ?? this.url,
    sha256: sha256 ?? this.sha256,
    sizeBytes: sizeBytes ?? this.sizeBytes,
    minRamMb: minRamMb ?? this.minRamMb,
    contextLength: contextLength ?? this.contextLength,
    quantization: quantization ?? this.quantization,
    qualityRank: qualityRank ?? this.qualityRank,
    description: description ?? this.description,
    tier: tier ?? this.tier,
    repo: repo ?? this.repo,
    filename: filename ?? this.filename,
    revision: revision ?? this.revision,
    supportsToolCalling: supportsToolCalling ?? this.supportsToolCalling,
    thinkingMode: thinkingMode ?? this.thinkingMode,
    languages: languages ?? this.languages,
    license: license ?? this.license,
    source: source ?? this.source,
  );

  static String _thinkingModeFromJson(Map<String, dynamic> json) {
    final raw = json['thinking_mode'];
    if (raw is String && kThinkingModes.contains(raw)) return raw;
    // Backward compatibility for previously imported registry entries.
    if (json['supports_thinking_toggle'] == true) {
      return kThinkingModeHybridQwen;
    }
    return kThinkingModeNone;
  }

  static String _resolveQuantization(Map<String, dynamic> json) {
    final explicit = '${json['quantization'] ?? json['quant'] ?? ''}'.trim();
    if (explicit.isNotEmpty) return explicit;
    final filename = '${json['filename'] ?? json['id'] ?? ''}';
    final upper = filename.toUpperCase();
    for (final quant in const [
      'UD-Q4_K_XL',
      'Q4_K_XL',
      'IQ4_XS',
      'IQ4_NL',
      'Q4_K_M',
      'Q4_K_S',
      'Q5_K_M',
      'Q5_K_S',
      'Q6_K',
      'Q8_0',
      'Q4_0',
      'Q3_K_M',
      'Q3_K_S',
      'Q2_K',
    ]) {
      if (upper.contains(quant)) return quant;
    }
    return '';
  }

  static String? _nonEmpty(Object? value) {
    if (value == null) return null;
    final text = '$value'.trim();
    return text.isEmpty ? null : text;
  }

  static List<String> _stringList(Object? value) {
    if (value is! List) return const [];
    return value
        .where((item) => item != null)
        .map((item) => '$item')
        .where((item) => item.isNotEmpty)
        .toList(growable: false);
  }

  static int _asInt(Object? value) {
    if (value is int) return value;
    if (value is num) return value.toInt();
    return int.tryParse('${value ?? ''}') ?? 0;
  }
}

/// Parses a catalogue document and rejects malformed entries.
List<ModelSpec> parseModelCatalogJson(String source) {
  final decoded = jsonDecode(source);
  if (decoded is! Map) {
    throw const FormatException('catalogue root must be an object');
  }
  final rawModels = decoded['models'];
  if (rawModels is! List) {
    throw const FormatException('catalogue models must be a list');
  }
  final models = <ModelSpec>[];
  final seen = <String>{};
  for (final raw in rawModels) {
    if (raw is! Map) continue;
    final spec = ModelSpec.fromJson(Map<String, dynamic>.from(raw));
    if (spec.id.isEmpty || !seen.add(spec.id)) continue;
    models.add(spec);
  }
  return sortModelsByQuality(models);
}

/// Orders models best first for the in-app assistant.  Curated entries carry
/// a positive [ModelSpec.qualityRank]; unranked entries (imports, custom Hugging
/// Face files) follow in name order.
List<ModelSpec> sortModelsByQuality(Iterable<ModelSpec> models) {
  final out = models.toList(growable: false);
  out.sort((a, b) {
    final ar = a.qualityRank > 0 ? a.qualityRank : 1 << 30;
    final br = b.qualityRank > 0 ? b.qualityRank : 1 << 30;
    if (ar != br) return ar.compareTo(br);
    return a.name.compareTo(b.name);
  });
  return out;
}

const String kModelCatalogAsset = 'assets/assistant/model_catalog.json';

/// Loads the curated catalogue from the shipped asset.
Future<List<ModelSpec>> loadModelCatalog({AssetBundle? bundle}) async {
  final source = await (bundle ?? rootBundle).loadString(kModelCatalogAsset);
  return parseModelCatalogJson(source);
}

/// The built-in catalogue, kept identical to the JSON asset.
const List<ModelSpec> kModelCatalog = <ModelSpec>[
  ModelSpec(
    id: 'qwen3-8b-q4km',
    name: 'Qwen3 8B (Desktop Pro)',
    url: 'https://huggingface.co/unsloth/Qwen3-8B-GGUF/resolve/a6adef130ffb23ddaf1a62fec9dced968c9bc482/Qwen3-8B-Q4_K_M.gguf',
    sha256: '120307ba529eb2439d6c430d94104dabd578497bc7bfe7e322b5d9933b449bd4',
    sizeBytes: 5027784512,
    minRamMb: 10240,
    contextLength: 4096,
    qualityRank: 1,
    quantization: 'Q4_K_M',
    tier: 'desktop_pro',
    repo: 'unsloth/Qwen3-8B-GGUF',
    filename: 'Qwen3-8B-Q4_K_M.gguf',
    revision: 'a6adef130ffb23ddaf1a62fec9dced968c9bc482',
    supportsToolCalling: true,
    thinkingMode: 'hybrid_qwen',
    languages: ['fa', 'en', 'fr', 'es', 'de', 'ru'],
    license: 'Apache-2.0',
  ),
  ModelSpec(
    id: 'qwen3.5-4b-q4km',
    name: 'Qwen3.5 4B',
    url: 'https://huggingface.co/unsloth/Qwen3.5-4B-GGUF/resolve/e87f176479d0855a907a41277aca2f8ee7a09523/Qwen3.5-4B-Q4_K_M.gguf',
    sha256: '00fe7986ff5f6b463e62455821146049db6f9313603938a70800d1fb69ef11a4',
    sizeBytes: 2740937888,
    minRamMb: 6144,
    contextLength: 4096,
    qualityRank: 2,
    quantization: 'Q4_K_M',
    tier: 'modern_balanced',
    repo: 'unsloth/Qwen3.5-4B-GGUF',
    filename: 'Qwen3.5-4B-Q4_K_M.gguf',
    revision: 'e87f176479d0855a907a41277aca2f8ee7a09523',
    supportsToolCalling: true,
    thinkingMode: 'hybrid_qwen',
    languages: ['fa', 'en', 'fr', 'es', 'de', 'ru'],
    license: 'Apache-2.0',
  ),
  ModelSpec(
    id: 'gemma-4-e2b-it-q4km',
    name: 'Gemma 4 E2B IT',
    url: 'https://huggingface.co/unsloth/gemma-4-E2B-it-GGUF/resolve/0314792d7f1f7e229411f620751375812bb9faf2/gemma-4-E2B-it-Q4_K_M.gguf',
    sha256: '740185b21d22ceb83a11c3aa62ad5842ef32c70f6096d756bbee85a1e4ec34b8',
    sizeBytes: 3106738272,
    minRamMb: 6144,
    contextLength: 4096,
    qualityRank: 3,
    quantization: 'Q4_K_M',
    tier: 'modern_balanced',
    repo: 'unsloth/gemma-4-E2B-it-GGUF',
    filename: 'gemma-4-E2B-it-Q4_K_M.gguf',
    revision: '0314792d7f1f7e229411f620751375812bb9faf2',
    supportsToolCalling: true,
    thinkingMode: 'gemma_thought',
    languages: ['fa', 'en', 'fr', 'es', 'de', 'ru'],
    license: 'Gemma',
  ),
  ModelSpec(
    id: 'qwen3-4b-thinking-2507-q4km',
    name: 'Qwen3 4B Thinking (2507)',
    url: 'https://huggingface.co/unsloth/Qwen3-4B-Thinking-2507-GGUF/resolve/f40adb104d4d44aee52f398b60597c5866a973a3/Qwen3-4B-Thinking-2507-Q4_K_M.gguf',
    sha256: 'ddd52e18200baab281c5c46f70d544ce4d4fe4846eab1608f2fff48a64554212',
    sizeBytes: 2497281152,
    minRamMb: 6144,
    contextLength: 4096,
    qualityRank: 4,
    quantization: 'Q4_K_M',
    tier: 'balanced_deep',
    repo: 'unsloth/Qwen3-4B-Thinking-2507-GGUF',
    filename: 'Qwen3-4B-Thinking-2507-Q4_K_M.gguf',
    revision: 'f40adb104d4d44aee52f398b60597c5866a973a3',
    supportsToolCalling: true,
    thinkingMode: 'always_think',
    languages: ['fa', 'en', 'fr', 'es', 'de', 'ru'],
    license: 'Apache-2.0',
  ),
  ModelSpec(
    id: 'qwen3-4b-instruct-2507-q4km',
    name: 'Qwen3 4B Instruct (2507)',
    url: 'https://huggingface.co/unsloth/Qwen3-4B-Instruct-2507-GGUF/resolve/a06e946bb6b655725eafa393f4a9745d460374c9/Qwen3-4B-Instruct-2507-Q4_K_M.gguf',
    sha256: '3605803b982cb64aead44f6c1b2ae36e3acdb41d8e46c8a94c6533bc4c67e597',
    sizeBytes: 2497281120,
    minRamMb: 6144,
    contextLength: 4096,
    qualityRank: 5,
    quantization: 'Q4_K_M',
    tier: 'balanced_fast',
    repo: 'unsloth/Qwen3-4B-Instruct-2507-GGUF',
    filename: 'Qwen3-4B-Instruct-2507-Q4_K_M.gguf',
    revision: 'a06e946bb6b655725eafa393f4a9745d460374c9',
    supportsToolCalling: true,
    thinkingMode: 'none',
    languages: ['fa', 'en', 'fr', 'es', 'de', 'ru'],
    license: 'Apache-2.0',
  ),
  ModelSpec(
    id: 'nemotron-3-nano-4b-q4km',
    name: 'Nemotron 3 Nano 4B',
    url: 'https://huggingface.co/nvidia/NVIDIA-Nemotron-3-Nano-4B-GGUF/resolve/ba223d14e45525f7fae81db77ea8cabeb2fc6c25/NVIDIA-Nemotron3-Nano-4B-Q4_K_M.gguf',
    sha256: 'be5d9a656a51922f24f1f09a759cebb694e1f5d9728bf0ef9f8c972c5a0b5ef2',
    sizeBytes: 2837072864,
    minRamMb: 6144,
    contextLength: 4096,
    qualityRank: 6,
    quantization: 'Q4_K_M',
    tier: 'agentic_reasoning',
    repo: 'nvidia/NVIDIA-Nemotron-3-Nano-4B-GGUF',
    filename: 'NVIDIA-Nemotron3-Nano-4B-Q4_K_M.gguf',
    revision: 'ba223d14e45525f7fae81db77ea8cabeb2fc6c25',
    supportsToolCalling: true,
    thinkingMode: 'none',
    languages: ['en'],
    license: 'NVIDIA Nemotron Open Model License',
  ),
  ModelSpec(
    id: 'nemotron-3.5-bolt-e2b-q4km',
    name: 'Nemotron 3.5 Bolt E2B',
    url: 'https://huggingface.co/nvidia/NVIDIA-Nemotron-3.5-Bolt-E2B-2GB/resolve/2d9e14bfc11f514814d65fd3c1f7126ded6cc524/Nemotron-3.5-Bolt-E2B-Q4_K_M.gguf',
    sha256: 'ca72b685d193c997f7a118aa00d95bf82b6ca69de7b91e540b4b602ac570c014',
    sizeBytes: 4094252352,
    minRamMb: 6144,
    contextLength: 4096,
    qualityRank: 7,
    quantization: 'Q4_K_M',
    tier: 'edge_agentic',
    repo: 'nvidia/NVIDIA-Nemotron-3.5-Bolt-E2B-2GB',
    filename: 'Nemotron-3.5-Bolt-E2B-Q4_K_M.gguf',
    revision: '2d9e14bfc11f514814d65fd3c1f7126ded6cc524',
    supportsToolCalling: true,
    thinkingMode: 'always_think',
    languages: ['en', 'de', 'es', 'fr', 'ru'],
    license: 'OpenMDW-1.1',
  ),
  ModelSpec(
    id: 'qwen3.5-4b-deepthought-stem-q4km',
    name: 'Qwen3.5 4B DeepThought STEM',
    url: 'https://huggingface.co/hUh63/Qwen3.5-4B-DeepThought-STEM-MTP-Q4_K_M-GGUF/resolve/a2b5a990b4a24e49aadf57953e9a88e7aa90dc86/Qwen3.5-4B-DeepThought-STEM-MTP-Q4_K_M.gguf',
    sha256: '763e2e6519c65dc06a97a277ed0ea7061c482d9c86f6edac4f597523c05e9a2c',
    sizeBytes: 2869420256,
    minRamMb: 6144,
    contextLength: 4096,
    qualityRank: 8,
    quantization: 'Q4_K_M',
    tier: 'stem_specialist',
    repo: 'hUh63/Qwen3.5-4B-DeepThought-STEM-MTP-Q4_K_M-GGUF',
    filename: 'Qwen3.5-4B-DeepThought-STEM-MTP-Q4_K_M.gguf',
    revision: 'a2b5a990b4a24e49aadf57953e9a88e7aa90dc86',
    supportsToolCalling: false,
    thinkingMode: 'always_think',
    languages: ['en', 'de', 'es', 'fr', 'ru'],
    license: 'Apache-2.0',
  ),
  ModelSpec(
    id: 'qwen3-4b-grpo-openmath-q4km',
    name: 'Qwen3 4B GRPO OpenMath',
    url: 'https://huggingface.co/Harsha901/Qwen3_4B_GRPO_GGUF/resolve/6f4ff0589a73f2114d5e7cfc9f8e1404b2278efd/Qwen3-4B-Base.Q4_K_M.gguf',
    sha256: 'f6a98cd4fb65e3ae4f78efbb9c51e57fcba4e6e3adabc2dc409e19811574ca86',
    sizeBytes: 2497276832,
    minRamMb: 6144,
    contextLength: 4096,
    qualityRank: 9,
    quantization: 'Q4_K_M',
    tier: 'math_specialist',
    repo: 'Harsha901/Qwen3_4B_GRPO_GGUF',
    filename: 'Qwen3-4B-Base.Q4_K_M.gguf',
    revision: '6f4ff0589a73f2114d5e7cfc9f8e1404b2278efd',
    supportsToolCalling: false,
    thinkingMode: 'none',
    languages: ['en'],
    license: 'Apache-2.0',
  ),
  ModelSpec(
    id: 'smollm3-3b-q4km',
    name: 'SmolLM3 3B',
    url: 'https://huggingface.co/nile-academy/smollm3-3b-gguf/resolve/ff998f8864478cdce98957d4ebc00da7fbb11c02/SmolLM3-3B-Q4_K_M.gguf',
    sha256: 'cbf626619fe9883b27593b3454b36a79805ab3ca4362b65672fb00ba2bd17e55',
    sizeBytes: 1915305792,
    minRamMb: 4096,
    contextLength: 4096,
    qualityRank: 10,
    quantization: 'Q4_K_M',
    tier: 'european_tool_calling',
    repo: 'nile-academy/smollm3-3b-gguf',
    filename: 'SmolLM3-3B-Q4_K_M.gguf',
    revision: 'ff998f8864478cdce98957d4ebc00da7fbb11c02',
    supportsToolCalling: true,
    thinkingMode: 'hybrid_qwen',
    languages: ['en', 'fr', 'es', 'de', 'ru'],
    license: 'Apache-2.0',
  ),
  ModelSpec(
    id: 'phi-4-mini-reasoning-q4km',
    name: 'Phi-4 Mini Reasoning',
    url: 'https://huggingface.co/unsloth/Phi-4-mini-reasoning-GGUF/resolve/6b9cfad9419cad66996ad42ebddbff9b34446479/Phi-4-mini-reasoning-Q4_K_M.gguf',
    sha256: '81878401a2f8160473649af89560a7fc0932f3623e4f6e58143d5dcbf71d6480',
    sizeBytes: 2491875232,
    minRamMb: 6144,
    contextLength: 4096,
    qualityRank: 11,
    quantization: 'Q4_K_M',
    tier: 'math_reasoning',
    repo: 'unsloth/Phi-4-mini-reasoning-GGUF',
    filename: 'Phi-4-mini-reasoning-Q4_K_M.gguf',
    revision: '6b9cfad9419cad66996ad42ebddbff9b34446479',
    supportsToolCalling: true,
    thinkingMode: 'always_think',
    languages: ['en'],
    license: 'MIT',
  ),
  ModelSpec(
    id: 'qwen3.5-2b-q4km',
    name: 'Qwen3.5 2B (Text)',
    url: 'https://huggingface.co/unsloth/Qwen3.5-2B-GGUF/resolve/f6d5376be1edb4d416d56da11e5397a961aca8ae/Qwen3.5-2B-Q4_K_M.gguf',
    sha256: 'aaf42c8b7c3cab2bf3d69c355048d4a0ee9973d48f16c731c0520ee914699223',
    sizeBytes: 1280835840,
    minRamMb: 3072,
    contextLength: 4096,
    qualityRank: 12,
    quantization: 'Q4_K_M',
    tier: 'modern_light',
    repo: 'unsloth/Qwen3.5-2B-GGUF',
    filename: 'Qwen3.5-2B-Q4_K_M.gguf',
    revision: 'f6d5376be1edb4d416d56da11e5397a961aca8ae',
    supportsToolCalling: true,
    thinkingMode: 'hybrid_qwen',
    languages: ['fa', 'en', 'fr', 'es', 'de', 'ru'],
    license: 'Apache-2.0',
  ),
  ModelSpec(
    id: 'minicpm5-2b-q4km',
    name: 'MiniCPM5 2B',
    url: 'https://huggingface.co/Xylolabs/MiniCPM5-2B-GGUF/resolve/5ec4d1a37f5fa2691bb88643724d99ab8a43c46c/MiniCPM5-2B-MIX-Q4_K_M.gguf',
    sha256: 'eeb7f8992ca7c87b5f081257700572a27061f125470b325fa23c11dff5ca0265',
    sizeBytes: 1561284512,
    minRamMb: 3072,
    contextLength: 4096,
    qualityRank: 13,
    quantization: 'Q4_K_M',
    tier: 'modern_light',
    repo: 'Xylolabs/MiniCPM5-2B-GGUF',
    filename: 'MiniCPM5-2B-MIX-Q4_K_M.gguf',
    revision: '5ec4d1a37f5fa2691bb88643724d99ab8a43c46c',
    supportsToolCalling: true,
    thinkingMode: 'none',
    languages: ['en'],
    license: 'Apache-2.0',
  ),
  ModelSpec(
    id: 'vibethinker-3b-q4km',
    name: 'VibeThinker 3B',
    url: 'https://huggingface.co/prithivMLmods/VibeThinker-3B-GGUF/resolve/c94abbc502a2fb1aa54afc5048dafaeb84a7ba4e/VibeThinker-3B.Q4_K_M.gguf',
    sha256: '9782b918cc220fb81d59e21be3e45c3ae027e5d86fb56ce7c6d537a347c80d79',
    sizeBytes: 1929902784,
    minRamMb: 4096,
    contextLength: 4096,
    qualityRank: 14,
    quantization: 'Q4_K_M',
    tier: 'english_math_specialist',
    repo: 'prithivMLmods/VibeThinker-3B-GGUF',
    filename: 'VibeThinker-3B.Q4_K_M.gguf',
    revision: 'c94abbc502a2fb1aa54afc5048dafaeb84a7ba4e',
    supportsToolCalling: false,
    thinkingMode: 'always_think',
    languages: ['en'],
    license: 'MIT',
  ),
  ModelSpec(
    id: 'qwen3-1.7b-q4km',
    name: 'Qwen3 1.7B',
    url: 'https://huggingface.co/unsloth/Qwen3-1.7B-GGUF/resolve/d7f544eead698dbd1f15126ef60b45a1e1933222/Qwen3-1.7B-Q4_K_M.gguf',
    sha256: 'b139949c5bd74937ad8ed8c8cf3d9ffb1e99c866c823204dc42c0d91fa181897',
    sizeBytes: 1107409472,
    minRamMb: 3072,
    contextLength: 4096,
    qualityRank: 15,
    quantization: 'Q4_K_M',
    tier: 'default_light',
    repo: 'unsloth/Qwen3-1.7B-GGUF',
    filename: 'Qwen3-1.7B-Q4_K_M.gguf',
    revision: 'd7f544eead698dbd1f15126ef60b45a1e1933222',
    supportsToolCalling: true,
    thinkingMode: 'hybrid_qwen',
    languages: ['fa', 'en', 'fr', 'es', 'de', 'ru'],
    license: 'Apache-2.0',
  ),
  ModelSpec(
    id: 'openreasoning-nemotron-1.5b-q4km',
    name: 'OpenReasoning-Nemotron 1.5B',
    url: 'https://huggingface.co/bartowski/nvidia_OpenReasoning-Nemotron-1.5B-GGUF/resolve/9b6c802caafdc99c2924ddb374c5a5995f0bb2f1/nvidia_OpenReasoning-Nemotron-1.5B-Q4_K_M.gguf',
    sha256: '7c39e6fa1f335bec37e51404d104b47de0b80aafeaae534080aa8c2e11c71101',
    sizeBytes: 986046784,
    minRamMb: 3072,
    contextLength: 4096,
    qualityRank: 16,
    quantization: 'Q4_K_M',
    tier: 'english_math_specialist',
    repo: 'bartowski/nvidia_OpenReasoning-Nemotron-1.5B-GGUF',
    filename: 'nvidia_OpenReasoning-Nemotron-1.5B-Q4_K_M.gguf',
    revision: '9b6c802caafdc99c2924ddb374c5a5995f0bb2f1',
    supportsToolCalling: true,
    thinkingMode: 'always_think',
    languages: ['en'],
    license: 'CC-BY-4.0',
  ),
  ModelSpec(
    id: 'openmath-nemotron-1.5b-q4km',
    name: 'OpenMath-Nemotron 1.5B',
    url: 'https://huggingface.co/bartowski/nvidia_OpenMath-Nemotron-1.5B-GGUF/resolve/31f3806301fbdac87485d5ae46ac45cf89cc9307/nvidia_OpenMath-Nemotron-1.5B-Q4_K_M.gguf',
    sha256: 'cdb74247c7918fdb70f9a9aa8217476f2f02e2fff723631255a441eb0db302e2',
    sizeBytes: 986046976,
    minRamMb: 3072,
    contextLength: 4096,
    qualityRank: 17,
    quantization: 'Q4_K_M',
    tier: 'english_math_specialist',
    repo: 'bartowski/nvidia_OpenMath-Nemotron-1.5B-GGUF',
    filename: 'nvidia_OpenMath-Nemotron-1.5B-Q4_K_M.gguf',
    revision: '31f3806301fbdac87485d5ae46ac45cf89cc9307',
    supportsToolCalling: true,
    thinkingMode: 'none',
    languages: ['en'],
    license: 'CC-BY-4.0',
  ),
  ModelSpec(
    id: 'vibethinker-1.5b-q4km',
    name: 'VibeThinker 1.5B',
    url: 'https://huggingface.co/Mungert/VibeThinker-1.5B-GGUF/resolve/c1a3642cc306e358a9c320c884f9eba420680419/VibeThinker-1.5B-q4_k_m.gguf',
    sha256: '0e138fca39873e938bd00029d6b12d02c4ab6222531c4cbde440d791acf0064d',
    sizeBytes: 1281017664,
    minRamMb: 3072,
    contextLength: 4096,
    qualityRank: 18,
    quantization: 'Q4_K_M',
    tier: 'english_math_specialist',
    repo: 'Mungert/VibeThinker-1.5B-GGUF',
    filename: 'VibeThinker-1.5B-q4_k_m.gguf',
    revision: 'c1a3642cc306e358a9c320c884f9eba420680419',
    supportsToolCalling: false,
    thinkingMode: 'always_think',
    languages: ['en'],
    license: 'MIT',
  ),
  ModelSpec(
    id: 'deepscaler-1.5b-preview-q4km',
    name: 'DeepScaleR 1.5B Preview',
    url: 'https://huggingface.co/bartowski/agentica-org_DeepScaleR-1.5B-Preview-GGUF/resolve/9632aa047524c44510438cb3a7bc6262833e9014/agentica-org_DeepScaleR-1.5B-Preview-Q4_K_M.gguf',
    sha256: 'bf51b412360a84792ae9145e2ca322379234c118dbff498ff08e589253b67ded',
    sizeBytes: 1117322144,
    minRamMb: 3072,
    contextLength: 4096,
    qualityRank: 19,
    quantization: 'Q4_K_M',
    tier: 'english_math_specialist',
    repo: 'bartowski/agentica-org_DeepScaleR-1.5B-Preview-GGUF',
    filename: 'agentica-org_DeepScaleR-1.5B-Preview-Q4_K_M.gguf',
    revision: '9632aa047524c44510438cb3a7bc6262833e9014',
    supportsToolCalling: false,
    thinkingMode: 'always_think',
    languages: ['en'],
    license: 'MIT',
  ),
  ModelSpec(
    id: 'qwen2.5-math-1.5b-instruct-q4km',
    name: 'Qwen2.5-Math 1.5B Instruct',
    url: 'https://huggingface.co/bartowski/Qwen2.5-Math-1.5B-Instruct-GGUF/resolve/951ed2aea09c43e331c612e74d83e4a23ca98e3b/Qwen2.5-Math-1.5B-Instruct-Q4_K_M.gguf',
    sha256: '9614a50f03c897028920ca0dc4365da570bf587f9ee7768261216fe370b37e8e',
    sizeBytes: 986048832,
    minRamMb: 3072,
    contextLength: 4096,
    qualityRank: 20,
    quantization: 'Q4_K_M',
    tier: 'english_math_specialist',
    repo: 'bartowski/Qwen2.5-Math-1.5B-Instruct-GGUF',
    filename: 'Qwen2.5-Math-1.5B-Instruct-Q4_K_M.gguf',
    revision: '951ed2aea09c43e331c612e74d83e4a23ca98e3b',
    supportsToolCalling: true,
    thinkingMode: 'none',
    languages: ['en'],
    license: 'Apache-2.0',
  ),
  ModelSpec(
    id: 'qwen3-1.7b-gsm8k-q8',
    name: 'Qwen3 1.7B GSM8K SFT',
    url: 'https://huggingface.co/HuggingFaceTB/qwen3-1.7b-gsm8k-sft/resolve/b0a537b73930e835e38b349bba1581202022a945/qwen3-1.7b-gsm8k-q8_0.gguf',
    sha256: '9508fd895d10cb39fd4799d709c3599efeb00a61d4afbc05ecbfa34b02998e1a',
    sizeBytes: 1834426048,
    minRamMb: 4096,
    contextLength: 4096,
    qualityRank: 21,
    quantization: 'Q8_0',
    tier: 'english_math_specialist',
    repo: 'HuggingFaceTB/qwen3-1.7b-gsm8k-sft',
    filename: 'qwen3-1.7b-gsm8k-q8_0.gguf',
    revision: 'b0a537b73930e835e38b349bba1581202022a945',
    supportsToolCalling: true,
    thinkingMode: 'hybrid_qwen',
    languages: ['en'],
    license: 'Apache-2.0',
  ),
];
