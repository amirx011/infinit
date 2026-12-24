import 'dart:async';
import 'dart:io';

import 'package:flutter/material.dart';

import '../../../shared/i18n/l10n.dart';
import '../../../shared/platform/external_url.dart';
import '../../../shared/ui/design.dart';
import '../../../shared/ui/theme.dart';
import '../../../shared/widgets/widgets.dart';
import '../../scanner/capture/desktop_import.dart';
import '../catalog/model_catalog.dart';
import '../data/ffi_llm_engine.dart';
import '../data/llm_engine.dart';
import '../data/local_model_importer.dart';
import '../data/model_downloader.dart';
import '../data/model_registry.dart';
import '../widgets/model_settings_sheet.dart';

typedef _Progress = ({int received, int? total});

/// Hugging Face repositories usually list one family at several
/// quantizations; show the highest precision and largest variant first.
List<HfRepoFile> _sortHfFilesBestFirst(Iterable<HfRepoFile> files) {
  const order = [
    'Q8_0',
    'Q6_K',
    'Q5_K_M',
    'Q5_K_S',
    'Q4_K_XL',
    'Q4_K_M',
    'Q4_K_S',
    'IQ4_NL',
    'IQ4_XS',
    'Q4_0',
    'Q3_K_M',
    'Q3_K_S',
    'Q2_K',
  ];
  int quantRank(String name) {
    final upper = name.toUpperCase();
    for (var i = 0; i < order.length; i++) {
      if (upper.contains(order[i])) return i;
    }
    return order.length;
  }

  final out = files.toList();
  out.sort((a, b) {
    final qa = quantRank(a.name);
    final qb = quantRank(b.name);
    if (qa != qb) return qa.compareTo(qb);
    if (a.sizeBytes != b.sizeBytes) return b.sizeBytes.compareTo(a.sizeBytes);
    return a.name.compareTo(b.name);
  });
  return out;
}

/// Three-tab model hub: the curated catalogue, a Hugging Face browser and the
/// installed/import view.  Models live in the registry keyed by the same
/// support directory that stores the GGUF files.
class ModelManagerPage extends StatefulWidget {
  const ModelManagerPage({
    super.key,
    required this.l10n,
    this.catalog = kModelCatalog,
    this.storage,
    this.downloader,
    this.hfDownloader,
    this.registry,
    this.importer,
    this.desktopDrop,
    this.caps,
    this.capsProvider,
    this.activeModelId,
    this.onActiveModelChanged,
    this.hfHost,
    this.hfToken,
    this.onHfHostChanged,
    this.onHfTokenChanged,
    this.openExternalUrl,
  });

  final L10n l10n;
  final List<ModelSpec> catalog;

  /// Injected storage root. When null the page resolves the platform support
  /// directory lazily.
  final ModelStorage? storage;
  final ModelDownloader? downloader;
  final HfModelDownloader? hfDownloader;
  final ModelRegistryStore? registry;
  final LocalModelImporter? importer;

  /// Desktop drag-and-drop channel; tests can inject a dedicated channel.
  final DesktopImageImport? desktopDrop;

  /// Fixed device capabilities, mostly for tests and previews.
  final DeviceCaps? caps;
  final Future<DeviceCaps> Function()? capsProvider;
  final String? activeModelId;
  final Future<void> Function(String? id)? onActiveModelChanged;
  final String? hfHost;
  final String? hfToken;
  final Future<void> Function(String host)? onHfHostChanged;
  final Future<void> Function(String token)? onHfTokenChanged;

  /// Opens an upstream licence terms page; tests inject a recorder.
  final Future<bool> Function(String url)? openExternalUrl;

  @override
  State<ModelManagerPage> createState() => _ModelManagerPageState();
}

class _ModelManagerPageState extends State<ModelManagerPage> {
  ModelStorage? _storage;
  ModelDownloader? _downloader;
  HfModelDownloader? _hfDownloader;
  ModelRegistryStore? _registry;
  LocalModelImporter? _importer;
  DesktopImageImport? _desktopDrop;
  DeviceCaps? _caps;
  String? _storageError;
  final Set<String> _installed = <String>{};
  final Map<String, _Progress> _progress = {};
  final Map<String, String> _errors = {};
  final Set<String> _busy = {};
  final Set<String> _downloading = {};
  String? _active;
  bool _loading = true;
  String _tab = 'catalog';

  String _hfHost = 'huggingface.co';
  String _hfToken = '';
  bool _obscureToken = true;
  final _hfHostController = TextEditingController();
  final _hfTokenController = TextEditingController();
  final _hfRepoController = TextEditingController();
  bool _hfLoading = false;
  bool _hfHasFetched = false;
  String? _hfError;
  List<HfRepoFile> _hfFiles = const [];

  bool _importBusy = false;
  _Progress? _importProgress;
  String? _importError;

  L10n get _l => widget.l10n;

  @override
  void initState() {
    super.initState();
    _active = widget.activeModelId;
    _hfHost = normalizeHfHost(widget.hfHost) ?? 'huggingface.co';
    _hfToken = widget.hfToken?.trim() ?? '';
    _hfHostController.text = _hfHost;
    _hfTokenController.text = _hfToken;
    _desktopDrop = widget.desktopDrop ?? DesktopImageImport();
    _desktopDrop!.start(_onDesktopDrop);
    _bootstrap();
    unawaited(_loadCaps());
  }

  @override
  void didUpdateWidget(covariant ModelManagerPage oldWidget) {
    super.didUpdateWidget(oldWidget);
    if (widget.activeModelId != oldWidget.activeModelId) {
      _active = widget.activeModelId;
    }
    if (widget.caps != oldWidget.caps) {
      _caps = widget.caps;
    }
  }

  @override
  void dispose() {
    _desktopDrop?.stop();
    _hfHostController.dispose();
    _hfTokenController.dispose();
    _hfRepoController.dispose();
    super.dispose();
  }

