// History.
//
// The home page shows a short "Continue" strip; this page is the full record.
// Everything is local: the entries are the same rows the workbench writes after
// a successful solve, so opening one restores its input instead of recomputing
// it from a screenshot.
import 'package:flutter/material.dart';

import '../app_state.dart';
import '../design.dart';
import '../l10n.dart';
import '../library.dart';
import '../theme.dart';
import '../widgets.dart';

/// The drawer label and icon for a page, so a history row names the workbench
/// exactly as the catalog does.
typedef HistoryDestination = ({String label, IconData icon});

class HistoryPage extends StatefulWidget {
  const HistoryPage({
    super.key,
    required this.l10n,
    required this.onOpen,
    required this.destinationFor,
    required this.areaFor,
  });

  final L10n l10n;
  final ValueChanged<LibraryEntry> onOpen;
  final HistoryDestination? Function(int page) destinationFor;
  final String Function(int page) areaFor;

  @override
  State<HistoryPage> createState() => _HistoryPageState();
}

class _HistoryPageState extends State<HistoryPage> {
  final _search = TextEditingController();
  String _query = '';
  String? _area;
  bool _favoritesOnly = false;

  @override
  void dispose() {
    _search.dispose();
    super.dispose();
  }

  @override
  Widget build(BuildContext context) {
    final l = widget.l10n;
    final c = context.colors;
    final settings = SettingsScope.of(context);
    final source = _favoritesOnly ? settings.favorites : settings.recent;
    final query = _query.trim().toLowerCase();

    final areas = <String>{
      for (final entry in source)
        if (widget.areaFor(entry.page).isNotEmpty)
          widget.areaFor(entry.page),
    }.toList()..sort();

    final entries = source.where((entry) {
      if (_area != null && widget.areaFor(entry.page) != _area) return false;
      if (query.isEmpty) return true;
      final destination = widget.destinationFor(entry.page);
      return '${entry.input} ${entry.answer} ${destination?.label ?? ''}'
          .toLowerCase()
          .contains(query);
    }).toList();

    return Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        Row(
          children: [
            Expanded(
              child: SegmentedButton<bool>(
                showSelectedIcon: false,
                segments: [
                  ButtonSegment(
                    value: false,
                    icon: const Icon(Icons.history_rounded, size: 17),
                    label: Text(l.t('ui.recent_problems')),
                  ),
                  ButtonSegment(
                    value: true,
                    icon: const Icon(Icons.bookmark_outline_rounded, size: 17),
                    label: Text(l.t('ui.favorite_problems')),
                  ),
                ],
                selected: {_favoritesOnly},
                onSelectionChanged: (value) => setState(() {
                  _favoritesOnly = value.first;
                  _area = null;
                }),
              ),
            ),
          ],
        ),
        const SizedBox(height: OdeSpace.lg),
        TextField(
          controller: _search,
          onChanged: (value) => setState(() => _query = value),
          textInputAction: TextInputAction.search,
          decoration: InputDecoration(
            hintText: l.t('ui.search_history'),
            prefixIcon: Icon(Icons.search_rounded, color: c.muted),
            suffixIcon: _search.text.isEmpty
                ? null
                : IconButton(
                    tooltip: l.t('ui.clear'),
                    onPressed: () {
                      _search.clear();
                      setState(() => _query = '');
                    },
                    icon: const Icon(Icons.close_rounded, size: 18),
                  ),
          ),
        ),
        if (areas.isNotEmpty) ...[
          const SizedBox(height: OdeSpace.md),
          Wrap(
            spacing: OdeSpace.sm,
            runSpacing: OdeSpace.sm,
            children: [
              _FilterChip(
                label: l.t('ui.all_areas'),
                selected: _area == null,
                onTap: () => setState(() => _area = null),
              ),
              for (final area in areas)
                _FilterChip(
                  label: area,
                  selected: _area == area,
                  onTap: () => setState(() => _area = area),
                ),
            ],
          ),
        ],
        const SizedBox(height: OdeSpace.lg),
        if (entries.isEmpty)
          _EmptyHistory(
            l10n: l,
            favorites: _favoritesOnly,
            filtered: query.isNotEmpty || _area != null,
          )
        else
          for (final entry in entries) ...[
            _HistoryRow(
              entry: entry,
              l10n: l,
              destination: widget.destinationFor(entry.page),
              area: widget.areaFor(entry.page),
              isFavorite: settings.isFavorite(entry),
              onOpen: () => widget.onOpen(entry),
              onFavorite: () => settings.toggleFavorite(entry),
              onDelete: () => _delete(context, settings, entry),
            ),
            const SizedBox(height: OdeSpace.sm),
          ],
      ],
    );
  }

  Future<void> _delete(
    BuildContext context,
    AppSettings settings,
    LibraryEntry entry,
  ) async {
    final messenger = ScaffoldMessenger.of(context);
    final l = widget.l10n;
    // Capture the list the row came from: the Undo action must restore it
    // even if the user switches tabs before tapping.
    final fromFavorites = _favoritesOnly;
    if (fromFavorites) {
      await settings.removeFavorite(entry);
    } else {
      await settings.removeRecent(entry);
    }
    if (!mounted) return;
    messenger
      ..hideCurrentSnackBar()
      ..showSnackBar(
        SnackBar(
          content: Text(l.t('ui.history_row_removed')),
          action: SnackBarAction(
            label: l.t('ui.undo'),
            onPressed: () {
              if (fromFavorites) {
                settings.restoreFavorite(entry);
              } else {
                settings.restoreRecent(entry);
              }
            },
          ),
        ),
      );
  }
}

