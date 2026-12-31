// Saved problems.
//
// Everything here is local and reader-chosen: a row appears only after the
// bookmark on a result is tapped, so the list never fills with work the reader
// merely looked at.  Opening a row restores its input and fields instead of
// recomputing it from a screenshot.
import 'package:flutter/material.dart';

import '../../../../app/shell/app_state.dart';
import '../../../shared/ui/design.dart';
import '../../../shared/i18n/l10n.dart';
import '../../../shared/models/library.dart';
import '../../../shared/ui/theme.dart';
import '../../../shared/widgets/widgets.dart';
import 'package:infinit/src/shared/i18n/i18n_keys.g.dart';

/// The drawer label and icon for a page, so a saved row names the workbench
/// exactly as the catalog does.
typedef SavedDestination = ({String label, IconData icon});

class SavedPage extends StatefulWidget {
  const SavedPage({
    super.key,
    required this.l10n,
    required this.onOpen,
    required this.onOpenModule,
    required this.destinationFor,
    required this.areaFor,
    this.onOpenAssistant,
    this.onStudySite,
  });

  final L10n l10n;
  final ValueChanged<LibraryEntry> onOpen;
  final ValueChanged<int> onOpenModule;
  final SavedDestination? Function(int page) destinationFor;
  final String Function(int page) areaFor;
  final VoidCallback? onOpenAssistant;
  final VoidCallback? onStudySite;

  @override
  State<SavedPage> createState() => _SavedPageState();
}

class _SavedPageState extends State<SavedPage> {
  final _search = TextEditingController();
  String _query = '';
  String? _area;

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
    final source = settings.favorites;
    final moduleSource = settings.moduleFavorites;
    final query = _query.trim().toLowerCase();

    final areaCounts = <String, int>{};
    for (final entry in source) {
      final area = widget.areaFor(entry.page);
      if (area.isNotEmpty) areaCounts[area] = (areaCounts[area] ?? 0) + 1;
    }
    for (final page in moduleSource) {
      final area = widget.areaFor(page);
      if (area.isNotEmpty) areaCounts[area] = (areaCounts[area] ?? 0) + 1;
    }
    final areas = areaCounts.keys.toList()..sort();
    // Deleting the last bookmark of a selected area must not leave the page
    // filtered by a chip that no longer exists.
    final activeArea = _area != null && areas.contains(_area) ? _area : null;

    final modulePages = moduleSource.where((page) {
      if (activeArea != null && widget.areaFor(page) != activeArea) {
        return false;
      }
      if (query.isEmpty) return true;
      final destination = widget.destinationFor(page);
      return '${destination?.label ?? ''} ${widget.areaFor(page)}'
          .toLowerCase()
          .contains(query);
    }).toList();

    final entries = source.where((entry) {
      if (activeArea != null && widget.areaFor(entry.page) != activeArea) {
        return false;
      }
      if (query.isEmpty) return true;
      final destination = widget.destinationFor(entry.page);
      return '${entry.input} ${entry.answer} ${destination?.label ?? ''}'
          .toLowerCase()
          .contains(query);
    }).toList();

    final actions =
        <
          ({
            String key,
            IconData icon,
            String title,
            String subtitle,
            VoidCallback onTap,
          })
        >[
          if (widget.onOpenAssistant != null)
            (
              key: 'assistant',
              icon: Icons.psychology_alt_rounded,
              title: l.t(I18nKeys.ui_assistant),
              subtitle: l.t(I18nKeys.assistant_subtitle),
              onTap: widget.onOpenAssistant!,
            ),
          if (widget.onStudySite != null)
            (
              key: 'study-library',
              icon: Icons.auto_stories_outlined,
              title: l.t(I18nKeys.ui_study_library),
              subtitle: l.t(I18nKeys.ui_study_notes),
              onTap: widget.onStudySite!,
            ),
        ];

