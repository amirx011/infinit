part of '../../main.dart';

class _CommandPalette extends StatefulWidget {
  const _CommandPalette({required this.l10n, required this.entries});

  final L10n l10n;
  final List<_DrawerEntry> entries;

  @override
  State<_CommandPalette> createState() => _CommandPaletteState();
}

class _CommandPaletteState extends State<_CommandPalette> {
  final _controller = TextEditingController();
  late final FocusNode _focusNode;
  String _query = '';
  int _active = 0;

  @override
  void initState() {
    super.initState();
    _focusNode = FocusNode(onKeyEvent: _handleKey);
  }

  @override
  void dispose() {
    _focusNode.dispose();
    _controller.dispose();
    super.dispose();
  }

  List<_DrawerEntry> get _matches {
    final query = _query.trim().toLowerCase();
    if (query.isEmpty) {
      // Keep all pages visible and leave room for pinned shortcuts even when
      // the tool catalogue is long.
      final pages = widget.entries
          .where((e) => e.category == _PaletteCategory.pages)
          .toList();
      final tools = widget.entries
          .where((e) => e.category == _PaletteCategory.tools)
          .toList();
      final pinned = widget.entries
          .where((e) => e.category == _PaletteCategory.pinned)
          .toList();
      return [
        ...pages,
        ...tools.take(pinned.isEmpty ? 4 : 2),
        ...pinned,
      ].take(10).toList();
    }
    return widget.entries
        .where(
          (e) =>
              e.label.toLowerCase().contains(query) ||
              (e.hint ?? '').toLowerCase().contains(query),
        )
        .take(10)
        .toList();
  }

  KeyEventResult _handleKey(FocusNode node, KeyEvent event) {
    if (event is! KeyDownEvent && event is! KeyRepeatEvent) {
      return KeyEventResult.ignored;
    }
    final matches = _matches;
    if (matches.isEmpty) return KeyEventResult.ignored;
    if (event.logicalKey == LogicalKeyboardKey.arrowDown) {
      setState(() => _active = (_active + 1).clamp(0, matches.length - 1));
      return KeyEventResult.handled;
    }
    if (event.logicalKey == LogicalKeyboardKey.arrowUp) {
      setState(() => _active = (_active - 1).clamp(0, matches.length - 1));
      return KeyEventResult.handled;
    }
    if (event.logicalKey == LogicalKeyboardKey.enter ||
        event.logicalKey == LogicalKeyboardKey.numpadEnter) {
      final active = _active.clamp(0, matches.length - 1);
      _select(matches[active]);
      return KeyEventResult.handled;
    }
    return KeyEventResult.ignored;
  }

  void _select(_DrawerEntry entry) => Navigator.of(context).pop(entry);

  String _sectionTitle(_PaletteCategory category) => switch (category) {
    _PaletteCategory.pages => widget.l10n.t(I18nKeys.ui_palette_pages),
    _PaletteCategory.tools => widget.l10n.t(I18nKeys.ui_tools),
    _PaletteCategory.pinned => widget.l10n.t(I18nKeys.ui_pinned),
  };

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final l = widget.l10n;
    final matches = _matches;
    final active = matches.isEmpty ? -1 : _active.clamp(0, matches.length - 1);
    return Dialog(
      backgroundColor: c.card,
      insetPadding: const EdgeInsets.all(24),
      shape: RoundedRectangleBorder(
        borderRadius: BorderRadius.circular(OdeRadius.xl),
        side: BorderSide(color: c.line, width: OdeBorder.hairline),
      ),
      child: ConstrainedBox(
        constraints: const BoxConstraints(maxWidth: 580),
        child: Padding(
          padding: const EdgeInsets.fromLTRB(14, 14, 14, 10),
          child: Column(
            mainAxisSize: MainAxisSize.min,
            crossAxisAlignment: CrossAxisAlignment.stretch,
            children: [
              TextField(
                controller: _controller,
                focusNode: _focusNode,
                autofocus: true,
                onChanged: (value) => setState(() {
                  _query = value;
                  _active = 0;
                }),
                onSubmitted: (_) {
                  if (matches.isNotEmpty) _select(matches[active]);
                },
                decoration: InputDecoration(
                  hintText: l.t(I18nKeys.ui_search_modules_3),
                  prefixIcon: Icon(Icons.search_rounded, color: c.muted),
                  isDense: true,
                ),
              ),
              const SizedBox(height: 10),
              if (matches.isEmpty)
                Padding(
                  padding: const EdgeInsets.symmetric(
                    horizontal: 12,
                    vertical: 24,
                  ),
                  child: Text(
                    l.t(I18nKeys.ui_no_module_matches_that_search_2),
                    textAlign: TextAlign.center,
                    style: Theme.of(context).textTheme.bodySmall,
                  ),
                )
              else
                ConstrainedBox(
                  constraints: BoxConstraints(
                    maxHeight: (MediaQuery.sizeOf(context).height * 0.5).clamp(
                      240,
                      420,
                    ),
                  ),
                  child: ListView(
                    shrinkWrap: true,
                    children: [
                      for (var i = 0; i < matches.length; i++) ...[
                        if (i == 0 ||
                            matches[i].category != matches[i - 1].category)
                          Padding(
                            padding: EdgeInsetsDirectional.fromSTEB(
                              10,
                              i == 0 ? 2 : 12,
                              10,
                              6,
                            ),
                            child: Text(
                              _sectionTitle(matches[i].category),
                              style: Theme.of(context).textTheme.bodySmall
                                  ?.copyWith(
                                    color: c.muted,
                                    fontWeight: FontWeight.w700,
                                    letterSpacing: 0.2,
                                  ),
                            ),
                          ),
                        Padding(
                          padding: const EdgeInsets.only(bottom: 2),
                          child: _CommandPaletteItem(
                            key: ValueKey('command-palette-item-$i'),
                            entry: matches[i],
                            active: i == active,
                            onTap: () => _select(matches[i]),
                          ),
                        ),
                      ],
                    ],
                  ),
                ),
              const SizedBox(height: 8),
              Divider(color: c.line, height: 1),
              const SizedBox(height: 8),
              Padding(
                padding: const EdgeInsets.symmetric(horizontal: 4),
                child: Wrap(
                  spacing: 14,
                  runSpacing: 6,
                  crossAxisAlignment: WrapCrossAlignment.center,
                  children: [
                    _PaletteHint(
                      keys: const ['↑', '↓'],
                      label: l.t(I18nKeys.ui_palette_hint_navigate),
                    ),
                    _PaletteHint(
                      keys: const ['↵'],
                      label: l.t(I18nKeys.ui_palette_hint_open),
                    ),
                    _PaletteHint(keys: const ['Esc'], label: l.t(I18nKeys.ui_close)),
                  ],
                ),
              ),
            ],
          ),
        ),
      ),
    );
  }
}

