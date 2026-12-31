import 'dart:async';
import 'dart:io';

import 'package:file_selector/file_selector.dart';
import 'package:flutter/services.dart';

import 'gguf_inspector.dart';
import 'model_downloader.dart';
import 'model_registry.dart';
import 'resource_profile.dart';

/// A file or Android `content://` URI chosen for local GGUF import.
class PickedModelFile {
  const PickedModelFile({
    required this.path,
    required this.name,
    this.sizeBytes = 0,
    this.isContentUri = false,
  });

  final String path;
  final String name;
  final int sizeBytes;
  final bool isContentUri;
}

typedef ModelFilePicker = Future<PickedModelFile?> Function();
typedef ContentUriCopier = Future<void> Function(
  PickedModelFile file,
  String destPath,
  void Function(int received, int? total) onProgress,
);

/// Imports user-owned `.gguf` files.
///
/// Desktop defaults to link-in-place so a 2–5 GB file already used by LM
/// Studio or Ollama is not duplicated; the caller can choose copy mode.
/// Android always copies through the `ir.infinit/model_import` method channel
/// in 4 MB chunks because C++ cannot open a `content://` stream directly.
class LocalModelImporter {
  LocalModelImporter({
    required this.storage,
    this.registry,
    GgufInspector? inspector,
    ModelFilePicker? filePicker,
    ContentUriCopier? uriCopier,
    MethodChannel? channel,
    EventChannel? progressChannel,
    bool? android,
  }) : _inspector = inspector ?? inspectGguf,
       _filePicker = filePicker,
       _uriCopier = uriCopier,
       _channel = channel,
       _progressChannel = progressChannel,
       _android = android ?? Platform.isAndroid;

  final ModelStorage storage;
  final ModelRegistryStore? registry;
  final GgufInspector _inspector;
  final ModelFilePicker? _filePicker;
  final ContentUriCopier? _uriCopier;
  final MethodChannel? _channel;
  final EventChannel? _progressChannel;
  final bool _android;
  Future<void>? _operationTail;

  static const _channelName = 'ir.infinit/model_import';
  static const _progressChannelName = 'ir.infinit/model_import/progress';

  bool get usesContentUris => _android;

  /// Opens the platform picker and returns null when the user cancels.
  Future<PickedModelFile?> pickFile() async {
    final injected = _filePicker;
    if (injected != null) return injected();
    if (_android) return _pickAndroid();
    return _pickDesktop();
  }

  Future<PickedModelFile?> _pickDesktop() async {
    final file = await openFile(
      acceptedTypeGroups: const [
        XTypeGroup(label: 'GGUF', extensions: ['gguf']),
      ],
    );
    if (file == null) return null;
    var size = 0;
    try {
      size = await File(file.path).length();
    } catch (_) {
      size = 0;
    }
    final name = file.name.isNotEmpty
        ? file.name
        : file.path.split(Platform.pathSeparator).last;
    return PickedModelFile(
      path: file.path,
      name: name,
      sizeBytes: size,
      isContentUri: false,
    );
  }

  Future<PickedModelFile?> _pickAndroid() async {
    final channel = _channel ?? const MethodChannel(_channelName);
    try {
      final result = await channel.invokeMapMethod<String, dynamic>('pickGguf');
      if (result == null) return null;
      final uri = '${result['uri'] ?? ''}'.trim();
      if (uri.isEmpty) return null;
      final name = '${result['name'] ?? ''}'.trim();
      final size = _asInt(result['size']);
      return PickedModelFile(
        path: uri,
        name: name.isNotEmpty ? name : _nameFromUri(uri),
        sizeBytes: size > 0 ? size : 0,
        isContentUri: true,
      );
    } on MissingPluginException catch (e) {
      throw ModelDownloadException(
        ModelDownloadException.storageError,
        message: e.message ?? 'model import channel unavailable',
      );
    } on PlatformException catch (e) {
      throw ModelDownloadException(
        ModelDownloadException.storageError,
        message: e.message ?? e.code,
      );
    }
  }

  static String _nameFromUri(String uri) {
    final parsed = Uri.tryParse(uri);
    if (parsed != null && parsed.pathSegments.isNotEmpty) {
      final last = parsed.pathSegments.last;
      if (last.isNotEmpty) return last;
    }
    return 'imported.gguf';
  }

  /// Picks a file and imports it.  Returns null when the picker is cancelled.
  Future<ModelRegistryEntry?> pickAndImport({
    bool copy = false,
    void Function(int received, int? total)? onProgress,
  }) async {
    final picked = await pickFile();
    if (picked == null) return null;
    return importPicked(picked, copy: copy, onProgress: onProgress);
  }

