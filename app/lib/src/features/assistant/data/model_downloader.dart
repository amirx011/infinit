import 'dart:async';
import 'dart:io';

import 'package:crypto/crypto.dart';
import 'package:flutter/services.dart';

import '../catalog/model_catalog.dart';
import 'llm_engine.dart';

/// Error codes surfaced by the downloader.  They are i18n keys under
/// `assistant.err.*`, so the manager page localizes them directly.
class ModelDownloadException implements Exception {
  const ModelDownloadException(this.code, {this.message});

  final String code;
  final String? message;

  static const httpError = 'assistant.err.download_http';
  static const networkError = 'assistant.err.download_network';
  static const sha256Mismatch = 'assistant.err.sha256_mismatch';
  static const storageError = 'assistant.err.storage';

  @override
  String toString() =>
      'ModelDownloadException($code${message == null ? '' : ': $message'})';
}

/// RAM headroom assessment before a download or a model load.
class RamAssessment {
  const RamAssessment({required this.requiredMb, required this.availableMb});

  final int requiredMb;
  final int availableMb;

  /// Unknown caps report zero available RAM; treat that as "not measured"
  /// rather than warning on every launch of a device we could not inspect.
  bool get insufficient => availableMb > 0 && availableMb < requiredMb;

  int get deficitMb => insufficient ? requiredMb - availableMb : 0;
}

RamAssessment assessRam(ModelSpec spec, DeviceCaps caps) =>
    RamAssessment(requiredMb: spec.minRamMb, availableMb: caps.availRamMb);

/// Installed model files live under `<support_dir>/models/<model_id>.gguf`.
class ModelStorage {
  ModelStorage(this.root);

  final Directory root;

  File modelFile(String id) => File(_join(root.path, '$id.gguf'));

  File partFile(String id) => File(_join(root.path, '$id.gguf.part'));

  Future<bool> isInstalled(String id) => modelFile(id).exists();

  Future<List<String>> installedIds(Iterable<ModelSpec> catalog) async {
    final found = <String>[];
    for (final spec in catalog) {
      if (await isInstalled(spec.id)) found.add(spec.id);
    }
    return found;
  }

  Future<void> delete(String id) async {
    for (final file in [modelFile(id), partFile(id)]) {
      try {
        if (await file.exists()) await file.delete();
      } catch (_) {
        // A missing or locked file is reported by the next existence check.
      }
    }
  }

  Future<void> deletePart(String id) async {
    try {
      final part = partFile(id);
      if (await part.exists()) await part.delete();
    } catch (_) {
      // Best effort cleanup.
    }
  }

  static String _join(String parent, String child) =>
      parent.endsWith(Platform.pathSeparator)
      ? '$parent$child'
      : '$parent${Platform.pathSeparator}$child';

  /// Resolves the app's support directory and appends `models`.
  ///
  /// Android stores under the app's private files directory; desktop mirrors
  /// the settings location (config directory) so models sit next to
  /// `settings.json` and never inside the read-only asset bundle.
  static Future<Directory> defaultDirectory({MethodChannel? channel}) async {
    if (Platform.isAndroid) {
      try {
        final channelUsed =
            channel ?? const MethodChannel('ir.infinit/settings');
        final dir = await channelUsed.invokeMethod<String>('files_dir');
        if (dir != null && dir.isNotEmpty) {
          return Directory(_join(dir, 'models'));
        }
      } catch (_) {
        throw const ModelDownloadException(
          ModelDownloadException.storageError,
          message: 'files_dir is unavailable',
        );
      }
    }
    return Directory(_join(_desktopBase(), 'models'));
  }

  static String _desktopBase() {
    final env = Platform.environment;
    if (Platform.isWindows) {
      final appData = env['APPDATA'];
      final base = (appData != null && appData.isNotEmpty) ? appData : '.';
      return _join(base, 'infinit');
    }
    final xdgConfig = env['XDG_CONFIG_HOME'];
    if (xdgConfig != null && xdgConfig.isNotEmpty) {
      return _join(xdgConfig, 'infinit');
    }
    final home = env['HOME'];
    final base = (home != null && home.isNotEmpty) ? home : '.';
    return _join(_join(base, '.config'), 'infinit');
  }
}

typedef DownloadProgress = void Function(int receivedBytes, int? totalBytes);

/// HTTP Range resumable downloader with a streaming SHA-256 integrity gate.
///
/// Bytes go to `<id>.gguf.part`; the final `.gguf` appears only after the
/// completed file hashes to [ModelSpec.sha256]. A mismatch deletes both the
/// part and any stale final file before raising
/// [ModelDownloadException.sha256Mismatch].
class ModelDownloader {
  ModelDownloader({required this.storage, HttpClient Function()? clientFactory})
    : _clientFactory = clientFactory ?? HttpClient.new;

  final ModelStorage storage;
  final HttpClient Function() _clientFactory;

