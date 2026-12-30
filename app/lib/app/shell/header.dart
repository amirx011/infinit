part of '../../main.dart';

/// The infinit mark: the same artwork as the launcher icon, tinted with the
/// active palette. Using the real drawing instead of a tiny hand-built path
/// keeps the loops and the 0/1 counters smooth at header sizes.
class _Header extends StatelessWidget {
  const _Header({
    required this.l10n,
    required this.title,
    required this.isHome,
    required this.onBack,
    required this.onSearch,
    required this.onSettings,
    required this.onShortcuts,
    this.showSearch = true,
    this.showSettings = true,
    this.showAssistant = false,
  });

  final L10n l10n;

  /// The current screen's name. The brand mark is only on Home; inner screens
  /// show where the reader is, so the title is the way back marker.
  final String title;
  final bool isHome;
  final VoidCallback? onBack;
  final VoidCallback onSearch;
  final VoidCallback onSettings;
  final VoidCallback? onShortcuts;

  /// False when the desktop sidebar already owns the search entry point, so
  /// the header does not show a second palette or a redundant search icon.
  final bool showSearch;

  /// False when the desktop sidebar already owns the Settings entry, so the
  /// header does not repeat the gear on wide screens.
  final bool showSettings;

  /// True only on desktop, where the header replaces the floating assistant
  /// button with a compact toggle.
  final bool showAssistant;

  @override
  Widget build(BuildContext context) {
    final assistantHost = showAssistant
        ? AssistantHostScope.maybeOf(context)
        : null;
    return LayoutBuilder(
      builder: (context, constraints) {
        final compact = constraints.maxWidth < 700;
        final showPalette = showSearch && constraints.maxWidth >= 880;
        return SizedBox(
          key: const ValueKey('app-header'),
          height: 48,
          child: Row(
            children: [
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
                                  style: Theme.of(context).textTheme.titleLarge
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
              // The palette field already is the search on wide screens; when
              // the sidebar owns search neither header affordance is shown.
              if (showSearch && !showPalette) ...[
                const SizedBox(width: 2),
                _RoundIconButton(
                  tooltip: _isMobilePlatform
                      ? l10n.t('ui.search_modules')
                      : l10n.t('ui.search_modules_ctrl_k'),
                  icon: Icons.search_rounded,
                  onPressed: onSearch,
                ),
              ],
              if (assistantHost != null && assistantHost.enabled) ...[
                const SizedBox(width: 4),
                _HeaderAssistantButton(
                  l10n: l10n,
                  open: assistantHost.open,
                  onPressed: assistantHost.onToggle,
                  showLabel: constraints.maxWidth >= 620,
                ),
              ],
              // Settings stays reachable from the header on every phone and
              // tablet width (including 320 dp phones), on all four tabs.
              // Desktop keeps the single entry at the bottom of the sidebar.
              if (showSettings) ...[
                const SizedBox(width: 2),
                _RoundIconButton(
                  tooltip: l10n.t('ui.settings_ctrl'),
                  icon: Icons.settings_rounded,
                  onPressed: onSettings,
                ),
              ],
            ],
          ),
        );
      },
    );
  }
}

/// The desktop header trigger for the docked Assistant panel. The pill carries
/// an accent fill and border while the panel is open so its state is visible
/// without taking focus away from the page.
class _HeaderAssistantButton extends StatelessWidget {
  const _HeaderAssistantButton({
    required this.l10n,
    required this.open,
    required this.onPressed,
    required this.showLabel,
  });

