/// Curated downloadable GGUF models for the local math assistant.
///
/// The catalogue ships empty until a model release is vetted for size, RAM
/// requirements and licence; a build can inject its own [ModelSpec] list
/// without touching the downloader or the manager page.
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
    this.description = '',
  });

  final String id;
  final String name;
  final String url;
  final String sha256;
  final int sizeBytes;
  final int minRamMb;
  final int contextLength;
  final String quantization;
  final String description;

  String get fileName => '$id.gguf';

  String get partFileName => '$id.gguf.part';

  factory ModelSpec.fromJson(Map<String, dynamic> json) => ModelSpec(
    id: '${json['id'] ?? ''}',
    name: '${json['name'] ?? json['id'] ?? ''}',
    url: '${json['url'] ?? ''}',
    sha256: '${json['sha256'] ?? ''}',
    sizeBytes: _asInt(json['size_bytes']),
    minRamMb: _asInt(json['min_ram_mb']),
    contextLength: _asInt(json['context_length']),
    quantization: '${json['quantization'] ?? ''}',
    description: '${json['description'] ?? ''}',
  );

  Map<String, dynamic> toJson() => {
    'id': id,
    'name': name,
    'url': url,
    'sha256': sha256,
    'size_bytes': sizeBytes,
    'min_ram_mb': minRamMb,
    'context_length': contextLength,
    'quantization': quantization,
    'description': description,
  };

  static int _asInt(Object? value) {
    if (value is int) return value;
    if (value is num) return value.toInt();
    return int.tryParse('${value ?? ''}') ?? 0;
  }
}

/// The built-in catalogue. Intentionally empty until a vetted model is added.
const List<ModelSpec> kModelCatalog = <ModelSpec>[];