  Future<void> _bootstrap() async {
    try {
      final ModelStorage storage;
      if (widget.storage != null) {
        storage = widget.storage!;
      } else {
        storage = ModelStorage(await ModelStorage.defaultDirectory());
      }
      final registry =
          widget.registry ??
          widget.downloader?.registry ??
          ModelRegistryStore.file(storage.registryFile());
      if (!registry.loaded) await registry.load();
      final downloader =
          widget.downloader ??
          ModelDownloader(
            storage: storage,
            hfHost: _hfHost,
            hfToken: _hfToken,
            registry: registry,
          );
      downloader.registry ??= registry;
      downloader.hfHost ??= _hfHost;
      downloader.hfToken ??= _hfToken;
      final hfDownloader =
          widget.hfDownloader ??
          HfModelDownloader(
            storage: storage,
            hfHost: _hfHost,
            hfToken: _hfToken,
            registry: registry,
          );
      hfDownloader.registry ??= registry;
      final importer =
          widget.importer ??
          LocalModelImporter(storage: storage, registry: registry);
      if (!mounted) return;
      setState(() {
        _storage = storage;
        _registry = registry;
        _downloader = downloader;
        _hfDownloader = hfDownloader;
        _importer = importer;
        _active = widget.activeModelId ?? registry.activeModelId;
      });
      await _refreshInstalled();
    } catch (e) {
      if (!mounted) return;
      setState(() {
        _storageError = e is ModelDownloadException
            ? e.code
            : ModelDownloadException.storageError;
        _loading = false;
      });
    }
  }

  Future<void> _refreshInstalled() async {
    final storage = _storage;
    if (storage == null) return;
    final found = <String>{};
    for (final spec in widget.catalog) {
      if (await storage.isInstalled(spec.id)) found.add(spec.id);
    }
    final registry = _registry;
    if (registry != null) {
      for (final entry in registry.entries) {
        if (!entry.exists) continue;
        final specId = entry.specId ?? entry.id;
        if (widget.catalog.any((spec) => spec.id == specId)) found.add(specId);
        if (widget.catalog.any((spec) => spec.id == entry.id)) {
          found.add(entry.id);
        }
      }
    }
    if (!mounted) return;
    setState(() {
      _installed
        ..clear()
        ..addAll(found);
      _loading = false;
    });
  }

  Future<void> _loadCaps() async {
    final caps = await _resolveCaps();
    if (!mounted) return;
    setState(() => _caps = caps);
  }

  Future<DeviceCaps> _resolveCaps() async {
    if (widget.caps != null) return widget.caps!;
    final provider = widget.capsProvider;
    if (provider != null) {
      try {
        return await provider();
      } catch (_) {
        return DeviceCaps.unknown;
      }
    }
    final engine = FfiLlmEngine();
    try {
      return await engine.getDeviceCaps();
    } catch (_) {
      return DeviceCaps.unknown;
    } finally {
      try {
        await engine.dispose();
      } catch (_) {
        // The worker may never have started when the library is absent.
      }
    }
  }

  bool _ramInsufficient(int minRamMb) {
    final caps = _caps;
    if (caps == null || minRamMb <= 0) return false;
    return RamAssessment(
      requiredMb: minRamMb,
      availableMb: caps.availRamMb,
    ).insufficient;
  }

  /// Non-blocking warning shown inside the affected model card; the action
  /// stays available so the user can proceed without a modal interruption.
  Widget _ramBanner(BuildContext context, String keyId, int minRamMb) {
    final c = context.colors;
    final theme = Theme.of(context).textTheme;
    final caps = _caps!;
    return Padding(
      padding: const EdgeInsets.only(top: OdeSpace.md),
      child: SoftCard(
        key: ValueKey('ram-warning-$keyId'),
        color: c.cardAlt,
        child: Row(
          crossAxisAlignment: CrossAxisAlignment.start,
          children: [
            Icon(Icons.warning_amber_rounded, size: 20, color: c.warning),
            const SizedBox(width: OdeSpace.md),
            Expanded(
              child: Column(
                crossAxisAlignment: CrossAxisAlignment.start,
                children: [
                  Text(
                    _l.t('assistant.models.ram_warning_title'),
                    style: theme.titleSmall?.copyWith(
                      fontWeight: FontWeight.w700,
                    ),
                  ),
                  const SizedBox(height: 2),
                  Text(
                    _l.t('assistant.models.ram_warning_message', {
                      'required': '$minRamMb',
                      'available': '${caps.availRamMb}',
                    }),
                    style: theme.bodySmall,
                  ),
                ],
              ),
            ),
          ],
        ),
      ),
    );
  }

  Future<void> _openLicenseTerms(ModelSpec spec) async {
    final url = spec.licenseTermsUrl;
    if (url == null) return;
    final open = widget.openExternalUrl ?? ExternalUrl.open;
    final ok = await open(url);
    if (!ok && mounted) {
      ScaffoldMessenger.maybeOf(context)?.showSnackBar(
        SnackBar(content: Text(_l.t('assistant.models.license_link_failed'))),
      );
    }
  }

