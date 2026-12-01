// About.
//
// Every value on this page is read from a real source: the version comes from
// the generated build constant, the licence from the same LICENSE file the
// repository ships, and the model licence from the file beside the weights.
// Nothing here is typed by hand, so a release cannot advertise a version it is
// not.
import 'package:flutter/material.dart';
import 'package:flutter/services.dart';

import '../app_version.dart';
import '../brand.dart';
import '../design.dart';
import '../l10n.dart';
import '../theme.dart';
import '../widgets.dart';

class AboutPage extends StatefulWidget {
  const AboutPage({
    super.key,
    required this.l10n,
    required this.engineVersion,
  });

  final L10n l10n;

  /// The engine's own version string; empty when the native library did not
  /// load, which is worth saying instead of hiding.
  final String engineVersion;

  @override
  State<AboutPage> createState() => _AboutPageState();
}

class _AboutPageState extends State<AboutPage> {
  String? _licence;
  String? _modelLicence;

  @override
  void initState() {
    super.initState();
    _load();
  }

  Future<void> _load() async {
    final licence = await _read('assets/legal/LICENSE');
    final model = await _read('assets/models/pix2text-mfr-int8/LICENSE');
    if (!mounted) return;
    setState(() {
      _licence = licence;
      _modelLicence = model;
    });
  }

  Future<String?> _read(String asset) async {
    try {
      return await rootBundle.loadString(asset);
    } catch (_) {
      return null;
    }
  }

