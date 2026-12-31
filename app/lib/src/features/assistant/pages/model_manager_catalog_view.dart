part of 'model_manager_page.dart';

mixin _ModelManagerCatalogView on _ModelManagerStateBase {
  @override
  Widget _catalogTab(BuildContext context) {
    final c = context.colors;
    final theme = Theme.of(context).textTheme;
    if (widget.catalog.isEmpty) {
      return EmptyState(
        icon: Icons.inventory_2_outlined,
        title: _l.t(I18nKeys.assistant_models_catalog_empty_title),
        message: _l.t(I18nKeys.assistant_models_catalog_empty_message),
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
                    _l.t(I18nKeys.assistant_models_none_installed),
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

  @override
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

    final lowRam = _ramInsufficient(spec.minRamMb);
    final hasMeta =
        spec.quantization.isNotEmpty ||
        spec.contextLength > 0 ||
        spec.minRamMb > 0 ||
        spec.sizeBytes > 0 ||
        spec.license.isNotEmpty;
    final progressLabel = _l.t(I18nKeys.assistant_models_downloading, {
      'received': _formatSize(received),
      'total': _formatSize(total),
    });

    return SoftCard(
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
                  color: c.accentSoft.withValues(alpha: 0.6),
                  borderRadius: BorderRadius.circular(OdeRadius.sm),
                  border: Border.all(
                    color: c.accent.withValues(alpha: 0.18),
                    width: OdeBorder.hairline,
                  ),
                ),
                child: Icon(Icons.memory_rounded, size: 20, color: c.accent),
              ),
              const SizedBox(width: OdeSpace.md),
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
          if (spec.qualityRank > 0 || hasMeta) ...[
            const SizedBox(height: OdeSpace.sm),
            Wrap(
              spacing: OdeSpace.sm,
              runSpacing: OdeSpace.xs,
              children: [
                if (spec.qualityRank > 0)
                  TypeBadge(
                    _l.t(I18nKeys.assistant_models_rank, {
                      'rank': '${spec.qualityRank}',
                    }),
                    key: ValueKey('rank-${spec.id}'),
                    icon: Icons.emoji_events_outlined,
                    tone: spec.qualityRank == 1 ? c.success : c.accent,
                  ),
                if (spec.quantization.isNotEmpty)
                  TypeBadge(
                    spec.quantization,
                    icon: Icons.tune_rounded,
                    tone: c.accent,
                  ),
                if (spec.contextLength > 0)
                  TypeBadge(
                    '${spec.contextLength} ctx',
                    icon: Icons.visibility_outlined,
                    tone: c.muted,
                  ),
                if (spec.minRamMb > 0)
                  TypeBadge(
                    '${spec.minRamMb} MB RAM',
                    key: ValueKey('ram-${spec.id}'),
                    icon: Icons.memory_rounded,
                    tone: lowRam ? c.warning : c.success,
                  ),
                if (spec.sizeBytes > 0)
                  TypeBadge(
                    _formatSize(spec.sizeBytes),
                    icon: Icons.sd_storage_outlined,
                    tone: c.muted,
                  ),
                if (spec.license.isNotEmpty)
                  TypeBadge(
                    spec.license,
                    icon: Icons.gavel_rounded,
                    tone: c.muted,
                  ),
              ],
            ),
          ],
          if (progress != null) ...[
            const SizedBox(height: OdeSpace.md),
            _ModelProgressPanel(
              key: ValueKey('model-progress-${spec.id}'),
              fraction: fraction,
              label: progressLabel,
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
                        ? _l.t(I18nKeys.assistant_models_downloading_short)
                        : _l.t(I18nKeys.assistant_models_download),
                  ),
                ),
              if (_downloading.contains(spec.id))
                OutlinedButton.icon(
                  key: ValueKey('cancel-${spec.id}'),
                  onPressed: () => _cancelDownload(spec.id),
                  icon: const Icon(Icons.close_rounded, size: 18),
                  label: Text(_l.t(I18nKeys.assistant_models_cancel_download)),
                ),
              if (installed && !active)
                FilledButton.icon(
                  key: ValueKey('use-${spec.id}'),
                  onPressed: busy ? null : () => _activateSpec(spec),
                  icon: const Icon(Icons.offline_bolt_outlined, size: 18),
                  label: Text(_l.t(I18nKeys.assistant_models_use)),
                ),
              if (installed)
                OutlinedButton.icon(
                  key: ValueKey('delete-${spec.id}'),
                  onPressed: busy ? null : () => _deleteSpec(spec),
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
