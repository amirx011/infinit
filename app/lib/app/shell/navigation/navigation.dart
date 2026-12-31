part of '../../../main.dart';

// ---------------------------------------------------------------- navigation

/// One row of the drawer: either a link to a page or a collapsible group.
/// Grouping used by the command palette sections.
enum _PaletteCategory { pages, tools, pinned }

class _DrawerEntry {
  const _DrawerEntry.link({
    required this.index,
    required this.icon,
    required this.label,
    this.hint,
    this.category = _PaletteCategory.tools,
  }) : children = const [];

  const _DrawerEntry.group({
    required this.icon,
    required this.label,
    required this.children,
    this.hint,
  }) : index = null,
       category = _PaletteCategory.tools;

  /// Destination page, null for a group.
  final int? index;
  final IconData icon;
  final String label;
  final String? hint;
  final List<_DrawerEntry> children;
  final _PaletteCategory category;

  bool get isGroup => index == null;
}

/// A section overview page.  It renders the same navigation tree the drawer
/// uses, so the quick access rows and the section page can never disagree.
class _SectionHomePage extends StatelessWidget {
  const _SectionHomePage({
    super.key,
    required this.l10n,
    required this.group,
    required this.onOpen,
  });

  final L10n l10n;
  final _DrawerEntry group;
  final void Function(int page) onOpen;

  Widget _link(BuildContext context, _DrawerEntry entry, int depth) {
    final c = context.colors;
    final settings = SettingsScope.of(context);
    final saved = settings.isModuleFavorite(entry.index!);
    return OdeTapSurface(
      onTap: () => onOpen(entry.index!),
      borderRadius: BorderRadius.circular(OdeRadius.sm),
      hoverColor: c.accent.withValues(alpha: 0.06),
      childBuilder: (context, hovered, focused) {
        final active = hovered || focused;
        return Padding(
          padding: EdgeInsetsDirectional.fromSTEB(12 + depth * 10.0, 10, 8, 10),
          child: Row(
            children: [
              Container(
                width: 32,
                height: 32,
                decoration: BoxDecoration(
                  color: active ? c.accentSoft : c.cardAlt,
                  borderRadius: BorderRadius.circular(9),
                  border: Border.all(
                    color: active ? c.accent.withValues(alpha: 0.35) : c.line,
                    width: OdeBorder.hairline,
                  ),
                ),
                child: Icon(
                  entry.icon,
                  size: 17,
                  color: active ? c.accent : c.muted,
                ),
              ),
              const SizedBox(width: 11),
              Expanded(
                child: Column(
                  crossAxisAlignment: CrossAxisAlignment.start,
                  mainAxisSize: MainAxisSize.min,
                  children: [
                    Text(
                      entry.label,
                      style: Theme.of(context).textTheme.bodyMedium?.copyWith(
                        fontWeight: FontWeight.w600,
                        color: active ? c.accent : c.text,
                      ),
                    ),
                    if (entry.hint != null && entry.hint!.isNotEmpty) ...[
                      const SizedBox(height: 2),
                      Text(
                        entry.hint!,
                        maxLines: 1,
                        overflow: TextOverflow.ellipsis,
                        style: Theme.of(context).textTheme.bodySmall
                            ?.copyWith(color: c.muted),
                      ),
                    ],
                  ],
                ),
              ),
              IconButton(
                tooltip: saved
                    ? l10n.t('ui.remove_from_favorites')
                    : l10n.t('ui.add_to_favorites'),
                onPressed: () => settings.toggleModuleFavorite(entry.index!),
                icon: Icon(
                  saved
                      ? Icons.bookmark_rounded
                      : Icons.bookmark_border_rounded,
                  size: 18,
                  color: saved ? c.accent : c.muted,
                ),
                visualDensity: VisualDensity.compact,
                padding: EdgeInsets.zero,
                constraints: const BoxConstraints.tightFor(
                  width: 36,
                  height: 36,
                ),
              ),
              Icon(
                Icons.chevron_right_rounded,
                size: 18,
                color: active ? c.accent : c.muted,
              ),
            ],
          ),
        );
      },
    );
  }

  List<Widget> _rows(BuildContext context, List<_DrawerEntry> entries, int depth) {
    final c = context.colors;
    final out = <Widget>[];
    for (final entry in entries) {
      if (out.isNotEmpty) {
        out.add(
          Divider(
            height: 1,
            indent: 54 + depth * 10.0,
            endIndent: 12,
            color: c.line,
          ),
        );
      }
      if (entry.isGroup) {
        out.add(
          Padding(
            padding: EdgeInsetsDirectional.fromSTEB(
              12 + depth * 10.0,
              depth == 0 ? 8 : 14,
              12,
              4,
            ),
            child: Row(
              children: [
                Container(
                  width: 4,
                  height: 14,
                  decoration: BoxDecoration(
                    color: c.accent,
                    borderRadius: BorderRadius.circular(2),
                  ),
                ),
                const SizedBox(width: 8),
                Expanded(
                  child: Text(
                    entry.label,
                    style: Theme.of(context).textTheme.bodySmall?.copyWith(
                      color: c.muted,
                      fontWeight: FontWeight.w700,
                      letterSpacing: 0.2,
                    ),
                  ),
                ),
              ],
            ),
          ),
        );
        out.addAll(_rows(context, entry.children, depth + 1));
      } else {
        out.add(_link(context, entry, depth));
      }
    }
    return out;
  }

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final directLinks = group.children.where((e) => !e.isGroup).toList();
    final groups = group.children.where((e) => e.isGroup).toList();
    return Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        Container(
          decoration: BoxDecoration(
            color: c.card,
            borderRadius: OdeRadius.card,
            border: Border.all(color: c.line, width: OdeBorder.hairline),
          ),
          clipBehavior: Clip.antiAlias,
          child: Column(
            crossAxisAlignment: CrossAxisAlignment.stretch,
            children: [
              Padding(
                padding: const EdgeInsets.fromLTRB(16, 16, 16, 12),
                child: Row(
                  crossAxisAlignment: CrossAxisAlignment.start,
                  children: [
                    Container(
                      width: 42,
                      height: 42,
                      decoration: BoxDecoration(
                        color: c.accentSoft,
                        borderRadius: BorderRadius.circular(12),
                        border: Border.all(
                          color: c.accent.withValues(alpha: 0.28),
                          width: OdeBorder.hairline,
                        ),
                      ),
                      child: Icon(group.icon, size: 21, color: c.accent),
                    ),
                    const SizedBox(width: 12),
                    Expanded(
                      child: Column(
                        crossAxisAlignment: CrossAxisAlignment.start,
                        mainAxisSize: MainAxisSize.min,
                        children: [
                          Text(
                            group.label,
                            style: Theme.of(context).textTheme.titleMedium
                                ?.copyWith(
                                  fontWeight: FontWeight.w700,
                                  fontSize: OdeType.titleLarge,
                                ),
                          ),
                          if ((group.hint ?? '').trim().isNotEmpty) ...[
                            const SizedBox(height: 4),
                            Text(
                              group.hint!,
                              style: Theme.of(context).textTheme.bodySmall
                                  ?.copyWith(color: c.muted, height: 1.45),
                            ),
                          ],
                        ],
                      ),
                    ),
                  ],
                ),
              ),
              if (directLinks.isNotEmpty) ...[
                Divider(height: 1, color: c.line),
                const SizedBox(height: 4),
                ..._rows(context, directLinks, 0),
                const SizedBox(height: 4),
              ],
            ],
          ),
        ),
        for (final entry in groups) ...[
          const SizedBox(height: 14),
          Container(
            decoration: BoxDecoration(
              color: c.card,
              borderRadius: OdeRadius.card,
              border: Border.all(color: c.line, width: OdeBorder.hairline),
            ),
            clipBehavior: Clip.antiAlias,
            child: Padding(
              padding: const EdgeInsets.symmetric(vertical: 6),
              child: Column(
                crossAxisAlignment: CrossAxisAlignment.stretch,
                children: _rows(context, [entry], 0),
              ),
            ),
          ),
        ],
      ],
    );
  }
}

/// One top-level branch of the Tools hub.
class _ToolsBranch {
  const _ToolsBranch({
    required this.id,
    required this.icon,
    required this.title,
    required this.children,
    this.blurb,
  });

  final String id;
  final IconData icon;
  final String title;
  final String? blurb;
  final List<_DrawerEntry> children;
}

_DrawerEntry? _sectionByLabel(List<_DrawerEntry> sections, String label) {
  for (final section in sections) {
    if (section.isGroup && section.label == label) return section;
  }
  return null;
}

/// The seven Tools branches. They split the existing navigation tree into the
/// textbook areas and pull the three 3D workbenches out of Geometry so 3D
/// visualisation has its own destination. Every reachable module appears in
/// exactly one branch.
List<_ToolsBranch> _toolsBranches(L10n l10n) {
  final sections = _navSections(l10n);
  List<_DrawerEntry> childrenOf(String label) =>
      _sectionByLabel(sections, label)?.children ?? const [];

  final geometryChildren = childrenOf(l10n.t('ui.area.geometry'));
  const threeDIds = {kImplicitSurfacePage, kCurve3DPage, kParamSurfacePage};
  final threeD = [
    for (final entry in geometryChildren)
      if (entry.index != null && threeDIds.contains(entry.index)) entry,
  ];
  final geometry2d = [
    for (final entry in geometryChildren)
      if (entry.index == null || !threeDIds.contains(entry.index)) entry,
  ];

  return [
    _ToolsBranch(
      id: 'calculus',
      icon: Icons.architecture_rounded,
      title: l10n.t('ui.area.calculus'),
      blurb: l10n.t('ui.area.calculus.blurb'),
      children: childrenOf(l10n.t('ui.differential_integral')),
    ),
    _ToolsBranch(
      id: 'de',
      icon: Icons.functions_rounded,
      title: l10n.t('ui.area.de'),
      blurb: l10n.t('ui.area.de.blurb'),
      children: childrenOf(l10n.t('ui.differential_equations')),
    ),
    _ToolsBranch(
      id: 'linalg',
      icon: Icons.grid_on_rounded,
      title: l10n.t('ui.area.linalg'),
      blurb: l10n.t('ui.area.linalg.blurb'),
      children: childrenOf(l10n.t('nav.group.linalg')),
    ),
    _ToolsBranch(
      id: 'geometry',
      icon: Icons.join_inner_rounded,
      title: l10n.t('ui.area.geometry'),
      blurb: l10n.t('ui.area.geometry.blurb'),
      children: geometry2d,
    ),
    _ToolsBranch(
      id: 'discrete',
      icon: Icons.calculate_rounded,
      title: l10n.t('ui.area.discrete'),
      blurb: l10n.t('ui.area.discrete.blurb'),
      children: childrenOf(l10n.t('ui.area.discrete')),
    ),
    _ToolsBranch(
      id: 'probability',
      icon: Icons.insights_rounded,
      title: l10n.t('ui.area.probability'),
      blurb: l10n.t('ui.area.probability.blurb'),
      children: childrenOf(l10n.t('ui.area.probability')),
    ),
    _ToolsBranch(
      id: 'visual3d',
      icon: Icons.view_in_ar_rounded,
      title: l10n.t('ui.home.visual3d'),
      blurb: l10n.t('ui.home.visual3d.blurb'),
      children: threeD,
    ),
  ];
}

