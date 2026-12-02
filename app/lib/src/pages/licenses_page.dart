// Licences.
//
// One page lists what actually ships in the build: the application licence
// read from the repository LICENSE, the bundled fonts, every recognition model
// in the catalogue with its licence, and the Flutter/Dart packages themselves.
// Nothing is fetched; every text comes from an asset or the package registry.
import 'package:flutter/material.dart';
import 'package:flutter/services.dart';

import '../design.dart';
import '../l10n.dart';
import '../recognition/model_store.dart';
import '../theme.dart';
import '../widgets.dart';

class LicencesPage extends StatefulWidget {
  const LicencesPage({super.key, required this.l10n});

  final L10n l10n;

  @override
  State<LicencesPage> createState() => _LicencesPageState();
}

class _LicencesPageState extends State<LicencesPage> {
  String? _appLicence;
  final Map<String, String> _modelLicences = {};

  @override
  void initState() {
    super.initState();
    _load();
  }

  Future<void> _load() async {
    final app = await _read('assets/legal/LICENSE');
    final models = <String, String>{};
    for (final model in kModelCatalog.where((model) => model.bundled)) {
      final text = await _read('assets/models/${model.id}/LICENSE');
      if (text != null) models[model.id] = text;
    }
    if (!mounted) return;
    setState(() {
      _appLicence = app;
      _modelLicences.addAll(models);
    });
  }

  Future<String?> _read(String asset) async {
    try {
      return await rootBundle.loadString(asset);
    } catch (_) {
      return null;
    }
  }

  void _show(String title, String text) {
    showDialog<void>(
      context: context,
      builder: (context) => AlertDialog(
        title: Text(title),
        content: SizedBox(
          width: 640,
          child: SingleChildScrollView(
            child: SelectableText(
              text,
              style: Theme.of(context).textTheme.bodySmall
                  ?.copyWith(height: 1.55),
            ),
          ),
        ),
        actions: [
          TextButton(
            onPressed: () => Navigator.of(context).pop(),
            child: Text(widget.l10n.t('ui.close')),
          ),
        ],
      ),
    );
  }

  @override
  Widget build(BuildContext context) {
    final l = widget.l10n;
    final c = context.colors;
    final theme = Theme.of(context).textTheme;
    return Scaffold(
      appBar: AppBar(title: Text(l.t('ui.licences_page_title'))),
      body: Container(
        decoration: pageBackground(c),
        child: SafeArea(
          child: Center(
            child: ConstrainedBox(
              constraints: const BoxConstraints(maxWidth: 760),
              child: ListView(
                padding: const EdgeInsets.fromLTRB(20, 20, 20, 40),
                children: [
                  Text(
                    l.t('ui.licences_subtitle'),
                    style: theme.bodyMedium?.copyWith(color: c.muted),
                  ),
                  const SizedBox(height: OdeSpace.lg),
                  _card(
                    icon: Icons.balance_rounded,
                    title: l.t('ui.licences_app'),
                    child: Row(
                      children: [
                        Expanded(
                          child: Text(
                            'Infinit Lab · Apache License 2.0',
                            style: theme.bodyMedium,
                          ),
                        ),
                        if (_appLicence != null)
                          TextButton(
                            onPressed: () => _show(
                              l.t('ui.about.app_licence'),
                              _appLicence!,
                            ),
                            child: Text(l.t('ui.licences_view')),
                          ),
                      ],
                    ),
                  ),
                  const SizedBox(height: OdeSpace.md),
                  _card(
                    icon: Icons.text_fields_rounded,
                    title: l.t('ui.licences_fonts'),
                    child: Column(
                      crossAxisAlignment: CrossAxisAlignment.start,
                      children: [
                        _row('Vazirmatn', 'SIL OFL 1.1'),
                        const SizedBox(height: 6),
                        _row('Space Grotesk', 'SIL OFL 1.1'),
                        const SizedBox(height: OdeSpace.sm),
                        Text(
                          l.t('ui.licences_font_note'),
                          style: theme.bodySmall?.copyWith(color: c.muted),
                        ),
                      ],
                    ),
                  ),
                  const SizedBox(height: OdeSpace.md),
                  _card(
                    icon: Icons.memory_rounded,
                    title: l.t('ui.licences_models'),
                    child: Column(
                      crossAxisAlignment: CrossAxisAlignment.start,
                      children: [
                        for (var i = 0; i < kModelCatalog.length; i++) ...[
                          if (i > 0)
                            Divider(color: c.line, height: OdeSpace.xxl),
                          _modelRow(context, kModelCatalog[i]),
                        ],
                      ],
                    ),
                  ),
                  const SizedBox(height: OdeSpace.md),
                  _card(
                    icon: Icons.inventory_2_outlined,
                    title: l.t('ui.licences_packages'),
                    child: Column(
                      crossAxisAlignment: CrossAxisAlignment.start,
                      children: [
                        Text(
                          l.t('ui.licences_packages_subtitle'),
                          style: theme.bodySmall?.copyWith(color: c.muted),
                        ),
                        const SizedBox(height: OdeSpace.sm),
                        OutlinedButton.icon(
                          onPressed: () => showLicensePage(
                            context: context,
                            applicationName: 'Infinit Lab',
                          ),
                          icon: const Icon(Icons.article_outlined, size: 18),
                          label: Text(l.t('ui.licences_view')),
                        ),
                      ],
                    ),
                  ),
                  const SizedBox(height: OdeSpace.lg),
                  Row(
                    children: [
                      Icon(
                        Icons.lock_outline_rounded,
                        size: 16,
                        color: c.muted,
                      ),
                      const SizedBox(width: OdeSpace.sm),
                      Expanded(
                        child: Text(
                          l.t('ui.licences_offline'),
                          style: theme.bodySmall?.copyWith(color: c.muted),
                        ),
                      ),
                    ],
                  ),
                ],
              ),
            ),
          ),
        ),
      ),
    );
  }

