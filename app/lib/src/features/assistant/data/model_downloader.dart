import 'dart:async';
import 'dart:convert';
import 'dart:io';

import 'package:crypto/crypto.dart';
import 'package:flutter/services.dart';

import '../catalog/model_catalog.dart';
import 'gguf_inspector.dart';
import 'llm_engine.dart';
import 'model_registry.dart';
import 'package:infinit/src/shared/i18n/i18n_keys.g.dart';

/// Error codes surfaced by the downloader.  They are i18n keys under
/// `assistant.err.*`, so the manager page localizes them directly.
class ModelDownloadException implements Exception {
  const ModelDownloadException(this.code, {this.message});

  final String code;
  final String? message;

  static const httpError = I18nKeys.assistant_err_download_http;
  static const networkError = I18nKeys.assistant_err_download_network;
  static const checksumMismatch = I18nKeys.assistant_err_checksum_mismatch;
  static const sha256Mismatch = checksumMismatch;
  static const invalidGguf = I18nKeys.assistant_err_invalid_gguf;
  static const insufficientDisk = I18nKeys.assistant_err_insufficient_disk;
  static const storageError = I18nKeys.assistant_err_storage;
  static const cancelled = I18nKeys.assistant_err_download_cancelled;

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

class DownloadStats {
  const DownloadStats({
    required this.receivedBytes,
    required this.totalBytes,
    required this.speedBps,
    required this.etaSeconds,
  });

  final int receivedBytes;
  final int? totalBytes;
  final double speedBps;
  final int? etaSeconds;
}

/// Installed model files live under `<support_dir>/models/<model_id>.gguf`.
class ModelStorage {
  ModelStorage(this.root);

  final Directory root;

  File modelFile(String id) => File(_join(root.path, '$id.gguf'));

  File partFile(String id) => File(_join(root.path, '$id.gguf.part'));

  File registryFile() => File(_join(root.path, 'registry.json'));

  Future<bool> isInstalled(String id) async => modelFile(id).existsSync();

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
typedef DiskSpaceProbe = Future<int?> Function(Directory directory);

/// HTTP Range resumable downloader with a streaming SHA-256 integrity gate,
/// GGUF header validation and atomic commit.
///
/// Bytes go to `<id>.gguf.part`; the final `.gguf` appears only after the
/// completed file (when a checksum is pinned) hashes to [ModelSpec.sha256] and
/// passes [GgufInspector].
class ModelDownloader {
  ModelDownloader({
    required this.storage,
    HttpClient Function()? clientFactory,
    this.hfHost,
    this.hfToken,
    this.registry,
    GgufInspector? inspector,
    DiskSpaceProbe? diskSpaceProbe,
    this.onStats,
  }) : _clientFactory = clientFactory ?? HttpClient.new,
       _inspector = inspector ?? inspectGguf,
       _diskSpaceProbe = diskSpaceProbe ?? defaultDiskSpaceProbe;

  final ModelStorage storage;
  final HttpClient Function() _clientFactory;
  final GgufInspector _inspector;
  final DiskSpaceProbe _diskSpaceProbe;

  String? hfHost;
  String? hfToken;
  ModelRegistryStore? registry;
  void Function(DownloadStats stats)? onStats;

  final Map<String, _DownloadControl> _active = {};

  /// Whether a download for [id] is currently in flight.
  bool isDownloading(String id) => _active.containsKey(id);

  /// Asks the in-flight download for [id] to stop.  The partial file is kept
  /// so the next attempt resumes from the bytes already written.  Returns
  /// whether a download was actually active.
  bool cancelDownload(String id) {
    final control = _active[id];
    if (control == null) return false;
    control.cancelled = true;
    control.client.close(force: true);
    return true;
  }