class _PaletteHint extends StatelessWidget {
  const _PaletteHint({required this.keys, required this.label});

  final List<String> keys;
  final String label;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    return Row(
      mainAxisSize: MainAxisSize.min,
      children: [
        for (final key in keys) ...[
          Container(
            padding: const EdgeInsets.symmetric(horizontal: 5, vertical: 1),
            decoration: BoxDecoration(
              color: c.cardAlt,
              borderRadius: BorderRadius.circular(5),
              border: Border.all(color: c.line, width: OdeBorder.hairline),
            ),
            child: Text(
              key,
              textDirection: TextDirection.ltr,
              style: TextStyle(
                fontFamily: 'SpaceGrotesk',
                fontSize: OdeType.micro,
                fontWeight: FontWeight.w600,
                color: c.muted,
              ),
            ),
          ),
          const SizedBox(width: 3),
        ],
        const SizedBox(width: 2),
        Text(
          label,
          style: Theme.of(context).textTheme.bodySmall
              ?.copyWith(fontSize: OdeType.micro, color: c.muted),
        ),
      ],
    );
  }
}

/// One destination row in the command palette. Hover, pointer and keyboard
/// focus share the same accent treatment so pointer and keyboard users see
/// the same selection.
class _CommandPaletteItem extends StatelessWidget {
  const _CommandPaletteItem({
    super.key,
    required this.entry,
    required this.active,
    required this.onTap,
  });

  final _DrawerEntry entry;
  final bool active;
  final VoidCallback onTap;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final radius = BorderRadius.circular(OdeRadius.sm);
    return OdeTapSurface(
      onTap: onTap,
      borderRadius: radius,
      color: active ? c.accentSoft : Colors.transparent,
      hoverColor: c.accent.withValues(alpha: 0.08),
      childBuilder: (context, hovered, focused) {
        final highlighted = active || hovered || focused;
        final row = Container(
          padding: const EdgeInsets.symmetric(horizontal: 12, vertical: 11),
          decoration: BoxDecoration(
            borderRadius: radius,
            border: Border.all(
              color: active
                  ? c.accent.withValues(alpha: 0.42)
                  : Colors.transparent,
              width: OdeBorder.hairline,
            ),
          ),
          child: Row(
            children: [
              Icon(
                entry.icon,
                size: 19,
                color: highlighted ? c.accent : c.muted,
              ),
              const SizedBox(width: 12),
              Expanded(
                flex: 3,
                child: Text(
                  entry.label,
                  maxLines: 1,
                  overflow: TextOverflow.ellipsis,
                  style: TextStyle(
                    fontFamily: 'Vazirmatn',
                    fontSize: OdeType.body,
                    fontWeight: FontWeight.w600,
                    color: highlighted ? c.accent : c.text,
                  ),
                ),
              ),
              if (entry.hint != null)
                Flexible(
                  child: Text(
                    entry.hint!,
                    maxLines: 1,
                    overflow: TextOverflow.ellipsis,
                    textAlign: TextAlign.end,
                    style: TextStyle(
                      fontFamily: 'Vazirmatn',
                      fontSize: OdeType.caption,
                      color: c.muted,
                    ),
                  ),
                ),
              const SizedBox(width: 8),
              Icon(
                Icons.arrow_forward_rounded,
                size: 15,
                color: highlighted ? c.accent : c.muted,
              ),
            ],
          ),
        );
        if (!active) return row;
        return Stack(
          children: [
            row,
            PositionedDirectional(
              start: 0,
              top: 7,
              bottom: 7,
              child: Container(
                width: 3,
                decoration: BoxDecoration(
                  color: c.accent,
                  borderRadius: BorderRadius.circular(2),
                ),
              ),
            ),
          ],
        );
      },
    );
  }
}
