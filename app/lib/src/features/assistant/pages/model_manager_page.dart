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
import 'package:infinit/src/shared/i18n/i18n_keys.g.dart';

part 'model_manager_actions.dart';
part 'model_manager_catalog_view.dart';
part 'model_manager_huggingface.dart';
part 'model_manager_installed_view.dart';
part 'model_manager_widgets.dart';

typedef _Progress = ({int received, int? total});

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

abstract class _ModelManagerStateBase extends State<ModelManagerPage> {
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
  int _refreshInstalledGeneration = 0;
  String _tab = 'catalog';

  String _hfHost = 'huggingface.co';
  String _hfToken = '';
  bool _obscureToken = true;
  final _hfHostController = TextEditingController();
  final _hfTokenController = TextEditingController();
  final _hfRepoController = TextEditingController();
  bool _hfLoading = false;
  int _hfFetchGeneration = 0;
  bool _hfHasFetched = false;
  String? _hfError;
  List<HfRepoFile> _hfFiles = const [];

  bool _importBusy = false;
  _Progress? _importProgress;
  String? _importError;

  L10n get _l => widget.l10n;

  // Implemented by the sibling part mixins below.
  bool _ramInsufficient(int minRamMb);
  Widget _ramBanner(BuildContext context, String keyId, int minRamMb);
  // ignore: unused_element
  Widget _tabSelector(BuildContext context);
  Widget _errorRow(BuildContext context, String code);
  // ignore: unused_element
  Future<void> _openLicenseTerms(ModelSpec spec);
  Widget _licenseNotice(BuildContext context, ModelSpec spec);
  String _formatSize(int bytes);
  ModelRegistryEntry _entryFromSpec(ModelSpec spec);
  bool _isCatalogInstalled(ModelSpec spec);
  void _cancelDownload(String id);
  void _finishDownloadState(String id, {String? error});
  Future<void> _download(ModelSpec spec);
  Future<void> _deleteSpec(ModelSpec spec);
  Future<void> _deleteEntry(ModelRegistryEntry entry);
  Future<void> _activateSpec(ModelSpec spec);
  Future<void> _activateEntry(ModelRegistryEntry entry);
  Future<void> _openEntrySettings(ModelRegistryEntry entry);
  Future<void> _relocateEntry(ModelRegistryEntry entry);
  // ignore: unused_element
  void _onImportProgress(int received, int? total);
  // ignore: unused_element
  Future<void> _runImport(Future<ModelRegistryEntry?> Function() action);
  Future<void> _importFile({required bool copy});
  // ignore: unused_element
  Future<void> _onDesktopDrop(String path);
  // ignore: unused_element
  Future<void> _commitHfSettings();
  // ignore: unused_element
  Future<void> _fetchHfFiles();
  // ignore: unused_element
  Future<void> _downloadHfFile(HfRepoFile file);
  // ignore: unused_element
  Widget _hfTab(BuildContext context);
  // ignore: unused_element
  Widget _hfFileCard(BuildContext context, HfRepoFile file);
  // ignore: unused_element
  List<ModelRegistryEntry> _installedEntries();
  // ignore: unused_element
  Widget _installedTab(BuildContext context);
  // ignore: unused_element
  String _sourceKey(ModelRegistryEntry entry);
  // ignore: unused_element
  Widget _installedCard(BuildContext context, ModelRegistryEntry entry);
  // ignore: unused_element
  Widget _catalogTab(BuildContext context);
  // ignore: unused_element
  Widget _modelCard(BuildContext context, ModelSpec spec);
  Future<void> _refreshInstalled();
}

class _ModelManagerPageState extends _ModelManagerStateBase
    with
        _ModelManagerWidgets,
        _ModelManagerActions,
        _ModelManagerCatalogView,
        _ModelManagerInstalledView,
        _ModelManagerHuggingFace {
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

  @override
  Future<void> _refreshInstalled() async {
    final generation = ++_refreshInstalledGeneration;
    final storage = _storage;
    if (storage == null) return;
    final catalog = widget.catalog;
    final found = <String>{};
    for (final spec in catalog) {
      if (generation != _refreshInstalledGeneration) return;
      if (await storage.isInstalled(spec.id)) found.add(spec.id);
    }
    if (generation != _refreshInstalledGeneration) return;
    final registry = _registry;
    if (registry != null) {
      for (final entry in registry.entries) {
        if (!entry.exists) continue;
        final specId = entry.specId ?? entry.id;
        if (catalog.any((spec) => spec.id == specId)) found.add(specId);
        if (catalog.any((spec) => spec.id == entry.id)) {
          found.add(entry.id);
        }
      }
    }
    if (!mounted || generation != _refreshInstalledGeneration) return;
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

  @override
  Widget build(BuildContext context) {
    return Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        PageTitle(
          icon: Icons.memory_rounded,
          title: _l.t(I18nKeys.assistant_models_title),
          subtitle: _l.t(I18nKeys.assistant_models_subtitle),
        ),
        const SizedBox(height: OdeSpace.lg),
        if (_storageError != null)
          EmptyState(
            icon: Icons.folder_off_outlined,
            title: _l.t(I18nKeys.assistant_models_storage_error_title),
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
          title: Text(l10n.t(I18nKeys.assistant_models_title)),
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
