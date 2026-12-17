part of '../../main.dart';

/// The infinit mark: the same artwork as the launcher icon, tinted with the
/// active palette. Using the real drawing instead of a tiny hand-built path
/// keeps the loops and the 0/1 counters smooth at header sizes.
class _Header extends StatelessWidget {
  const _Header({
    required this.l10n,
    required this.title,
    required this.isHome,
    required this.onMenu,
    required this.onBack,
    required this.onSearch,
    required this.onSettings,
    required this.onShortcuts,
  });

  final L10n l10n;

  /// The current screen's name. The brand mark is only on Home; inner screens
  /// show where the reader is, so the title is the way back marker.
  final String title;
  final bool isHome;
  final VoidCallback onMenu;
  final VoidCallback? onBack;
  final VoidCallback onSearch;
  final VoidCallback onSettings;
  final VoidCallback? onShortcuts;

  @override
  Widget build(BuildContext context) {
    return LayoutBuilder(
      builder: (context, constraints) {
        final compact = constraints.maxWidth < 700;
        final showPalette = constraints.maxWidth >= 880;
        final c = context.colors;
        return DecoratedBox(
          decoration: BoxDecoration(
            color: c.card.withValues(alpha: 0.86),
            borderRadius: BorderRadius.circular(16),
            border: Border.all(color: c.line),
          ),
          child: SizedBox(
            height: 48,
            child: Padding(
              padding: const EdgeInsets.symmetric(horizontal: 2),
              child: Row(
                children: [
                  _RoundIconButton(
                    tooltip: l10n.t('ui.open_menu'),
                    icon: Icons.menu_rounded,
                    onPressed: onMenu,
                  ),
                  if (onBack != null) ...[
                    const SizedBox(width: 2),
                    _RoundIconButton(
                      tooltip: l10n.t('ui.back'),
                      icon: Icons.arrow_back_rounded,
                      mirror: true,
                      onPressed: onBack!,
                    ),
                  ],
                  const SizedBox(width: 4),
                  Expanded(
                    child: Align(
                      alignment: AlignmentDirectional.centerStart,
                      child: isHome
                          // The mark and the wordmark are one lockup, so their
                          // order and orientation stay the same in every
                          // language: mark, then "infinit".
                          ? Directionality(
                              textDirection: TextDirection.ltr,
                              child: Row(
                                mainAxisSize: MainAxisSize.min,
                                children: [
                                  InfinitMark(size: compact ? 22 : 26),
                                  SizedBox(width: compact ? 6 : 9),
                                  Flexible(
                                    child: Text(
                                      title,
                                      maxLines: 1,
                                      overflow: TextOverflow.ellipsis,
                                      style: Theme.of(context)
                                          .textTheme
                                          .titleLarge
                                          ?.copyWith(
                                            fontFamily: 'SpaceGrotesk',
                                            fontSize: compact ? 17 : 20,
                                            fontWeight: FontWeight.w700,
                                            letterSpacing: -0.4,
                                          ),
                                    ),
                                  ),
                                ],
                              ),
                            )
                          : Text(
                              title,
                              maxLines: 1,
                              overflow: TextOverflow.ellipsis,
                              style: Theme.of(context).textTheme.titleLarge
                                  ?.copyWith(
                                    fontFamily: 'Vazirmatn',
                                    fontSize: 15,
                                    fontWeight: FontWeight.w700,
                                    letterSpacing: -0.2,
                                  ),
                            ),
                    ),
                  ),
                  if (showPalette) ...[
                    const SizedBox(width: 16),
                    Expanded(
                      child: Align(
                        alignment: AlignmentDirectional.centerEnd,
                        child: _HeaderSearch(l10n: l10n, onTap: onSearch),
                      ),
                    ),
                  ],
                  if (onShortcuts != null && !compact) ...[
                    const SizedBox(width: 4),
                    _RoundIconButton(
                      tooltip: l10n.t('ui.keyboard_shortcuts'),
                      icon: Icons.keyboard_alt_outlined,
                      onPressed: onShortcuts!,
                    ),
                  ],
                  // The palette field already is the search on wide screens.
                  if (!showPalette) ...[
                    const SizedBox(width: 2),
                    _RoundIconButton(
                      tooltip: _isMobilePlatform
                          ? l10n.t('ui.search_modules')
                          : l10n.t('ui.search_modules_ctrl_k'),
                      icon: Icons.search_rounded,
                      onPressed: onSearch,
                    ),
                  ],
                  // A phone has room for the page name, search and one action.
                  // Settings stays in the drawer, one clearly labelled tap away.
                  // Below 360 dp the brand needs that room more than the gear does.
                  if (!compact ||
                      (isHome && MediaQuery.sizeOf(context).width >= 360)) ...[
                    const SizedBox(width: 2),
                    _RoundIconButton(
                      tooltip: l10n.t('ui.settings_ctrl'),
                      icon: Icons.settings_rounded,
                      onPressed: onSettings,
                    ),
                  ],
                ],
              ),
            ),
          ),
        );
      },
    );
  }
}