    return Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        if (actions.isNotEmpty) ...[
          LayoutBuilder(
            builder: (context, constraints) {
              const gap = OdeSpace.lg;
              final columns = ((constraints.maxWidth + gap) / (340 + gap))
                  .floor()
                  .clamp(1, 6);
              final itemWidth =
                  (constraints.maxWidth - gap * (columns - 1)) / columns;
              return Wrap(
                spacing: gap,
                runSpacing: gap,
                children: [
                  for (final action in actions)
                    SizedBox(
                      width: itemWidth,
                      child: _LibraryActionCard(
                        key: ValueKey('library-action-${action.key}'),
                        icon: action.icon,
                        title: action.title,
                        subtitle: action.subtitle,
                        onTap: action.onTap,
                      ),
                    ),
                ],
              );
            },
          ),
          const SizedBox(height: OdeSpace.lg),
        ],
        TextField(
          controller: _search,
          onChanged: (value) => setState(() => _query = value),
          textInputAction: TextInputAction.search,
          decoration: InputDecoration(
            hintText: l.t(I18nKeys.ui_search_favorites),
            prefixIcon: Icon(Icons.search_rounded, color: c.muted),
            suffixIcon: _search.text.isEmpty
                ? null
                : IconButton(
                    tooltip: l.t(I18nKeys.ui_clear),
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
                label: l.t(I18nKeys.ui_all_areas),
                count: source.length + moduleSource.length,
                selected: activeArea == null,
                onTap: () => setState(() => _area = null),
              ),
              for (final area in areas)
                _FilterChip(
                  label: area,
                  count: areaCounts[area] ?? 0,
                  selected: activeArea == area,
                  onTap: () => setState(() => _area = area),
                ),
            ],
          ),
        ],
        const SizedBox(height: OdeSpace.lg),
        if (entries.isEmpty && modulePages.isEmpty)
          _EmptySaved(l10n: l, filtered: query.isNotEmpty || activeArea != null)
        else ...[
          if (modulePages.isNotEmpty) ...[
            SectionLabel(
              l.t(I18nKeys.ui_favorite_modules),
              icon: Icons.widgets_outlined,
            ),
            const SizedBox(height: OdeSpace.sm),
            for (final page in modulePages) ...[
              _SavedModuleRow(
                page: page,
                l10n: l,
                destination: widget.destinationFor(page),
                area: widget.areaFor(page),
                onOpen: () => widget.onOpenModule(page),
                onDelete: () => _deleteModule(context, settings, page),
              ),
              const SizedBox(height: OdeSpace.sm),
            ],
            if (entries.isNotEmpty) const SizedBox(height: OdeSpace.md),
          ],
          if (entries.isNotEmpty) ...[
            SectionLabel(
              l.t(I18nKeys.ui_saved_problems),
              icon: Icons.bookmark_outline_rounded,
              trailing: _CountPill(label: l.n(entries.length)),
            ),
            const SizedBox(height: OdeSpace.sm),
            LayoutBuilder(
              builder: (context, constraints) {
                const gap = OdeSpace.md;
                final columns = constraints.maxWidth >= 760 ? 2 : 1;
                final width =
                    (constraints.maxWidth - gap * (columns - 1)) / columns;
                return Wrap(
                  spacing: gap,
                  runSpacing: gap,
                  children: [
                    for (final entry in entries)
                      SizedBox(
                        width: width,
                        child: _SavedRow(
                          key: ValueKey(
                            'saved-entry-${entry.page}-${entry.at}-${entry.input}',
                          ),
                          entry: entry,
                          l10n: l,
                          destination: widget.destinationFor(entry.page),
                          area: widget.areaFor(entry.page),
                          onOpen: () => widget.onOpen(entry),
                          onDelete: () => _delete(context, settings, entry),
                        ),
                      ),
                  ],
                );
              },
            ),
          ],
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
    await settings.removeFavorite(entry);
    if (!mounted) return;
    messenger
      ..hideCurrentSnackBar()
      ..showSnackBar(
        SnackBar(
          content: Text(l.t(I18nKeys.ui_favorite_removed)),
          action: SnackBarAction(
            label: l.t(I18nKeys.ui_undo),
            onPressed: () => settings.restoreFavorite(entry),
          ),
        ),
      );
  }

  Future<void> _deleteModule(
    BuildContext context,
    AppSettings settings,
    int page,
  ) async {
    final messenger = ScaffoldMessenger.of(context);
    final l = widget.l10n;
    await settings.removeModuleFavorite(page);
    if (!mounted) return;
    messenger
      ..hideCurrentSnackBar()
      ..showSnackBar(
        SnackBar(
          content: Text(l.t(I18nKeys.ui_favorite_removed)),
          action: SnackBarAction(
            label: l.t(I18nKeys.ui_undo),
            onPressed: () => settings.restoreModuleFavorite(page),
          ),
        ),
      );
  }
}

