// About.
//
// Every value on this page is read from a real source: the version comes from
// the generated build constant and the engine version from the loaded native
// library. Nothing here is typed by hand, so a release cannot advertise a
// version it is not.  Licence texts live in Settings, not here.
import 'package:flutter/material.dart';

import '../../../app_version.dart';
import '../../../shared/ui/brand.dart';
import '../../../shared/ui/design.dart';
import '../../../shared/i18n/l10n.dart';
import '../../../shared/ui/theme.dart';
import '../../../shared/widgets/widgets.dart';
import 'package:infinit/src/shared/i18n/i18n_keys.g.dart';

class AboutPage extends StatefulWidget {
  const AboutPage({super.key, required this.l10n, required this.engineVersion});

  final L10n l10n;

  /// The engine's own version string; empty when the native library did not
  /// load, which is worth saying instead of hiding.
  final String engineVersion;

  @override
  State<AboutPage> createState() => _AboutPageState();
}

class _AboutPageState extends State<AboutPage> {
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
                  Container(
                    padding: const EdgeInsets.all(6),
                    decoration: BoxDecoration(
                      color: c.accentSoft,
                      borderRadius: BorderRadius.circular(OdeRadius.md),
                      border: Border.all(
                        color: c.accent.withValues(alpha: 0.28),
                        width: OdeBorder.hairline,
                      ),
                    ),
                    child: const InfinitMark(size: 40),
                  ),
                  const SizedBox(width: 14),
                  Expanded(
                    child: Column(
                      crossAxisAlignment: CrossAxisAlignment.start,
                      children: [
                        Text(
                          'infinit',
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
                          l.t(I18nKeys.ui_about_tagline),
                          style: Theme.of(context).textTheme.bodySmall
                              ?.copyWith(height: 1.5),
                        ),
                      ],
                    ),
                  ),
                ],
              ),
              const SizedBox(height: OdeSpace.lg),
              Divider(height: 1, color: c.line),
              const SizedBox(height: OdeSpace.lg),
              Wrap(
                spacing: OdeSpace.sm,
                runSpacing: OdeSpace.sm,
                children: [
                  _Pill(
                    icon: Icons.numbers_rounded,
                    label: l.t(I18nKeys.ui_about_version, {
                      'version': kAppVersion,
                      'build': '$kAppBuildNumber',
                    }),
                  ),
                  _Pill(
                    icon: Icons.memory_rounded,
                    label: widget.engineVersion.isEmpty
                        ? l.t(I18nKeys.ui_about_engine_missing)
                        : l.t(I18nKeys.ui_about_engine, {
                            'version': widget.engineVersion,
                          }),
                  ),
                  _Pill(
                    icon: Icons.cloud_off_rounded,
                    label: l.t(I18nKeys.ui_works_fully_offline),
                  ),
                ],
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
              Container(
                width: 34,
                height: 34,
                decoration: BoxDecoration(
                  color: c.card,
                  borderRadius: BorderRadius.circular(OdeRadius.sm),
                  border: Border.all(
                    color: c.accent.withValues(alpha: 0.28),
                    width: OdeBorder.hairline,
                  ),
                ),
                child: Icon(
                  Icons.lock_outline_rounded,
                  size: 18,
                  color: c.accent,
                ),
              ),
              const SizedBox(width: OdeSpace.md),
              Expanded(
                child: Column(
                  crossAxisAlignment: CrossAxisAlignment.start,
                  children: [
                    Text(
                      l.t(I18nKeys.ui_about_privacy_title),
                      style: Theme.of(context).textTheme.titleSmall
                          ?.copyWith(fontWeight: FontWeight.w700),
                    ),
                    const SizedBox(height: 4),
                    MathText(
                      l.t(I18nKeys.ui_about_privacy_body),
                      style: Theme.of(context).textTheme.bodySmall
                          ?.copyWith(height: 1.55),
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
      padding: const EdgeInsetsDirectional.fromSTEB(6, 5, 12, 5),
      decoration: BoxDecoration(
        color: c.cardAlt,
        borderRadius: BorderRadius.circular(OdeRadius.pill),
        border: Border.all(color: c.line, width: OdeBorder.hairline),
      ),
      child: Row(
        mainAxisSize: MainAxisSize.min,
        children: [
          Container(
            width: 24,
            height: 24,
            decoration: BoxDecoration(
              color: c.accentSoft,
              shape: BoxShape.circle,
            ),
            child: Icon(icon, size: 13, color: c.accent),
          ),
          const SizedBox(width: 7),
          Flexible(
            child: Text(
              label,
              style: Theme.of(context).textTheme.bodySmall
                  ?.copyWith(fontWeight: FontWeight.w600, color: c.text),
            ),
          ),
        ],
      ),
    );
  }
}