  Widget _card({
    required IconData icon,
    required String title,
    required Widget child,
  }) {
    final c = context.colors;
    return SoftCard(
      padding: const EdgeInsets.all(OdeSpace.lg),
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          Row(
            children: [
              Icon(icon, size: 18, color: c.accent),
              const SizedBox(width: OdeSpace.sm),
              Text(
                title,
                style: Theme.of(context).textTheme.titleSmall
                    ?.copyWith(fontWeight: FontWeight.w700),
              ),
            ],
          ),
          const SizedBox(height: OdeSpace.md),
          child,
        ],
      ),
    );
  }

  Widget _row(String name, String licence) {
    final theme = Theme.of(context).textTheme;
    return Row(
      children: [
        Expanded(child: Text(name, style: theme.bodyMedium)),
        TypeBadge(licence, icon: Icons.verified_outlined),
      ],
    );
  }

  Widget _modelRow(BuildContext context, ModelPackage model) {
    final l = widget.l10n;
    final theme = Theme.of(context).textTheme;
    final c = context.colors;
    final licenceText = _modelLicences[model.id];
    final stated = model.license.trim();
    final verified =
        stated.isNotEmpty &&
        !stated.toLowerCase().contains('unknown') &&
        !stated.toLowerCase().contains('check');
    return Column(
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
                    model.name,
                    style: theme.bodyMedium?.copyWith(
                      fontWeight: FontWeight.w600,
                    ),
                  ),
                  const SizedBox(height: 2),
                  Text(
                    '${model.family} · ${model.sizeMb} MB',
                    style: theme.bodySmall?.copyWith(color: c.muted),
                  ),
                ],
              ),
            ),
            const SizedBox(width: OdeSpace.sm),
            TypeBadge(
              model.bundled
                  ? l.t('ui.licences_bundled')
                  : l.t('ui.licences_optional'),
              icon: model.bundled
                  ? Icons.inventory_2_outlined
                  : Icons.download_rounded,
            ),
          ],
        ),
        const SizedBox(height: 6),
        Row(
          children: [
            Expanded(
              child: Text(
                verified ? stated : l.t('ui.model_license_unknown_value'),
                style: theme.bodySmall?.copyWith(
                  color: verified ? c.text : c.warning,
                ),
              ),
            ),
            if (licenceText != null)
              TextButton(
                onPressed: () => _show(model.name, licenceText),
                child: Text(l.t('ui.licences_view')),
              ),
          ],
        ),
      ],
    );
  }
}