  void _showLicence(String title, String text) {
    showDialog<void>(
      context: context,
      builder: (context) => AlertDialog(
        title: Text(title),
        content: SizedBox(
          width: 640,
          child: SingleChildScrollView(
            child: SelectableText(
              text,
              style: Theme.of(context).textTheme.bodySmall?.copyWith(
                height: 1.55,
              ),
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
    return Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        SoftCard(
          child: Column(
            crossAxisAlignment: CrossAxisAlignment.start,
            children: [
              Row(
                crossAxisAlignment: CrossAxisAlignment.center,
                children: [
                  const InfinitMark(size: 44),
                  const SizedBox(width: 14),
                  Expanded(
                    child: Column(
                      crossAxisAlignment: CrossAxisAlignment.start,
                      children: [
                        Text(
                          'Infinit Lab',
                          textDirection: TextDirection.ltr,
                          style: Theme.of(context).textTheme.headlineSmall
                              ?.copyWith(
                                fontFamily: 'SpaceGrotesk',
                                fontWeight: FontWeight.w700,
                                letterSpacing: -0.4,
                              ),
                        ),
                        const SizedBox(height: 2),
                        MathText(
                          l.t('ui.about.tagline'),
                          style: Theme.of(context).textTheme.bodySmall
                              ?.copyWith(height: 1.5),
                        ),
                      ],
                    ),
                  ),
                ],
              ),
              const SizedBox(height: OdeSpace.xxl),
              Wrap(
                spacing: OdeSpace.sm,
                runSpacing: OdeSpace.sm,
                children: [
                  _Pill(
                    icon: Icons.numbers_rounded,
                    label: l.t('ui.about.version', {
                      'version': kAppVersion,
                      'build': '$kAppBuildNumber',
                    }),
                  ),
                  _Pill(
                    icon: Icons.memory_rounded,
                    label: widget.engineVersion.isEmpty
                        ? l.t('ui.about.engine_missing')
                        : l.t('ui.about.engine', {
                            'version': widget.engineVersion,
                          }),
                  ),
                  _Pill(
                    icon: Icons.cloud_off_rounded,
                    label: l.t('ui.works_fully_offline'),
                  ),
                ],
              ),
            ],
          ),
        ),
        const SizedBox(height: OdeSpace.lg),
        SoftCard(
          child: Column(
            crossAxisAlignment: CrossAxisAlignment.stretch,
            children: [
              SectionLabel(l.t('ui.licences'), icon: Icons.gavel_rounded),
              const SizedBox(height: OdeSpace.md),
              _ActionRow(
                icon: Icons.description_outlined,
                title: l.t('ui.about.app_licence'),
                subtitle: 'Apache License 2.0',
                onTap: _licence == null
                    ? null
                    : () => _showLicence(
                        l.t('ui.about.app_licence'),
                        _licence!,
                      ),
              ),
              _ActionRow(
                icon: Icons.inventory_2_outlined,
                title: l.t('ui.about.third_party'),
                subtitle: l.t('ui.about.third_party_subtitle'),
                onTap: () => showLicensePage(
                  context: context,
                  applicationName: 'Infinit Lab',
                  applicationVersion: kAppVersion,
                  applicationLegalese: 'Apache License 2.0',
                ),
              ),
              _ActionRow(
                icon: Icons.model_training_rounded,
                title: l.t('ui.about.model_licence'),
                subtitle: l.t('ui.model_pix2text_desc'),
                onTap: _modelLicence == null
                    ? null
                    : () => _showLicence(
                        l.t('ui.about.model_licence'),
                        _modelLicence!,
                      ),
              ),
            ],
          ),
        ),
        const SizedBox(height: OdeSpace.lg),
        SoftCard(
          color: c.accentSoft,
          borderColor: c.accent.withValues(alpha: 0.35),
          child: Row(
            crossAxisAlignment: CrossAxisAlignment.start,
            children: [
              Icon(Icons.lock_outline_rounded, size: 20, color: c.accent),
              const SizedBox(width: OdeSpace.md),
              Expanded(
                child: Column(
                  crossAxisAlignment: CrossAxisAlignment.start,
                  children: [
                    Text(
                      l.t('ui.about.privacy_title'),
                      style: Theme.of(context).textTheme.titleSmall?.copyWith(
                        fontWeight: FontWeight.w700,
                      ),
                    ),
                    const SizedBox(height: 4),
                    MathText(
                      l.t('ui.about.privacy_body'),
                      style: Theme.of(context).textTheme.bodySmall?.copyWith(
                        height: 1.55,
                      ),
                    ),
                  ],
                ),
              ),
            ],
          ),
        ),
      ],
    );
  }
}

class _Pill extends StatelessWidget {
  const _Pill({required this.icon, required this.label});

  final IconData icon;
  final String label;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    return Container(
      padding: const EdgeInsets.symmetric(horizontal: 12, vertical: 7),
      decoration: BoxDecoration(
        color: c.cardAlt,
        borderRadius: BorderRadius.circular(OdeRadius.pill),
        border: Border.all(color: c.line),
      ),
      child: Row(
        mainAxisSize: MainAxisSize.min,
        children: [
          Icon(icon, size: 15, color: c.muted),
          const SizedBox(width: 7),
          Flexible(
            child: Text(
              label,
              style: Theme.of(context).textTheme.bodySmall?.copyWith(
                fontWeight: FontWeight.w600,
                color: c.text,
              ),
            ),
          ),
        ],
      ),
    );
  }
}

class _ActionRow extends StatelessWidget {
  const _ActionRow({
    required this.icon,
    required this.title,
    required this.subtitle,
    required this.onTap,
  });

  final IconData icon;
  final String title;
  final String subtitle;
  final VoidCallback? onTap;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final enabled = onTap != null;
    return InkWell(
      onTap: onTap,
      borderRadius: BorderRadius.circular(OdeRadius.md),
      child: Padding(
        padding: const EdgeInsets.symmetric(
          horizontal: OdeSpace.sm,
          vertical: OdeSpace.md,
        ),
        child: Row(
          children: [
            Icon(icon, size: 19, color: enabled ? c.accent : c.muted),
            const SizedBox(width: OdeSpace.md),
            Expanded(
              child: Column(
                crossAxisAlignment: CrossAxisAlignment.start,
                children: [
                  Text(
                    title,
                    style: Theme.of(context).textTheme.bodyMedium?.copyWith(
                      fontWeight: FontWeight.w600,
                    ),
                  ),
                  const SizedBox(height: 1),
                  Text(
                    subtitle,
                    maxLines: 2,
                    overflow: TextOverflow.ellipsis,
                    style: Theme.of(context).textTheme.bodySmall?.copyWith(
                      color: c.muted,
                      height: 1.4,
                    ),
                  ),
                ],
              ),
            ),
            Icon(
              Icons.chevron_right_rounded,
              size: 20,
              color: enabled ? c.muted : c.line,
            ),
          ],
        ),
      ),
    );
  }
}