  Widget _licenseNotice(BuildContext context, ModelSpec spec) {
    final c = context.colors;
    final theme = Theme.of(context).textTheme;
    final termsUrl = spec.licenseTermsUrl;
    return Container(
      key: ValueKey('license-notice-${spec.id}'),
      padding: const EdgeInsets.symmetric(
        horizontal: OdeSpace.md,
        vertical: OdeSpace.sm,
      ),
      decoration: BoxDecoration(
        color: c.cardAlt,
        borderRadius: OdeRadius.control,
      ),
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          Row(
            crossAxisAlignment: CrossAxisAlignment.start,
            children: [
              Icon(Icons.gavel_rounded, size: 18, color: c.warning),
              const SizedBox(width: OdeSpace.sm),
              Expanded(
                child: Text(
                  _l.t('assistant.models.license_notice', {
                    'license': spec.license,
                  }),
                  style: theme.bodySmall,
                ),
              ),
            ],
          ),
          if (termsUrl != null)
            TextButton.icon(
              key: ValueKey('license-terms-${spec.id}'),
              onPressed: () => _openLicenseTerms(spec),
              icon: const Icon(Icons.open_in_new_rounded, size: 16),
              label: Text(_l.t('assistant.models.license_terms')),
            ),
        ],
      ),
    );
  }

  String _formatSize(int bytes) {
    final mb = bytes / (1024 * 1024);
    return '${mb.toStringAsFixed(mb >= 100 ? 0 : 1)} MB';
  }

  ModelRegistryEntry _entryFromSpec(ModelSpec spec) {
    final storage = _storage;
    return ModelRegistryEntry(
      id: spec.id,
      name: spec.name,
      localPath: storage?.modelFile(spec.id).path ?? '',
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
    );
  }

  bool _isCatalogInstalled(ModelSpec spec) =>
      _installed.contains(spec.id) ||
      (_registry?.entry(spec.id)?.exists ?? false);

  void _cancelDownload(String id) {
    (_downloader?.cancelDownload(id) ?? false) ||
        (_hfDownloader?.cancelDownload(id) ?? false);
  }

  void _finishDownloadState(String id, {String? error}) {
    _busy.remove(id);
    _downloading.remove(id);
    _progress.remove(id);
    if (error != null) {
      _errors[id] = error;
    } else {
      _errors.remove(id);
    }
  }

  Future<void> _download(ModelSpec spec) async {
    final downloader = _downloader;
    if (downloader == null || _busy.contains(spec.id)) return;
    downloader.hfHost = _hfHost;
    downloader.hfToken = _hfToken;
    setState(() {
      _busy.add(spec.id);
      _downloading.add(spec.id);
      _errors.remove(spec.id);
      _progress[spec.id] = (received: 0, total: spec.sizeBytes);
    });
    try {
      await downloader.download(
        spec,
        onProgress: (received, total) {
          if (!mounted) return;
          setState(() {
            _progress[spec.id] = (
              received: received,
              total: total == null || total <= 0 ? null : total,
            );
          });
        },
      );
      if (!mounted) return;
      setState(() {
        _installed.add(spec.id);
        _finishDownloadState(spec.id);
      });
      await _refreshInstalled();
    } on ModelDownloadException catch (e) {
      if (!mounted) return;
      final cancelled = e.code == ModelDownloadException.cancelled;
      setState(() {
        _finishDownloadState(spec.id, error: cancelled ? null : e.code);
      });
      if (cancelled) {
        ScaffoldMessenger.maybeOf(context)?.showSnackBar(
          SnackBar(content: Text(_l.t('assistant.models.download_cancelled'))),
        );
      }
    } catch (_) {
      if (!mounted) return;
      setState(() {
        _finishDownloadState(
          spec.id,
          error: ModelDownloadException.storageError,
        );
      });
    }
  }

  Future<void> _deleteEntry(ModelRegistryEntry entry) async {
    final storage = _storage;
    if (storage == null || _busy.contains(entry.id)) return;
    final ok = await showDialog<bool>(
      context: context,
      builder: (context) {
        final c = context.colors;
        return AlertDialog(
          backgroundColor: c.card,
          title: Text(_l.t('assistant.models.delete_confirm_title')),
          content: Text(
            _l.t('assistant.models.delete_confirm_message', {
              'name': entry.name,
            }),
          ),
          actions: [
            TextButton(
              onPressed: () => Navigator.of(context).pop(false),
              child: Text(_l.t('assistant.models.cancel')),
            ),
            FilledButton(
              style: FilledButton.styleFrom(
                backgroundColor: c.warning,
                foregroundColor: Colors.black,
              ),
              onPressed: () => Navigator.of(context).pop(true),
              child: Text(_l.t('assistant.models.delete')),
            ),
          ],
        );
      },
    );
    if (ok != true) return;
    final path = entry.localPath;
    final root = storage.root.absolute.path;
    final separator = Platform.pathSeparator;
    final insideRoot =
        path.isNotEmpty && (path.startsWith('$root$separator') || path == root);
    try {
      // A linked file belongs to the user (LM Studio/Ollama); removing the
      // entry must never delete it.  Copies inside models/ are ours to delete.
      if (insideRoot && await File(path).exists()) {
        await File(path).delete();
      }
    } catch (_) {
      // Best effort; the registry entry still goes away.
    }
    await storage.deletePart(entry.id);
    final registry = _registry;
    if (registry != null && registry.entry(entry.id) != null) {
      await registry.remove(entry.id);
    } else if (insideRoot && path != storage.modelFile(entry.id).path) {
      try {
        if (await storage.modelFile(entry.id).exists()) {
          await storage.modelFile(entry.id).delete();
        }
      } catch (_) {}
    }
    if (!mounted) return;
    setState(() {
      _installed.remove(entry.id);
      if (entry.specId != null) _installed.remove(entry.specId);
      _progress.remove(entry.id);
      _errors.remove(entry.id);
    });
    if (_active == entry.id) {
      setState(() => _active = null);
      await widget.onActiveModelChanged?.call(null);
    }
    await _refreshInstalled();
  }

  Future<void> _deleteSpec(ModelSpec spec) =>
      _deleteEntry(_registry?.entry(spec.id) ?? _entryFromSpec(spec));

  Future<void> _activateEntry(ModelRegistryEntry entry) async {
    if (_busy.contains(entry.id)) return;
    setState(() => _active = entry.id);
    final registry = _registry;
    if (registry != null) {
      if (registry.entry(entry.id) == null) {
        await registry.register(entry, makeActive: true);
      } else {
        await registry.setActive(entry.id);
      }
    }
    await widget.onActiveModelChanged?.call(entry.id);
  }

  Future<void> _activateSpec(ModelSpec spec) =>
      _activateEntry(_registry?.entry(spec.id) ?? _entryFromSpec(spec));

  Future<void> _openEntrySettings(ModelRegistryEntry entry) async {
    final overrides = await showModelSettingsSheet(
      context,
      l10n: _l,
      modelName: entry.name,
      initial: entry.overrides,
    );
    if (overrides == null) return;
    final registry = _registry;
    if (registry == null) return;
    if (registry.entry(entry.id) == null) {
      await registry.register(entry.copyWith(overrides: overrides));
    } else {
      await registry.updateOverrides(entry.id, overrides);
    }
    if (!mounted) return;
    setState(() {});
  }

  Future<void> _relocateEntry(ModelRegistryEntry entry) async {
    final importer = _importer;
    if (importer == null || _busy.contains(entry.id)) return;
    setState(() {
      _busy.add(entry.id);
      _errors.remove(entry.id);
      _progress[entry.id] = (
        received: 0,
        total: entry.sizeBytes > 0 ? entry.sizeBytes : null,
      );
    });
    try {
      final updated = await importer.relocateEntry(
        entry,
        onProgress: (received, total) {
          if (!mounted) return;
          setState(() {
            _progress[entry.id] = (
              received: received,
              total: total == null || total <= 0 ? null : total,
            );
          });
        },
      );
      if (!mounted) return;
      final active = updated != null && _active == entry.id;
      setState(() {
        _busy.remove(entry.id);
        _progress.remove(entry.id);
        if (active) {
          // Keep the same id; force the assistant to reload by re-calling the
          // active-model callback after the file is readable again.
          _errors.remove(entry.id);
        }
      });
      await _refreshInstalled();
      if (active && mounted) {
        await widget.onActiveModelChanged?.call(entry.id);
      }
    } on ModelDownloadException catch (e) {
      if (!mounted) return;
      setState(() {
        _busy.remove(entry.id);
        _progress.remove(entry.id);
        _errors[entry.id] = e.code;
      });
    } catch (_) {
      if (!mounted) return;
      setState(() {
        _busy.remove(entry.id);
        _progress.remove(entry.id);
        _errors[entry.id] = ModelDownloadException.storageError;
      });
    }
  }

  void _onImportProgress(int received, int? total) {
    if (!mounted) return;
    setState(() {
      _importProgress = (
        received: received,
        total: total == null || total <= 0 ? null : total,
      );
    });
  }

  Future<void> _runImport(Future<ModelRegistryEntry?> Function() action) async {
    setState(() {
      _importBusy = true;
      _importError = null;
      _importProgress = (received: 0, total: null);
    });
    try {
      final entry = await action();
      if (!mounted) return;
      setState(() {
        _importBusy = false;
        _importProgress = null;
        if (entry != null) {
          _tab = 'installed';
          _importError = null;
        }
      });
      await _refreshInstalled();
    } on ModelDownloadException catch (e) {
      if (!mounted) return;
      setState(() {
        _importBusy = false;
        _importProgress = null;
        _importError = e.code;
      });
    } catch (_) {
      if (!mounted) return;
      setState(() {
        _importBusy = false;
        _importProgress = null;
        _importError = ModelDownloadException.storageError;
      });
    }
  }

  Future<void> _importFile({required bool copy}) async {
    final importer = _importer;
    if (importer == null || _importBusy) return;
    await _runImport(
      () => importer.pickAndImport(copy: copy, onProgress: _onImportProgress),
    );
  }

  Future<void> _onDesktopDrop(String path) async {
    // Image drops belong to the scanner; only .gguf files enter the model hub.
    if (!path.toLowerCase().endsWith('.gguf')) return;
    final importer = _importer;
    if (importer == null || _importBusy) return;
    final name = path.split(RegExp(r'[/\\]')).last;
    var size = 0;
    try {
      size = await File(path).length();
    } catch (_) {
      size = 0;
    }
    if (!mounted) return;
    await _runImport(
      () => importer.importPicked(
        PickedModelFile(path: path, name: name, sizeBytes: size),
        copy: false,
        onProgress: _onImportProgress,
      ),
    );
  }

  Future<void> _commitHfSettings() async {
    final host = normalizeHfHost(_hfHostController.text) ?? 'huggingface.co';
    final token = _hfTokenController.text.trim();
    var changed = false;
    if (host != _hfHost) {
      _hfHost = host;
      changed = true;
      await widget.onHfHostChanged?.call(host);
    }
    if (token != _hfToken) {
      _hfToken = token;
      changed = true;
      await widget.onHfTokenChanged?.call(token);
    }
    _downloader?.hfHost = _hfHost;
    _downloader?.hfToken = _hfToken;
    _hfDownloader?.hfHost = _hfHost;
    _hfDownloader?.hfToken = _hfToken;
    if (changed && mounted) setState(() {});
  }

  Future<void> _fetchHfFiles() async {
    final hf = _hfDownloader;
    if (hf == null || _hfLoading) return;
    await _commitHfSettings();
    if (!mounted) return;
    final input = _hfRepoController.text.trim();
    if (input.isEmpty) {
      setState(() {
        _hfError = 'assistant.hf.empty_repo';
        _hfHasFetched = false;
        _hfFiles = const [];
      });
      return;
    }
    setState(() {
      _hfLoading = true;
      _hfError = null;
      _hfFiles = const [];
      _hfHasFetched = false;
    });
    try {
      final files = await hf.fetchRepoFiles(
        input,
        hfHost: _hfHost,
        hfToken: _hfToken,
      );
      if (!mounted) return;
      setState(() {
        _hfLoading = false;
        _hfFiles = _sortHfFilesBestFirst(files);
        _hfHasFetched = true;
      });
    } on ModelDownloadException catch (e) {
      if (!mounted) return;
      setState(() {
        _hfLoading = false;
        _hfError = e.code;
        _hfHasFetched = false;
      });
    } catch (_) {
      if (!mounted) return;
      setState(() {
        _hfLoading = false;
        _hfError = ModelDownloadException.networkError;
        _hfHasFetched = false;
      });
    }
  }

  Future<void> _downloadHfFile(HfRepoFile file) async {
    final hf = _hfDownloader;
    if (hf == null || _hfLoading) return;
    await _commitHfSettings();
    if (!mounted) return;
    final spec = file.toModelSpec(host: _hfHost);
    if (_busy.contains(spec.id)) return;
    setState(() {
      _busy.add(spec.id);
      _downloading.add(spec.id);
      _errors.remove(spec.id);
      _progress[spec.id] = (received: 0, total: spec.sizeBytes);
    });
    try {
      await hf.download(
        spec,
        onProgress: (received, total) {
          if (!mounted) return;
          setState(() {
            _progress[spec.id] = (
              received: received,
              total: total == null || total <= 0 ? null : total,
            );
          });
        },
      );
      if (!mounted) return;
      setState(() {
        _finishDownloadState(spec.id);
      });
      await _refreshInstalled();
    } on ModelDownloadException catch (e) {
      if (!mounted) return;
      final cancelled = e.code == ModelDownloadException.cancelled;
      setState(() {
        _finishDownloadState(spec.id, error: cancelled ? null : e.code);
      });
      if (cancelled) {
        ScaffoldMessenger.maybeOf(context)?.showSnackBar(
          SnackBar(content: Text(_l.t('assistant.models.download_cancelled'))),
        );
      }
    } catch (_) {
      if (!mounted) return;
      setState(() {
        _finishDownloadState(
          spec.id,
          error: ModelDownloadException.networkError,
        );
      });
    }
  }

  List<ModelRegistryEntry> _installedEntries() {
    final out = <ModelRegistryEntry>[];
    final seen = <String>{};
    final registry = _registry;
    if (registry != null) {
      for (final entry in registry.entries) {
        if (seen.add(entry.id)) out.add(entry);
      }
    }
    final storage = _storage;
    if (storage != null) {
      for (final spec in widget.catalog) {
        if (seen.contains(spec.id)) continue;
        if (storage.modelFile(spec.id).existsSync()) {
          seen.add(spec.id);
          out.add(_entryFromSpec(spec));
        }
      }
    }
    return out;
  }

  @override
  Widget build(BuildContext context) {
    return Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        PageTitle(
          icon: Icons.memory_rounded,
          title: _l.t('assistant.models.title'),
          subtitle: _l.t('assistant.models.subtitle'),
        ),
        const SizedBox(height: OdeSpace.lg),
        if (_storageError != null)
          EmptyState(
            icon: Icons.folder_off_outlined,
            title: _l.t('assistant.models.storage_error_title'),
            message: _l.t(_storageError!),
          )
        else ...[
          _tabSelector(context),
          const SizedBox(height: OdeSpace.lg),
          if (_loading)
            const LoadingSkeleton(lines: 4)
          else
            switch (_tab) {
              'hf' => _hfTab(context),
              'installed' => _installedTab(context),
              _ => _catalogTab(context),
            },
        ],
      ],
    );
  }

  Widget _tabSelector(BuildContext context) {
    final tabs = <(String, String, IconData)>[
      ('catalog', 'assistant.models.tab_catalog', Icons.apps_rounded),
      ('hf', 'assistant.models.tab_hf', Icons.cloud_download_outlined),
      (
        'installed',
        'assistant.models.tab_installed',
        Icons.sd_storage_outlined,
      ),
    ];
    return Wrap(
      spacing: OdeSpace.sm,
      runSpacing: OdeSpace.sm,
      children: [
        for (final tab in tabs)
          ChoiceChip(
            key: ValueKey('model-tab-${tab.$1}'),
            selected: _tab == tab.$1,
            onSelected: (_) => setState(() => _tab = tab.$1),
            avatar: Icon(tab.$3, size: 18),
            label: Text(_l.t(tab.$2)),
          ),
      ],
    );
  }

  Widget _errorRow(BuildContext context, String code) {
    final c = context.colors;
    return Padding(
      padding: const EdgeInsets.only(top: OdeSpace.md),
      child: Row(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          Icon(Icons.error_outline_rounded, size: 18, color: c.warning),
          const SizedBox(width: OdeSpace.sm),
          Expanded(
            child: Text(
              _l.t(code),
              style: Theme.of(context).textTheme.bodySmall
                  ?.copyWith(color: c.warning),
            ),
          ),
        ],
      ),
    );
  }

  Widget _catalogTab(BuildContext context) {
    final c = context.colors;
    final theme = Theme.of(context).textTheme;
    if (widget.catalog.isEmpty) {
      return EmptyState(
        icon: Icons.inventory_2_outlined,
        title: _l.t('assistant.models.catalog_empty_title'),
        message: _l.t('assistant.models.catalog_empty_message'),
      );
    }
    final models = sortModelsByQuality(widget.catalog);
    return Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        if (_installed.isEmpty) ...[
          SoftCard(
            color: c.cardAlt,
            child: Row(
              crossAxisAlignment: CrossAxisAlignment.start,
              children: [
                Icon(Icons.info_outline_rounded, size: 20, color: c.info),
                const SizedBox(width: OdeSpace.md),
                Expanded(
                  child: Text(
                    _l.t('assistant.models.none_installed'),
                    style: theme.bodySmall,
                  ),
                ),
              ],
            ),
          ),
          const SizedBox(height: OdeSpace.lg),
        ],
        for (final spec in models) ...[
          _modelCard(context, spec),
          const SizedBox(height: OdeSpace.md),
        ],
      ],
    );
  }

  Widget _modelCard(BuildContext context, ModelSpec spec) {
    final c = context.colors;
    final theme = Theme.of(context).textTheme;
    final installed = _isCatalogInstalled(spec);
    final active = _active == spec.id;
    final busy = _busy.contains(spec.id);
    final progress = _progress[spec.id];
    final error = _errors[spec.id];
    final total = progress?.total ?? spec.sizeBytes;
    final received = progress?.received ?? 0;
    final fraction = total > 0 ? (received / total).clamp(0.0, 1.0) : null;

    final meta = <String>[
      if (spec.quantization.isNotEmpty) spec.quantization,
      if (spec.contextLength > 0) '${spec.contextLength} ctx',
      if (spec.minRamMb > 0) '${spec.minRamMb} MB RAM',
      if (spec.sizeBytes > 0) _formatSize(spec.sizeBytes),
      if (spec.license.isNotEmpty) spec.license,
    ];

    return SoftCard(
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          Row(
            crossAxisAlignment: CrossAxisAlignment.start,
            children: [
              Expanded(
                child: Column(
                  crossAxisAlignment: CrossAxisAlignment.start,
                  children: [
                    if (spec.qualityRank > 0) ...[
                      TypeBadge(
                        _l.t('assistant.models.rank', {
                          'rank': '${spec.qualityRank}',
                        }),
                        key: ValueKey('rank-${spec.id}'),
                        tone: spec.qualityRank == 1 ? c.success : c.accent,
                      ),
                      const SizedBox(height: OdeSpace.xs),
                    ],
                    Text(
                      spec.name,
                      style: theme.titleMedium?.copyWith(
                        fontWeight: FontWeight.w700,
                      ),
                    ),
                    if (spec.description.isNotEmpty) ...[
                      const SizedBox(height: OdeSpace.xs),
                      Text(spec.description, style: theme.bodySmall),
                    ],
                    if (meta.isNotEmpty) ...[
                      const SizedBox(height: OdeSpace.sm),
                      Wrap(
                        spacing: OdeSpace.sm,
                        runSpacing: OdeSpace.xs,
                        children: [
                          for (final item in meta)
                            TypeBadge(item, tone: c.accent),
                        ],
                      ),
                    ],
                  ],
                ),
              ),
              const SizedBox(width: OdeSpace.md),
              if (active)
                Chip(
                  avatar: Icon(Icons.check_circle_rounded, color: c.success),
                  label: Text(_l.t('assistant.models.active')),
                ),
            ],
          ),
          if (progress != null) ...[
            const SizedBox(height: OdeSpace.md),
            LinearProgressIndicator(
              value: fraction,
              minHeight: 6,
              borderRadius: BorderRadius.circular(4),
            ),
            const SizedBox(height: OdeSpace.xs),
            Text(
              _l.t('assistant.models.downloading', {
                'received': _formatSize(received),
                'total': _formatSize(total),
              }),
              style: theme.bodySmall,
            ),
          ],
          if (error != null) _errorRow(context, error),
          if (_ramInsufficient(spec.minRamMb))
            _ramBanner(context, spec.id, spec.minRamMb),
          if (spec.licenseNeedsNotice) ...[
            const SizedBox(height: OdeSpace.sm),
            _licenseNotice(context, spec),
          ],
          const SizedBox(height: OdeSpace.md),
          Wrap(
            spacing: OdeSpace.sm,
            runSpacing: OdeSpace.sm,
            children: [
              if (!installed)
                FilledButton.icon(
                  key: ValueKey('download-${spec.id}'),
                  onPressed: busy ? null : () => _download(spec),
                  icon: const Icon(Icons.download_rounded, size: 18),
                  label: Text(
                    busy
                        ? _l.t('assistant.models.downloading_short')
                        : _l.t('assistant.models.download'),
                  ),
                ),
              if (_downloading.contains(spec.id))
                OutlinedButton.icon(
                  key: ValueKey('cancel-${spec.id}'),
                  onPressed: () => _cancelDownload(spec.id),
                  icon: const Icon(Icons.close_rounded, size: 18),
                  label: Text(_l.t('assistant.models.cancel_download')),
                ),
              if (installed && !active)
                FilledButton.icon(
                  key: ValueKey('use-${spec.id}'),
                  onPressed: busy ? null : () => _activateSpec(spec),
                  icon: const Icon(Icons.offline_bolt_outlined, size: 18),
                  label: Text(_l.t('assistant.models.use')),
                ),
              if (installed)
                OutlinedButton.icon(
                  key: ValueKey('delete-${spec.id}'),
                  onPressed: busy ? null : () => _deleteSpec(spec),
                  icon: const Icon(Icons.delete_outline_rounded, size: 18),
                  label: Text(_l.t('assistant.models.delete')),
                ),
            ],
          ),
        ],
      ),
    );
  }

  Widget _hfTab(BuildContext context) {
    final c = context.colors;
    final theme = Theme.of(context).textTheme;
    final hf = _hfDownloader;
    return Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        SoftCard(
          child: Column(
            crossAxisAlignment: CrossAxisAlignment.start,
            children: [
              Text(
                _l.t('assistant.hf.title'),
                style: theme.titleMedium?.copyWith(fontWeight: FontWeight.w700),
              ),
              const SizedBox(height: OdeSpace.xs),
              Text(_l.t('assistant.hf.subtitle'), style: theme.bodySmall),
              const SizedBox(height: OdeSpace.lg),
              LayoutBuilder(
                builder: (context, constraints) {
                  final wide = constraints.maxWidth >= 540;
                  final hostField = TextField(
                    key: const ValueKey('hf-host-input'),
                    controller: _hfHostController,
                    onEditingComplete: _commitHfSettings,
                    onSubmitted: (_) => _commitHfSettings(),
                    decoration: InputDecoration(
                      labelText: _l.t('assistant.hf.host'),
                      hintText: _l.t('assistant.hf.host_hint'),
                      prefixIcon: Icon(Icons.public_rounded, color: c.muted),
                    ),
                  );
                  final tokenField = TextField(
                    key: const ValueKey('hf-token-input'),
                    controller: _hfTokenController,
                    obscureText: _obscureToken,
                    onEditingComplete: _commitHfSettings,
                    onSubmitted: (_) => _commitHfSettings(),
                    decoration: InputDecoration(
                      labelText: _l.t('assistant.hf.token'),
                      hintText: _l.t('assistant.hf.token_hint'),
                      prefixIcon: Icon(Icons.key_rounded, color: c.muted),
                      suffixIcon: IconButton(
                        tooltip: _l.t(
                          _obscureToken
                              ? 'assistant.hf.show_token'
                              : 'assistant.hf.hide_token',
                        ),
                        onPressed: () =>
                            setState(() => _obscureToken = !_obscureToken),
                        icon: Icon(
                          _obscureToken
                              ? Icons.visibility_outlined
                              : Icons.visibility_off_outlined,
                        ),
                      ),
                    ),
                  );
                  if (!wide) {
                    return Column(
                      crossAxisAlignment: CrossAxisAlignment.stretch,
                      children: [
                        hostField,
                        const SizedBox(height: 12),
                        tokenField,
                      ],
                    );
                  }
                  return Row(
                    children: [
                      Expanded(child: hostField),
                      const SizedBox(width: 12),
                      Expanded(child: tokenField),
                    ],
                  );
                },
              ),
              const SizedBox(height: 12),
              TextField(
                key: const ValueKey('hf-repo-input'),
                controller: _hfRepoController,
                onSubmitted: (_) => _fetchHfFiles(),
                decoration: InputDecoration(
                  labelText: _l.t('assistant.hf.repo'),
                  hintText: _l.t('assistant.hf.repo_hint'),
                  prefixIcon: Icon(Icons.link_rounded, color: c.muted),
                ),
              ),
              const SizedBox(height: OdeSpace.md),
              FilledButton.icon(
                key: const ValueKey('hf-fetch'),
                onPressed: _hfLoading ? null : _fetchHfFiles,
                icon: const Icon(Icons.search_rounded, size: 18),
                label: Text(
                  _hfLoading
                      ? _l.t('assistant.hf.fetching')
                      : _l.t('assistant.hf.fetch'),
                ),
              ),
              if (_hfLoading) ...[
                const SizedBox(height: OdeSpace.md),
                const LinearProgressIndicator(minHeight: 4),
              ],
              if (_hfError != null) _errorRow(context, _hfError!),
            ],
          ),
        ),
        const SizedBox(height: OdeSpace.lg),
        if (hf == null) const LoadingSkeleton(lines: 2),
        if (_hfHasFetched && _hfFiles.isEmpty && !_hfLoading)
          EmptyState(
            icon: Icons.search_off_rounded,
            title: _l.t('assistant.hf.files_empty_title'),
            message: _l.t('assistant.hf.files_empty_message'),
          ),
        for (final file in _hfFiles) ...[
          _hfFileCard(context, file),
          const SizedBox(height: OdeSpace.md),
        ],
      ],
    );
  }

  Widget _hfFileCard(BuildContext context, HfRepoFile file) {
    final c = context.colors;
    final theme = Theme.of(context).textTheme;
    final spec = file.toModelSpec(host: _hfHost);
    final busy = _busy.contains(spec.id);
    final progress = _progress[spec.id];
    final error = _errors[spec.id];
    final total = progress?.total ?? spec.sizeBytes;
    final received = progress?.received ?? 0;
    final fraction = total > 0 ? (received / total).clamp(0.0, 1.0) : null;
    final meta = <String>[
      if (spec.quantization.isNotEmpty) spec.quantization,
      if (file.sizeBytes > 0) _formatSize(file.sizeBytes),
      if (file.sha256.isNotEmpty) 'SHA-256',
    ];
    return SoftCard(
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          Text(
            file.name,
            style: theme.titleSmall?.copyWith(fontWeight: FontWeight.w700),
          ),
          if (file.path != file.name) ...[
            const SizedBox(height: 2),
            Text(file.path, style: theme.bodySmall),
          ],
          if (meta.isNotEmpty) ...[
            const SizedBox(height: OdeSpace.sm),
            Wrap(
              spacing: OdeSpace.sm,
              runSpacing: OdeSpace.xs,
              children: [
                for (final item in meta) TypeBadge(item, tone: c.accent),
              ],
            ),
          ],
          if (progress != null) ...[
            const SizedBox(height: OdeSpace.md),
            LinearProgressIndicator(
              value: fraction,
              minHeight: 6,
              borderRadius: BorderRadius.circular(4),
            ),
            const SizedBox(height: OdeSpace.xs),
            Text(
              _l.t('assistant.models.downloading', {
                'received': _formatSize(received),
                'total': _formatSize(total),
              }),
              style: theme.bodySmall,
            ),
          ],
          if (error != null) _errorRow(context, error),
          if (_ramInsufficient(spec.minRamMb))
            _ramBanner(context, spec.id, spec.minRamMb),
          const SizedBox(height: OdeSpace.md),
          Wrap(
            spacing: OdeSpace.sm,
            runSpacing: OdeSpace.sm,
            children: [
              FilledButton.icon(
                key: ValueKey('hf-download-${file.path}'),
                onPressed: busy ? null : () => _downloadHfFile(file),
                icon: const Icon(Icons.download_rounded, size: 18),
                label: Text(
                  busy
                      ? _l.t('assistant.models.downloading_short')
                      : _l.t('assistant.models.download'),
                ),
              ),
              if (_downloading.contains(spec.id))
                OutlinedButton.icon(
                  key: ValueKey('hf-cancel-${file.path}'),
                  onPressed: () => _cancelDownload(spec.id),
                  icon: const Icon(Icons.close_rounded, size: 18),
                  label: Text(_l.t('assistant.models.cancel_download')),
                ),
            ],
          ),
        ],
      ),
    );
  }

  Widget _installedTab(BuildContext context) {
    final c = context.colors;
    final theme = Theme.of(context).textTheme;
    final importer = _importer;
    final android = importer?.usesContentUris ?? Platform.isAndroid;
    final importProgress = _importProgress;
    final importTotal = importProgress?.total ?? 0;
    final importFraction = importProgress != null && importTotal > 0
        ? (importProgress.received / importTotal).clamp(0.0, 1.0)
        : null;
    final entries = _installedEntries();
    return Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        SoftCard(
          child: Column(
            crossAxisAlignment: CrossAxisAlignment.start,
            children: [
              Text(
                _l.t('assistant.import.title'),
                style: theme.titleMedium?.copyWith(fontWeight: FontWeight.w700),
              ),
              const SizedBox(height: OdeSpace.xs),
              Text(_l.t('assistant.import.subtitle'), style: theme.bodySmall),
              const SizedBox(height: OdeSpace.md),
              Wrap(
                spacing: OdeSpace.sm,
                runSpacing: OdeSpace.sm,
                children: [
                  if (android)
                    FilledButton.icon(
                      key: const ValueKey('import-gguf'),
                      onPressed: _importBusy
                          ? null
                          : () => _importFile(copy: true),
                      icon: const Icon(Icons.upload_file_rounded, size: 18),
                      label: Text(_l.t('assistant.import.import')),
                    )
                  else ...[
                    FilledButton.icon(
                      key: const ValueKey('import-link'),
                      onPressed: _importBusy
                          ? null
                          : () => _importFile(copy: false),
                      icon: const Icon(Icons.link_rounded, size: 18),
                      label: Text(_l.t('assistant.import.link')),
                    ),
                    OutlinedButton.icon(
                      key: const ValueKey('import-copy'),
                      onPressed: _importBusy
                          ? null
                          : () => _importFile(copy: true),
                      icon: const Icon(Icons.file_copy_outlined, size: 18),
                      label: Text(_l.t('assistant.import.copy')),
                    ),
                  ],
                ],
              ),
              if (_importBusy) ...[
                const SizedBox(height: OdeSpace.md),
                LinearProgressIndicator(
                  value: importFraction,
                  minHeight: 6,
                  borderRadius: BorderRadius.circular(4),
                ),
                const SizedBox(height: OdeSpace.xs),
                Text(_l.t('assistant.import.copying'), style: theme.bodySmall),
              ],
              if (_importError != null) _errorRow(context, _importError!),
            ],
          ),
        ),
        const SizedBox(height: OdeSpace.lg),
        if (entries.isEmpty)
          SoftCard(
            color: c.cardAlt,
            child: Row(
              crossAxisAlignment: CrossAxisAlignment.start,
              children: [
                Icon(Icons.info_outline_rounded, size: 20, color: c.info),
                const SizedBox(width: OdeSpace.md),
                Expanded(
                  child: Text(
                    _l.t('assistant.models.none_installed_import'),
                    style: theme.bodySmall,
                  ),
                ),
              ],
            ),
          )
        else
          for (final entry in entries) ...[
            _installedCard(context, entry),
            const SizedBox(height: OdeSpace.md),
          ],
      ],
    );
  }

  String _sourceKey(ModelRegistryEntry entry) => switch (entry.source) {
    ModelSource.catalog => 'assistant.models.source_catalog',
    ModelSource.huggingFace => 'assistant.models.source_hf',
    _ => 'assistant.models.source_local',
  };

  Widget _installedCard(BuildContext context, ModelRegistryEntry entry) {
    final c = context.colors;
    final theme = Theme.of(context).textTheme;
    final missing = !entry.exists;
    final active = _active == entry.id;
    final busy = _busy.contains(entry.id);
    final progress = _progress[entry.id];
    final error = _errors[entry.id];
    final total =
        progress?.total ?? (entry.sizeBytes > 0 ? entry.sizeBytes : 0);
    final received = progress?.received ?? 0;
    final fraction = total > 0 ? (received / total).clamp(0.0, 1.0) : null;
    final meta = <String>[
      if (entry.quantization.isNotEmpty) entry.quantization,
      '${entry.overrides.nCtx} ctx',
      if (entry.sizeBytes > 0) _formatSize(entry.sizeBytes),
      if (entry.license.isNotEmpty) entry.license,
      if (entry.filename.isNotEmpty) entry.filename,
    ];
    return SoftCard(
      color: missing ? c.cardAlt : null,
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          Row(
            crossAxisAlignment: CrossAxisAlignment.start,
            children: [
              Expanded(
                child: Column(
                  crossAxisAlignment: CrossAxisAlignment.start,
                  children: [
                    Text(
                      entry.name,
                      style: theme.titleMedium?.copyWith(
                        fontWeight: FontWeight.w700,
                      ),
                    ),
                    const SizedBox(height: OdeSpace.sm),
                    Wrap(
                      spacing: OdeSpace.sm,
                      runSpacing: OdeSpace.xs,
                      children: [
                        TypeBadge(_l.t(_sourceKey(entry)), tone: c.accent),
                        for (final item in meta) TypeBadge(item, tone: c.muted),
                        if (missing)
                          TypeBadge(
                            _l.t('assistant.models.missing_file'),
                            tone: c.warning,
                            icon: Icons.broken_image_outlined,
                          ),
                      ],
                    ),
                  ],
                ),
              ),
              const SizedBox(width: OdeSpace.md),
              if (active)
                Chip(
                  avatar: Icon(Icons.check_circle_rounded, color: c.success),
                  label: Text(_l.t('assistant.models.active')),
                ),
            ],
          ),
          if (progress != null) ...[
            const SizedBox(height: OdeSpace.md),
            LinearProgressIndicator(
              value: fraction,
              minHeight: 6,
              borderRadius: BorderRadius.circular(4),
            ),
            const SizedBox(height: OdeSpace.xs),
            Text(_l.t('assistant.import.copying'), style: theme.bodySmall),
          ],
          if (error != null) _errorRow(context, error),
          if (_ramInsufficient(entry.minRamMb))
            _ramBanner(context, entry.id, entry.minRamMb),
          const SizedBox(height: OdeSpace.md),
          Wrap(
            spacing: OdeSpace.sm,
            runSpacing: OdeSpace.sm,
            children: [
              if (missing)
                FilledButton.icon(
                  key: ValueKey('relocate-${entry.id}'),
                  onPressed: busy ? null : () => _relocateEntry(entry),
                  icon: const Icon(Icons.folder_open_rounded, size: 18),
                  label: Text(_l.t('assistant.models.relocate')),
                ),
              if (!missing && !active)
                FilledButton.icon(
                  key: ValueKey('installed-use-${entry.id}'),
                  onPressed: busy ? null : () => _activateEntry(entry),
                  icon: const Icon(Icons.offline_bolt_outlined, size: 18),
                  label: Text(_l.t('assistant.models.use')),
                ),
              OutlinedButton.icon(
                key: ValueKey('model-settings-${entry.id}'),
                onPressed: busy ? null : () => _openEntrySettings(entry),
                icon: const Icon(Icons.tune_rounded, size: 18),
                label: Text(_l.t('assistant.models.settings')),
              ),
              OutlinedButton.icon(
                key: ValueKey('installed-delete-${entry.id}'),
                onPressed: busy ? null : () => _deleteEntry(entry),
                icon: const Icon(Icons.delete_outline_rounded, size: 18),
                label: Text(_l.t('assistant.models.delete')),
              ),
            ],
          ),
        ],
      ),
    );
  }
}

