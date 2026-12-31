part of 'model_manager_page.dart';

mixin _ModelManagerInstalledView on _ModelManagerStateBase {
  @override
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
                _l.t(I18nKeys.assistant_import_title),
                style: theme.titleMedium?.copyWith(fontWeight: FontWeight.w700),
              ),
              const SizedBox(height: OdeSpace.xs),
              Text(_l.t(I18nKeys.assistant_import_subtitle), style: theme.bodySmall),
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
                      label: Text(_l.t(I18nKeys.assistant_import_import)),
                    )
                  else ...[
                    FilledButton.icon(
                      key: const ValueKey('import-link'),
                      onPressed: _importBusy
                          ? null
                          : () => _importFile(copy: false),
                      icon: const Icon(Icons.link_rounded, size: 18),
                      label: Text(_l.t(I18nKeys.assistant_import_link)),
                    ),
                    OutlinedButton.icon(
                      key: const ValueKey('import-copy'),
                      onPressed: _importBusy
                          ? null
                          : () => _importFile(copy: true),
                      icon: const Icon(Icons.file_copy_outlined, size: 18),
                      label: Text(_l.t(I18nKeys.assistant_import_copy)),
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
                Text(_l.t(I18nKeys.assistant_import_copying), style: theme.bodySmall),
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
                    _l.t(I18nKeys.assistant_models_none_installed_import),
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

  @override
  String _sourceKey(ModelRegistryEntry entry) => switch (entry.source) {
    ModelSource.catalog => I18nKeys.assistant_models_source_catalog,
    ModelSource.huggingFace => I18nKeys.assistant_models_source_hf,
    _ => I18nKeys.assistant_models_source_local,
  };

  @override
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
    final lowRam = _ramInsufficient(entry.minRamMb);
    return SoftCard(
      color: missing ? c.cardAlt : null,
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          Row(
            crossAxisAlignment: CrossAxisAlignment.start,
            children: [
              Container(
                width: 40,
                height: 40,
                decoration: BoxDecoration(
                  color: (missing ? c.warning : c.accent).withValues(
                    alpha: 0.12,
                  ),
                  borderRadius: BorderRadius.circular(OdeRadius.sm),
                  border: Border.all(
                    color: (missing ? c.warning : c.accent).withValues(
                      alpha: 0.22,
                    ),
                    width: OdeBorder.hairline,
                  ),
                ),
                child: Icon(
                  missing
                      ? Icons.broken_image_outlined
                      : Icons.sd_storage_outlined,
                  size: 20,
                  color: missing ? c.warning : c.accent,
                ),
              ),
              const SizedBox(width: OdeSpace.md),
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
                    if (entry.filename.isNotEmpty) ...[
                      const SizedBox(height: 2),
                      Text(
                        entry.filename,
                        style: theme.bodySmall?.copyWith(color: c.muted),
                        maxLines: 1,
                        overflow: TextOverflow.ellipsis,
                      ),
                    ],
                  ],
                ),
              ),
              const SizedBox(width: OdeSpace.sm),
              if (active)
                Chip(
                  avatar: Icon(
                    Icons.check_circle_rounded,
                    size: 18,
                    color: c.success,
                  ),
                  label: Text(_l.t(I18nKeys.assistant_models_active)),
                ),
            ],
          ),
          const SizedBox(height: OdeSpace.sm),
          Wrap(
            spacing: OdeSpace.sm,
            runSpacing: OdeSpace.xs,
            children: [
              TypeBadge(
                _l.t(_sourceKey(entry)),
                icon: Icons.source_outlined,
                tone: c.accent,
              ),
              if (entry.quantization.isNotEmpty)
                TypeBadge(
                  entry.quantization,
                  icon: Icons.tune_rounded,
                  tone: c.muted,
                ),
              TypeBadge(
                '${entry.overrides.nCtx} ctx',
                icon: Icons.visibility_outlined,
                tone: c.muted,
              ),
              if (entry.minRamMb > 0)
                TypeBadge(
                  '${entry.minRamMb} MB RAM',
                  icon: Icons.memory_rounded,
                  tone: lowRam ? c.warning : c.success,
                ),
              if (entry.sizeBytes > 0)
                TypeBadge(
                  _formatSize(entry.sizeBytes),
                  icon: Icons.sd_storage_outlined,
                  tone: c.muted,
                ),
              if (entry.license.isNotEmpty)
                TypeBadge(
                  entry.license,
                  icon: Icons.gavel_rounded,
                  tone: c.muted,
                ),
              if (missing)
                TypeBadge(
                  _l.t(I18nKeys.assistant_models_missing_file),
                  tone: c.warning,
                  icon: Icons.broken_image_outlined,
                ),
            ],
          ),
          if (progress != null) ...[
            const SizedBox(height: OdeSpace.md),
            _ModelProgressPanel(
              fraction: fraction,
              label: _l.t(I18nKeys.assistant_import_copying),
            ),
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
                  label: Text(_l.t(I18nKeys.assistant_models_relocate)),
                ),
              if (!missing && !active)
                FilledButton.icon(
                  key: ValueKey('installed-use-${entry.id}'),
                  onPressed: busy ? null : () => _activateEntry(entry),
                  icon: const Icon(Icons.offline_bolt_outlined, size: 18),
                  label: Text(_l.t(I18nKeys.assistant_models_use)),
                ),
              OutlinedButton.icon(
                key: ValueKey('model-settings-${entry.id}'),
                onPressed: busy ? null : () => _openEntrySettings(entry),
                icon: const Icon(Icons.tune_rounded, size: 18),
                label: Text(_l.t(I18nKeys.assistant_models_settings)),
              ),
              OutlinedButton.icon(
                key: ValueKey('installed-delete-${entry.id}'),
                onPressed: busy ? null : () => _deleteEntry(entry),
                icon: const Icon(Icons.delete_outline_rounded, size: 18),
                label: Text(_l.t(I18nKeys.assistant_models_delete)),
              ),
            ],
          ),
        ],
      ),
    );
  }
}
