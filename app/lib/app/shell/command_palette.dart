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
    if (query.isEmpty) return widget.entries.take(10).toList();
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

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final l = widget.l10n;
    final matches = _matches;
    final active = matches.isEmpty ? -1 : _active.clamp(0, matches.length - 1);
    return Dialog(
      backgroundColor: c.card,
      insetPadding: const EdgeInsets.all(24),
      shape: RoundedRectangleBorder(borderRadius: BorderRadius.circular(22)),
      child: ConstrainedBox(
        constraints: const BoxConstraints(maxWidth: 560),
        child: Padding(
          padding: const EdgeInsets.fromLTRB(16, 16, 16, 12),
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
                  hintText: l.t('ui.search_modules_3'),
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
                    l.t('ui.no_module_matches_that_search_2'),
                    textAlign: TextAlign.center,
                    style: Theme.of(context).textTheme.bodySmall,
                  ),
                )
              else
                ConstrainedBox(
                  constraints: const BoxConstraints(maxHeight: 360),
                  child: ListView(
                    shrinkWrap: true,
                    children: [
                      for (var i = 0; i < matches.length; i++)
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
                  ),
                ),
              const SizedBox(height: 8),
              Row(
                children: [
                  Icon(Icons.keyboard_rounded, size: 14, color: c.muted),
                  const SizedBox(width: 6),
                  Expanded(
                    child: Text(
                      l.t('ui.enter_to_open_esc_to_close'),
                      style: Theme.of(context).textTheme.bodySmall
                          ?.copyWith(fontSize: 11),
                    ),
                  ),
                ],
              ),
            ],
          ),
        ),
      ),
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
    final radius = BorderRadius.circular(12);
    return OdeTapSurface(
      onTap: onTap,
      borderRadius: radius,
      color: active ? c.accentSoft : Colors.transparent,
      hoverColor: c.accent.withValues(alpha: 0.08),
      childBuilder: (context, hovered, focused) {
        final highlighted = active || hovered || focused;
        return Container(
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
                    fontSize: 13.5,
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
                      fontSize: 11.5,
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
      },
    );
  }
}
