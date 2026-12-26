part of 'model_manager_page.dart';

mixin _ModelManagerCatalogView on _ModelManagerStateBase {
  @override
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

}