class _LibraryActionCard extends StatelessWidget {
  const _LibraryActionCard({
    super.key,
    required this.icon,
    required this.title,
    required this.subtitle,
    required this.onTap,
  });

  final IconData icon;
  final String title;
  final String subtitle;
  final VoidCallback onTap;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final body = Theme.of(context).textTheme;
    return OdeTapSurface(
      onTap: onTap,
      borderRadius: OdeRadius.card,
      color: c.card,
      hoverColor: c.accent.withValues(alpha: 0.05),
      childBuilder: (context, hovered, focused) {
        final active = hovered || focused;
        return Container(
          constraints: const BoxConstraints(minHeight: 84),
          decoration: BoxDecoration(
            borderRadius: OdeRadius.card,
            border: Border.all(
              color: active ? c.accent.withValues(alpha: 0.55) : c.line,
              width: active ? OdeBorder.focusRing : OdeBorder.hairline,
            ),
          ),
          clipBehavior: Clip.antiAlias,
          child: Row(
            children: [
              Container(
                width: 4,
                constraints: const BoxConstraints(minHeight: 84),
                color: active ? c.accent : c.accent.withValues(alpha: 0.45),
              ),
              Expanded(
                child: Padding(
                  padding: const EdgeInsetsDirectional.fromSTEB(14, 14, 12, 14),
                  child: Row(
                    children: [
                      Container(
                        width: 42,
                        height: 42,
                        decoration: BoxDecoration(
                          color: active ? c.accentSoft : c.cardAlt,
                          borderRadius: BorderRadius.circular(12),
                          border: Border.all(
                            color: active
                                ? c.accent.withValues(alpha: 0.4)
                                : c.line,
                          ),
                        ),
                        child: Icon(icon, size: 20, color: c.accent),
                      ),
                      const SizedBox(width: 12),
                      Expanded(
                        child: Column(
                          crossAxisAlignment: CrossAxisAlignment.start,
                          mainAxisSize: MainAxisSize.min,
                          children: [
                            Text(
                              title,
                              maxLines: 1,
                              overflow: TextOverflow.ellipsis,
                              style: body.titleSmall?.copyWith(
                                fontSize: OdeType.title,
                                fontWeight: FontWeight.w700,
                                color: active ? c.accent : c.text,
                              ),
                            ),
                            const SizedBox(height: 3),
                            Text(
                              subtitle,
                              maxLines: 2,
                              overflow: TextOverflow.ellipsis,
                              style: body.bodySmall?.copyWith(
                                color: c.muted,
                                height: 1.35,
                              ),
                            ),
                          ],
                        ),
                      ),
                      const SizedBox(width: 8),
                      Container(
                        width: 30,
                        height: 30,
                        decoration: BoxDecoration(
                          color: active ? c.accentSoft : c.cardAlt,
                          shape: BoxShape.circle,
                          border: Border.all(color: c.line),
                        ),
                        child: Icon(
                          Icons.arrow_forward_rounded,
                          size: 15,
                          color: active ? c.accent : c.muted,
                        ),
                      ),
                    ],
                  ),
                ),
              ),
            ],
          ),
        );
      },
    );
  }
}

class _SavedModuleRow extends StatelessWidget {
  const _SavedModuleRow({
    required this.page,
    required this.l10n,
    required this.destination,
    required this.area,
    required this.onOpen,
    required this.onDelete,
  });