/// Every page index the Tools hub offers, in display order. It must cover the
/// navigation tree exactly once; the navigation test compares the two sets.
@visibleForTesting
List<int> moduleDirectoryIndices(L10n l10n) {
  final seen = <int>{};
  final result = <int>[];
  for (final branch in _toolsBranches(l10n)) {
    for (final entry in _flattenNav(branch.children)) {
      final index = entry.index;
      if (index == null || index == 0 || index == 22) continue;
      if (seen.add(index)) result.add(index);
    }
  }
  return result;
}

bool _fuzzyToken(String token, String haystack) {
  if (haystack.contains(token)) return true;
  // Subsequence match so "dl" finds "differential" and "int" finds "integral".
  var at = 0;
  for (var i = 0; i < haystack.length && at < token.length; i++) {
    if (haystack[i] == token[at]) at++;
  }
  return at == token.length;
}

bool _fuzzyMatches(_DrawerEntry entry, List<String> tokens) {
  if (tokens.isEmpty) return true;
  final haystack = '${entry.label} ${entry.hint ?? ''}'.toLowerCase();
  return tokens.every((token) => _fuzzyToken(token, haystack));
}

class _ToolsBranchChip extends StatelessWidget {
  const _ToolsBranchChip({
    required this.branch,
    required this.selected,
    required this.onTap,
  });

  final _ToolsBranch branch;
  final bool selected;
  final VoidCallback onTap;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final radius = BorderRadius.circular(OdeRadius.pill);
    return Padding(
      padding: const EdgeInsetsDirectional.only(end: 8),
      child: Semantics(
        button: true,
        selected: selected,
        child: OdeTapSurface(
          tapKey: ValueKey('tools-branch-${branch.id}'),
          onTap: onTap,
          borderRadius: radius,
          color: selected ? c.accentSoft : c.cardAlt,
          hoverColor: c.accent.withValues(alpha: 0.08),
          childBuilder: (context, hovered, focused) {
            final active = selected || hovered || focused;
            return Container(
              constraints: const BoxConstraints(minHeight: 44),
              padding: const EdgeInsets.symmetric(horizontal: 14, vertical: 9),
              decoration: BoxDecoration(
                borderRadius: radius,
                border: Border.all(
                  color: active
                      ? (selected
                            ? c.accent.withValues(alpha: 0.75)
                            : c.accent.withValues(alpha: 0.45))
                      : c.line,
                  width: selected ? OdeBorder.focusRing : OdeBorder.hairline,
                ),
              ),
              child: Row(
                mainAxisSize: MainAxisSize.min,
                children: [
                  Icon(
                    branch.icon,
                    size: 17,
                    color: active ? c.accent : c.muted,
                  ),
                  const SizedBox(width: 7),
                  Text(
                    branch.title,
                    maxLines: 1,
                    style: TextStyle(
                      fontFamily: 'Vazirmatn',
                      fontSize: OdeType.label,
                      fontWeight: selected ? FontWeight.w700 : FontWeight.w500,
                      color: active ? c.accent : c.text,
                    ),
                  ),
                ],
              ),
            );
          },
        ),
      ),
    );
  }
}

class _ToolsLinkGrid extends StatelessWidget {
  const _ToolsLinkGrid({
    required this.l10n,
    required this.entries,
    required this.onOpen,
  });

  final L10n l10n;
  final List<_DrawerEntry> entries;
  final ValueChanged<int> onOpen;

  @override
  Widget build(BuildContext context) {
    return LayoutBuilder(
      builder: (context, constraints) {
        final width = constraints.maxWidth;
        const gap = 16.0;
        final columns = (width / (340 + gap)).ceil().clamp(1, 6);
        final itemWidth = (width - gap * (columns - 1)) / columns;
        return Wrap(
          key: const ValueKey('tools-link-grid'),
          spacing: gap,
          runSpacing: gap,
          children: [
            for (final entry in entries)
              SizedBox(
                key: ValueKey('tools-link-${entry.index}'),
                width: itemWidth,
                child: _WideCard(
                  page: entry.index!,
                  l10n: l10n,
                  icon: entry.icon,
                  title: entry.label,
                  subtitle: entry.hint ?? '',
                  onTap: () => onOpen(entry.index!),
                ),
              ),
          ],
        );
      },
    );
  }
}

/// Renders a branch recursively inside the Tools page, so the reader drills
/// down without leaving the shell. Subgroups are collapsible accordions and
/// the first subgroup starts expanded; a search query renders the flat grid
/// instead and therefore surfaces matches from every collapsed subgroup.
class _ToolsBranchBody extends StatefulWidget {
  const _ToolsBranchBody({
    super.key,
    required this.l10n,
    required this.entries,
    required this.onOpen,
    this.autoExpandAll = false,
  });

  final L10n l10n;
  final List<_DrawerEntry> entries;
  final ValueChanged<int> onOpen;
  final bool autoExpandAll;

  @override
  State<_ToolsBranchBody> createState() => _ToolsBranchBodyState();
}

class _ToolsBranchBodyState extends State<_ToolsBranchBody> {
  final Set<String> _expanded = <String>{};

  @override
  void initState() {
    super.initState();
    _initExpanded();
  }

  @override
  void didUpdateWidget(covariant _ToolsBranchBody oldWidget) {
    super.didUpdateWidget(oldWidget);
    if (oldWidget.autoExpandAll != widget.autoExpandAll ||
        oldWidget.l10n.locale != widget.l10n.locale) {
      _initExpanded();
    }
  }

  void _initExpanded() {
    _expanded.clear();
    if (widget.autoExpandAll) {
      void collect(List<_DrawerEntry> entries, String prefix) {
        for (var i = 0; i < entries.length; i++) {
          final entry = entries[i];
          if (!entry.isGroup) continue;
          final path = prefix.isEmpty ? '$i' : '$prefix-$i';
          _expanded.add(path);
          collect(entry.children, path);
        }
      }

      collect(widget.entries, '');
      return;
    }
    final firstGroup = widget.entries.indexWhere((entry) => entry.isGroup);
    if (firstGroup >= 0) _expanded.add('$firstGroup');
  }

  void _toggle(String path) {
    setState(() {
      if (!_expanded.remove(path)) _expanded.add(path);
    });
  }

  Widget _group(
    BuildContext context,
    _DrawerEntry entry,
    String path,
    int depth,
  ) {
    final c = context.colors;
    final theme = Theme.of(context).textTheme;
    final expanded = _expanded.contains(path);
    final direct = entry.children.where((child) => !child.isGroup).toList();
    final nested = <Widget>[];
    for (var i = 0; i < entry.children.length; i++) {
      final child = entry.children[i];
      if (!child.isGroup) continue;
      nested.add(
        Padding(
          padding: EdgeInsetsDirectional.only(
            top: 12,
            start: depth == 0 ? 0 : 8,
          ),
          child: _group(context, child, '$path-$i', depth + 1),
        ),
      );
    }
    final radius = depth == 0 ? 16.0 : 12.0;
    final header = Semantics(
      button: true,
      expanded: expanded,
      child: OdeTapSurface(
        tapKey: ValueKey('tools-group-$path'),
        onTap: () => _toggle(path),
        borderRadius: BorderRadius.circular(radius),
        hoverColor: c.accent.withValues(alpha: 0.05),
        childBuilder: (context, hovered, focused) {
          final active = expanded || hovered || focused;
          return Padding(
            padding: const EdgeInsetsDirectional.fromSTEB(14, 12, 12, 12),
            child: Row(
              children: [
                Container(
                  width: 32,
                  height: 32,
                  decoration: BoxDecoration(
                    color: active ? c.accentSoft : c.cardAlt,
                    borderRadius: BorderRadius.circular(9),
                    border: Border.all(
                      color: expanded
                          ? c.accent.withValues(alpha: 0.32)
                          : active
                          ? c.accent.withValues(alpha: 0.32)
                          : c.line,
                      width: OdeBorder.hairline,
                    ),
                  ),
                  child: Icon(
                    entry.icon,
                    size: 17,
                    color: expanded ? c.accent : c.muted,
                  ),
                ),
                const SizedBox(width: 10),
                Expanded(
                  child: Column(
                    crossAxisAlignment: CrossAxisAlignment.start,
                    mainAxisSize: MainAxisSize.min,
                    children: [
                      Text(
                        entry.label,
                        maxLines: 1,
                        overflow: TextOverflow.ellipsis,
                        style: theme.titleSmall?.copyWith(
                          fontWeight: FontWeight.w700,
                        ),
                      ),
                      if (entry.hint != null && entry.hint!.isNotEmpty) ...[
                        const SizedBox(height: 2),
                        Text(
                          entry.hint!,
                          maxLines: 1,
                          overflow: TextOverflow.ellipsis,
                          style: theme.bodySmall?.copyWith(color: c.muted),
                        ),
                      ],
                    ],
                  ),
                ),
                const SizedBox(width: 8),
                Container(
                  padding: const EdgeInsets.symmetric(
                    horizontal: 8,
                    vertical: 2,
                  ),
                  decoration: BoxDecoration(
                    color: active ? c.accentSoft : c.cardAlt,
                    borderRadius: BorderRadius.circular(OdeRadius.pill),
                    border: Border.all(color: c.line),
                  ),
                  child: Text(
                    '${_flattenNav(entry.children).length}',
                    style: theme.bodySmall?.copyWith(
                      fontSize: OdeType.micro,
                      fontWeight: FontWeight.w700,
                      color: active ? c.accent : c.muted,
                    ),
                  ),
                ),
                const SizedBox(width: 6),
                AnimatedRotation(
                  turns: expanded ? 0.5 : 0,
                  duration: OdeMotion.of(
                    context,
                    const Duration(milliseconds: 180),
                  ),
                  curve: Curves.easeOutCubic,
                  child: Icon(
                    Icons.expand_more_rounded,
                    size: 20,
                    color: expanded ? c.accent : c.muted,
                  ),
                ),
              ],
            ),
          );
        },
      ),
    );
    final body = expanded
        ? Column(
            crossAxisAlignment: CrossAxisAlignment.stretch,
            children: [
              Divider(height: 1, color: c.line),
              Padding(
                padding: const EdgeInsetsDirectional.fromSTEB(14, 14, 14, 14),
                child: Column(
                  crossAxisAlignment: CrossAxisAlignment.stretch,
                  children: [
                    if (direct.isNotEmpty)
                      _ToolsLinkGrid(
                        l10n: widget.l10n,
                        entries: direct,
                        onOpen: widget.onOpen,
                      ),
                    ...nested,
                  ],
                ),
              ),
            ],
          )
        : const SizedBox.shrink();
    return Container(
      decoration: BoxDecoration(
        color: c.card,
        borderRadius: BorderRadius.circular(radius),
        border: Border.all(color: c.line),
      ),
      clipBehavior: Clip.antiAlias,
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.stretch,
        children: [
          header,
          if (direct.isNotEmpty || nested.isNotEmpty)
            AnimatedSize(
              duration: OdeMotion.of(
                context,
                const Duration(milliseconds: 180),
              ),
              curve: Curves.easeOutCubic,
              alignment: AlignmentDirectional.topStart,
              child: body,
            ),
        ],
      ),
    );
  }

  @override
  Widget build(BuildContext context) {
    final direct = widget.entries.where((entry) => !entry.isGroup).toList();
    final groups = <Widget>[];
    for (var i = 0; i < widget.entries.length; i++) {
      final entry = widget.entries[i];
      if (!entry.isGroup) continue;
      groups.add(
        Padding(
          padding: EdgeInsetsDirectional.only(top: groups.isEmpty ? 0 : 10),
          child: _group(context, entry, '$i', 0),
        ),
      );
    }
    return Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        if (direct.isNotEmpty) ...[
          _ToolsLinkGrid(
            l10n: widget.l10n,
            entries: direct,
            onOpen: widget.onOpen,
          ),
          if (groups.isNotEmpty) const SizedBox(height: 18),
        ],
        ...groups,
      ],
    );
  }
}