  Future<File> download(
    ModelSpec spec, {
    DeviceCaps? caps,
    DownloadProgress? onProgress,
    bool Function()? isCancelled,
  }) async {
    final url = resolveUrl(spec);
    if (url.isEmpty || spec.id.isEmpty) {
      throw const ModelDownloadException(
        ModelDownloadException.httpError,
        message: 'incomplete model spec',
      );
    }
    if (_active.containsKey(spec.id)) {
      throw const ModelDownloadException(
        ModelDownloadException.httpError,
        message: 'download already active for this model',
      );
    }
    final client = _clientFactory();
    final control = _DownloadControl(spec.id, client);
    _active[spec.id] = control;
    bool cancelled() => control.cancelled || (isCancelled?.call() ?? false);
    IOSink? sink;
    try {
      await storage.root.create(recursive: true);
      await _checkDiskSpace(spec);
      final part = storage.partFile(spec.id);
      final finalFile = storage.modelFile(spec.id);
      var existing = await part.exists() ? await part.length() : 0;
      if (existing > 0 && spec.sizeBytes > 0 && existing >= spec.sizeBytes) {
        // A part at or past the expected length cannot be resumed usefully.
        await storage.deletePart(spec.id);
        existing = 0;
      }

      final target = Uri.parse(url);
      final request = await client.getUrl(target);
      if (existing > 0) {
        request.headers.set(HttpHeaders.rangeHeader, 'bytes=$existing-');
      }
      final token = hfToken?.trim() ?? '';
      if (token.isNotEmpty && _allowsHfAuthorization(target, hfHost)) {
        request.headers.set(HttpHeaders.authorizationHeader, 'Bearer $token');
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
        final range = _parseContentRange(
          response.headers.value(HttpHeaders.contentRangeHeader),
        );
        if (range == null || range.start != existing) {
          await response.drain<void>();
          throw ModelDownloadException(
            ModelDownloadException.httpError,
            message:
                'invalid Content-Range ${response.headers.value(HttpHeaders.contentRangeHeader)} for offset $existing',
          );
        }
        if (spec.sizeBytes > 0 &&
            range.total != null &&
            range.total != spec.sizeBytes) {
          await response.drain<void>();
          throw ModelDownloadException(
            ModelDownloadException.httpError,
            message:
                'Content-Range total ${range.total} does not match expected ${spec.sizeBytes}',
          );
        }
      } else if (response.statusCode == HttpStatus.ok) {
        // Server ignored Range: restart from zero.
        append = false;
      } else if (response.statusCode ==
              HttpStatus.requestedRangeNotSatisfiable &&
          existing > 0) {
        await response.drain<void>();
        if (cancelled()) {
          throw const ModelDownloadException(
            ModelDownloadException.cancelled,
            message: 'cancelled',
          );
        }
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
      final stopwatch = Stopwatch()..start();
      onProgress?.call(received, total);
      onStats?.call(
        DownloadStats(
          receivedBytes: received,
          totalBytes: total,
          speedBps: 0,
          etaSeconds: null,
        ),
      );

      await for (final chunk in response) {
        if (cancelled()) {
          throw const ModelDownloadException(
            ModelDownloadException.cancelled,
            message: 'cancelled',
          );
        }
        sink.add(chunk);
        hashInput.add(chunk);
        received += chunk.length;
        onProgress?.call(received, total);
        final elapsed = stopwatch.elapsedMilliseconds;
        final speed = elapsed > 0 ? received * 1000 / elapsed : 0.0;
        final eta = (total != null && total > received && speed > 0)
            ? ((total - received) / speed).ceil()
            : null;
        onStats?.call(
          DownloadStats(
            receivedBytes: received,
            totalBytes: total,
            speedBps: speed.toDouble(),
            etaSeconds: eta,
          ),
        );
      }
      await sink.flush();
      await sink.close();
      sink = null;
      hashInput.close();
      // The response stream can end cleanly when the client is closed for
      // cancellation; never finalize a cancelled download.
      if (cancelled()) {
        throw const ModelDownloadException(
          ModelDownloadException.cancelled,
          message: 'cancelled',
        );
      }
      if (spec.sizeBytes > 0 && received != spec.sizeBytes) {
        await storage.deletePart(spec.id);
        throw ModelDownloadException(
          ModelDownloadException.httpError,
          message:
              'partial file size mismatch: expected ${spec.sizeBytes}, got $received',
        );
      }

      final digest = hashSink.value.toString();
      final expected = spec.sha256.trim().toLowerCase();
      if (expected.isNotEmpty && digest.toLowerCase() != expected) {
        await storage.deletePart(spec.id);
        throw ModelDownloadException(
          ModelDownloadException.checksumMismatch,
          message: 'expected ${spec.sha256}, got $digest',
        );
      }
      await _inspectAndInstall(spec, part, finalFile);
      return finalFile;
    } on ModelDownloadException catch (e) {
      if (control.cancelled && e.code != ModelDownloadException.cancelled) {
        throw const ModelDownloadException(
          ModelDownloadException.cancelled,
          message: 'cancelled',
        );
      }
      rethrow;
    } on SocketException catch (e) {
      if (control.cancelled) {
        throw const ModelDownloadException(
          ModelDownloadException.cancelled,
          message: 'cancelled',
        );
      }
      throw ModelDownloadException(
        ModelDownloadException.networkError,
        message: e.message,
      );
    } on HttpException catch (e) {
      if (control.cancelled) {
        throw const ModelDownloadException(
          ModelDownloadException.cancelled,
          message: 'cancelled',
        );
      }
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
      if (identical(_active[spec.id], control)) {
        _active.remove(spec.id);
      }
    }
  }

  Future<void> _checkDiskSpace(ModelSpec spec) async {
    if (spec.sizeBytes <= 0) return;
    int? free;
    try {
      free = await _diskSpaceProbe(storage.root);
    } catch (_) {
      free = null;
    }
    if (free == null) return;
    final required = (spec.sizeBytes * 1.15).ceil();
    if (free < required) {
      throw ModelDownloadException(
        ModelDownloadException.insufficientDisk,
        message: 'need $required bytes, have $free',
      );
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
    if (spec.sizeBytes > 0 && await part.length() != spec.sizeBytes) {
      final length = await part.length();
      await storage.deletePart(spec.id);
      throw ModelDownloadException(
        ModelDownloadException.httpError,
        message:
            'partial file size mismatch: expected ${spec.sizeBytes}, got $length',
      );
    }
    final expected = spec.sha256.trim().toLowerCase();
    if (expected.isNotEmpty) {
      final sink = _DigestSink();
      final input = sha256.startChunkedConversion(sink);
      await for (final chunk in part.openRead()) {
        input.add(chunk);
      }
      input.close();
      final digest = sink.value.toString();
      if (digest.toLowerCase() != expected) {
        await storage.deletePart(spec.id);
        throw ModelDownloadException(
          ModelDownloadException.checksumMismatch,
          message: 'expected ${spec.sha256}, got $digest',
        );
      }
    }
    await _inspectAndInstall(spec, part, finalFile);
    return finalFile;
  }

  Future<void> _inspectAndInstall(
    ModelSpec spec,
    File part,
    File finalFile,
  ) async {
    final info = await _inspector(part.path);
    if (!info.valid) {
      await storage.deletePart(spec.id);
      throw ModelDownloadException(
        ModelDownloadException.invalidGguf,
        message: info.error ?? 'invalid GGUF header',
      );
    }
    await _install(part, finalFile);
    await _register(spec, finalFile);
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

  Future<void> _register(ModelSpec spec, File finalFile) async {
    final registry = this.registry;
    if (registry == null) return;
    await registry.register(
      ModelRegistryEntry(
        id: spec.id,
        name: spec.name,
        localPath: finalFile.path,
        source: spec.source == 'huggingface'
            ? ModelSource.huggingFace
            : ModelSource.catalog,
        specId: spec.id,
        repo: spec.repo,
        filename: spec.filename.isEmpty ? spec.fileName : spec.filename,
        quantization: spec.quantization,
        license: spec.license,
        sha256: spec.sha256,
        sizeBytes: spec.sizeBytes,
        minRamMb: spec.minRamMb,
        overrides: ModelOverrides(
          enableToolCalling: spec.supportsToolCalling,
          enableThinking: spec.thinkingMode != kThinkingModeNone,
          nCtx: spec.contextLength > 0 ? spec.contextLength : 4096,
        ),
      ),
    );
  }

  /// Resolves [spec] against the configured mirror host.
  String resolveUrl(ModelSpec spec) {
    final host = normalizeHfHost(hfHost);
    var raw = spec.url.trim();
    if (raw.isEmpty &&
        spec.repo.trim().isNotEmpty &&
        spec.filename.trim().isNotEmpty) {
      raw = buildHfDownloadUrl(
        repo: spec.repo,
        filename: spec.filename,
        revision: spec.revision.isEmpty ? 'main' : spec.revision,
        host: hfHost ?? 'huggingface.co',
      );
    }
    if (raw.isEmpty) return '';
    final target = _parseHfHost(hfHost);
    if (target == null || host == null || host.isEmpty) return raw;
    final uri = Uri.tryParse(raw);
    if (uri == null || !uri.hasScheme) return raw;
    if (!isHuggingFaceHost(uri.host)) return raw;
    final sameHost = uri.host.toLowerCase() == target.host.toLowerCase();
    final samePort = !target.hasPort || uri.port == target.port;
    if (sameHost && samePort) return raw;
    return uri
        .replace(
          scheme: target.scheme,
          host: target.host,
          port: target.hasPort ? target.port : null,
        )
        .toString();
  }
}

class _DownloadControl {
  _DownloadControl(this.id, this.client);

  final String id;
  final HttpClient client;
  bool cancelled = false;
}

/// Requests files from the Hugging Face tree API and builds download specs.
class HfModelDownloader extends ModelDownloader {
  HfModelDownloader({
    required super.storage,
    super.clientFactory,
    super.hfHost,
    super.hfToken,
    super.registry,
    super.inspector,
    super.diskSpaceProbe,
    super.onStats,
    this.treeBaseUrl,
  });

  /// Test hook for a loopback tree API; production leaves this null and uses
  /// `https://<hfHost>/api/models/...`.
  final Uri? treeBaseUrl;

  Future<List<HfRepoFile>> fetchRepoFiles(
    String input, {
    String? hfHost,
    String? hfToken,
  }) async {
    final text = input.trim();
    if (text.isEmpty) {
      throw const ModelDownloadException(
        ModelDownloadException.httpError,
        message: 'empty repository or URL',
      );
    }
    final configuredHost = hfHost ?? this.hfHost;
    final uri = Uri.tryParse(text);
    if (uri != null && uri.hasScheme && uri.scheme.startsWith('http')) {
      final last = uri.pathSegments.isEmpty ? '' : uri.pathSegments.last;
      if (last.toLowerCase().endsWith('.gguf')) {
        return [
          HfRepoFile(path: last, downloadUrl: text, revision: 'main', repo: ''),
        ];
      }
      if (!isHuggingFaceHost(uri.host)) {
        throw const ModelDownloadException(
          ModelDownloadException.httpError,
          message: 'URL is neither a GGUF file nor a Hugging Face repo',
        );
      }
      if (uri.pathSegments.length < 2) {
        throw const ModelDownloadException(
          ModelDownloadException.httpError,
          message: 'repository id needs owner/repo',
        );
      }
      final repo = '${uri.pathSegments[0]}/${uri.pathSegments[1]}';
      final uriHost = uri.hasPort
          ? '${uri.scheme}://${uri.host}:${uri.port}'
          : uri.scheme == 'http' || uri.scheme == 'https'
          ? '${uri.scheme}://${uri.host}'
          : uri.host;
      return _fetchTree(
        repo,
        hfHost: configuredHost ?? uriHost,
        hfToken: hfToken,
      );
    }
    final segments = text
        .split('/')
        .where((part) => part.trim().isNotEmpty)
        .toList();
    if (segments.length < 2) {
      throw const ModelDownloadException(
        ModelDownloadException.httpError,
        message: 'repository id needs owner/repo',
      );
    }
    final repo = '${segments[0].trim()}/${segments[1].trim()}';
    return _fetchTree(
      repo,
      hfHost: configuredHost ?? 'huggingface.co',
      hfToken: hfToken,
    );
  }

  Future<List<HfRepoFile>> _fetchTree(
    String repo, {
    required String hfHost,
    String? hfToken,
  }) async {
    final client = _clientForFetch();
    final base = treeBaseUrl;
    final hostUri = _parseHfHost(hfHost) ?? Uri.parse('https://huggingface.co');
    final api = base == null
        ? Uri(
            scheme: hostUri.scheme,
            host: hostUri.host,
            port: hostUri.hasPort ? hostUri.port : null,
            pathSegments: ['api', 'models', ...repo.split('/'), 'tree', 'main'],
          )
        : base.replace(
            pathSegments: [
              ...base.pathSegments.where((segment) => segment.isNotEmpty),
              'api',
              'models',
              ...repo.split('/'),
              'tree',
              'main',
            ],
          );
    try {
      final request = await client.getUrl(api);
      request.headers.set(HttpHeaders.acceptHeader, 'application/json');
      final token = (hfToken ?? this.hfToken)?.trim() ?? '';
      if (token.isNotEmpty) {
        request.headers.set(HttpHeaders.authorizationHeader, 'Bearer $token');
      }
      final response = await request.close();
      if (response.statusCode != HttpStatus.ok) {
        await response.drain<void>();
        throw ModelDownloadException(
          ModelDownloadException.httpError,
          message: 'HTTP ${response.statusCode}',
        );
      }
      final body = await response.transform(utf8.decoder).join();
      final decoded = jsonDecode(body);
      final rawList = decoded is List
          ? decoded
          : (decoded is Map && decoded['siblings'] is List
                ? decoded['siblings'] as List
                : const []);
      final files = <HfRepoFile>[];
      for (final raw in rawList) {
        if (raw is! Map) continue;
        final entry = Map<String, dynamic>.from(raw);
        final path = '${entry['path'] ?? entry['rfilename'] ?? ''}';
        if (!path.toLowerCase().endsWith('.gguf')) continue;
        final baseName = path.split('/').last.toLowerCase();
        if (baseName.startsWith('mmproj')) continue;
        final lfs = entry['lfs'] is Map
            ? Map<String, dynamic>.from(entry['lfs'] as Map)
            : const <String, dynamic>{};
        final size = _asInt(lfs['size']) > 0
            ? _asInt(lfs['size'])
            : _asInt(entry['size']);
        var oid = '${lfs['oid'] ?? ''}'.toLowerCase();
        if (oid.startsWith('sha256:')) oid = oid.substring('sha256:'.length);
        final sha = RegExp(r'^[0-9a-f]{64}$').hasMatch(oid) ? oid : '';
        files.add(
          HfRepoFile(
            path: path,
            sizeBytes: size,
            sha256: sha,
            downloadUrl: buildHfDownloadUrl(
              repo: repo,
              filename: path,
              revision: 'main',
              host: hfHost,
            ),
            revision: 'main',
            repo: repo,
          ),
        );
      }
      files.sort((a, b) => a.path.compareTo(b.path));
      return files;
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
    } on FormatException catch (e) {
      throw ModelDownloadException(
        ModelDownloadException.httpError,
        message: e.message,
      );
    } finally {
      client.close(force: true);
    }
  }

  HttpClient _clientForFetch() => _clientFactory();
}

class HfRepoFile {
  const HfRepoFile({
    required this.path,
    required this.downloadUrl,
    required this.revision,
    required this.repo,
    this.sizeBytes = 0,
    this.sha256 = '',
  });

  final String path;
  final String downloadUrl;
  final String revision;
  final String repo;
  final int sizeBytes;
  final String sha256;

  String get name => path.split('/').last;

  String get id {
    final safe = name
        .replaceAll(RegExp(r'\.gguf$', caseSensitive: false), '')
        .toLowerCase()
        .replaceAll(RegExp(r'[^a-z0-9._-]+'), '-')
        .replaceAll(RegExp(r'^-+|-+$'), '');
    final repoPrefix = repo.isEmpty
        ? 'hf'
        : 'hf-${repo.split('/').last.toLowerCase().replaceAll(RegExp(r'[^a-z0-9._-]+'), '-')}';
    return '$repoPrefix-${safe.isEmpty ? 'model' : safe}';
  }

  ModelSpec toModelSpec({String? host}) => ModelSpec(
    id: id,
    name: name,
    url: host == null || host.isEmpty
        ? downloadUrl
        : _swapHost(downloadUrl, host),
    sha256: sha256,
    sizeBytes: sizeBytes > 0 ? sizeBytes : 0,
    minRamMb: 3072,
    contextLength: 4096,
    quantization: _guessQuant(name),
    repo: repo,
    filename: name,
    revision: revision,
    source: 'huggingface',
  );

  static String _swapHost(String url, String host) {
    final uri = Uri.tryParse(url);
    final target = _parseHfHost(host);
    if (uri == null || !uri.hasScheme || target == null) return url;
    if (!isHuggingFaceHost(uri.host)) return url;
    return uri
        .replace(
          scheme: target.scheme,
          host: target.host,
          port: target.hasPort ? target.port : null,
        )
        .toString();
  }

  static String _guessQuant(String filename) {
    final upper = filename.toUpperCase();
    for (final quant in const [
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
      'UD-Q4_K_XL',
      'Q4_K_XL',
    ]) {
      if (upper.contains(quant)) return quant;
    }
    return '';
  }
}

bool isHuggingFaceHost(String host) {
  final value = host.toLowerCase();
  return value == 'huggingface.co' ||
      value == 'www.huggingface.co' ||
      value == 'hf.co' ||
      value == 'www.hf.co' ||
      value == 'hf-mirror.com';
}

/// Credentials may only travel over HTTPS to Hugging Face or to the mirror the
/// user explicitly configured. Direct GGUF URLs on arbitrary hosts never see
/// the Hugging Face token.
bool _allowsHfAuthorization(Uri uri, String? configuredHost) {
  if (uri.scheme != 'https') return false;
  if (isHuggingFaceHost(uri.host)) return true;
  final target = _parseHfHost(configuredHost);
  if (target == null || target.scheme != 'https') return false;
  return uri.host.toLowerCase() == target.host.toLowerCase() &&
      (!target.hasPort || uri.port == target.port);
}

String? normalizeHfHost(String? raw) {
  final text = raw?.trim() ?? '';
  if (text.isEmpty) return null;
  if (text.contains('://')) {
    final uri = Uri.tryParse(text);
    if (uri != null && uri.host.isNotEmpty) {
      final host = uri.host.toLowerCase();
      return uri.hasPort ? '$host:${uri.port}' : host;
    }
    return null;
  }
  final withoutPath = text.split('/').first.trim();
  if (withoutPath.isEmpty) return null;
  return withoutPath.toLowerCase();
}

Uri? _parseHfHost(String? raw) {
  final normalized = normalizeHfHost(raw);
  if (normalized == null) return null;
  var scheme = 'https';
  final text = raw?.trim() ?? '';
  if (text.contains('://')) {
    final parsed = Uri.tryParse(text);
    if (parsed != null &&
        (parsed.scheme == 'http' || parsed.scheme == 'https')) {
      scheme = parsed.scheme;
    }
  }
  final uri = Uri.tryParse('$scheme://$normalized');
  if (uri == null || uri.host.isEmpty) return null;
  return uri;
}

String buildHfDownloadUrl({
  required String repo,
  required String filename,
  required String revision,
  required String host,
}) {
  final pathParts = <String>[
    ...repo.split('/').where((part) => part.isNotEmpty),
    'resolve',
    revision.isEmpty ? 'main' : revision,
    ...filename.split('/').where((part) => part.isNotEmpty),
  ];
  final target = _parseHfHost(host);
  if (target == null) {
    return Uri(
      scheme: 'https',
      host: host,
      pathSegments: pathParts,
    ).toString();
  }
  return Uri(
    scheme: target.scheme,
    host: target.host,
    port: target.hasPort ? target.port : null,
    pathSegments: pathParts,
  ).toString();
}

class _ContentRange {
  const _ContentRange(this.start, this.end, this.total);

  final int start;
  final int end;
  final int? total;
}

final _contentRangePattern = RegExp(
  r'^bytes\s+(\d+)-(\d+)/(\d+|\*)$',
  caseSensitive: false,
);

_ContentRange? _parseContentRange(String? header) {
  if (header == null) return null;
  final match = _contentRangePattern.firstMatch(header.trim());
  if (match == null) return null;
  final start = int.tryParse(match.group(1)!);
  final end = int.tryParse(match.group(2)!);
  final rawTotal = match.group(3)!;
  final total = rawTotal == '*' ? null : int.tryParse(rawTotal);
  if (start == null || end == null || end < start) return null;
  return _ContentRange(start, end, total);
}

typedef ProcessRunner = Future<ProcessResult> Function(
  String executable,
  List<String> arguments,
);

/// Android's private files directory lives inside the app's storage bucket;
/// `StatFs` gives the real free bytes on that filesystem.
Future<int?> probeAndroidDiskSpace(
  Directory directory, {
  MethodChannel? channel,
}) async {
  try {
    final bytes = await (channel ?? const MethodChannel('ir.infinit/settings'))
        .invokeMethod<int>('free_disk_space', {'path': directory.path});
    return bytes != null && bytes > 0 ? bytes : null;
  } catch (_) {
    return null;
  }
}

int? parseDfAvailableBytes(String stdout) {
  final lines = stdout.trim().split(RegExp(r'\r?\n'));
  if (lines.length < 2) return null;
  final fields = lines.last.trim().split(RegExp(r'\s+'));
  if (fields.length < 4) return null;
  final availableKb = int.tryParse(fields[3]);
  if (availableKb == null || availableKb <= 0) return null;
  return availableKb * 1024;
}

int? parseWindowsFreeBytes(String stdout) {
  for (final line in stdout.split(RegExp(r'\r?\n'))) {
    final value = int.tryParse(line.trim());
    if (value != null && value > 0) return value;
  }
  return null;
}

String? windowsDriveRoot(String path) {
  final normalized = path.replaceAll('/', '\\');
  if (normalized.length >= 2 && RegExp(r'^[A-Za-z]:').hasMatch(normalized)) {
    return '${normalized[0]}:\\';
  }
  if (normalized.startsWith('\\\\')) {
    final parts = normalized
        .split(RegExp(r'\\+'))
        .where((part) => part.isNotEmpty)
        .toList();
    if (parts.length >= 2) return '\\\\${parts[0]}\\${parts[1]}';
  }
  return null;
}

/// Windows has no `df`; PowerShell's DriveInfo reports AvailableFreeSpace for
/// the volume that holds the models directory.
Future<int?> probeWindowsDiskSpace(
  Directory directory, {
  ProcessRunner? runProcess,
}) async {
  try {
    final rawPath = directory.path;
    final root = windowsDriveRoot(
      windowsDriveRoot(rawPath) != null ? rawPath : directory.absolute.path,
    );
    if (root == null) return null;
    final escaped = root.replaceAll("'", "''");
    final runner = runProcess ?? Process.run;
    final result = await runner('powershell', [
      '-NoProfile',
      '-NonInteractive',
      '-Command',
      "(New-Object System.IO.DriveInfo('$escaped')).AvailableFreeSpace",
    ]);
    if (result.exitCode != 0) return null;
    return parseWindowsFreeBytes('${result.stdout}');
  } catch (_) {
    return null;
  }
}

Future<int?> defaultDiskSpaceProbe(Directory directory) async {
  if (Platform.isAndroid) return probeAndroidDiskSpace(directory);
  if (Platform.isWindows) return probeWindowsDiskSpace(directory);
  if (!Platform.isLinux && !Platform.isMacOS) return null;
  try {
    final result = await Process.run('df', ['-Pk', directory.path]);
    if (result.exitCode != 0) return null;
    return parseDfAvailableBytes('${result.stdout}');
  } catch (_) {
    return null;
  }
}

int _asInt(Object? value) {
  if (value is int) return value;
  if (value is num) return value.toInt();
  return int.tryParse('${value ?? ''}') ?? 0;
}

class _DigestSink implements Sink<Digest> {
  Digest? _value;

  Digest get value => _value!;

  @override
  void add(Digest data) => _value = data;

  @override
  void close() {}
}