  final int page;
  final L10n l10n;
  final SavedDestination? destination;
  final String area;
  final VoidCallback onOpen;
  final VoidCallback onDelete;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final icon = destination?.icon ?? Icons.widgets_outlined;
    final label = destination?.label ?? l10n.t(I18nKeys.ui_unknown_workbench);
    return SoftCard(
      padding: EdgeInsets.zero,
      child: OdeTapSurface(
        onTap: onOpen,
        borderRadius: OdeRadius.card,
        hoverColor: c.accent.withValues(alpha: 0.04),
        childBuilder: (context, hovered, focused) => Padding(
          padding: const EdgeInsetsDirectional.fromSTEB(
            OdeSpace.lg,
            OdeSpace.md,
            OdeSpace.sm,
            OdeSpace.md,
          ),
          child: Row(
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
                    Text(
                      label,
                      maxLines: 1,
                      overflow: TextOverflow.ellipsis,
                      style: Theme.of(context).textTheme.titleSmall?.copyWith(
                        fontWeight: FontWeight.w600,
                        color: c.text,
                      ),
                    ),
                    if (area.isNotEmpty) ...[
                      const SizedBox(height: 4),
                      Text(
                        area,
                        maxLines: 1,
                        overflow: TextOverflow.ellipsis,
                        style: TextStyle(
                          fontFamily: 'Vazirmatn',
                          fontSize: OdeType.micro,
                          color: c.muted,
                        ),
                      ),
                    ],
                  ],
                ),
              ),
              IconButton(
                tooltip: l10n.t(I18nKeys.ui_remove_from_favorites),
                onPressed: onDelete,
                icon: Icon(
                  Icons.bookmark_remove_outlined,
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

class _FilterChip extends StatelessWidget {
  const _FilterChip({
    required this.label,
    required this.selected,
    required this.onTap,
    this.count,
  });

  final String label;
  final bool selected;
  final VoidCallback onTap;
  final int? count;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final radius = BorderRadius.circular(OdeRadius.pill);
    return OdeTapSurface(
      onTap: onTap,
      borderRadius: radius,
      color: selected ? c.accentSoft : c.card,
      hoverColor: c.accent.withValues(alpha: 0.08),
      childBuilder: (context, hovered, focused) {
        final active = selected || hovered || focused;
        return Container(
          constraints: const BoxConstraints(minHeight: 36),
          padding: const EdgeInsets.symmetric(horizontal: 12, vertical: 7),
          decoration: BoxDecoration(
            borderRadius: radius,
            border: Border.all(
              color: active
                  ? c.accent.withValues(alpha: selected ? 0.6 : 0.4)
                  : c.line,
              width: selected ? OdeBorder.focusRing : OdeBorder.hairline,
            ),
          ),
          child: Row(
            mainAxisSize: MainAxisSize.min,
            children: [
              Text(
                label,
                style: TextStyle(
                  fontFamily: 'Vazirmatn',
                  fontSize: OdeType.caption,
                  fontWeight: selected ? FontWeight.w700 : FontWeight.w500,
                  color: active ? c.accent : c.text,
                ),
              ),
              if (count != null && count! > 0) ...[
                const SizedBox(width: 6),
                Container(
                  constraints: const BoxConstraints(minWidth: 18),
                  padding: const EdgeInsets.symmetric(
                    horizontal: 5,
                    vertical: 1,
                  ),
                  decoration: BoxDecoration(
                    color: selected
                        ? c.accent
                        : active
                        ? c.accentSoft
                        : c.cardAlt,
                    borderRadius: BorderRadius.circular(OdeRadius.pill),
                  ),
                  child: Text(
                    L10n.of(context).n(count!),
                    textAlign: TextAlign.center,
                    style: TextStyle(
                      fontFamily: 'Vazirmatn',
                      fontSize: OdeType.micro,
                      fontWeight: FontWeight.w700,
                      color: selected
                          ? c.background
                          : active
                          ? c.accent
                          : c.muted,
                    ),
                  ),
                ),
              ],
            ],
          ),
        );
      },
    );
  }
}

class _CountPill extends StatelessWidget {
  const _CountPill({required this.label});

  final String label;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    return Container(
      padding: const EdgeInsets.symmetric(horizontal: 8, vertical: 2),
      decoration: BoxDecoration(
        color: c.cardAlt,
        borderRadius: BorderRadius.circular(OdeRadius.pill),
        border: Border.all(color: c.line),
      ),
      child: Text(
        label,
        style: Theme.of(context).textTheme.bodySmall?.copyWith(
          fontSize: OdeType.micro,
          fontWeight: FontWeight.w700,
          color: c.muted,
        ),
      ),
    );
  }
}

class _SavedRow extends StatelessWidget {
  const _SavedRow({
    super.key,
    required this.entry,
    required this.l10n,
    required this.destination,
    required this.area,
    required this.onOpen,
    required this.onDelete,
  });

  final LibraryEntry entry;
  final L10n l10n;
  final SavedDestination? destination;
  final String area;
  final VoidCallback onOpen;
  final VoidCallback onDelete;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final icon = destination?.icon ?? Icons.functions_rounded;
    final label = destination?.label ?? l10n.t(I18nKeys.ui_unknown_workbench);
    final date = DateTime.fromMillisecondsSinceEpoch(entry.at);
    final stamp =
        '${date.year.toString().padLeft(4, '0')}-'
        '${date.month.toString().padLeft(2, '0')}-'
        '${date.day.toString().padLeft(2, '0')}';
    return OdeTapSurface(
      onTap: onOpen,
      borderRadius: OdeRadius.card,
      color: c.card,
      hoverColor: c.accent.withValues(alpha: 0.04),
      childBuilder: (context, hovered, focused) {
        final active = hovered || focused;
        return Container(
          decoration: BoxDecoration(
            borderRadius: OdeRadius.card,
            border: Border.all(
              color: active ? c.accent.withValues(alpha: 0.45) : c.line,
              width: active ? OdeBorder.focusRing : OdeBorder.hairline,
            ),
          ),
          padding: const EdgeInsetsDirectional.fromSTEB(
            OdeSpace.md,
            OdeSpace.md,
            OdeSpace.xs,
            OdeSpace.md,
          ),
          child: Row(
            crossAxisAlignment: CrossAxisAlignment.start,
            children: [
              Container(
                width: 36,
                height: 36,
                decoration: BoxDecoration(
                  color: active ? c.accent : c.accentSoft,
                  borderRadius: BorderRadius.circular(10),
                  border: Border.all(color: active ? c.accent : c.line),
                ),
                child: Icon(
                  icon,
                  size: 18,
                  color: active ? c.background : c.accent,
                ),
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
                      style: Theme.of(context).textTheme.bodyMedium
                          ?.copyWith(fontWeight: FontWeight.w600, height: 1.35),
                    ),
                    if (entry.answer.isNotEmpty) ...[
                      const SizedBox(height: 4),
                      MathText(
                        '= ${entry.answer}',
                        maxLines: 1,
                        overflow: TextOverflow.ellipsis,
                        style: Theme.of(context).textTheme.bodySmall?.copyWith(
                          fontSize: OdeType.caption,
                          color: c.muted,
                        ),
                      ),
                    ],
                    const SizedBox(height: 6),
                    Text(
                      [label, if (area.isNotEmpty) area, stamp].join('  ·  '),
                      maxLines: 1,
                      overflow: TextOverflow.ellipsis,
                      style: TextStyle(
                        fontFamily: 'Vazirmatn',
                        fontSize: OdeType.micro,
                        color: c.muted,
                      ),
                    ),
                  ],
                ),
              ),
              IconButton(
                tooltip: l10n.t(I18nKeys.ui_delete),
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
        );
      },
    );
  }
}

class _EmptySaved extends StatelessWidget {
  const _EmptySaved({required this.l10n, required this.filtered});

  final L10n l10n;
  final bool filtered;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final key = filtered ? I18nKeys.ui_no_favorites_matches : I18nKeys.ui_no_favorites_yet;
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
          Icon(Icons.bookmark_outline_rounded, size: 34, color: c.muted),
          const SizedBox(height: OdeSpace.md),
          Text(
            l10n.t(key),
            textAlign: TextAlign.center,
            style: Theme.of(context).textTheme.bodyMedium
                ?.copyWith(color: c.muted, height: 1.6),
          ),
        ],
      ),
    );
  }
}