/// The Tools hub: seven branch chips, instant fuzzy search across every
/// module, a Frequently Used strip and the selected branch's drill-down.
class _ToolsPage extends StatefulWidget {
  const _ToolsPage({
    super.key,
    required this.l10n,
    required this.onOpen,
    this.initialBranchId = 'calculus',
    this.onBranchChanged,
  });

  final L10n l10n;
  final void Function(int page, {String? seed, Map<String, String>? fields})
  onOpen;
  final String initialBranchId;
  final ValueChanged<String>? onBranchChanged;

  @override
  State<_ToolsPage> createState() => _ToolsPageState();
}

class _ToolsPageState extends State<_ToolsPage> {
  final _search = TextEditingController();
  String _query = '';
  late String _branchId;

  @override
  void initState() {
    super.initState();
    _branchId = widget.initialBranchId;
  }

  @override
  void didUpdateWidget(covariant _ToolsPage oldWidget) {
    super.didUpdateWidget(oldWidget);
    if (oldWidget.initialBranchId != widget.initialBranchId &&
        widget.initialBranchId != _branchId) {
      _branchId = widget.initialBranchId;
    }
  }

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
    final branches = _toolsBranches(l);
    final activeBranch = branches.firstWhere(
      (branch) => branch.id == _branchId,
      orElse: () => branches.first,
    );
    final tokens = _query
        .trim()
        .toLowerCase()
        .split(RegExp(r'\s+'))
        .where((token) => token.isNotEmpty)
        .toList();
    final allEntries = <_DrawerEntry>[
      for (final branch in branches)
        for (final entry in _flattenNav(branch.children))
          if (entry.index != null) entry,
    ];
    final matches = tokens.isEmpty
        ? const <_DrawerEntry>[]
        : allEntries.where((entry) => _fuzzyMatches(entry, tokens)).toList();

    final byPage = <int, _DrawerEntry>{
      for (final entry in allEntries) entry.index!: entry,
    };
    final frequent =
        <({String label, IconData icon, int page, LibraryEntry? favorite})>[];
    for (final page in settings.moduleFavorites.take(5)) {
      final entry = byPage[page];
      if (entry == null) continue;
      frequent.add((
        label: entry.label,
        icon: entry.icon,
        page: page,
        favorite: null,
      ));
    }
    final remaining = 5 - frequent.length;
    if (remaining > 0) {
      for (final entry in settings.favorites.take(remaining)) {
        final destination = byPage[entry.page];
        frequent.add((
          label: entry.input.trim().isEmpty
              ? (destination?.label ?? l.t('ui.unknown_workbench'))
              : entry.input,
          icon: destination?.icon ?? Icons.functions_rounded,
          page: entry.page,
          favorite: entry,
        ));
      }
    }

    return Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        TextField(
          key: const ValueKey('tools-search'),
          controller: _search,
          autofocus: false,
          textInputAction: TextInputAction.search,
          decoration: InputDecoration(
            hintText: l.t('ui.search_modules'),
            prefixIcon: Padding(
              padding: const EdgeInsetsDirectional.only(start: 10, end: 4),
              child: Container(
                width: 34,
                height: 34,
                decoration: BoxDecoration(
                  color: c.accentSoft,
                  borderRadius: BorderRadius.circular(10),
                ),
                child: Icon(Icons.search_rounded, size: 18, color: c.accent),
              ),
            ),
            suffixIcon: _query.isEmpty
                ? null
                : IconButton(
                    tooltip: l.t('ui.clear'),
                    icon: const Icon(Icons.close_rounded, size: 18),
                    onPressed: () {
                      _search.clear();
                      setState(() => _query = '');
                    },
                  ),
          ),
          onChanged: (value) => setState(() => _query = value),
        ),
        const SizedBox(height: 16),
        if (frequent.isNotEmpty) ...[
          Column(
            key: const ValueKey('tools-frequently-used'),
            crossAxisAlignment: CrossAxisAlignment.stretch,
            children: [
              SectionLabel(
                l.t('ui.frequently_used'),
                icon: Icons.history_rounded,
              ),
              const SizedBox(height: 8),
              Wrap(
                spacing: 8,
                runSpacing: 8,
                children: [
                  for (final item in frequent)
                    ConstrainedBox(
                      constraints: const BoxConstraints(maxWidth: 240),
                      child: ActionChip(
                        avatar: Icon(item.icon, size: 16, color: c.accent),
                        label: Text(
                          item.label,
                          maxLines: 1,
                          overflow: TextOverflow.ellipsis,
                        ),
                        onPressed: () {
                          if (item.favorite != null) {
                            widget.onOpen(
                              item.page,
                              seed: item.favorite!.input,
                              fields: item.favorite!.fields,
                            );
                          } else {
                            widget.onOpen(item.page);
                          }
                        },
                      ),
                    ),
                ],
              ),
            ],
          ),
          const SizedBox(height: 16),
        ],
        SingleChildScrollView(
          key: const ValueKey('tools-branches'),
          scrollDirection: Axis.horizontal,
          padding: const EdgeInsets.symmetric(vertical: 2),
          child: Row(
            children: [
              for (final branch in branches)
                _ToolsBranchChip(
                  branch: branch,
                  selected: tokens.isEmpty && activeBranch.id == branch.id,
                  onTap: () {
                    setState(() {
                      _branchId = branch.id;
                      _query = '';
                      _search.clear();
                    });
                    widget.onBranchChanged?.call(branch.id);
                  },
                ),
            ],
          ),
        ),
        const SizedBox(height: 18),
        if (tokens.isNotEmpty) ...[
          if (matches.isEmpty)
            SoftCard(
              child: Row(
                children: [
                  Icon(Icons.search_off_rounded, size: 20, color: c.muted),
                  const SizedBox(width: 10),
                  Expanded(
                    child: Text(
                      l.t('ui.no_module_matches_that_search'),
                      style: Theme.of(context).textTheme.bodyMedium,
                    ),
                  ),
                ],
              ),
            )
          else
            _ToolsLinkGrid(l10n: l, entries: matches, onOpen: widget.onOpen),
        ] else ...[
          if (activeBranch.blurb != null) ...[
            Container(
              padding: const EdgeInsetsDirectional.fromSTEB(12, 10, 12, 10),
              decoration: BoxDecoration(
                color: c.cardAlt,
                borderRadius: BorderRadius.circular(OdeRadius.md),
                border: Border.all(color: c.line, width: OdeBorder.hairline),
              ),
              child: Row(
                crossAxisAlignment: CrossAxisAlignment.start,
                children: [
                  Icon(activeBranch.icon, size: 17, color: c.accent),
                  const SizedBox(width: 10),
                  Expanded(
                    child: Text(
                      activeBranch.blurb!,
                      style: Theme.of(context).textTheme.bodySmall
                          ?.copyWith(color: c.muted, height: 1.45),
                    ),
                  ),
                ],
              ),
            ),
            const SizedBox(height: 14),
          ],
          _ToolsBranchBody(
            key: ValueKey('tools-body-${activeBranch.id}'),
            l10n: l,
            entries: activeBranch.children,
            onOpen: widget.onOpen,
            autoExpandAll: tokens.isNotEmpty,
          ),
        ],
        const SizedBox(height: 32),
      ],
    );
  }
}

List<_DrawerEntry> _flattenNav(List<_DrawerEntry> entries) {
  final result = <_DrawerEntry>[];
  for (final entry in entries) {
    if (entry.isGroup) {
      result.addAll(_flattenNav(entry.children));
    } else {
      result.add(entry);
    }
  }
  return result;
}

/// True on phones and tablets, where keyboard hints do not apply.
bool get _isMobilePlatform =>
    !kIsWeb &&
    (defaultTargetPlatform == TargetPlatform.android ||
        defaultTargetPlatform == TargetPlatform.iOS);

/// Page indices reachable from the drawer and the command palette.
@visibleForTesting
List<int> navReachableIndices(L10n l10n) => [
  for (final entry in _flattenNav(_navSections(l10n)))
    if (entry.index != null) entry.index!,
];

/// Drawer labels after catalogue lookup, in menu order. An unresolved key
/// renders verbatim as `nav.66.label`, so the curriculum guard can reject it.
@visibleForTesting
List<String> navResolvedLabels(L10n l10n) => [
  for (final entry in _flattenNav(_navSections(l10n))) entry.label,
];

/// Labels of groups that still wrap exactly one child. The drawer normalizer
/// must keep this list empty at every depth.
@visibleForTesting
List<String> navSingleChildGroupLabels(L10n l10n) {
  final violations = <String>[];
  void walk(List<_DrawerEntry> entries) {
    for (final entry in entries) {
      if (!entry.isGroup) continue;
      if (entry.children.length == 1) violations.add(entry.label);
      walk(entry.children);
    }
  }

  walk(_navSections(l10n));
  return violations;
}

/// Collapses groups that only hold a single entry.
///
/// A one-child group makes the user open a folder that repeats the destination
/// underneath. Promoting the child keeps the drawer flat without special-casing
/// any particular index, so future single-entry groups collapse automatically.
List<_DrawerEntry> _collapseSingleChildGroups(List<_DrawerEntry> entries) {
  final result = <_DrawerEntry>[];
  for (final entry in entries) {
    if (!entry.isGroup) {
      result.add(entry);
      continue;
    }
    final children = _collapseSingleChildGroups(entry.children);
    if (children.length == 1) {
      result.add(children.single);
    } else {
      result.add(
        _DrawerEntry.group(
          icon: entry.icon,
          label: entry.label,
          hint: entry.hint,
          children: children,
        ),
      );
    }
  }
  return result;
}

_DrawerEntry _discreteGroup(L10n l10n) {
  _DrawerEntry link(int page, IconData icon, String labelKey) =>
      _DrawerEntry.link(index: page, icon: icon, label: l10n.t(labelKey));

  return _DrawerEntry.group(
    icon: Icons.calculate_rounded,
    label: l10n.t('ui.area.discrete'),
    hint: l10n.t('ui.area.discrete.blurb'),
    children: [
      link(221, Icons.calculate_rounded, 'topic.discrete_combinations.title'),
      link(222, Icons.swap_horiz_rounded, 'topic.discrete_permutations.title'),
      link(223, Icons.shuffle_rounded, 'topic.discrete_derangements.title'),
      link(224, Icons.account_tree_rounded, 'topic.discrete_stirling.title'),
      link(225, Icons.bubble_chart_rounded, 'topic.discrete_bell.title'),
      link(226, Icons.polyline_rounded, 'topic.discrete_catalan.title'),
      link(227, Icons.grid_view_rounded, 'topic.discrete_partitions.title'),
      link(228, Icons.repeat_rounded, 'topic.discrete_recurrence.title'),
      link(229, Icons.rule_rounded, 'topic.discrete_crt.title'),
      link(230, Icons.lock_rounded, 'topic.discrete_modinv.title'),
      link(231, Icons.toggle_on_rounded, 'topic.discrete_boolean.title'),
      link(232, Icons.route_rounded, 'topic.discrete_graph_paths.title'),
      link(233, Icons.hub_rounded, 'topic.discrete_graph_structure.title'),
      link(258, Icons.verified_rounded, 'topic.discrete_isprime.title'),
      link(259, Icons.call_split_rounded, 'topic.discrete_factorize.title'),
      link(260, Icons.percent_rounded, 'topic.discrete_phi.title'),
      link(264, Icons.sync_alt_rounded, 'topic.discrete_gcd.title'),
      link(265, Icons.functions_rounded, 'topic.discrete_genfunc.title'),
      link(266, Icons.groups_rounded, 'topic.discrete_group.title'),
      link(261, Icons.account_tree_rounded, 'topic.discrete_relation.title'),
    ],
  );
}

