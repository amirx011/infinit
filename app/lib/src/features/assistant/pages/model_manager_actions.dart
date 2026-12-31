part of 'model_manager_page.dart';

mixin _ModelManagerActions on _ModelManagerStateBase {
  @override
  Future<void> _openLicenseTerms(ModelSpec spec) async {
    final url = spec.licenseTermsUrl;
    if (url == null) return;
    final open = widget.openExternalUrl ?? ExternalUrl.open;
    final ok = await open(url);
    if (!ok && mounted) {
      ScaffoldMessenger.maybeOf(context)?.showSnackBar(
        SnackBar(content: Text(_l.t(I18nKeys.assistant_models_license_link_failed))),
      );
    }
  }

  @override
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
                  _l.t(I18nKeys.assistant_models_license_notice, {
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
              label: Text(_l.t(I18nKeys.assistant_models_license_terms)),
            ),
        ],
      ),
    );
  }

  @override
  String _formatSize(int bytes) {
    final mb = bytes / (1024 * 1024);
    return '${mb.toStringAsFixed(mb >= 100 ? 0 : 1)} MB';
  }

  @override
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

  @override
  bool _isCatalogInstalled(ModelSpec spec) =>
      _installed.contains(spec.id) ||
      (_registry?.entry(spec.id)?.exists ?? false);

  @override
  void _cancelDownload(String id) {
    (_downloader?.cancelDownload(id) ?? false) ||
        (_hfDownloader?.cancelDownload(id) ?? false);
  }

  @override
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

  @override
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
          SnackBar(content: Text(_l.t(I18nKeys.assistant_models_download_cancelled))),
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

  @override
  Future<void> _deleteEntry(ModelRegistryEntry entry) async {
    final storage = _storage;
    if (storage == null || _busy.contains(entry.id)) return;
    final ok = await showDialog<bool>(
      context: context,
      builder: (context) {
        final c = context.colors;
        return AlertDialog(
          backgroundColor: c.card,
          title: Text(_l.t(I18nKeys.assistant_models_delete_confirm_title)),
          content: Text(
            _l.t(I18nKeys.assistant_models_delete_confirm_message, {
              'name': entry.name,
            }),
          ),
          actions: [
            TextButton(
              onPressed: () => Navigator.of(context).pop(false),
              child: Text(_l.t(I18nKeys.assistant_models_cancel)),
            ),
            FilledButton(
              style: FilledButton.styleFrom(
                backgroundColor: c.warning,
                foregroundColor: c.card,
              ),
              onPressed: () => Navigator.of(context).pop(true),
              child: Text(_l.t(I18nKeys.assistant_models_delete)),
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

  @override
  Future<void> _deleteSpec(ModelSpec spec) =>
      _deleteEntry(_registry?.entry(spec.id) ?? _entryFromSpec(spec));

  @override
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

  @override
  Future<void> _activateSpec(ModelSpec spec) =>
      _activateEntry(_registry?.entry(spec.id) ?? _entryFromSpec(spec));

  @override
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

  @override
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

  @override
  void _onImportProgress(int received, int? total) {
    if (!mounted) return;
    setState(() {
      _importProgress = (
        received: received,
        total: total == null || total <= 0 ? null : total,
      );
    });
  }

  @override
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

  @override
  Future<void> _importFile({required bool copy}) async {
    final importer = _importer;
    if (importer == null || _importBusy) return;
    await _runImport(
      () => importer.pickAndImport(copy: copy, onProgress: _onImportProgress),
    );
  }

  @override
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
}
