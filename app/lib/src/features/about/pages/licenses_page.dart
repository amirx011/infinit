// Licences.
//
// One page lists what actually ships in the build: the application licence
// read from the repository LICENSE, the bundled fonts, the native-component
// notices and the Flutter/Dart packages themselves. Nothing is fetched; every
// text comes from an asset or the package registry.
import 'package:flutter/material.dart';
import 'package:flutter/services.dart';

import '../../../shared/ui/design.dart';
import '../../../shared/i18n/l10n.dart';
import '../../../shared/ui/theme.dart';
import '../../../shared/widgets/widgets.dart';

class LicencesPage extends StatefulWidget {
  const LicencesPage({super.key, required this.l10n});

  final L10n l10n;

  @override
  State<LicencesPage> createState() => _LicencesPageState();
}

class _LicencesPageState extends State<LicencesPage> {
  String? _appLicence;
  String? _fontLicence;
  String? _studyNotices;
  String? _nativeNotices;

  @override
  void initState() {
    super.initState();
    _load();
  }

  Future<void> _load() async {
    final app = await _read('assets/legal/LICENSE');
    final font = await _read('assets/legal/OFL-1.1.txt');
    final study = await _read('assets/legal/STUDY_NOTICES.txt');
    final native = await _read('assets/legal/NATIVE_NOTICES.txt');
    if (!mounted) return;
    setState(() {
      _appLicence = app;
      _fontLicence = font;
      _studyNotices = study;
      _nativeNotices = native;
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
                            'infinit · Apache License 2.0',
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
                        Row(
                          children: [
                            Expanded(
                              child: _row('Space Grotesk', 'SIL OFL 1.1'),
                            ),
                            if (_fontLicence != null)
                              TextButton(
                                onPressed: () => _show(
                                  l.t('ui.licences_fonts'),
                                  _fontLicence!,
                                ),
                                child: Text(l.t('ui.licences_view')),
                              ),
                          ],
                        ),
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
                    icon: Icons.menu_book_outlined,
                    title: l.t('ui.licences_study'),
                    child: Column(
                      crossAxisAlignment: CrossAxisAlignment.start,
                      children: [
                        Row(
                          children: [
                            Expanded(
                              child: Text(
                                'three.js · React · htm',
                                style: theme.bodyMedium,
                              ),
                            ),
                            if (_studyNotices != null)
                              TextButton(
                                onPressed: () => _show(
                                  l.t('ui.licences_study_notice'),
                                  _studyNotices!,
                                ),
                                child: Text(l.t('ui.licences_view')),
                              ),
                          ],
                        ),
                        const SizedBox(height: OdeSpace.sm),
                        Text(
                          l.t('ui.licences_study_note'),
                          style: theme.bodySmall?.copyWith(color: c.muted),
                        ),
                      ],
                    ),
                  ),
                  const SizedBox(height: OdeSpace.md),
                  _card(
                    icon: Icons.memory_rounded,
                    title: l.t('ui.licences_native'),
                    child: Column(
                      crossAxisAlignment: CrossAxisAlignment.start,
                      children: [
                        Row(
                          children: [
                            Expanded(
                              child: Text(
                                'llama.cpp · ggml · ONNX Runtime · stb · OpenCV',
                                style: theme.bodyMedium,
                              ),
                            ),
                            if (_nativeNotices != null)
                              TextButton(
                                onPressed: () => _show(
                                  l.t('ui.licences_native'),
                                  _nativeNotices!,
                                ),
                                child: Text(l.t('ui.licences_view')),
                              ),
                          ],
                        ),
                        const SizedBox(height: OdeSpace.sm),
                        Text(
                          l.t('ui.licences_native_note'),
                          style: theme.bodySmall?.copyWith(color: c.muted),
                        ),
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
                            applicationName: 'infinit',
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
}