  /// Validates [picked] and registers it in [registry].
  Future<ModelRegistryEntry> importPicked(
    PickedModelFile picked, {
    bool copy = false,
    void Function(int received, int? total)? onProgress,
  }) {
    // Serialize imports so two picks with the same filename cannot compute
    // the same registry id or write the same .part file concurrently.
    return _serialized(
      () => _importPicked(picked, copy: copy, onProgress: onProgress),
    );
  }

  Future<T> _serialized<T>(Future<T> Function() action) {
    final previous = _operationTail;
    final result = previous == null
        ? action()
        : previous.then((_) => action());
    final tail = result.then<void>((_) {}, onError: (_) {});
    _operationTail = tail;
    tail.whenComplete(() {
      if (identical(_operationTail, tail)) _operationTail = null;
    }).ignore();
    return result;
  }

  Future<ModelRegistryEntry> _importPicked(
    PickedModelFile picked, {
    bool copy = false,
    void Function(int received, int? total)? onProgress,
  }) async {
    final registry = this.registry;
    await storage.root.create(recursive: true);
    final filename = _safeCurrentName(picked);
    if (!filename.toLowerCase().endsWith('.gguf')) {
      throw const ModelDownloadException(
        ModelDownloadException.invalidGguf,
        message: 'a .gguf file is required',
      );
    }
    final shouldCopy = _android || copy;
    if (_android) {
      return _importAndroid(picked, filename, onProgress);
    }
    if (shouldCopy) {
      return _importDesktopCopy(picked, filename, onProgress);
    }
    final source = File(picked.path);
    if (!await source.exists()) {
      throw const ModelDownloadException(
        ModelDownloadException.invalidGguf,
        message: 'picked file does not exist',
      );
    }
    final absolute = source.absolute.path;
    final id = _idFor(filename, linkPath: absolute, registry: registry);
    final info = await _inspector(absolute);
    if (!info.valid) {
      throw ModelDownloadException(
        ModelDownloadException.invalidGguf,
        message: info.error ?? 'invalid GGUF header',
      );
    }
    final sizeBytes = info.fileSizeBytes > 0
        ? info.fileSizeBytes
        : picked.sizeBytes;
    final entry = ModelRegistryEntry(
      id: id,
      name: filename,
      localPath: absolute,
      source: ModelSource.local,
      filename: filename,
      quantization: info.quantization,
      sizeBytes: sizeBytes,
      minRamMb: ResourceProfile.estimateMinRamMbForFileSize(sizeBytes),
      overrides: _defaultOverrides(info),
    );
    await registry?.register(entry);
    return entry;
  }

  /// Re-links a registry entry whose file went missing.  Returns null when
  /// the picker is cancelled.
  Future<ModelRegistryEntry?> relocateEntry(
    ModelRegistryEntry entry, {
    void Function(int received, int? total)? onProgress,
  }) {
    return _serialized(
      () => _relocateEntry(entry, onProgress: onProgress),
    );
  }

  Future<ModelRegistryEntry?> _relocateEntry(
    ModelRegistryEntry entry, {
    void Function(int received, int? total)? onProgress,
  }) async {
    final picked = await pickFile();
    if (picked == null) return null;
    if (_android || picked.isContentUri) {
      final finalFile = storage.modelFile(entry.id);
      final part = storage.partFile(entry.id);
      try {
        await storage.root.create(recursive: true);
        await _copyContentUri(
          picked,
          part.path,
          (received, total) => onProgress?.call(received, total),
        );
        final info = await _inspector(part.path);
        if (!info.valid) {
          throw ModelDownloadException(
            ModelDownloadException.invalidGguf,
            message: info.error ?? 'invalid GGUF header',
          );
        }
        await _installValidatedPart(part, finalFile);
        final sizeBytes = info.fileSizeBytes > 0
            ? info.fileSizeBytes
            : (picked.sizeBytes > 0 ? picked.sizeBytes : entry.sizeBytes);
        final minRamMb = ResourceProfile.estimateMinRamMbForFileSize(
          sizeBytes,
        );
        await registry?.updatePath(
          entry.id,
          finalFile.path,
          sizeBytes: sizeBytes,
          minRamMb: minRamMb,
        );
        return registry?.entry(entry.id) ??
            entry.copyWith(
              localPath: finalFile.path,
              sizeBytes: sizeBytes,
              minRamMb: minRamMb,
            );
      } on ModelDownloadException {
        await storage.deletePart(entry.id);
        rethrow;
      } catch (error) {
        await storage.deletePart(entry.id);
        throw ModelDownloadException(
          ModelDownloadException.storageError,
          message: '$error',
        );
      }
    }
    final source = File(picked.path);
    if (!await source.exists()) {
      throw const ModelDownloadException(
        ModelDownloadException.invalidGguf,
        message: 'picked file does not exist',
      );
    }
    final path = source.absolute.path;
    final info = await _inspector(path);
    if (!info.valid) {
      throw ModelDownloadException(
        ModelDownloadException.invalidGguf,
        message: info.error ?? 'invalid GGUF header',
      );
    }
    final sizeBytes = info.fileSizeBytes > 0
        ? info.fileSizeBytes
        : (picked.sizeBytes > 0 ? picked.sizeBytes : entry.sizeBytes);
    final minRamMb = ResourceProfile.estimateMinRamMbForFileSize(sizeBytes);
    await registry?.updatePath(
      entry.id,
      path,
      sizeBytes: sizeBytes,
      minRamMb: minRamMb,
    );
    return registry?.entry(entry.id) ??
        entry.copyWith(
          localPath: path,
          sizeBytes: sizeBytes,
          minRamMb: minRamMb,
        );
  }