_DrawerEntry _probabilityGroup(L10n l10n) {
  _DrawerEntry link(int page, IconData icon, String labelKey) =>
      _DrawerEntry.link(index: page, icon: icon, label: l10n.t(labelKey));

  return _DrawerEntry.group(
    icon: Icons.insights_rounded,
    label: l10n.t('ui.area.probability'),
    hint: l10n.t('ui.area.probability.blurb'),
    children: [
      link(234, Icons.call_split_rounded, 'topic.prob_bayes.title'),
      link(235, Icons.merge_type_rounded, 'topic.prob_total.title'),
      link(236, Icons.bar_chart_rounded, 'topic.prob_binomial.title'),
      link(237, Icons.stairs_rounded, 'topic.prob_geometric.title'),
      link(238, Icons.repeat_on_rounded, 'topic.prob_negbinom.title'),
      link(239, Icons.inventory_2_rounded, 'topic.prob_hypergeometric.title'),
      link(240, Icons.scatter_plot_rounded, 'topic.prob_poisson.title'),
      link(241, Icons.ssid_chart_rounded, 'topic.prob_normal.title'),
      link(242, Icons.waves_rounded, 'topic.prob_gamma.title'),
      link(243, Icons.water_drop_rounded, 'topic.prob_beta.title'),
      link(244, Icons.functions_rounded, 'topic.prob_chi2.title'),
      link(245, Icons.compare_arrows_rounded, 'topic.prob_t.title'),
      link(246, Icons.balance_rounded, 'topic.prob_f.title'),
      link(247, Icons.summarize_rounded, 'topic.prob_describe.title'),
      link(248, Icons.timeline_rounded, 'topic.prob_correlation.title'),
      link(249, Icons.show_chart_rounded, 'topic.prob_regression.title'),
      link(250, Icons.straighten_rounded, 'topic.prob_ztest.title'),
      link(251, Icons.linear_scale_rounded, 'topic.prob_ttest.title'),
      link(252, Icons.compare_arrows_rounded, 'topic.prob_ttest2.title'),
      link(253, Icons.checklist_rounded, 'topic.prob_chisq_gof.title'),
      link(254, Icons.stacked_bar_chart_rounded, 'topic.prob_anova.title'),
      link(255, Icons.vertical_align_center_rounded, 'topic.prob_ci.title'),
      link(256, Icons.alt_route_rounded, 'topic.prob_markov.title'),
      link(257, Icons.functions_rounded, 'topic.prob_mgf.title'),
      link(262, Icons.grid_on_rounded, 'topic.prob_chisq_indep.title'),
      link(267, Icons.table_chart_rounded, 'topic.prob_joint.title'),
      link(268, Icons.calculate_rounded, 'topic.prob_expectation.title'),
      link(269, Icons.functions_rounded, 'topic.prob_more_distributions.title'),
      link(270, Icons.query_stats_rounded, 'topic.prob_estimation.title'),
      link(271, Icons.rule_rounded, 'topic.prob_tests_proportion.title'),
      link(
        272,
        Icons.multiline_chart_rounded,
        'topic.prob_regression_multiple.title',
      ),
    ],
  );
}

_DrawerEntry _geometryGroup(L10n l10n, {bool includeTrajectoryLinks = true}) {
  _DrawerEntry link(int page, IconData icon, String labelKey) =>
      _DrawerEntry.link(index: page, icon: icon, label: l10n.t(labelKey));

  return _DrawerEntry.group(
    icon: Icons.join_inner_rounded,
    label: l10n.t('ui.area.geometry'),
    hint: l10n.t('ui.area.geometry.blurb'),
    children: [
      link(
        kGeometryLinePage,
        Icons.straighten_rounded,
        'topic.geom_line_2d.title',
      ),
      link(
        kGeomTriangleSolverPage,
        Icons.change_history_rounded,
        'topic.geom_triangle_solver.title',
      ),
      link(
        kGeomTriangleCentersPage,
        Icons.scatter_plot_rounded,
        'topic.geom_triangle_centers.title',
      ),
      link(
        kGeomCircleTheoremsPage,
        Icons.circle_outlined,
        'topic.geom_circle_theorems.title',
      ),
      link(
        kGeomPolygonMetricsPage,
        Icons.hexagon_outlined,
        'topic.geom_polygon_metrics.title',
      ),
      link(
        kGeomSimilarityRatiosPage,
        Icons.percent_rounded,
        'topic.geom_similarity_ratios.title',
      ),
      link(
        kGeomSolids3dPage,
        Icons.view_in_ar_rounded,
        'topic.geom_solids_3d.title',
      ),
      link(
        kGeomVectors3dPage,
        Icons.threed_rotation_rounded,
        'topic.geom_vectors_3d.title',
      ),
      link(
        kGeomLinePlane3dPage,
        Icons.linear_scale_rounded,
        'topic.geom_line_plane_3d.title',
      ),
      link(
        kGeomSphere3dPage,
        Icons.public_rounded,
        'topic.geom_sphere_3d.title',
      ),
      link(
        kGeomCoordsConvertPage,
        Icons.swap_horiz_rounded,
        'topic.geom_coords_convert.title',
      ),
      link(
        kGeomCurve2dDiffPage,
        Icons.timeline_rounded,
        'topic.geom_curve_2d_diff.title',
      ),
      link(
        kGeomOsculatingEvolutePage,
        Icons.blur_circular_rounded,
        'topic.geom_osculating_evolute.title',
      ),
      link(
        kGeomFrenet3dPage,
        Icons.threed_rotation_rounded,
        'topic.geom_frenet_3d.title',
      ),
      link(
        kGeomArcReparamPage,
        Icons.straighten_rounded,
        'topic.geom_arc_reparam.title',
      ),
      link(
        kGeomIsoclinesPage,
        Icons.grid_on_rounded,
        'topic.geom_isoclines.title',
      ),
      link(
        kGeomPhaseGeometryPage,
        Icons.scatter_plot_rounded,
        'topic.geom_phase_geometry.title',
      ),
      link(
        kGeomTransform2dPage,
        Icons.transform_rounded,
        'topic.geom_transform_2d.title',
      ),
      link(
        kGeomTransform3dPage,
        Icons.threed_rotation_rounded,
        'topic.geom_transform_3d.title',
      ),
      link(
        kGeomConicClassifyPage,
        Icons.adjust_rounded,
        'topic.geom_conic_classify.title',
      ),
      link(
        273,
        Icons.architecture_rounded,
        'topic.geom_conic_properties.title',
      ),
      link(
        kGeomQuadricClassifyPage,
        Icons.blur_circular_rounded,
        'topic.geom_quadric_classify.title',
      ),
      link(
        kGeomQuadraticFormPage,
        Icons.grid_4x4_rounded,
        'topic.geom_quadratic_form.title',
      ),
      link(
        kGeomLeastSquaresFitPage,
        Icons.show_chart_rounded,
        'topic.geom_least_squares_fit.title',
      ),
      link(
        kGeomSurfaceTangentPage,
        Icons.architecture_rounded,
        'topic.geom_surface_tangent.title',
      ),
      link(
        kGeomFirstFundamentalPage,
        Icons.straighten_rounded,
        'topic.geom_first_fundamental.title',
      ),
      link(
        kGeomSecondFundamentalPage,
        Icons.layers_rounded,
        'topic.geom_second_fundamental.title',
      ),
      link(
        kGeomSurfaceCurvaturePage,
        Icons.blur_on_rounded,
        'topic.geom_surface_curvature.title',
      ),
      link(274, Icons.public_rounded, 'topic.geom_riemann_metric.title'),
      link(
        kGeomSurfaceCurvesPage,
        Icons.gesture_rounded,
        'topic.geom_surface_curves.title',
      ),
      link(
        kGeomChristoffelPage,
        Icons.grid_on_rounded,
        'topic.geom_christoffel.title',
      ),
      link(
        kGeomGeodesicsPage,
        Icons.route_rounded,
        'topic.geom_geodesics.title',
      ),
      link(
        kGeomGlobalSurfacePage,
        Icons.travel_explore_rounded,
        'topic.geom_global_surface.title',
      ),
      link(
        kGeomProjective2dPage,
        Icons.filter_center_focus_rounded,
        'topic.geom_projective_2d.title',
      ),
      link(
        kGeomBarycentricPage,
        Icons.pie_chart_outline_rounded,
        'topic.geom_barycentric.title',
      ),
      link(
        kGeomResultantElimPage,
        Icons.functions_rounded,
        'topic.geom_resultant_elim.title',
      ),
      link(
        kGeomBezierSplinePage,
        Icons.draw_rounded,
        'topic.geom_bezier_spline.title',
      ),
      link(
        kGeomVoronoiDelaunayPage,
        Icons.hub_rounded,
        'topic.geom_voronoi_delaunay.title',
      ),
      link(
        kGeomPolygonClipPage,
        Icons.crop_rounded,
        'topic.geom_polygon_clip.title',
      ),
      link(
        kGeomConvexHullPage,
        Icons.scatter_plot_rounded,
        'topic.geom_convex_hull.title',
      ),
      link(
        kGeomMeshSimplifyPage,
        Icons.deblur_rounded,
        'topic.geom_mesh_simplify.title',
      ),
      link(
        kImplicitSurfacePage,
        Icons.view_in_ar_rounded,
        'ui.implicit_surface',
      ),
      link(kCurve3DPage, Icons.timeline_rounded, 'ui.curve_3d'),
      link(kParamSurfacePage, Icons.grid_3x3_rounded, 'ui.param_surface_3d'),
      // The drawer lists these four workbenches under their own chapters, so
      // repeating them here would duplicate search and history entries.
      if (includeTrajectoryLinks) ...[
        link(4, Icons.join_inner_rounded, 'ui.envelope'),
        link(20, Icons.swap_calls_rounded, 'ui.orthogonal_trajectories'),
        // Oblique trajectories are a secondary route from the envelope page.
        link(21, Icons.swap_horiz_rounded, 'ui.oblique_trajectories'),
        link(3, Icons.grid_on_rounded, 'ui.wronskian'),
      ],
    ],
  );
}