class _FilterChip extends StatelessWidget {
  const _FilterChip({
    required this.label,
    required this.selected,
    required this.onTap,
  });

  final String label;
  final bool selected;
  final VoidCallback onTap;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    return Material(
      color: selected ? c.accentSoft : c.card,
      borderRadius: BorderRadius.circular(OdeRadius.pill),
      child: InkWell(
        onTap: onTap,
        borderRadius: BorderRadius.circular(OdeRadius.pill),
        child: Container(
          padding: const EdgeInsets.symmetric(horizontal: 12, vertical: 7),
          decoration: BoxDecoration(
            borderRadius: BorderRadius.circular(OdeRadius.pill),
            border: Border.all(
              color: selected ? c.accent.withValues(alpha: 0.45) : c.line,
            ),
          ),
          child: Text(
            label,
            style: TextStyle(
              fontFamily: 'Vazirmatn',
              fontSize: 12,
              fontWeight: selected ? FontWeight.w700 : FontWeight.w500,
              color: selected ? c.accent : c.text,
            ),
          ),
        ),
      ),
    );
  }
}

class _HistoryRow extends StatelessWidget {
  const _HistoryRow({
    required this.entry,
    required this.l10n,
    required this.destination,
    required this.area,
    required this.isFavorite,
    required this.onOpen,
    required this.onFavorite,
    required this.onDelete,
  });