  Future<File> download(
    ModelSpec spec, {
    DeviceCaps? caps,
    DownloadProgress? onProgress,
    bool Function()? isCancelled,
  }) async {
    if (spec.url.isEmpty || spec.id.isEmpty || spec.sha256.isEmpty) {
      throw const ModelDownloadException(
        ModelDownloadException.httpError,
        message: 'incomplete model spec',
      );
    }
    final part = storage.partFile(spec.id);
    final finalFile = storage.modelFile(spec.id);
    final client = _clientFactory();
    IOSink? sink;
    try {
      await storage.root.create(recursive: true);
      var existing = await part.exists() ? await part.length() : 0;
      if (existing > 0 && spec.sizeBytes > 0 && existing >= spec.sizeBytes) {
        // A part at or past the expected length cannot be resumed usefully.
        await storage.deletePart(spec.id);
        existing = 0;
      }

      final request = await client.getUrl(Uri.parse(spec.url));
      if (existing > 0) {
        request.headers.set(HttpHeaders.rangeHeader, 'bytes=$existing-');
      }
      final response = await request.close();

      var append = existing > 0;
      if (response.statusCode == HttpStatus.partialContent) {
        if (!append) {
          await response.drain<void>();
          throw const ModelDownloadException(
            ModelDownloadException.httpError,
            message: 'unexpected 206 without a range request',
          );
        }
      } else if (response.statusCode == HttpStatus.ok) {
        // Server ignored Range: restart from zero.
        append = false;
      } else if (response.statusCode ==
              HttpStatus.requestedRangeNotSatisfiable &&
          existing > 0) {
        await response.drain<void>();
        // The part may already be the complete file; verify it as-is.
        return await _verifyAndInstall(spec, part, finalFile);
      } else {
        await response.drain<void>();
        throw ModelDownloadException(
          ModelDownloadException.httpError,
          message: 'HTTP ${response.statusCode}',
        );
      }

      final hashSink = _DigestSink();
      final hashInput = sha256.startChunkedConversion(hashSink);
      var received = append ? existing : 0;
      if (append) {
        await for (final chunk in part.openRead()) {
          hashInput.add(chunk);
        }
      } else if (await part.exists()) {
        await part.delete();
      }

      sink = part.openWrite(mode: append ? FileMode.append : FileMode.write);
      final total = spec.sizeBytes > 0 ? spec.sizeBytes : null;
      onProgress?.call(received, total);

      await for (final chunk in response) {
        if (isCancelled?.call() ?? false) {
          throw const ModelDownloadException(
            ModelDownloadException.networkError,
            message: 'cancelled',
          );
        }
        sink.add(chunk);
        hashInput.add(chunk);
        received += chunk.length;
        onProgress?.call(received, total);
      }
      await sink.flush();
      await sink.close();
      sink = null;
      hashInput.close();

      final digest = hashSink.value.toString();
      if (digest.toLowerCase() != spec.sha256.trim().toLowerCase()) {
        await storage.delete(spec.id);
        throw ModelDownloadException(
          ModelDownloadException.sha256Mismatch,
          message: 'expected ${spec.sha256}, got $digest',
        );
      }
      await _install(part, finalFile);
      return finalFile;
    } on ModelDownloadException {
      rethrow;
    } on SocketException catch (e) {
      throw ModelDownloadException(
        ModelDownloadException.networkError,
        message: e.message,
      );
    } on HttpException catch (e) {
      throw ModelDownloadException(
        ModelDownloadException.networkError,
        message: e.message,
      );
    } on FileSystemException catch (e) {
      throw ModelDownloadException(
        ModelDownloadException.storageError,
        message: e.message,
      );
    } finally {
      try {
        await sink?.close();
      } catch (_) {
        // Preserve the original failure.
      }
      client.close(force: true);
    }
  }

  Future<File> _verifyAndInstall(
    ModelSpec spec,
    File part,
    File finalFile,
  ) async {
    if (!await part.exists()) {
      throw const ModelDownloadException(
        ModelDownloadException.storageError,
        message: 'partial file disappeared before verification',
      );
    }
    final sink = _DigestSink();
    final input = sha256.startChunkedConversion(sink);
    await for (final chunk in part.openRead()) {
      input.add(chunk);
    }
    input.close();
    final digest = sink.value.toString();
    if (digest.toLowerCase() != spec.sha256.trim().toLowerCase()) {
      await storage.delete(spec.id);
      throw ModelDownloadException(
        ModelDownloadException.sha256Mismatch,
        message: 'expected ${spec.sha256}, got $digest',
      );
    }
    await _install(part, finalFile);
    return finalFile;
  }

  Future<void> _install(File part, File finalFile) async {
    try {
      if (await finalFile.exists()) await finalFile.delete();
      await part.rename(finalFile.path);
    } on FileSystemException catch (e) {
      throw ModelDownloadException(
        ModelDownloadException.storageError,
        message: e.message,
      );
    }
  }
}

class _DigestSink implements Sink<Digest> {
  Digest? _value;

  Digest get value => _value!;

  @override
  void add(Digest data) => _value = data;

  @override
  void close() {}
}