/// Opens the model hub as a routed page; used by Settings and by the
/// assistant's empty state CTA.
Future<void> showModelManagerPage(
  BuildContext context, {
  required L10n l10n,
  List<ModelSpec> catalog = kModelCatalog,
  ModelStorage? storage,
  ModelDownloader? downloader,
  HfModelDownloader? hfDownloader,
  ModelRegistryStore? registry,
  LocalModelImporter? importer,
  DeviceCaps? caps,
  Future<DeviceCaps> Function()? capsProvider,
  String? activeModelId,
  Future<void> Function(String? id)? onActiveModelChanged,
  String? hfHost,
  String? hfToken,
  Future<void> Function(String host)? onHfHostChanged,
  Future<void> Function(String token)? onHfTokenChanged,
  Future<bool> Function(String url)? openExternalUrl,
}) {
  final c = context.colors;
  return Navigator.of(context).push(
    MaterialPageRoute<void>(
      builder: (_) => Scaffold(
        backgroundColor: c.background,
        appBar: AppBar(
          title: Text(l10n.t('assistant.models.title')),
          backgroundColor: c.background,
          surfaceTintColor: Colors.transparent,
        ),
        body: Container(
          decoration: pageBackground(c),
          child: SafeArea(
            top: false,
            child: SingleChildScrollView(
              padding: const EdgeInsets.fromLTRB(24, 20, 24, 48),
              child: Center(
                child: ConstrainedBox(
                  constraints: const BoxConstraints(maxWidth: 900),
                  child: ModelManagerPage(
                    l10n: l10n,
                    catalog: catalog,
                    storage: storage,
                    downloader: downloader,
                    hfDownloader: hfDownloader,
                    registry: registry,
                    importer: importer,
                    caps: caps,
                    capsProvider: capsProvider,
                    activeModelId: activeModelId,
                    onActiveModelChanged: onActiveModelChanged,
                    hfHost: hfHost,
                    hfToken: hfToken,
                    onHfHostChanged: onHfHostChanged,
                    onHfTokenChanged: onHfTokenChanged,
                    openExternalUrl: openExternalUrl,
                  ),
                ),
              ),
            ),
          ),
        ),
      ),
    ),
  );
}
