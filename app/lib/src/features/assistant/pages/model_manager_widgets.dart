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


  @override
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
