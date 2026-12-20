import 'dart:convert';
import 'dart:ffi';
import 'dart:isolate';

import 'package:ffi/ffi.dart';

import 'ffi_llm_engine.dart';

/// Parsed result of `infinit_llm_inspect_gguf_json()`.
class GgufInfo {
  const GgufInfo({
    required this.valid,
    this.architecture = '',
    this.quantization = '',
    this.contextLength = 0,
    this.hasChatTemplate = false,
    this.chatTemplate = '',
    this.isSplit = false,
    this.splitIndex = 0,
    this.splitCount = 1,
    this.fileSizeBytes = 0,
    this.error,
  });

  final bool valid;
  final String architecture;
  final String quantization;
  final int contextLength;
  final bool hasChatTemplate;
  final String chatTemplate;
  final bool isSplit;
  final int splitIndex;
  final int splitCount;
  final int fileSizeBytes;
  final String? error;

  factory GgufInfo.fromJson(Map<String, dynamic> json) => GgufInfo(
    valid: json['valid'] == true,
    architecture: '${json['architecture'] ?? ''}',
    quantization: '${json['quantization'] ?? ''}',
    contextLength: _asInt(json['context_length']),
    hasChatTemplate: json['has_chat_template'] == true,
    chatTemplate: '${json['chat_template'] ?? ''}',
    isSplit: json['is_split'] == true,
    splitIndex: _asInt(json['split_index']),
    splitCount: _asInt(json['split_count'], fallback: 1),
    fileSizeBytes: _asInt(json['file_size_bytes']),
    error: json['error'] == null ? null : '${json['error']}',
  );

  static int _asInt(Object? value, {int fallback = 0}) {
    if (value is int) return value;
    if (value is num) return value.toInt();
    return int.tryParse('${value ?? ''}') ?? fallback;
  }
}

typedef GgufInspector = Future<GgufInfo> Function(String path);

typedef _InspectNative = Pointer<Utf8> Function(Pointer<Utf8> path);
typedef _InspectDart = Pointer<Utf8> Function(Pointer<Utf8> path);
typedef _FreeStringNative = Void Function(Pointer<Utf8> value);
typedef _FreeStringDart = void Function(Pointer<Utf8> value);

/// Synchronous FFI call; safe to run inside [inspectGguf]'s worker isolate.
GgufInfo inspectGgufSync(String path, {String? libraryPath}) {
  if (path.isEmpty) {
    return const GgufInfo(valid: false, error: 'invalid_argument');
  }
  try {
    final library = DynamicLibrary.open(
      resolveInfinitLlmLibraryPath(explicit: libraryPath),
    );
    final inspect = library.lookupFunction<_InspectNative, _InspectDart>(
      'infinit_llm_inspect_gguf_json',
    );
    final free = library.lookupFunction<_FreeStringNative, _FreeStringDart>(
      'infinit_llm_free_string',
    );
    final pathPtr = path.toNativeUtf8();
    Pointer<Utf8> raw = nullptr;
    try {
      raw = inspect(pathPtr);
      if (raw == nullptr) {
        return const GgufInfo(valid: false, error: 'null_response');
      }
      final text = raw.toDartString();
      final decoded = jsonDecode(text);
      if (decoded is! Map) {
        return const GgufInfo(valid: false, error: 'malformed_response');
      }
      return GgufInfo.fromJson(Map<String, dynamic>.from(decoded));
    } finally {
      if (raw != nullptr) free(raw);
      calloc.free(pathPtr);
    }
  } catch (error) {
    // Keep the stable code prefix for callers, but surface the cause so the
    // controller can log and show a useful inspection warning.
    return GgufInfo(valid: false, error: 'library_unavailable: $error');
  }
}

/// Inspects a GGUF header off the UI isolate.
Future<GgufInfo> inspectGguf(String path, {String? libraryPath}) {
  final payload = <String, String>{
    'path': path,
    if (libraryPath != null) 'library': libraryPath,
  };
  return Isolate.run(() {
    return inspectGgufSync(payload['path']!, libraryPath: payload['library']);
  });
}
