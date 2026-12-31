part of 'model_manager_page.dart';

mixin _ModelManagerWidgets on _ModelManagerStateBase {
  @override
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
  @override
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
                    _l.t(I18nKeys.assistant_models_ram_warning_title),
                    style: theme.titleSmall?.copyWith(
                      fontWeight: FontWeight.w700,
                    ),
                  ),
                  const SizedBox(height: 2),
                  Text(
                    _l.t(I18nKeys.assistant_models_ram_warning_message, {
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

  @override
  Widget _tabSelector(BuildContext context) {
    final tabs = <(String, String, IconData)>[
      ('catalog', I18nKeys.assistant_models_tab_catalog, Icons.apps_rounded),
      ('hf', I18nKeys.assistant_models_tab_hf, Icons.cloud_download_outlined),
      (
        'installed',
        I18nKeys.assistant_models_tab_installed,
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

  @override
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
}

/// Shared progress panel used by catalogue, Hugging Face and installed cards.
class _ModelProgressPanel extends StatelessWidget {
  const _ModelProgressPanel({
    super.key,
    required this.fraction,
    required this.label,
  });

  final double? fraction;
  final String label;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final theme = Theme.of(context).textTheme;
    final percent = fraction == null ? null : (fraction! * 100).round();
    return Container(
      padding: const EdgeInsetsDirectional.fromSTEB(12, 10, 12, 12),
      decoration: BoxDecoration(
        color: c.cardAlt,
        borderRadius: BorderRadius.circular(OdeRadius.md),
        border: Border.all(color: c.line, width: OdeBorder.hairline),
      ),
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.stretch,
        children: [
          Row(
            children: [
              Icon(Icons.downloading_rounded, size: 15, color: c.accent),
              const SizedBox(width: OdeSpace.xs),
              Expanded(
                child: Text(
                  label,
                  style: theme.bodySmall?.copyWith(
                    color: c.text,
                    fontWeight: FontWeight.w600,
                  ),
                ),
              ),
              if (percent != null)
                Text(
                  '$percent%',
                  style: theme.labelSmall?.copyWith(
                    color: c.accent,
                    fontWeight: FontWeight.w700,
                  ),
                ),
            ],
          ),
          const SizedBox(height: 8),
          ClipRRect(
            borderRadius: BorderRadius.circular(OdeRadius.pill),
            child: LinearProgressIndicator(
              value: fraction,
              minHeight: 6,
              backgroundColor: c.line.withValues(alpha: 0.55),
              valueColor: AlwaysStoppedAnimation<Color>(c.accent),
            ),
          ),
        ],
      ),
    );
  }
}