  Future<ModelRegistryEntry> _importDesktopCopy(
    PickedModelFile picked,
    String filename,
    void Function(int received, int? total)? onProgress,
  ) async {
    final source = File(picked.path);
    if (!await source.exists()) {
      throw const ModelDownloadException(
        ModelDownloadException.invalidGguf,
        message: 'picked file does not exist',
      );
    }
    final id = _idFor(filename, registry: registry);
    final part = storage.partFile(id);
    final finalFile = storage.modelFile(id);
    try {
      await storage.root.create(recursive: true);
      final total = await source.length();
      final sink = part.openWrite();
      var received = 0;
      try {
        onProgress?.call(0, total);
        await for (final chunk in source.openRead()) {
          sink.add(chunk);
          received += chunk.length;
          onProgress?.call(received, total);
        }
        await sink.flush();
      } finally {
        await sink.close();
      }
      final info = await _inspector(part.path);
      if (!info.valid) {
        await storage.deletePart(id);
        throw ModelDownloadException(
          ModelDownloadException.invalidGguf,
          message: info.error ?? 'invalid GGUF header',
        );
      }
      await _installValidatedPart(part, finalFile);
      final sizeBytes = info.fileSizeBytes > 0 ? info.fileSizeBytes : received;
      final entry = ModelRegistryEntry(
        id: id,
        name: filename,
        localPath: finalFile.path,
        source: ModelSource.local,
        filename: filename,
        quantization: info.quantization,
        sizeBytes: sizeBytes,
        minRamMb: ResourceProfile.estimateMinRamMbForFileSize(sizeBytes),
        overrides: _defaultOverrides(info),
      );
      await registry?.register(entry);
      return entry;
    } on ModelDownloadException {
      await storage.deletePart(id);
      rethrow;
    } on FileSystemException catch (e) {
      await storage.deletePart(id);
      throw ModelDownloadException(
        ModelDownloadException.storageError,
        message: e.message,
      );
    }
  }

  Future<ModelRegistryEntry> _importAndroid(
    PickedModelFile picked,
    String filename,
    void Function(int received, int? total)? onProgress,
  ) async {
    final id = _idFor(filename, registry: registry);
    final finalFile = storage.modelFile(id);
    final part = storage.partFile(id);
    try {
      await storage.root.create(recursive: true);
      await _copyContentUri(
        picked,
        part.path,
        (received, total) => onProgress?.call(received, total),
      );
      final info = await _inspector(part.path);
      if (!info.valid) {
        throw ModelDownloadException(
          ModelDownloadException.invalidGguf,
          message: info.error ?? 'invalid GGUF header',
        );
      }
      await _installValidatedPart(part, finalFile);
      final sizeBytes = info.fileSizeBytes > 0
          ? info.fileSizeBytes
          : picked.sizeBytes;
      final entry = ModelRegistryEntry(
        id: id,
        name: filename,
        localPath: finalFile.path,
        source: ModelSource.local,
        filename: filename,
        quantization: info.quantization,
        sizeBytes: sizeBytes,
        minRamMb: ResourceProfile.estimateMinRamMbForFileSize(sizeBytes),
        overrides: _defaultOverrides(info),
      );
      await registry?.register(entry);
      return entry;
    } on ModelDownloadException {
      await storage.deletePart(id);
      rethrow;
    } catch (error) {
      await storage.deletePart(id);
      throw ModelDownloadException(
        ModelDownloadException.storageError,
        message: '$error',
      );
    }
  }