List<_DrawerEntry> _navSections(L10n l10n) {
  _DrawerEntry soon(int index, IconData icon, String labelKey) =>
      _DrawerEntry.link(index: index, icon: icon, label: l10n.t(labelKey));

  // An implemented curriculum slot.  It looks like a normal link because the
  // workbench behind it is ready, not a reserved placeholder.
  _DrawerEntry topic(int index, IconData icon, String labelKey) =>
      _DrawerEntry.link(index: index, icon: icon, label: l10n.t(labelKey));

  return _collapseSingleChildGroups(<_DrawerEntry>[
    _DrawerEntry.group(
      icon: Icons.grid_on_rounded,
      label: l10n.t('nav.group.linalg'),
      hint: l10n.t('ui.matrices_eigenvalues'),
      children: [
        _DrawerEntry.link(
          index: 1,
          icon: Icons.dashboard_customize_rounded,
          label: l10n.t('linalg.home.overview'),
          hint: l10n.t('linalg.home.subtitle'),
        ),
        _DrawerEntry.group(
          icon: Icons.table_rows_rounded,
          label: l10n.t('nav.group.linalg.matrices'),
          children: [
            topic(127, Icons.table_rows_rounded, 'topic.linalg_rank.title'),
            topic(128, Icons.calculate_rounded, 'topic.linalg_det.title'),
            topic(129, Icons.flip_rounded, 'topic.linalg_inverse.title'),
            topic(130, Icons.call_split_rounded, 'topic.linalg_lu.title'),
            topic(126, Icons.calculate_rounded, 'topic.linear_solve.title'),
          ],
        ),
        _DrawerEntry.group(
          icon: Icons.blur_on_rounded,
          label: l10n.t('nav.group.linalg.vector_spaces'),
          children: [
            topic(131, Icons.blur_on_rounded, 'topic.linalg_span.title'),
            topic(132, Icons.rule_rounded, 'topic.linalg_independence.title'),
            topic(133, Icons.account_tree_rounded, 'topic.linalg_basis.title'),
            topic(
              134,
              Icons.my_location_rounded,
              'topic.linalg_coordinates.title',
            ),
            topic(
              135,
              Icons.swap_horiz_rounded,
              'topic.linalg_change_basis.title',
            ),
            topic(136, Icons.checklist_rounded, 'topic.linalg_subspace.title'),
            topic(144, Icons.hub_rounded, 'topic.linalg_graph.title'),
          ],
        ),
        _DrawerEntry.group(
          icon: Icons.vertical_align_center_rounded,
          label: l10n.t('nav.group.linalg.orthogonality'),
          children: [
            topic(
              137,
              Icons.vertical_align_center_rounded,
              'topic.linalg_projection.title',
            ),
            topic(
              138,
              Icons.auto_fix_high_rounded,
              'topic.linalg_gram_schmidt.title',
            ),
            topic(139, Icons.qr_code_2_rounded, 'topic.linalg_qr.title'),
            topic(
              140,
              Icons.show_chart_rounded,
              'topic.linalg_least_squares.title',
            ),
            topic(
              143,
              Icons.blur_circular_rounded,
              'topic.linalg_orthogonal_complement.title',
            ),
            topic(145, Icons.graphic_eq_rounded, 'topic.linalg_fft.title'),
          ],
        ),
        _DrawerEntry.group(
          icon: Icons.filter_center_focus_rounded,
          label: l10n.t('nav.group.linalg.eigen'),
          children: [
            topic(28, Icons.grid_4x4_rounded, 'topic.matrix_eigen.title'),
            topic(
              141,
              Icons.filter_center_focus_rounded,
              'topic.linalg_diagonalize.title',
            ),
            topic(142, Icons.bolt_rounded, 'topic.linalg_power.title'),
            topic(
              146,
              Icons.compare_arrows_rounded,
              'topic.linalg_similarity.title',
            ),
            topic(147, Icons.timeline_rounded, 'topic.linalg_matrix_exp.title'),
            topic(156, Icons.balance_rounded, 'topic.linalg_symmetric.title'),
          ],
        ),
        _DrawerEntry.group(
          icon: Icons.check_circle_rounded,
          label: l10n.t('nav.group.linalg.positive'),
          children: [
            topic(
              148,
              Icons.check_circle_rounded,
              'topic.linalg_positive_definite.title',
            ),
            topic(149, Icons.auto_graph_rounded, 'topic.linalg_svd.title'),
          ],
        ),
        _DrawerEntry.group(
          icon: Icons.straighten_rounded,
          label: l10n.t('nav.group.linalg.numerical'),
          children: [
            topic(150, Icons.straighten_rounded, 'topic.linalg_norm.title'),
            topic(
              151,
              Icons.trending_up_rounded,
              'topic.linalg_power_iteration.title',
            ),
            topic(
              152,
              Icons.qr_code_2_rounded,
              'topic.linalg_qr_algorithm.title',
            ),
            topic(153, Icons.sync_rounded, 'topic.linalg_iterative.title'),
          ],
        ),
        _DrawerEntry.group(
          icon: Icons.linear_scale_rounded,
          label: l10n.t('nav.group.linalg.optimization'),
          children: [
            topic(154, Icons.linear_scale_rounded, 'topic.linalg_lp.title'),
            topic(155, Icons.sports_esports_rounded, 'topic.linalg_game.title'),
          ],
        ),
        _DrawerEntry.group(
          icon: Icons.calculate_rounded,
          label: l10n.t('nav.group.linalg.arithmetic'),
          children: [
            topic(275, Icons.add_box_rounded, 'topic.linalg_matrix_add.title'),
            topic(
              276,
              Icons.exposure_rounded,
              'topic.linalg_matrix_scalar.title',
            ),
            topic(
              277,
              Icons.grid_view_rounded,
              'topic.linalg_matrix_multiply.title',
            ),
            topic(278, Icons.flip_rounded, 'topic.linalg_transpose.title'),
            topic(279, Icons.drag_handle_rounded, 'topic.linalg_trace.title'),
            topic(280, Icons.table_chart_rounded, 'topic.linalg_rref.title'),
            topic(281, Icons.functions_rounded, 'topic.linalg_gaussian.title'),
          ],
        ),
        _DrawerEntry.group(
          icon: Icons.straighten_rounded,
          label: l10n.t('nav.group.linalg.dense_numeric'),
          children: [
            topic(
              282,
              Icons.calculate_rounded,
              'topic.linalg_numeric_solve.title',
            ),
            topic(
              283,
              Icons.flip_rounded,
              'topic.linalg_numeric_inverse.title',
            ),
            topic(
              284,
              Icons.call_split_rounded,
              'topic.linalg_numeric_lu.title',
            ),
            topic(
              285,
              Icons.qr_code_2_rounded,
              'topic.linalg_numeric_qr.title',
            ),
            topic(
              286,
              Icons.check_circle_rounded,
              'topic.linalg_numeric_cholesky.title',
            ),
            topic(
              287,
              Icons.auto_graph_rounded,
              'topic.linalg_numeric_svd.title',
            ),
            topic(
              288,
              Icons.blur_on_rounded,
              'topic.linalg_numeric_eigen.title',
            ),
            topic(
              289,
              Icons.show_chart_rounded,
              'topic.linalg_numeric_least_squares.title',
            ),
            topic(
              290,
              Icons.straighten_rounded,
              'topic.linalg_numeric_norm.title',
            ),
          ],
        ),
        _DrawerEntry.group(
          icon: Icons.hub_rounded,
          label: l10n.t('nav.group.linalg.sparse'),
          children: [
            topic(291, Icons.sync_rounded, 'topic.linalg_sparse_solve.title'),
            topic(
              292,
              Icons.trending_up_rounded,
              'topic.linalg_sparse_power.title',
            ),
          ],
        ),
        _DrawerEntry.group(
          icon: Icons.blur_on_rounded,
          label: l10n.t('nav.group.linalg.advanced'),
          children: [
            topic(
              293,
              Icons.blur_on_rounded,
              'topic.linalg_complex_hermitian.title',
            ),
            topic(294, Icons.grid_on_rounded, 'topic.linalg_schur_polar.title'),
            topic(
              295,
              Icons.auto_graph_rounded,
              'topic.linalg_generalized_eigen.title',
            ),
            topic(
              296,
              Icons.compare_arrows_rounded,
              'topic.linalg_jordan.title',
            ),
            topic(
              297,
              Icons.tune_rounded,
              'topic.linalg_preconditioning.title',
            ),
            topic(298, Icons.trending_up_rounded, 'topic.linalg_krylov.title'),
            topic(299, Icons.compress_rounded, 'topic.linalg_low_rank.title'),
            topic(
              300,
              Icons.show_chart_rounded,
              'topic.linalg_regularization.title',
            ),
            topic(
              301,
              Icons.functions_rounded,
              'topic.linalg_matrix_equations.title',
            ),
            topic(
              302,
              Icons.timeline_rounded,
              'topic.linalg_matrix_functions.title',
            ),
          ],
        ),
      ],
    ),
    _DrawerEntry.group(
      icon: Icons.functions_rounded,
      label: l10n.t('ui.differential_equations'),
      hint: l10n.t('ui.area.de.blurb'),
      children: [
        // The solver is the primary action, so it stays above the curriculum
        // groups even though it is a single link.
        _DrawerEntry.link(
          index: 2,
          icon: Icons.edit_note_rounded,
          label: l10n.t('ui.solve_an_equation'),
          hint: l10n.t('ui.forms'),
        ),
        _DrawerEntry.group(
          icon: Icons.alt_route_rounded,
          label: l10n.t('nav.group.ch2'),
          children: [
            soon(98, Icons.explore_rounded, 'nav.98.label'),
            soon(66, Icons.compare_arrows_rounded, 'nav.66.label'),
            soon(99, Icons.linear_scale_rounded, 'nav.99.label'),
            soon(100, Icons.call_split_rounded, 'nav.100.label'),
            soon(101, Icons.rule_rounded, 'nav.101.label'),
            soon(102, Icons.balance_rounded, 'nav.102.label'),
            soon(103, Icons.functions_rounded, 'nav.103.label'),
            soon(67, Icons.verified_user_rounded, 'nav.67.label'),
            soon(68, Icons.format_list_numbered_rounded, 'nav.68.label'),
          ],
        ),
        _DrawerEntry.group(
          icon: Icons.vibration_rounded,
          label: l10n.t('nav.group.ch3'),
          children: [
            topic(3, Icons.grid_on_rounded, 'ui.wronskian'),
            soon(104, Icons.push_pin_rounded, 'nav.104.label'),
            soon(105, Icons.blur_on_rounded, 'nav.105.label'),
            soon(106, Icons.repeat_rounded, 'nav.106.label'),
            soon(107, Icons.add_circle_outline_rounded, 'nav.107.label'),
            soon(108, Icons.tune_rounded, 'nav.108.label'),
            topic(50, Icons.architecture_rounded, 'topic.spring_mass.title'),
            topic(
              51,
              Icons.vibration_rounded,
              'topic.damped_oscillation.title',
            ),
            topic(52, Icons.electrical_services_rounded, 'topic.circuit.title'),
            soon(69, Icons.graphic_eq_rounded, 'nav.69.label'),
          ],
        ),
        _DrawerEntry.group(
          icon: Icons.stairs_rounded,
          label: l10n.t('nav.group.ch4'),
          children: [
            soon(70, Icons.functions_rounded, 'nav.70.label'),
            soon(109, Icons.layers_rounded, 'nav.109.label'),
            soon(110, Icons.layers_clear_rounded, 'nav.110.label'),
            soon(71, Icons.tune_rounded, 'nav.71.label'),
          ],
        ),
        _DrawerEntry.group(
          icon: Icons.auto_graph_rounded,
          label: l10n.t('ui.series_special_functions'),
          children: [
            topic(32, Icons.auto_graph_rounded, 'topic.series_power.title'),
            topic(
              33,
              Icons.adjust_rounded,
              'topic.series_singular_points.title',
            ),
            topic(
              35,
              Icons.legend_toggle_rounded,
              'topic.special_legendre.title',
            ),
            topic(111, Icons.functions_rounded, 'topic.euler_equations.title'),
            topic(
              34,
              Icons.account_tree_rounded,
              'topic.series_frobenius.title',
            ),
            topic(36, Icons.cyclone_rounded, 'topic.special_bessel.title'),
          ],
        ),
        _DrawerEntry.group(
          icon: Icons.transform_rounded,
          label: l10n.t('ui.transforms'),
          children: [
            topic(37, Icons.transform_rounded, 'topic.laplace.title'),
            topic(
              114,
              Icons.linear_scale_rounded,
              'topic.transform_derivatives.title',
            ),
            topic(115, Icons.rule_rounded, 'topic.laplace_ivp.title'),
            topic(38, Icons.u_turn_left_rounded, 'topic.inverse_laplace.title'),
            topic(72, Icons.stairs_rounded, 'topic.step_functions.title'),
            topic(73, Icons.bolt_rounded, 'topic.discontinuous_forcing.title'),
            topic(74, Icons.flash_on_rounded, 'topic.impulse.title'),
            topic(39, Icons.join_full_rounded, 'topic.convolution.title'),
          ],
        ),
        _DrawerEntry.group(
          icon: Icons.account_tree_rounded,
          label: l10n.t('nav.group.ch7'),
          children: [
            topic(27, Icons.hub_rounded, 'topic.linear_system.title'),
            topic(75, Icons.account_tree_rounded, 'topic.system_theory.title'),
            topic(
              76,
              Icons.blur_on_rounded,
              'topic.system_complex_eigen.title',
            ),
            topic(77, Icons.grid_4x4_rounded, 'topic.system_fundamental.title'),
            topic(78, Icons.repeat_rounded, 'topic.system_repeated.title'),
            topic(
              79,
              Icons.add_circle_outline_rounded,
              'topic.system_nonhomogeneous.title',
            ),
          ],
        ),
        _DrawerEntry.group(
          icon: Icons.scatter_plot_rounded,
          label: l10n.t('nav.group.ch9'),
          children: [
            topic(29, Icons.scatter_plot_rounded, 'topic.phase_portrait.title'),
            topic(30, Icons.place_rounded, 'topic.critical_points.title'),
            topic(31, Icons.pets_rounded, 'topic.predator_prey.title'),
            topic(
              81,
              Icons.compare_arrows_rounded,
              'topic.competing_species.title',
            ),
            topic(82, Icons.trending_down_rounded, 'topic.liapunov.title'),
            topic(83, Icons.all_inclusive_rounded, 'topic.limit_cycle.title'),
            topic(
              84,
              Icons.scatter_plot_rounded,
              'topic.chaos_attractor.title',
            ),
            topic(
              112,
              Icons.linear_scale_rounded,
              'topic.local_linearization.title',
            ),
          ],
        ),
        _DrawerEntry.group(
          icon: Icons.calculate_rounded,
          label: l10n.t('ui.numerical_methods'),
          children: [
            topic(42, Icons.straighten_rounded, 'topic.euler.title'),
            topic(65, Icons.linear_scale_rounded, 'topic.heun.title'),
            topic(43, Icons.stacked_line_chart_rounded, 'topic.rk4.title'),
            topic(
              44,
              Icons.format_list_numbered_rounded,
              'topic.multistep.title',
            ),
            topic(
              45,
              Icons.error_outline_rounded,
              'topic.error_convergence.title',
            ),
            topic(
              80,
              Icons.stacked_line_chart_rounded,
              'topic.system_rk4.title',
            ),
          ],
        ),
        _DrawerEntry.group(
          icon: Icons.grid_on_rounded,
          label: l10n.t('nav.group.ch10'),
          children: [
            topic(
              40,
              Icons.multiline_chart_rounded,
              'topic.fourier_series.title',
            ),
            topic(86, Icons.rule_rounded, 'topic.fourier_convergence.title'),
            topic(87, Icons.balance_rounded, 'topic.fourier_even_odd.title'),
            topic(57, Icons.call_split_rounded, 'topic.pde_separation.title'),
            topic(58, Icons.local_fire_department_rounded, 'topic.heat.title'),
            topic(
              88,
              Icons.local_fire_department_rounded,
              'topic.heat_derivation.title',
            ),
            topic(
              113,
              Icons.local_fire_department_rounded,
              'topic.heat_other_bc.title',
            ),
            topic(59, Icons.waves_rounded, 'topic.wave.title'),
            topic(89, Icons.waves_rounded, 'topic.wave_derivation.title'),
            topic(60, Icons.blur_circular_rounded, 'topic.laplace_pde.title'),
            topic(85, Icons.straighten_rounded, 'topic.bvp_two_point.title'),
          ],
        ),
        _DrawerEntry.group(
          icon: Icons.auto_graph_rounded,
          label: l10n.t('nav.group.ch11'),
          children: [
            topic(90, Icons.link_rounded, 'topic.bvp_occurrence.title'),
            topic(91, Icons.auto_graph_rounded, 'topic.sturm_liouville.title'),
            topic(
              92,
              Icons.add_chart_rounded,
              'topic.bvp_nonhomogeneous.title',
            ),
            topic(
              93,
              Icons.adjust_rounded,
              'topic.sturm_liouville_singular.title',
            ),
            topic(94, Icons.cyclone_rounded, 'topic.bessel_series.title'),
            topic(95, Icons.functions_rounded, 'topic.orthogonal_series.title'),
          ],
        ),
        _DrawerEntry.group(
          icon: Icons.science_rounded,
          label: l10n.t('ui.applications'),
          children: [
            topic(46, Icons.trending_up_rounded, 'topic.growth_decay.title'),
            topic(47, Icons.thermostat_rounded, 'topic.cooling.title'),
            topic(48, Icons.groups_rounded, 'topic.logistic.title'),
            topic(49, Icons.science_rounded, 'topic.mixing.title'),
            topic(53, Icons.arrow_downward_rounded, 'topic.falling_body.title'),
            _DrawerEntry.link(
              index: 4,
              icon: Icons.join_inner_rounded,
              label: l10n.t('ui.envelope'),
            ),
            _DrawerEntry.link(
              index: 20,
              icon: Icons.swap_calls_rounded,
              label: l10n.t('ui.orthogonal_trajectories'),
              hint: l10n.t('ui.right_angles'),
            ),
          ],
        ),
      ],
    ),
    _DrawerEntry.group(
      icon: Icons.calculate_rounded,
      label: l10n.t('ui.differential_integral'),
      hint: l10n.t('ui.area.calculus.blurb'),
      children: [
        _DrawerEntry.group(
          icon: Icons.category_rounded,
          label: l10n.t('nav.group.calculus_foundations'),
          children: [
            _DrawerEntry.link(
              index: 7,
              icon: Icons.linear_scale_rounded,
              label: l10n.t('ui.limit'),
              hint: l10n.t('ui.both_sides'),
            ),
            _DrawerEntry.link(
              index: 8,
              icon: Icons.timeline_rounded,
              label: l10n.t('ui.continuity'),
            ),
            _DrawerEntry.link(
              index: 9,
              icon: Icons.explore_rounded,
              label: l10n.t('ui.domain_range'),
              hint: l10n.t('ui.plot'),
            ),
          ],
        ),
        _DrawerEntry.group(
          icon: Icons.drive_file_rename_outline_rounded,
          label: l10n.t('nav.group.calculus_differentiation'),
          children: [
            _DrawerEntry.link(
              index: 5,
              icon: Icons.drive_file_rename_outline_rounded,
              label: l10n.t('ui.derivative'),
              hint: l10n.t('ui.1st_10th_order'),
            ),
            _DrawerEntry.group(
              icon: Icons.insights_rounded,
              label: l10n.t('ui.applications_of_the_derivative'),
              children: [
                _DrawerEntry.link(
                  index: 10,
                  icon: Icons.insights_rounded,
                  label: l10n.t('ui.function_behaviour'),
                ),
                _DrawerEntry.link(
                  index: 11,
                  icon: Icons.show_chart_rounded,
                  label: l10n.t('ui.tangent_normal'),
                ),
                _DrawerEntry.link(
                  index: 12,
                  icon: Icons.vertical_align_bottom_rounded,
                  label: l10n.t('ui.optimisation'),
                ),
                _DrawerEntry.link(
                  index: 13,
                  icon: Icons.speed_rounded,
                  label: l10n.t('ui.related_rates'),
                ),
                _DrawerEntry.group(
                  icon: Icons.rule_rounded,
                  label: l10n.t('ui.important_theorems'),
                  children: [
                    _DrawerEntry.link(
                      index: 14,
                      icon: Icons.compare_arrows_rounded,
                      label: l10n.t('ui.l_h_pital_s_rule'),
                    ),
                    _DrawerEntry.link(
                      index: 15,
                      icon: Icons.rule_rounded,
                      label: l10n.t('ui.mean_value_theorem'),
                    ),
                    _DrawerEntry.link(
                      index: 16,
                      icon: Icons.horizontal_rule_rounded,
                      label: l10n.t('ui.rolle_s_theorem'),
                    ),
                    _DrawerEntry.link(
                      index: 18,
                      icon: Icons.menu_book_rounded,
                      label: l10n.t('ui.derivative_theorems_complete'),
                    ),
                  ],
                ),
              ],
            ),
          ],
        ),
        _DrawerEntry.group(
          icon: Icons.integration_instructions_rounded,
          label: l10n.t('nav.group.calculus_integration'),
          children: [
            _DrawerEntry.link(
              index: 6,
              icon: Icons.integration_instructions_rounded,
              label: l10n.t('ui.integral'),
              hint: l10n.t('ui.1d_2d_3d'),
            ),
            _DrawerEntry.link(
              index: 24,
              icon: Icons.architecture_rounded,
              label: l10n.t('ui.integral_applications'),
              hint: l10n.t('ui.area_volume'),
            ),
            topic(
              97,
              Icons.integration_instructions_rounded,
              'topic.integration_techniques.title',
            ),
          ],
        ),
        _DrawerEntry.group(
          icon: Icons.multiline_chart_rounded,
          label: l10n.t('nav.group.calculus_series'),
          children: [
            _DrawerEntry.link(
              index: 23,
              icon: Icons.polyline_rounded,
              label: l10n.t('ui.taylor_maclaurin'),
              hint: l10n.t('ui.polynomial'),
            ),
            _DrawerEntry.link(
              index: 26,
              icon: Icons.waves_rounded,
              label: l10n.t('ui.series_convergence'),
              hint: l10n.t('ui.tests'),
            ),
          ],
        ),
        _DrawerEntry.group(
          icon: Icons.extension_rounded,
          label: l10n.t('nav.group.calculus_further'),
          children: [
            _DrawerEntry.link(
              index: 25,
              icon: Icons.grid_4x4_rounded,
              label: l10n.t('ui.partial_derivatives'),
              hint: l10n.t('ui.gradient'),
            ),
            topic(96, Icons.show_chart_rounded, 'topic.transcendental.title'),
          ],
        ),
      ],
    ),
    _geometryGroup(l10n, includeTrajectoryLinks: false),
    _discreteGroup(l10n),
    _probabilityGroup(l10n),
  ]);
}