  final LibraryEntry entry;
  final L10n l10n;
  final HistoryDestination? destination;
  final String area;
  final bool isFavorite;
  final VoidCallback onOpen;
  final VoidCallback onFavorite;
  final VoidCallback onDelete;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final icon = destination?.icon ?? Icons.functions_rounded;
    final label = destination?.label ?? l10n.t('ui.unknown_workbench');
    final date = DateTime.fromMillisecondsSinceEpoch(entry.at);
    final stamp =
        '${date.year.toString().padLeft(4, '0')}-'
        '${date.month.toString().padLeft(2, '0')}-'
        '${date.day.toString().padLeft(2, '0')}';
    return SoftCard(
      padding: EdgeInsets.zero,
      child: InkWell(
        onTap: onOpen,
        borderRadius: OdeRadius.card,
        child: Padding(
          padding: const EdgeInsetsDirectional.fromSTEB(
            OdeSpace.lg,
            OdeSpace.md,
            OdeSpace.sm,
            OdeSpace.md,
          ),
          child: Row(
            crossAxisAlignment: CrossAxisAlignment.start,
            children: [
              Container(
                width: 36,
                height: 36,
                decoration: BoxDecoration(
                  color: c.accentSoft,
                  borderRadius: BorderRadius.circular(10),
                ),
                child: Icon(icon, size: 18, color: c.accent),
              ),
              const SizedBox(width: OdeSpace.md),
              Expanded(
                child: Column(
                  crossAxisAlignment: CrossAxisAlignment.start,
                  children: [
                    MathText(
                      entry.input,
                      maxLines: 2,
                      overflow: TextOverflow.ellipsis,
                      style: const TextStyle(
                        fontFamily: 'SpaceGrotesk',
                        fontSize: 14,
                        fontWeight: FontWeight.w600,
                        height: 1.35,
                      ),
                    ),
                    if (entry.answer.isNotEmpty) ...[
                      const SizedBox(height: 4),
                      MathText(
                        '= ${entry.answer}',
                        maxLines: 1,
                        overflow: TextOverflow.ellipsis,
                        style: TextStyle(
                          fontFamily: 'SpaceGrotesk',
                          fontSize: 12.5,
                          color: c.muted,
                        ),
                      ),
                    ],
                    const SizedBox(height: 6),
                    Text(
                      [
                        label,
                        if (area.isNotEmpty) area,
                        stamp,
                      ].join('  ·  '),
                      maxLines: 1,
                      overflow: TextOverflow.ellipsis,
                      style: TextStyle(
                        fontFamily: 'Vazirmatn',
                        fontSize: 11,
                        color: c.muted,
                      ),
                    ),
                  ],
                ),
              ),
              IconButton(
                tooltip: isFavorite
                    ? l10n.t('ui.remove_from_favorites')
                    : l10n.t('ui.add_to_favorites'),
                onPressed: onFavorite,
                icon: Icon(
                  isFavorite
                      ? Icons.bookmark_rounded
                      : Icons.bookmark_outline_rounded,
                  size: 19,
                  color: isFavorite ? c.accent : c.muted,
                ),
                style: IconButton.styleFrom(
                  minimumSize: const Size(38, 38),
                  tapTargetSize: MaterialTapTargetSize.shrinkWrap,
                ),
              ),
              IconButton(
                tooltip: l10n.t('ui.delete'),
                onPressed: onDelete,
                icon: Icon(
                  Icons.delete_outline_rounded,
                  size: 19,
                  color: c.muted,
                ),
                style: IconButton.styleFrom(
                  minimumSize: const Size(38, 38),
                  tapTargetSize: MaterialTapTargetSize.shrinkWrap,
                ),
              ),
            ],
          ),
        ),
      ),
    );
  }
}

class _EmptyHistory extends StatelessWidget {
  const _EmptyHistory({
    required this.l10n,
    required this.favorites,
    required this.filtered,
  });

  final L10n l10n;
  final bool favorites;
  final bool filtered;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final key = filtered
        ? 'ui.no_history_matches'
        : favorites
        ? 'ui.no_favorites_yet'
        : 'ui.history_empty';
    return Container(
      padding: const EdgeInsets.symmetric(
        horizontal: OdeSpace.xxl,
        vertical: OdeSpace.giant,
      ),
      decoration: BoxDecoration(
        color: c.card,
        borderRadius: OdeRadius.card,
        border: Border.all(color: c.line),
      ),
      child: Column(
        children: [
          Icon(
            favorites ? Icons.bookmark_outline_rounded : Icons.history_rounded,
            size: 34,
            color: c.muted,
          ),
          const SizedBox(height: OdeSpace.md),
          Text(
            l10n.t(key),
            textAlign: TextAlign.center,
            style: Theme.of(context).textTheme.bodyMedium?.copyWith(
              color: c.muted,
              height: 1.6,
            ),
          ),
        ],
      ),
    );
  }
}
