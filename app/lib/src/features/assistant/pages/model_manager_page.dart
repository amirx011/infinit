import 'package:flutter/material.dart';

import '../../../shared/i18n/l10n.dart';
import '../../../shared/ui/design.dart';
import '../../../shared/ui/theme.dart';
import '../../../shared/widgets/widgets.dart';
import '../catalog/model_catalog.dart';
import '../data/ffi_llm_engine.dart';
import '../data/llm_engine.dart';
import '../data/model_downloader.dart';

/// Lists the curated GGUF catalogue, downloads models with progress, and
/// manages the installed files and the active model selection.
class ModelManagerPage extends StatefulWidget {
  const ModelManagerPage({
    super.key,
    required this.l10n,
    this.catalog = kModelCatalog,
    this.storage,
    this.downloader,
    this.caps,
    this.capsProvider,
    this.activeModelId,
    this.onActiveModelChanged,
  });

  final L10n l10n;
  final List<ModelSpec> catalog;

  /// Injected storage root. When null the page resolves the platform support
  /// directory lazily.
  final ModelStorage? storage;
  final ModelDownloader? downloader;

  /// Fixed device capabilities, mostly for tests and previews.
  final DeviceCaps? caps;
  final Future<DeviceCaps> Function()? capsProvider;
  final String? activeModelId;
  final Future<void> Function(String? id)? onActiveModelChanged;

  @override
  State<ModelManagerPage> createState() => _ModelManagerPageState();
}

class _ModelManagerPageState extends State<ModelManagerPage> {
  ModelStorage? _storage;
  ModelDownloader? _downloader;
  String? _storageError;
  final Set<String> _installed = <String>{};
  final Map<String, ({int received, int? total})> _progress = {};
  final Map<String, String> _errors = {};
  final Set<String> _busy = {};
  String? _active;
  bool _loading = true;

  L10n get _l => widget.l10n;

  @override
  void initState() {
    super.initState();
    _active = widget.activeModelId;
    _bootstrap();
  }

  @override
  void didUpdateWidget(covariant ModelManagerPage oldWidget) {
    super.didUpdateWidget(oldWidget);
    if (widget.activeModelId != oldWidget.activeModelId) {
      _active = widget.activeModelId;
    }
  }