/// The four top-level shell destinations. Every tier maps the same pages; only
/// the presentation changes (bottom bar, rail or sidebar).
typedef _ShellDestination = ({
  int page,
  IconData icon,
  IconData activeIcon,
  String label,
});

List<_ShellDestination> _shellDestinations(L10n l10n) => [
  (
    page: 0,
    icon: Icons.edit_note_outlined,
    activeIcon: Icons.edit_note_rounded,
    label: l10n.t('ui.home'),
  ),
  (
    page: kToolsPage,
    icon: Icons.widgets_outlined,
    activeIcon: Icons.widgets_rounded,
    label: l10n.t('ui.tools'),
  ),
  (
    page: kNotebookPage,
    icon: Icons.menu_book_outlined,
    activeIcon: Icons.menu_book_rounded,
    label: l10n.t('ui.notebook'),
  ),
  (
    page: kSavedPage,
    icon: Icons.collections_bookmark_outlined,
    activeIcon: Icons.collections_bookmark_rounded,
    label: l10n.t('ui.library'),
  ),
];

class _ShellNavigationBar extends StatelessWidget {
  const _ShellNavigationBar({
    required this.l10n,
    required this.selected,
    required this.onSelect,
  });

  final L10n l10n;
  final int selected;
  final ValueChanged<int> onSelect;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final destinations = _shellDestinations(l10n);
    final labelStyle = WidgetStateProperty.resolveWith<TextStyle>((states) {
      final active = states.contains(WidgetState.selected);
      return TextStyle(
        fontFamily: 'Vazirmatn',
        fontSize: 10.5,
        fontWeight: active ? FontWeight.w700 : FontWeight.w500,
        color: active ? c.accent : c.muted,
      );
    });
    final iconTheme = WidgetStateProperty.resolveWith<IconThemeData>((states) {
      final active = states.contains(WidgetState.selected);
      return IconThemeData(color: active ? c.accent : c.muted, size: 22);
    });
    return Container(
      key: const ValueKey('nav-bottom'),
      decoration: BoxDecoration(
        color: c.backgroundAlt,
        border: Border(
          top: BorderSide(color: c.line, width: OdeBorder.hairline),
        ),
      ),
      child: NavigationBarTheme(
        data: NavigationBarThemeData(
          backgroundColor: Colors.transparent,
          surfaceTintColor: Colors.transparent,
          indicatorColor: c.accentSoft,
          elevation: 0,
          height: 68,
          labelTextStyle: labelStyle,
          iconTheme: iconTheme,
        ),
        child: NavigationBar(
          height: 68,
          backgroundColor: Colors.transparent,
          surfaceTintColor: Colors.transparent,
          indicatorColor: c.accentSoft,
          elevation: 0,
          selectedIndex: selected.clamp(0, destinations.length - 1),
          labelBehavior: NavigationDestinationLabelBehavior.alwaysShow,
          onDestinationSelected: (i) => onSelect(destinations[i].page),
          destinations: [
            for (final destination in destinations)
              NavigationDestination(
                icon: Icon(destination.icon),
                selectedIcon: Icon(destination.activeIcon),
                label: destination.label,
                tooltip: destination.label,
              ),
          ],
        ),
      ),
    );
  }
}