/// The command-palette field in the desktop header. It is a button, not an
/// input: typing belongs in the palette's own search box, which owns focus,
/// history and keyboard navigation.
class _HeaderSearch extends StatelessWidget {
  const _HeaderSearch({required this.l10n, required this.onTap});

  final L10n l10n;
  final VoidCallback onTap;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    return Semantics(
      button: true,
      label: l10n.t('ui.search_modules_ctrl_k'),
      child: Material(
        color: c.cardAlt,
        borderRadius: BorderRadius.circular(9),
        child: InkWell(
          onTap: onTap,
          borderRadius: BorderRadius.circular(9),
          child: Container(
            constraints: const BoxConstraints(maxWidth: 320),
            padding: const EdgeInsetsDirectional.fromSTEB(9, 6, 6, 6),
            decoration: BoxDecoration(
              borderRadius: BorderRadius.circular(9),
              border: Border.all(color: c.line),
            ),
            child: Row(
              children: [
                Icon(Icons.search_rounded, size: 15, color: c.muted),
                const SizedBox(width: 7),
                Expanded(
                  child: Text(
                    l10n.t('ui.search_modules_2'),
                    maxLines: 1,
                    overflow: TextOverflow.ellipsis,
                    style: TextStyle(
                      fontFamily: 'Vazirmatn',
                      fontSize: 12,
                      color: c.muted,
                    ),
                  ),
                ),
                Container(
                  padding: const EdgeInsets.symmetric(
                    horizontal: 5,
                    vertical: 1,
                  ),
                  decoration: BoxDecoration(
                    color: c.card,
                    borderRadius: BorderRadius.circular(5),
                    border: Border.all(color: c.line),
                  ),
                  child: Text(
                    'Ctrl K',
                    textDirection: TextDirection.ltr,
                    style: TextStyle(
                      fontFamily: 'SpaceGrotesk',
                      fontSize: 9.5,
                      fontWeight: FontWeight.w600,
                      color: c.muted,
                    ),
                  ),
                ),
              ],
            ),
          ),
        ),
      ),
    );
  }
}

/// One keycap + description row inside the shortcut sheet and the settings page.
class _ShortcutLine extends StatelessWidget {
  const _ShortcutLine({required this.keys, required this.label});

  final List<String> keys;
  final String label;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    return Row(
      children: [
        for (final key in keys) ...[
          Container(
            padding: const EdgeInsets.symmetric(horizontal: 8, vertical: 4),
            decoration: BoxDecoration(
              color: c.card,
              borderRadius: BorderRadius.circular(7),
              border: Border.all(color: c.line),
            ),
            child: Text(
              key,
              textDirection: TextDirection.ltr,
              style: TextStyle(
                fontFamily: 'SpaceGrotesk',
                fontSize: 11,
                fontWeight: FontWeight.w600,
                color: c.text,
              ),
            ),
          ),
          const SizedBox(width: 4),
        ],
        const SizedBox(width: 6),
        Expanded(
          child: Text(label, style: Theme.of(context).textTheme.bodySmall),
        ),
      ],
    );
  }
}

class _RoundIconButton extends StatelessWidget {
  const _RoundIconButton({
    required this.tooltip,
    required this.icon,
    required this.onPressed,
    this.mirror = false,
  });

  final String tooltip;
  final IconData icon;
  final VoidCallback onPressed;

  /// Back and forward arrows follow the reading direction; a tool that has a
  /// fixed direction (a settings cog) does not.
  final bool mirror;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    return IconButton(
      tooltip: tooltip,
      onPressed: onPressed,
      style: IconButton.styleFrom(
        backgroundColor: c.cardAlt,
        side: BorderSide(color: c.line),
        // The disc stays 34; the padded tap target keeps 48 for the
        // accessibility guideline.
        minimumSize: const Size(34, 34),
        padding: const EdgeInsets.all(8),
        tapTargetSize: MaterialTapTargetSize.padded,
      ),
      icon: mirror
          ? MirrorIcon(icon, size: 18, color: c.muted)
          : Icon(icon, size: 18, color: c.muted),
    );
  }
}