  Future<void> _bootstrap() async {
    try {
      final ModelStorage storage;
      if (widget.storage != null) {
        storage = widget.storage!;
      } else {
        storage = ModelStorage(await ModelStorage.defaultDirectory());
      }
      if (!mounted) return;
      final downloader = widget.downloader ?? ModelDownloader(storage: storage);
      _storage = storage;
      _downloader = downloader;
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
    final found = await storage.installedIds(widget.catalog);
    if (!mounted) return;
    setState(() {
      _installed
        ..clear()
        ..addAll(found);
      _loading = false;
    });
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

  Future<bool> _confirmRam(ModelSpec spec) async {
    final caps = await _resolveCaps();
    final assessment = assessRam(spec, caps);
    if (!assessment.insufficient || !mounted) return true;
    final proceed = await showDialog<bool>(
      context: context,
      builder: (context) {
        final c = context.colors;
        return AlertDialog(
          backgroundColor: c.card,
          title: Text(_l.t('assistant.models.ram_warning_title')),
          content: Text(
            _l.t('assistant.models.ram_warning_message', {
              'required': '${assessment.requiredMb}',
              'available': '${assessment.availableMb}',
            }),
          ),
          actions: [
            TextButton(
              onPressed: () => Navigator.of(context).pop(false),
              child: Text(_l.t('assistant.models.cancel')),
            ),
            FilledButton(
              onPressed: () => Navigator.of(context).pop(true),
              child: Text(_l.t('assistant.models.continue_anyway')),
            ),
          ],
        );
      },
    );
    return proceed ?? false;
  }

  Future<void> _download(ModelSpec spec) async {
    final downloader = _downloader;
    if (downloader == null || _busy.contains(spec.id)) return;
    if (!await _confirmRam(spec)) return;
    if (!mounted) return;
    setState(() {
      _busy.add(spec.id);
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
        _busy.remove(spec.id);
        _progress.remove(spec.id);
      });
    } on ModelDownloadException catch (e) {
      if (!mounted) return;
      setState(() {
        _busy.remove(spec.id);
        _progress.remove(spec.id);
        _errors[spec.id] = e.code;
      });
    } catch (_) {
      if (!mounted) return;
      setState(() {
        _busy.remove(spec.id);
        _progress.remove(spec.id);
        _errors[spec.id] = ModelDownloadException.storageError;
      });
    }
  }

  Future<void> _delete(ModelSpec spec) async {
    final storage = _storage;
    if (storage == null || _busy.contains(spec.id)) return;
    final ok = await showDialog<bool>(
      context: context,
      builder: (context) {
        final c = context.colors;
        return AlertDialog(
          backgroundColor: c.card,
          title: Text(_l.t('assistant.models.delete_confirm_title')),
          content: Text(
            _l.t('assistant.models.delete_confirm_message', {
              'name': spec.name,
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
    await storage.delete(spec.id);
    if (!mounted) return;
    setState(() {
      _installed.remove(spec.id);
      _progress.remove(spec.id);
      _errors.remove(spec.id);
    });
    if (_active == spec.id) {
      setState(() => _active = null);
      await widget.onActiveModelChanged?.call(null);
    }
  }

  Future<void> _activate(ModelSpec spec) async {
    if (!await _confirmRam(spec)) return;
    if (!mounted) return;
    setState(() => _active = spec.id);
    await widget.onActiveModelChanged?.call(spec.id);
  }

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final theme = Theme.of(context).textTheme;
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
        else if (widget.catalog.isEmpty)
          EmptyState(
            icon: Icons.inventory_2_outlined,
            title: _l.t('assistant.models.catalog_empty_title'),
            message: _l.t('assistant.models.catalog_empty_message'),
          )
        else if (_loading)
          const LoadingSkeleton(lines: 4)
        else ...[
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
          for (final spec in widget.catalog) ...[
            _modelCard(context, spec),
            const SizedBox(height: OdeSpace.md),
          ],
        ],
      ],
    );
  }

  Widget _modelCard(BuildContext context, ModelSpec spec) {
    final c = context.colors;
    final theme = Theme.of(context).textTheme;
    final installed = _installed.contains(spec.id);
    final active = _active == spec.id;
    final busy = _busy.contains(spec.id);
    final progress = _progress[spec.id];
    final error = _errors[spec.id];
    final total = progress?.total ?? spec.sizeBytes;
    final received = progress?.received ?? 0;
    final fraction = total > 0 ? (received / total).clamp(0.0, 1.0) : null;

    String sizeLabel(int bytes) {
      final mb = bytes / (1024 * 1024);
      return '${mb.toStringAsFixed(mb >= 100 ? 0 : 1)} MB';
    }

    final meta = <String>[
      if (spec.quantization.isNotEmpty) spec.quantization,
      if (spec.contextLength > 0) '${spec.contextLength} ctx',
      if (spec.minRamMb > 0) '${spec.minRamMb} MB RAM',
      if (spec.sizeBytes > 0) sizeLabel(spec.sizeBytes),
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
                'received': sizeLabel(received),
                'total': sizeLabel(total),
              }),
              style: theme.bodySmall,
            ),
          ],
          if (error != null) ...[
            const SizedBox(height: OdeSpace.md),
            Row(
              crossAxisAlignment: CrossAxisAlignment.start,
              children: [
                Icon(Icons.error_outline_rounded, size: 18, color: c.warning),
                const SizedBox(width: OdeSpace.sm),
                Expanded(
                  child: Text(
                    _l.t(error),
                    style: theme.bodySmall?.copyWith(color: c.warning),
                  ),
                ),
              ],
            ),
          ],
          const SizedBox(height: OdeSpace.md),
          Wrap(
            spacing: OdeSpace.sm,
            runSpacing: OdeSpace.sm,
            children: [
              if (!installed)
                FilledButton.icon(
                  onPressed: busy ? null : () => _download(spec),
                  icon: Icon(Icons.download_rounded, size: 18),
                  label: Text(
                    busy
                        ? _l.t('assistant.models.downloading_short')
                        : _l.t('assistant.models.download'),
                  ),
                ),
              if (installed && !active)
                FilledButton.icon(
                  onPressed: busy ? null : () => _activate(spec),
                  icon: const Icon(Icons.offline_bolt_outlined, size: 18),
                  label: Text(_l.t('assistant.models.use')),
                ),
              if (installed)
                OutlinedButton.icon(
                  onPressed: busy ? null : () => _delete(spec),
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

/// Opens the model manager as a routed page; used by Settings and by the
/// assistant's empty state CTA.
Future<void> showModelManagerPage(
  BuildContext context, {
  required L10n l10n,
  List<ModelSpec> catalog = kModelCatalog,
  ModelStorage? storage,
  ModelDownloader? downloader,
  DeviceCaps? caps,
  Future<DeviceCaps> Function()? capsProvider,
  String? activeModelId,
  Future<void> Function(String? id)? onActiveModelChanged,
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
                    caps: caps,
                    capsProvider: capsProvider,
                    activeModelId: activeModelId,
                    onActiveModelChanged: onActiveModelChanged,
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