  /// Installs [part] over [finalFile] only after validation.  Any healthy
  /// previous file is restored when the rename fails.
  Future<void> _installValidatedPart(File part, File finalFile) async {
    final backup = File('${finalFile.path}.bak');
    var movedExisting = false;
    var installed = false;
    try {
      if (await backup.exists()) await backup.delete();
      if (await finalFile.exists()) {
        await finalFile.rename(backup.path);
        movedExisting = true;
      }
      await part.rename(finalFile.path);
      installed = true;
    } catch (_) {
      if (movedExisting) {
        try {
          if (await backup.exists()) {
            if (await finalFile.exists()) await finalFile.delete();
            await backup.rename(finalFile.path);
            movedExisting = false;
          }
        } catch (_) {
          // Keep the backup file instead of deleting the last healthy copy.
        }
      }
      rethrow;
    } finally {
      if ((installed || !movedExisting) && await backup.exists()) {
        try {
          await backup.delete();
        } catch (_) {
          // Best effort cleanup of the superseded backup.
        }
      }
    }
  }

  Future<void> _copyContentUri(
    PickedModelFile picked,
    String destPath,
    void Function(int received, int? total) onProgress,
  ) async {
    final copier = _uriCopier;
    if (copier != null) {
      try {
        await copier(picked, destPath, onProgress);
        return;
      } catch (e) {
        throw ModelDownloadException(
          ModelDownloadException.storageError,
          message: '$e',
        );
      }
    }
    final channel = _channel ?? const MethodChannel(_channelName);
    final progressChannel =
        _progressChannel ?? const EventChannel(_progressChannelName);
    StreamSubscription<dynamic>? subscription;
    try {
      subscription = progressChannel.receiveBroadcastStream().listen(
        (event) {
          if (event is! Map) return;
          if ('${event['destPath'] ?? ''}' != destPath) return;
          final received = _asInt(event['receivedBytes']);
          final rawTotal = event['totalBytes'];
          final total = rawTotal == null ? null : _asInt(rawTotal);
          if (total != null && total > 0) {
            onProgress(received, total);
          } else {
            onProgress(
              received,
              picked.sizeBytes > 0 ? picked.sizeBytes : null,
            );
          }
        },
        onError: (_) {},
        cancelOnError: false,
      );
    } catch (_) {
      subscription = null;
    }
    try {
      await channel.invokeMethod<String>('copyUriToModelsDir', {
        'uri': picked.path,
        'destPath': destPath,
      });
    } on MissingPluginException catch (e) {
      throw ModelDownloadException(
        ModelDownloadException.storageError,
        message: e.message ?? 'model import channel unavailable',
      );
    } on PlatformException catch (e) {
      throw ModelDownloadException(
        ModelDownloadException.storageError,
        message: e.message ?? e.code,
      );
    } finally {
      await subscription?.cancel();
    }
  }

  static String _safeCurrentName(PickedModelFile picked) {
    var name = picked.name.trim();
    if (name.isEmpty) {
      name = picked.path.split(RegExp(r'[/\\]')).last;
    }
    name = name.replaceAll(RegExp(r'[\x00-\x1f]'), '');
    return name.isEmpty ? 'imported.gguf' : name;
  }

  static String _idFor(
    String filename, {
    String? linkPath,
    ModelRegistryStore? registry,
  }) {
    if (linkPath != null && registry != null) {
      final normalized = File(linkPath).absolute.path;
      for (final entry in registry.entries) {
        if (entry.source == ModelSource.local &&
            File(entry.localPath).absolute.path == normalized) {
          return entry.id;
        }
      }
    }
    final stem = filename
        .replaceAll(RegExp(r'\.gguf$', caseSensitive: false), '')
        .toLowerCase()
        .replaceAll(RegExp(r'[^a-z0-9._-]+'), '-')
        .replaceAll(RegExp(r'^-+|-+$'), '');
    final base = 'local-${stem.isEmpty ? 'model' : stem}';
    final taken = <String>{
      for (final entry in registry?.entries ?? const <ModelRegistryEntry>[])
        entry.id,
    };
    if (!taken.contains(base)) return base;
    for (var i = 2; i < 10000; i++) {
      final candidate = '$base-$i';
      if (!taken.contains(candidate)) return candidate;
    }
    return '$base-${DateTime.now().microsecondsSinceEpoch}';
  }

  static ModelOverrides _defaultOverrides(GgufInfo info) => ModelOverrides(
    chatTemplateMode: 'auto_from_gguf',
    enableToolCalling: true,
    enableThinking: false,
    nCtx: 4096,
  );
}

int _asInt(Object? value) {
  if (value is int) return value;
  if (value is num) return value.toInt();
  return int.tryParse('${value ?? ''}') ?? 0;
}