  final L10n l10n;
  final bool open;
  final VoidCallback onPressed;
  final bool showLabel;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final tooltip = l10n.t(
      open ? 'assistant.close' : 'assistant.open_global',
    );
    final radius = BorderRadius.circular(OdeRadius.pill);
    return Tooltip(
      message: tooltip,
      child: Semantics(
        button: true,
        toggled: open,
        label: l10n.t('ui.assistant'),
        child: OdeTapSurface(
          tapKey: const ValueKey('header-assistant-toggle'),
          onTap: onPressed,
          borderRadius: radius,
          color: open ? c.accentSoft : c.cardAlt,
          hoverColor: c.accent.withValues(alpha: 0.10),
          childBuilder: (context, hovered, focused) {
            final active = open || hovered || focused;
            return Container(
              constraints: const BoxConstraints(minHeight: 36),
              padding: EdgeInsetsDirectional.fromSTEB(
                showLabel ? 10 : 8,
                7,
                showLabel ? 12 : 8,
                7,
              ),
              decoration: BoxDecoration(
                borderRadius: radius,
                border: Border.all(
                  color: open
                      ? c.accent.withValues(alpha: 0.65)
                      : active
                      ? c.accent.withValues(alpha: 0.42)
                      : c.line,
                  width: OdeBorder.hairline,
                ),
              ),
              child: Row(
                mainAxisSize: MainAxisSize.min,
                children: [
                  Icon(
                    Icons.psychology_alt_rounded,
                    size: 17,
                    color: active ? c.accent : c.muted,
                  ),
                  if (showLabel) ...[
                    const SizedBox(width: 6),
                    Text(
                      l10n.t('ui.assistant'),
                      maxLines: 1,
                      overflow: TextOverflow.ellipsis,
                      style: Theme.of(context).textTheme.bodySmall?.copyWith(
                        fontWeight: FontWeight.w600,
                        color: active ? c.accent : c.text,
                      ),
                    ),
                  ],
                  if (open) ...[
                    const SizedBox(width: 6),
                    Container(
                      width: 6,
                      height: 6,
                      decoration: BoxDecoration(
                        color: c.accent,
                        shape: BoxShape.circle,
                      ),
                    ),
                  ],
                ],
              ),
            );
          },
        ),
      ),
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
    final radius = BorderRadius.circular(9);
    return Semantics(
      button: true,
      label: l10n.t('ui.search_modules_ctrl_k'),
      child: OdeTapSurface(
        tapKey: const ValueKey('header-search'),
        onTap: onTap,
        borderRadius: radius,
        color: c.cardAlt,
        hoverColor: c.accent.withValues(alpha: 0.08),
        childBuilder: (context, hovered, focused) {
          final active = hovered || focused;
          return Container(
            constraints: const BoxConstraints(
              minWidth: 220,
              maxWidth: 520,
            ),
            padding: const EdgeInsetsDirectional.fromSTEB(9, 6, 6, 6),
            decoration: BoxDecoration(
              borderRadius: radius,
              border: Border.all(
                color: active
                    ? c.accent.withValues(alpha: 0.42)
                    : c.line,
                width: OdeBorder.hairline,
              ),
            ),
            child: Row(
              children: [
                Icon(
                  Icons.search_rounded,
                  size: 15,
                  color: active ? c.accent : c.muted,
                ),
                const SizedBox(width: 7),
                Expanded(
                  child: Text(
                    l10n.t('ui.search_modules_2'),
                    maxLines: 1,
                    overflow: TextOverflow.ellipsis,
                    style: TextStyle(
                      fontFamily: 'Vazirmatn',
                      fontSize: 12,
                      color: active ? c.text : c.muted,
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
                    border: Border.all(
                      color: active
                          ? c.accent.withValues(alpha: 0.42)
                          : c.line,
                      width: OdeBorder.hairline,
                    ),
                  ),
                  child: Text(
                    'Ctrl K',
                    textDirection: TextDirection.ltr,
                    style: TextStyle(
                      fontFamily: 'SpaceGrotesk',
                      fontSize: 9.5,
                      fontWeight: FontWeight.w600,
                      color: active ? c.accent : c.muted,
                    ),
                  ),
                ),
              ],
            ),
          );
        },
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
    final Widget glyph = mirror
        ? MirrorIcon(icon, size: 18, color: c.muted)
        : Icon(icon, size: 18, color: c.muted);
    return MouseRegion(
      cursor: SystemMouseCursors.click,
      child: IconButton(
        tooltip: tooltip,
        onPressed: onPressed,
        style: IconButton.styleFrom(
          foregroundColor: c.muted,
          backgroundColor: Colors.transparent,
          hoverColor: c.accent.withValues(alpha: 0.10),
          focusColor: c.accent.withValues(alpha: 0.14),
          highlightColor: c.accent.withValues(alpha: 0.16),
          shape: const CircleBorder(),
          // The glyph stays 18; the padded tap target keeps 48 for the
          // accessibility guideline.
          minimumSize: const Size(36, 36),
          padding: const EdgeInsets.all(9),
          tapTargetSize: MaterialTapTargetSize.padded,
        ).copyWith(
          mouseCursor: const WidgetStatePropertyAll(SystemMouseCursors.click),
          side: WidgetStateProperty.resolveWith(
            (states) => states.contains(WidgetState.focused)
                ? BorderSide(color: c.accent, width: OdeBorder.focusRing)
                : null,
          ),
        ),
        icon: glyph,
      ),
    );
  }
}