class _ShellNavigationRail extends StatelessWidget {
  const _ShellNavigationRail({
    required this.l10n,
    required this.selected,
    required this.onSelect,
    required this.onSearch,
    required this.onSettings,
    required this.onCycleTheme,
  });

  final L10n l10n;
  final int? selected;
  final ValueChanged<int> onSelect;
  final VoidCallback onSearch;
  final VoidCallback onSettings;
  final VoidCallback onCycleTheme;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final destinations = _shellDestinations(l10n);
    return Container(
      key: const ValueKey('nav-rail'),
      width: OdeBreakpoints.railWidth,
      decoration: BoxDecoration(
        color: c.backgroundAlt,
        border: BorderDirectional(
          end: BorderSide(color: c.line, width: OdeBorder.hairline),
        ),
      ),
      child: Column(
        children: [
          const SizedBox(height: 10),
          const InfinitMark(size: 26),
          const SizedBox(height: 6),
          IconButton(
            key: const ValueKey('rail-search'),
            tooltip: l10n.t('ui.search_modules_ctrl_k'),
            onPressed: onSearch,
            icon: Icon(Icons.search_rounded, size: 20, color: c.muted),
            style: IconButton.styleFrom(
              foregroundColor: c.muted,
              hoverColor: c.accent.withValues(alpha: 0.10),
              shape: const CircleBorder(),
              minimumSize: const Size(38, 38),
              padding: const EdgeInsets.all(8),
            ),
          ),
          const SizedBox(height: 4),
          Expanded(
            child: NavigationRail(
              backgroundColor: Colors.transparent,
              minWidth: OdeBreakpoints.railWidth,
              selectedIndex: selected,
              labelType: NavigationRailLabelType.selected,
              indicatorColor: c.accentSoft,
              indicatorShape: RoundedRectangleBorder(
                borderRadius: BorderRadius.circular(OdeRadius.pill),
              ),
              onDestinationSelected: (i) => onSelect(destinations[i].page),
              selectedIconTheme: IconThemeData(color: c.accent, size: 22),
              unselectedIconTheme: IconThemeData(color: c.muted, size: 21),
              selectedLabelTextStyle: TextStyle(
                fontFamily: 'Vazirmatn',
                fontSize: OdeType.micro,
                fontWeight: FontWeight.w700,
                color: c.accent,
              ),
              unselectedLabelTextStyle: TextStyle(
                fontFamily: 'Vazirmatn',
                fontSize: OdeType.micro,
                fontWeight: FontWeight.w500,
                color: c.muted,
              ),
              destinations: [
                for (final destination in destinations)
                  NavigationRailDestination(
                    icon: Tooltip(
                      message: destination.label,
                      child: Icon(destination.icon),
                    ),
                    selectedIcon: Tooltip(
                      message: destination.label,
                      child: Icon(destination.activeIcon, color: c.accent),
                    ),
                    label: Text(
                      destination.label,
                      maxLines: 1,
                      overflow: TextOverflow.ellipsis,
                    ),
                  ),
              ],
            ),
          ),
          Divider(color: c.line, height: 1),
          Padding(
            padding: const EdgeInsets.symmetric(vertical: 6),
            child: Column(
              children: [
                IconButton(
                  key: const ValueKey('rail-settings'),
                  tooltip: l10n.t('ui.settings'),
                  onPressed: onSettings,
                  icon: Icon(Icons.settings_outlined, size: 20, color: c.muted),
                  style: IconButton.styleFrom(
                    foregroundColor: c.muted,
                    hoverColor: c.accent.withValues(alpha: 0.10),
                    shape: const CircleBorder(),
                    minimumSize: const Size(38, 38),
                    padding: const EdgeInsets.all(8),
                  ),
                ),
                IconButton(
                  key: const ValueKey('rail-theme'),
                  tooltip: l10n.t('ui.theme_quick_toggle'),
                  onPressed: onCycleTheme,
                  icon: const _PaletteSwatchDot(size: 18),
                  style: IconButton.styleFrom(
                    foregroundColor: c.muted,
                    hoverColor: c.accent.withValues(alpha: 0.10),
                    shape: const CircleBorder(),
                    minimumSize: const Size(38, 38),
                    padding: const EdgeInsets.all(8),
                  ),
                ),
              ],
            ),
          ),
        ],
      ),
    );
  }
}

/// The live dual-colour swatch used by the palette quick switchers.
class _PaletteSwatchDot extends StatelessWidget {
  const _PaletteSwatchDot({required this.size});

  final double size;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    return Container(
      width: size,
      height: size,
      decoration: BoxDecoration(
        shape: BoxShape.circle,
        color: c.card,
        border: Border.all(color: c.line, width: OdeBorder.hairline),
      ),
      child: Center(
        child: Container(
          width: size * 0.56,
          height: size * 0.56,
          decoration: BoxDecoration(
            shape: BoxShape.circle,
            gradient: LinearGradient(
              begin: Alignment.topLeft,
              end: Alignment.bottomRight,
              colors: [c.accent, c.accentAlt],
            ),
          ),
        ),
      ),
    );
  }
}

class _SidebarItem extends StatelessWidget {
  const _SidebarItem({
    required this.icon,
    required this.label,
    required this.selected,
    required this.onTap,
    this.activeIcon,
    this.collapsed = false,
  });

  final IconData icon;
  final IconData? activeIcon;
  final String label;
  final bool selected;
  final VoidCallback onTap;
  final bool collapsed;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final radius = BorderRadius.circular(OdeRadius.sm);
    final content = OdeTapSurface(
      onTap: onTap,
      borderRadius: radius,
      color: selected ? c.accentSoft : Colors.transparent,
      hoverColor: selected
          ? c.accent.withValues(alpha: 0.10)
          : c.accent.withValues(alpha: 0.08),
      childBuilder: (context, hovered, focused) {
        final active = selected || hovered || focused;
        final glyph = Icon(
          selected ? (activeIcon ?? icon) : icon,
          size: 19,
          color: active ? c.accent : c.muted,
        );
        final row = ConstrainedBox(
          constraints: const BoxConstraints(minHeight: 44),
          child: Padding(
            padding: EdgeInsetsDirectional.fromSTEB(
              collapsed ? 0 : 11,
              9,
              collapsed ? 0 : 10,
              9,
            ),
            child: Row(
              mainAxisAlignment: collapsed
                  ? MainAxisAlignment.center
                  : MainAxisAlignment.start,
              children: [
                glyph,
                if (!collapsed) ...[
                  const SizedBox(width: 10),
                  Expanded(
                    child: Text(
                      label,
                      maxLines: 1,
                      overflow: TextOverflow.ellipsis,
                      style: TextStyle(
                        fontFamily: 'Vazirmatn',
                        fontSize: OdeType.label,
                        fontWeight: selected
                            ? FontWeight.w700
                            : FontWeight.w500,
                        color: active ? c.accent : c.text,
                      ),
                    ),
                  ),
                ],
              ],
            ),
          ),
        );
        if (collapsed || !selected) return row;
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
    final tip = collapsed ? label : null;
    final semantics = Semantics(
      button: true,
      selected: selected,
      label: collapsed ? label : null,
      child: content,
    );
    return Padding(
      padding: EdgeInsets.symmetric(
        horizontal: collapsed ? 8 : 10,
        vertical: 2,
      ),
      child: tip == null ? semantics : Tooltip(message: tip, child: semantics),
    );
  }
}

/// The compact palette quick switcher in the sidebar footer. The swatch dot
/// updates live from the active theme's accent and accent-alt colours.
class _SidebarPaletteSwitch extends StatelessWidget {
  const _SidebarPaletteSwitch({
    required this.label,
    required this.collapsed,
    required this.settings,
    required this.onTap,
  });

  final String label;
  final bool collapsed;
  final AppSettings settings;
  final VoidCallback onTap;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final radius = BorderRadius.circular(OdeRadius.sm);
    final content = OdeTapSurface(
      onTap: onTap,
      borderRadius: radius,
      hoverColor: c.accent.withValues(alpha: 0.08),
      childBuilder: (context, hovered, focused) {
        final active = hovered || focused;
        return ConstrainedBox(
          constraints: const BoxConstraints(minHeight: 44),
          child: Padding(
            padding: EdgeInsetsDirectional.fromSTEB(
              collapsed ? 0 : 11,
              9,
              collapsed ? 0 : 10,
              9,
            ),
            child: Row(
              mainAxisAlignment: collapsed
                  ? MainAxisAlignment.center
                  : MainAxisAlignment.start,
              children: [
                const _PaletteSwatchDot(size: 19),
                if (!collapsed) ...[
                  const SizedBox(width: 10),
                  Expanded(
                    child: Text(
                      label,
                      maxLines: 1,
                      overflow: TextOverflow.ellipsis,
                      style: TextStyle(
                        fontFamily: 'Vazirmatn',
                        fontSize: OdeType.label,
                        fontWeight: FontWeight.w500,
                        color: active ? c.accent : c.text,
                      ),
                    ),
                  ),
                ],
              ],
            ),
          ),
        );
      },
    );
    final tip = collapsed ? label : label;
    return Padding(
      padding: EdgeInsets.symmetric(
        horizontal: collapsed ? 8 : 10,
        vertical: 2,
      ),
      child: Tooltip(
        message: tip,
        child: Semantics(button: true, label: label, child: content),
      ),
    );
  }
}

/// The desktop sidebar: brand row with collapse, hairline search, four
/// destinations with filled/outlined icons and a start-edge indicator, a
/// collapsible Pinned section, Settings and the live palette quick switcher.
class _DesktopSidebar extends StatefulWidget {
  const _DesktopSidebar({
    required this.l10n,
    required this.width,
    required this.collapsed,
    required this.selected,
    required this.settingsSelected,
    required this.onSelect,
    required this.onOpenFavorite,
    required this.onSearch,
    required this.onSettings,
    required this.onCycleTheme,
    required this.onToggleCollapsed,
  });

  final L10n l10n;
  final double width;
  final bool collapsed;
  final int? selected;
  final bool settingsSelected;
  final ValueChanged<int> onSelect;
  final void Function(int page, {String? seed, Map<String, String>? fields})
  onOpenFavorite;
  final VoidCallback onSearch;
  final VoidCallback onSettings;
  final VoidCallback onCycleTheme;
  final VoidCallback onToggleCollapsed;

  @override
  State<_DesktopSidebar> createState() => _DesktopSidebarState();
}

class _DesktopSidebarState extends State<_DesktopSidebar> {
  bool _pinnedOpen = true;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final l = widget.l10n;
    final settings = SettingsScope.of(context);
    final destinations = _shellDestinations(l);
    final nav = _flattenNav(_navSections(l));
    final byPage = <int, _DrawerEntry>{
      for (final entry in nav)
        if (entry.index != null) entry.index!: entry,
    };

    final pinned =
        <({String label, IconData icon, int page, LibraryEntry? favorite})>[];
    for (final page in settings.moduleFavorites.take(5)) {
      final entry = byPage[page];
      if (entry == null) continue;
      pinned.add((
        label: entry.label,
        icon: entry.icon,
        page: page,
        favorite: null,
      ));
    }
    final remaining = 5 - pinned.length;
    if (remaining > 0) {
      for (final entry in settings.favorites.take(remaining)) {
        final destination = byPage[entry.page];
        pinned.add((
          label: entry.input.trim().isEmpty
              ? (destination?.label ?? l.t('ui.unknown_workbench'))
              : entry.input,
          icon: destination?.icon ?? Icons.functions_rounded,
          page: entry.page,
          favorite: entry,
        ));
      }
    }

    final hasPinned = pinned.isNotEmpty;
    final width = widget.collapsed
        ? OdeBreakpoints.collapsedSidebarWidth
        : widget.width;

    return AnimatedContainer(
      key: const ValueKey('nav-side'),
      duration: MediaQuery.maybeOf(context)?.disableAnimations ?? false
          ? Duration.zero
          : const Duration(milliseconds: 180),
      curve: Curves.easeOutCubic,
      width: width,
      decoration: BoxDecoration(
        color: c.backgroundAlt,
        border: BorderDirectional(
          end: BorderSide(color: c.line, width: OdeBorder.hairline),
        ),
      ),
      child: LayoutBuilder(
        builder: (context, constraints) {
          // The animated width passes through the narrow range before the
          // expanded chrome has room for its labels and shortcut badge.
          final compact = widget.collapsed || constraints.maxWidth < 160;
          final collapseButton = IconButton(
            key: const ValueKey('sidebar-collapse'),
            tooltip: l.t('ui.toggle_sidebar_shortcut'),
            onPressed: widget.onToggleCollapsed,
            icon: Icon(Icons.view_sidebar_outlined, size: 18, color: c.muted),
            style: IconButton.styleFrom(
              foregroundColor: c.muted,
              hoverColor: c.accent.withValues(alpha: 0.10),
              shape: const CircleBorder(),
              minimumSize: const Size(32, 32),
              padding: const EdgeInsets.all(7),
              visualDensity: VisualDensity.compact,
            ),
          );
          return Column(
            crossAxisAlignment: CrossAxisAlignment.stretch,
            children: [
              if (compact)
                Padding(
                  padding: const EdgeInsetsDirectional.fromSTEB(8, 10, 8, 2),
                  child: Column(
                    children: [
                      const InfinitMark(size: 26),
                      const SizedBox(height: 4),
                      collapseButton,
                    ],
                  ),
                )
              else
                Padding(
                  padding: const EdgeInsetsDirectional.fromSTEB(12, 10, 6, 4),
                  child: Row(
                    children: [
                      const InfinitMark(size: 25),
                      const SizedBox(width: 9),
                      Expanded(
                        child: Directionality(
                          textDirection: TextDirection.ltr,
                          child: Text(
                            'infinit',
                            maxLines: 1,
                            overflow: TextOverflow.ellipsis,
                            style: Theme.of(context).textTheme.titleMedium
                                ?.copyWith(
                                  fontFamily: 'SpaceGrotesk',
                                  fontWeight: FontWeight.w700,
                                  letterSpacing: -0.3,
                                ),
                          ),
                        ),
                      ),
                      collapseButton,
                    ],
                  ),
                ),
              Padding(
                padding: const EdgeInsetsDirectional.fromSTEB(10, 8, 10, 6),
                child: compact
                    ? _SidebarItem(
                        icon: Icons.search_rounded,
                        label: l.t('ui.search_modules_ctrl_k'),
                        selected: false,
                        collapsed: true,
                        onTap: widget.onSearch,
                      )
                    : _SidebarSearchButton(l10n: l, onTap: widget.onSearch),
              ),
              Padding(
                padding: const EdgeInsets.symmetric(
                  horizontal: 10,
                  vertical: 4,
                ),
                child: Column(
                  children: [
                    for (final destination in destinations)
                      _SidebarItem(
                        icon: destination.icon,
                        activeIcon: destination.activeIcon,
                        label: destination.label,
                        selected:
                            widget.selected ==
                            destinations.indexOf(destination),
                        collapsed: compact,
                        onTap: () => widget.onSelect(destination.page),
                      ),
                  ],
                ),
              ),
              if (hasPinned && !compact) ...[
                Divider(color: c.line, height: 20),
                Padding(
                  padding: const EdgeInsetsDirectional.fromSTEB(14, 0, 8, 0),
                  child: Row(
                    children: [
                      Expanded(
                        child: Text(
                          l.t('ui.pinned'),
                          maxLines: 1,
                          overflow: TextOverflow.ellipsis,
                          style: Theme.of(context).textTheme.bodySmall
                              ?.copyWith(
                                color: c.muted,
                                fontWeight: FontWeight.w700,
                              ),
                        ),
                      ),
                      IconButton(
                        tooltip: l.t(
                          _pinnedOpen ? 'ui.close_menu' : 'ui.open_menu',
                        ),
                        onPressed: () =>
                            setState(() => _pinnedOpen = !_pinnedOpen),
                        icon: Icon(
                          _pinnedOpen
                              ? Icons.expand_less_rounded
                              : Icons.expand_more_rounded,
                          size: 18,
                          color: c.muted,
                        ),
                        visualDensity: VisualDensity.compact,
                        constraints: const BoxConstraints.tightFor(
                          width: 32,
                          height: 32,
                        ),
                        padding: EdgeInsets.zero,
                      ),
                    ],
                  ),
                ),
                if (_pinnedOpen)
                  Expanded(
                    child: ListView(
                      padding: const EdgeInsets.only(bottom: 8),
                      children: [
                        for (final item in pinned)
                          _SidebarItem(
                            icon: item.icon,
                            label: item.label,
                            selected: false,
                            onTap: () {
                              if (item.favorite != null) {
                                widget.onOpenFavorite(
                                  item.page,
                                  seed: item.favorite!.input,
                                  fields: item.favorite!.fields,
                                );
                              } else {
                                widget.onSelect(item.page);
                              }
                            },
                          ),
                      ],
                    ),
                  )
                else
                  const Spacer(),
              ] else
                const Spacer(),
              Divider(color: c.line, height: 1),
              Padding(
                padding: const EdgeInsets.symmetric(
                  horizontal: 10,
                  vertical: 6,
                ),
                child: Column(
                  children: [
                    _SidebarItem(
                      icon: Icons.settings_outlined,
                      activeIcon: Icons.settings_rounded,
                      label: l.t('ui.settings'),
                      selected: widget.settingsSelected,
                      collapsed: compact,
                      onTap: widget.onSettings,
                    ),
                    _SidebarPaletteSwitch(
                      label: l.t('ui.theme_quick_toggle'),
                      collapsed: compact,
                      settings: settings,
                      onTap: widget.onCycleTheme,
                    ),
                  ],
                ),
              ),
            ],
          );
        },
      ),
    );
  }
}

class _SidebarSearchButton extends StatelessWidget {
  const _SidebarSearchButton({required this.l10n, required this.onTap});

  final L10n l10n;
  final VoidCallback onTap;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final radius = BorderRadius.circular(OdeRadius.sm);
    return Semantics(
      button: true,
      label: l10n.t('ui.search_modules_ctrl_k'),
      child: OdeTapSurface(
        tapKey: const ValueKey('sidebar-search'),
        onTap: onTap,
        borderRadius: radius,
        color: c.cardAlt,
        hoverColor: c.accent.withValues(alpha: 0.08),
        childBuilder: (context, hovered, focused) {
          final active = hovered || focused;
          return Container(
            constraints: const BoxConstraints(minHeight: 38),
            padding: const EdgeInsetsDirectional.fromSTEB(10, 7, 8, 7),
            decoration: BoxDecoration(
              borderRadius: radius,
              border: Border.all(
                color: active ? c.accent.withValues(alpha: 0.42) : c.line,
                width: OdeBorder.hairline,
              ),
            ),
            child: Row(
              children: [
                Icon(
                  Icons.search_rounded,
                  size: 16,
                  color: active ? c.accent : c.muted,
                ),
                const SizedBox(width: 8),
                Expanded(
                  child: Text(
                    l10n.t('ui.search_modules_2'),
                    maxLines: 1,
                    overflow: TextOverflow.ellipsis,
                    style: TextStyle(
                      fontFamily: 'Vazirmatn',
                      fontSize: OdeType.caption,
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
                      color: active ? c.accent.withValues(alpha: 0.42) : c.line,
                      width: OdeBorder.hairline,
                    ),
                  ),
                  child: Text(
                    'Ctrl+K',
                    textDirection: TextDirection.ltr,
                    style: TextStyle(
                      fontFamily: 'SpaceGrotesk',
                      fontSize: OdeType.micro,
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
