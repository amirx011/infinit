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
    this.seed,
    this.fields,
  }) : children = const [];

  const _DrawerEntry.group({
    required this.icon,
    required this.label,
    required this.children,
    this.hint,
  }) : index = null,
       category = _PaletteCategory.tools,
       seed = null,
       fields = null;

  /// Destination page, null for a group.
  final int? index;
  final IconData icon;
  final String label;
  final String? hint;
  final List<_DrawerEntry> children;
  final _PaletteCategory category;

  /// Problem restored when a pinned library entry is opened.
  final String? seed;
  final Map<String, String>? fields;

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
                    ? l10n.t(I18nKeys.ui_remove_from_favorites)
                    : l10n.t(I18nKeys.ui_add_to_favorites),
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

  final geometryChildren = childrenOf(l10n.t(I18nKeys.ui_area_geometry));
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
      title: l10n.t(I18nKeys.ui_area_calculus),
      blurb: l10n.t(I18nKeys.ui_area_calculus_blurb),
      children: childrenOf(l10n.t(I18nKeys.ui_differential_integral)),
    ),
    _ToolsBranch(
      id: 'de',
      icon: Icons.functions_rounded,
      title: l10n.t(I18nKeys.ui_area_de),
      blurb: l10n.t(I18nKeys.ui_area_de_blurb),
      children: childrenOf(l10n.t(I18nKeys.ui_differential_equations)),
    ),
    _ToolsBranch(
      id: 'linalg',
      icon: Icons.grid_on_rounded,
      title: l10n.t(I18nKeys.ui_area_linalg),
      blurb: l10n.t(I18nKeys.ui_area_linalg_blurb),
      children: childrenOf(l10n.t(I18nKeys.nav_group_linalg)),
    ),
    _ToolsBranch(
      id: 'geometry',
      icon: Icons.join_inner_rounded,
      title: l10n.t(I18nKeys.ui_area_geometry),
      blurb: l10n.t(I18nKeys.ui_area_geometry_blurb),
      children: geometry2d,
    ),
    _ToolsBranch(
      id: 'discrete',
      icon: Icons.calculate_rounded,
      title: l10n.t(I18nKeys.ui_area_discrete),
      blurb: l10n.t(I18nKeys.ui_area_discrete_blurb),
      children: childrenOf(l10n.t(I18nKeys.ui_area_discrete)),
    ),
    _ToolsBranch(
      id: 'probability',
      icon: Icons.insights_rounded,
      title: l10n.t(I18nKeys.ui_area_probability),
      blurb: l10n.t(I18nKeys.ui_area_probability_blurb),
      children: childrenOf(l10n.t(I18nKeys.ui_area_probability)),
    ),
    _ToolsBranch(
      id: 'visual3d',
      icon: Icons.view_in_ar_rounded,
      title: l10n.t(I18nKeys.ui_home_visual3d),
      blurb: l10n.t(I18nKeys.ui_home_visual3d_blurb),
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
              ? (destination?.label ?? l.t(I18nKeys.ui_unknown_workbench))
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
            hintText: l.t(I18nKeys.ui_search_modules),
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
                    tooltip: l.t(I18nKeys.ui_clear),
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
                l.t(I18nKeys.ui_frequently_used),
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
                      l.t(I18nKeys.ui_no_module_matches_that_search),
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
    label: l10n.t(I18nKeys.ui_area_discrete),
    hint: l10n.t(I18nKeys.ui_area_discrete_blurb),
    children: [
      link(221, Icons.calculate_rounded, I18nKeys.topic_discrete_combinations_title),
      link(222, Icons.swap_horiz_rounded, I18nKeys.topic_discrete_permutations_title),
      link(223, Icons.shuffle_rounded, I18nKeys.topic_discrete_derangements_title),
      link(224, Icons.account_tree_rounded, I18nKeys.topic_discrete_stirling_title),
      link(225, Icons.bubble_chart_rounded, I18nKeys.topic_discrete_bell_title),
      link(226, Icons.polyline_rounded, I18nKeys.topic_discrete_catalan_title),
      link(227, Icons.grid_view_rounded, I18nKeys.topic_discrete_partitions_title),
      link(228, Icons.repeat_rounded, I18nKeys.topic_discrete_recurrence_title),
      link(229, Icons.rule_rounded, I18nKeys.topic_discrete_crt_title),
      link(230, Icons.lock_rounded, I18nKeys.topic_discrete_modinv_title),
      link(231, Icons.toggle_on_rounded, I18nKeys.topic_discrete_boolean_title),
      link(232, Icons.route_rounded, I18nKeys.topic_discrete_graph_paths_title),
      link(233, Icons.hub_rounded, I18nKeys.topic_discrete_graph_structure_title),
      link(258, Icons.verified_rounded, I18nKeys.topic_discrete_isprime_title),
      link(259, Icons.call_split_rounded, I18nKeys.topic_discrete_factorize_title),
      link(260, Icons.percent_rounded, I18nKeys.topic_discrete_phi_title),
      link(264, Icons.sync_alt_rounded, I18nKeys.topic_discrete_gcd_title),
      link(265, Icons.functions_rounded, I18nKeys.topic_discrete_genfunc_title),
      link(266, Icons.groups_rounded, I18nKeys.topic_discrete_group_title),
      link(261, Icons.account_tree_rounded, I18nKeys.topic_discrete_relation_title),
    ],
  );
}

_DrawerEntry _probabilityGroup(L10n l10n) {
  _DrawerEntry link(int page, IconData icon, String labelKey) =>
      _DrawerEntry.link(index: page, icon: icon, label: l10n.t(labelKey));

  return _DrawerEntry.group(
    icon: Icons.insights_rounded,
    label: l10n.t(I18nKeys.ui_area_probability),
    hint: l10n.t(I18nKeys.ui_area_probability_blurb),
    children: [
      link(234, Icons.call_split_rounded, I18nKeys.topic_prob_bayes_title),
      link(235, Icons.merge_type_rounded, I18nKeys.topic_prob_total_title),
      link(236, Icons.bar_chart_rounded, I18nKeys.topic_prob_binomial_title),
      link(237, Icons.stairs_rounded, I18nKeys.topic_prob_geometric_title),
      link(238, Icons.repeat_on_rounded, I18nKeys.topic_prob_negbinom_title),
      link(239, Icons.inventory_2_rounded, I18nKeys.topic_prob_hypergeometric_title),
      link(240, Icons.scatter_plot_rounded, I18nKeys.topic_prob_poisson_title),
      link(241, Icons.ssid_chart_rounded, I18nKeys.topic_prob_normal_title),
      link(242, Icons.waves_rounded, I18nKeys.topic_prob_gamma_title),
      link(243, Icons.water_drop_rounded, I18nKeys.topic_prob_beta_title),
      link(244, Icons.functions_rounded, I18nKeys.topic_prob_chi2_title),
      link(245, Icons.compare_arrows_rounded, I18nKeys.topic_prob_t_title),
      link(246, Icons.balance_rounded, I18nKeys.topic_prob_f_title),
      link(247, Icons.summarize_rounded, I18nKeys.topic_prob_describe_title),
      link(248, Icons.timeline_rounded, I18nKeys.topic_prob_correlation_title),
      link(249, Icons.show_chart_rounded, I18nKeys.topic_prob_regression_title),
      link(250, Icons.straighten_rounded, I18nKeys.topic_prob_ztest_title),
      link(251, Icons.linear_scale_rounded, I18nKeys.topic_prob_ttest_title),
      link(252, Icons.compare_arrows_rounded, I18nKeys.topic_prob_ttest2_title),
      link(253, Icons.checklist_rounded, I18nKeys.topic_prob_chisq_gof_title),
      link(254, Icons.stacked_bar_chart_rounded, I18nKeys.topic_prob_anova_title),
      link(255, Icons.vertical_align_center_rounded, I18nKeys.topic_prob_ci_title),
      link(256, Icons.alt_route_rounded, I18nKeys.topic_prob_markov_title),
      link(257, Icons.functions_rounded, I18nKeys.topic_prob_mgf_title),
      link(262, Icons.grid_on_rounded, I18nKeys.topic_prob_chisq_indep_title),
      link(267, Icons.table_chart_rounded, I18nKeys.topic_prob_joint_title),
      link(268, Icons.calculate_rounded, I18nKeys.topic_prob_expectation_title),
      link(269, Icons.functions_rounded, I18nKeys.topic_prob_more_distributions_title),
      link(270, Icons.query_stats_rounded, I18nKeys.topic_prob_estimation_title),
      link(271, Icons.rule_rounded, I18nKeys.topic_prob_tests_proportion_title),
      link(
        272,
        Icons.multiline_chart_rounded,
        I18nKeys.topic_prob_regression_multiple_title,
      ),
    ],
  );
}

_DrawerEntry _geometryGroup(L10n l10n, {bool includeTrajectoryLinks = true}) {
  _DrawerEntry link(int page, IconData icon, String labelKey) =>
      _DrawerEntry.link(index: page, icon: icon, label: l10n.t(labelKey));

  return _DrawerEntry.group(
    icon: Icons.join_inner_rounded,
    label: l10n.t(I18nKeys.ui_area_geometry),
    hint: l10n.t(I18nKeys.ui_area_geometry_blurb),
    children: [
      link(
        kGeometryLinePage,
        Icons.straighten_rounded,
        I18nKeys.topic_geom_line_2d_title,
      ),
      link(
        kGeomTriangleSolverPage,
        Icons.change_history_rounded,
        I18nKeys.topic_geom_triangle_solver_title,
      ),
      link(
        kGeomTriangleCentersPage,
        Icons.scatter_plot_rounded,
        I18nKeys.topic_geom_triangle_centers_title,
      ),
      link(
        kGeomCircleTheoremsPage,
        Icons.circle_outlined,
        I18nKeys.topic_geom_circle_theorems_title,
      ),
      link(
        kGeomPolygonMetricsPage,
        Icons.hexagon_outlined,
        I18nKeys.topic_geom_polygon_metrics_title,
      ),
      link(
        kGeomSimilarityRatiosPage,
        Icons.percent_rounded,
        I18nKeys.topic_geom_similarity_ratios_title,
      ),
      link(
        kGeomSolids3dPage,
        Icons.view_in_ar_rounded,
        I18nKeys.topic_geom_solids_3d_title,
      ),
      link(
        kGeomVectors3dPage,
        Icons.threed_rotation_rounded,
        I18nKeys.topic_geom_vectors_3d_title,
      ),
      link(
        kGeomLinePlane3dPage,
        Icons.linear_scale_rounded,
        I18nKeys.topic_geom_line_plane_3d_title,
      ),
      link(
        kGeomSphere3dPage,
        Icons.public_rounded,
        I18nKeys.topic_geom_sphere_3d_title,
      ),
      link(
        kGeomCoordsConvertPage,
        Icons.swap_horiz_rounded,
        I18nKeys.topic_geom_coords_convert_title,
      ),
      link(
        kGeomCurve2dDiffPage,
        Icons.timeline_rounded,
        I18nKeys.topic_geom_curve_2d_diff_title,
      ),
      link(
        kGeomOsculatingEvolutePage,
        Icons.blur_circular_rounded,
        I18nKeys.topic_geom_osculating_evolute_title,
      ),
      link(
        kGeomFrenet3dPage,
        Icons.threed_rotation_rounded,
        I18nKeys.topic_geom_frenet_3d_title,
      ),
      link(
        kGeomArcReparamPage,
        Icons.straighten_rounded,
        I18nKeys.topic_geom_arc_reparam_title,
      ),
      link(
        kGeomIsoclinesPage,
        Icons.grid_on_rounded,
        I18nKeys.topic_geom_isoclines_title,
      ),
      link(
        kGeomPhaseGeometryPage,
        Icons.scatter_plot_rounded,
        I18nKeys.topic_geom_phase_geometry_title,
      ),
      link(
        kGeomTransform2dPage,
        Icons.transform_rounded,
        I18nKeys.topic_geom_transform_2d_title,
      ),
      link(
        kGeomTransform3dPage,
        Icons.threed_rotation_rounded,
        I18nKeys.topic_geom_transform_3d_title,
      ),
      link(
        kGeomConicClassifyPage,
        Icons.adjust_rounded,
        I18nKeys.topic_geom_conic_classify_title,
      ),
      link(
        273,
        Icons.architecture_rounded,
        I18nKeys.topic_geom_conic_properties_title,
      ),
      link(
        kGeomQuadricClassifyPage,
        Icons.blur_circular_rounded,
        I18nKeys.topic_geom_quadric_classify_title,
      ),
      link(
        kGeomQuadraticFormPage,
        Icons.grid_4x4_rounded,
        I18nKeys.topic_geom_quadratic_form_title,
      ),
      link(
        kGeomLeastSquaresFitPage,
        Icons.show_chart_rounded,
        I18nKeys.topic_geom_least_squares_fit_title,
      ),
      link(
        kGeomSurfaceTangentPage,
        Icons.architecture_rounded,
        I18nKeys.topic_geom_surface_tangent_title,
      ),
      link(
        kGeomFirstFundamentalPage,
        Icons.straighten_rounded,
        I18nKeys.topic_geom_first_fundamental_title,
      ),
      link(
        kGeomSecondFundamentalPage,
        Icons.layers_rounded,
        I18nKeys.topic_geom_second_fundamental_title,
      ),
      link(
        kGeomSurfaceCurvaturePage,
        Icons.blur_on_rounded,
        I18nKeys.topic_geom_surface_curvature_title,
      ),
      link(274, Icons.public_rounded, I18nKeys.topic_geom_riemann_metric_title),
      link(
        kGeomSurfaceCurvesPage,
        Icons.gesture_rounded,
        I18nKeys.topic_geom_surface_curves_title,
      ),
      link(
        kGeomChristoffelPage,
        Icons.grid_on_rounded,
        I18nKeys.topic_geom_christoffel_title,
      ),
      link(
        kGeomGeodesicsPage,
        Icons.route_rounded,
        I18nKeys.topic_geom_geodesics_title,
      ),
      link(
        kGeomGlobalSurfacePage,
        Icons.travel_explore_rounded,
        I18nKeys.topic_geom_global_surface_title,
      ),
      link(
        kGeomProjective2dPage,
        Icons.filter_center_focus_rounded,
        I18nKeys.topic_geom_projective_2d_title,
      ),
      link(
        kGeomBarycentricPage,
        Icons.pie_chart_outline_rounded,
        I18nKeys.topic_geom_barycentric_title,
      ),
      link(
        kGeomResultantElimPage,
        Icons.functions_rounded,
        I18nKeys.topic_geom_resultant_elim_title,
      ),
      link(
        kGeomBezierSplinePage,
        Icons.draw_rounded,
        I18nKeys.topic_geom_bezier_spline_title,
      ),
      link(
        kGeomVoronoiDelaunayPage,
        Icons.hub_rounded,
        I18nKeys.topic_geom_voronoi_delaunay_title,
      ),
      link(
        kGeomPolygonClipPage,
        Icons.crop_rounded,
        I18nKeys.topic_geom_polygon_clip_title,
      ),
      link(
        kGeomConvexHullPage,
        Icons.scatter_plot_rounded,
        I18nKeys.topic_geom_convex_hull_title,
      ),
      link(
        kGeomMeshSimplifyPage,
        Icons.deblur_rounded,
        I18nKeys.topic_geom_mesh_simplify_title,
      ),
      link(
        kImplicitSurfacePage,
        Icons.view_in_ar_rounded,
        I18nKeys.ui_implicit_surface,
      ),
      link(kCurve3DPage, Icons.timeline_rounded, I18nKeys.ui_curve_3d),
      link(kParamSurfacePage, Icons.grid_3x3_rounded, I18nKeys.ui_param_surface_3d),
      // The drawer lists these four workbenches under their own chapters, so
      // repeating them here would duplicate search and history entries.
      if (includeTrajectoryLinks) ...[
        link(4, Icons.join_inner_rounded, I18nKeys.ui_envelope),
        link(20, Icons.swap_calls_rounded, I18nKeys.ui_orthogonal_trajectories),
        // Oblique trajectories are a secondary route from the envelope page.
        link(21, Icons.swap_horiz_rounded, I18nKeys.ui_oblique_trajectories),
        link(3, Icons.grid_on_rounded, I18nKeys.ui_wronskian),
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
      label: l10n.t(I18nKeys.nav_group_linalg),
      hint: l10n.t(I18nKeys.ui_matrices_eigenvalues),
      children: [
        _DrawerEntry.link(
          index: 1,
          icon: Icons.dashboard_customize_rounded,
          label: l10n.t(I18nKeys.linalg_home_overview),
          hint: l10n.t(I18nKeys.linalg_home_subtitle),
        ),
        _DrawerEntry.group(
          icon: Icons.table_rows_rounded,
          label: l10n.t(I18nKeys.nav_group_linalg_matrices),
          children: [
            topic(127, Icons.table_rows_rounded, I18nKeys.topic_linalg_rank_title),
            topic(128, Icons.calculate_rounded, I18nKeys.topic_linalg_det_title),
            topic(129, Icons.flip_rounded, I18nKeys.topic_linalg_inverse_title),
            topic(130, Icons.call_split_rounded, I18nKeys.topic_linalg_lu_title),
            topic(126, Icons.calculate_rounded, I18nKeys.topic_linear_solve_title),
          ],
        ),
        _DrawerEntry.group(
          icon: Icons.blur_on_rounded,
          label: l10n.t(I18nKeys.nav_group_linalg_vector_spaces),
          children: [
            topic(131, Icons.blur_on_rounded, I18nKeys.topic_linalg_span_title),
            topic(132, Icons.rule_rounded, I18nKeys.topic_linalg_independence_title),
            topic(133, Icons.account_tree_rounded, I18nKeys.topic_linalg_basis_title),
            topic(
              134,
              Icons.my_location_rounded,
              I18nKeys.topic_linalg_coordinates_title,
            ),
            topic(
              135,
              Icons.swap_horiz_rounded,
              I18nKeys.topic_linalg_change_basis_title,
            ),
            topic(136, Icons.checklist_rounded, I18nKeys.topic_linalg_subspace_title),
            topic(144, Icons.hub_rounded, I18nKeys.topic_linalg_graph_title),
          ],
        ),
        _DrawerEntry.group(
          icon: Icons.vertical_align_center_rounded,
          label: l10n.t(I18nKeys.nav_group_linalg_orthogonality),
          children: [
            topic(
              137,
              Icons.vertical_align_center_rounded,
              I18nKeys.topic_linalg_projection_title,
            ),
            topic(
              138,
              Icons.auto_fix_high_rounded,
              I18nKeys.topic_linalg_gram_schmidt_title,
            ),
            topic(139, Icons.qr_code_2_rounded, I18nKeys.topic_linalg_qr_title),
            topic(
              140,
              Icons.show_chart_rounded,
              I18nKeys.topic_linalg_least_squares_title,
            ),
            topic(
              143,
              Icons.blur_circular_rounded,
              I18nKeys.topic_linalg_orthogonal_complement_title,
            ),
            topic(145, Icons.graphic_eq_rounded, I18nKeys.topic_linalg_fft_title),
          ],
        ),
        _DrawerEntry.group(
          icon: Icons.filter_center_focus_rounded,
          label: l10n.t(I18nKeys.nav_group_linalg_eigen),
          children: [
            topic(28, Icons.grid_4x4_rounded, I18nKeys.topic_matrix_eigen_title),
            topic(
              141,
              Icons.filter_center_focus_rounded,
              I18nKeys.topic_linalg_diagonalize_title,
            ),
            topic(142, Icons.bolt_rounded, I18nKeys.topic_linalg_power_title),
            topic(
              146,
              Icons.compare_arrows_rounded,
              I18nKeys.topic_linalg_similarity_title,
            ),
            topic(147, Icons.timeline_rounded, I18nKeys.topic_linalg_matrix_exp_title),
            topic(156, Icons.balance_rounded, I18nKeys.topic_linalg_symmetric_title),
          ],
        ),
        _DrawerEntry.group(
          icon: Icons.check_circle_rounded,
          label: l10n.t(I18nKeys.nav_group_linalg_positive),
          children: [
            topic(
              148,
              Icons.check_circle_rounded,
              I18nKeys.topic_linalg_positive_definite_title,
            ),
            topic(149, Icons.auto_graph_rounded, I18nKeys.topic_linalg_svd_title),
          ],
        ),
        _DrawerEntry.group(
          icon: Icons.straighten_rounded,
          label: l10n.t(I18nKeys.nav_group_linalg_numerical),
          children: [
            topic(150, Icons.straighten_rounded, I18nKeys.topic_linalg_norm_title),
            topic(
              151,
              Icons.trending_up_rounded,
              I18nKeys.topic_linalg_power_iteration_title,
            ),
            topic(
              152,
              Icons.qr_code_2_rounded,
              I18nKeys.topic_linalg_qr_algorithm_title,
            ),
            topic(153, Icons.sync_rounded, I18nKeys.topic_linalg_iterative_title),
          ],
        ),
        _DrawerEntry.group(
          icon: Icons.linear_scale_rounded,
          label: l10n.t(I18nKeys.nav_group_linalg_optimization),
          children: [
            topic(154, Icons.linear_scale_rounded, I18nKeys.topic_linalg_lp_title),
            topic(155, Icons.sports_esports_rounded, I18nKeys.topic_linalg_game_title),
          ],
        ),
        _DrawerEntry.group(
          icon: Icons.calculate_rounded,
          label: l10n.t(I18nKeys.nav_group_linalg_arithmetic),
          children: [
            topic(275, Icons.add_box_rounded, I18nKeys.topic_linalg_matrix_add_title),
            topic(
              276,
              Icons.exposure_rounded,
              I18nKeys.topic_linalg_matrix_scalar_title,
            ),
            topic(
              277,
              Icons.grid_view_rounded,
              I18nKeys.topic_linalg_matrix_multiply_title,
            ),
            topic(278, Icons.flip_rounded, I18nKeys.topic_linalg_transpose_title),
            topic(279, Icons.drag_handle_rounded, I18nKeys.topic_linalg_trace_title),
            topic(280, Icons.table_chart_rounded, I18nKeys.topic_linalg_rref_title),
            topic(281, Icons.functions_rounded, I18nKeys.topic_linalg_gaussian_title),
          ],
        ),
        _DrawerEntry.group(
          icon: Icons.straighten_rounded,
          label: l10n.t(I18nKeys.nav_group_linalg_dense_numeric),
          children: [
            topic(
              282,
              Icons.calculate_rounded,
              I18nKeys.topic_linalg_numeric_solve_title,
            ),
            topic(
              283,
              Icons.flip_rounded,
              I18nKeys.topic_linalg_numeric_inverse_title,
            ),
            topic(
              284,
              Icons.call_split_rounded,
              I18nKeys.topic_linalg_numeric_lu_title,
            ),
            topic(
              285,
              Icons.qr_code_2_rounded,
              I18nKeys.topic_linalg_numeric_qr_title,
            ),
            topic(
              286,
              Icons.check_circle_rounded,
              I18nKeys.topic_linalg_numeric_cholesky_title,
            ),
            topic(
              287,
              Icons.auto_graph_rounded,
              I18nKeys.topic_linalg_numeric_svd_title,
            ),
            topic(
              288,
              Icons.blur_on_rounded,
              I18nKeys.topic_linalg_numeric_eigen_title,
            ),
            topic(
              289,
              Icons.show_chart_rounded,
              I18nKeys.topic_linalg_numeric_least_squares_title,
            ),
            topic(
              290,
              Icons.straighten_rounded,
              I18nKeys.topic_linalg_numeric_norm_title,
            ),
          ],
        ),
        _DrawerEntry.group(
          icon: Icons.hub_rounded,
          label: l10n.t(I18nKeys.nav_group_linalg_sparse),
          children: [
            topic(291, Icons.sync_rounded, I18nKeys.topic_linalg_sparse_solve_title),
            topic(
              292,
              Icons.trending_up_rounded,
              I18nKeys.topic_linalg_sparse_power_title,
            ),
          ],
        ),
        _DrawerEntry.group(
          icon: Icons.blur_on_rounded,
          label: l10n.t(I18nKeys.nav_group_linalg_advanced),
          children: [
            topic(
              293,
              Icons.blur_on_rounded,
              I18nKeys.topic_linalg_complex_hermitian_title,
            ),
            topic(294, Icons.grid_on_rounded, I18nKeys.topic_linalg_schur_polar_title),
            topic(
              295,
              Icons.auto_graph_rounded,
              I18nKeys.topic_linalg_generalized_eigen_title,
            ),
            topic(
              296,
              Icons.compare_arrows_rounded,
              I18nKeys.topic_linalg_jordan_title,
            ),
            topic(
              297,
              Icons.tune_rounded,
              I18nKeys.topic_linalg_preconditioning_title,
            ),
            topic(298, Icons.trending_up_rounded, I18nKeys.topic_linalg_krylov_title),
            topic(299, Icons.compress_rounded, I18nKeys.topic_linalg_low_rank_title),
            topic(
              300,
              Icons.show_chart_rounded,
              I18nKeys.topic_linalg_regularization_title,
            ),
            topic(
              301,
              Icons.functions_rounded,
              I18nKeys.topic_linalg_matrix_equations_title,
            ),
            topic(
              302,
              Icons.timeline_rounded,
              I18nKeys.topic_linalg_matrix_functions_title,
            ),
          ],
        ),
      ],
    ),
    _DrawerEntry.group(
      icon: Icons.functions_rounded,
      label: l10n.t(I18nKeys.ui_differential_equations),
      hint: l10n.t(I18nKeys.ui_area_de_blurb),
      children: [
        // The solver is the primary action, so it stays above the curriculum
        // groups even though it is a single link.
        _DrawerEntry.link(
          index: 2,
          icon: Icons.edit_note_rounded,
          label: l10n.t(I18nKeys.ui_solve_an_equation),
          hint: l10n.t(I18nKeys.ui_forms),
        ),
        _DrawerEntry.group(
          icon: Icons.alt_route_rounded,
          label: l10n.t(I18nKeys.nav_group_ch2),
          children: [
            soon(98, Icons.explore_rounded, I18nKeys.nav_98_label),
            soon(66, Icons.compare_arrows_rounded, I18nKeys.nav_66_label),
            soon(99, Icons.linear_scale_rounded, I18nKeys.nav_99_label),
            soon(100, Icons.call_split_rounded, I18nKeys.nav_100_label),
            soon(101, Icons.rule_rounded, I18nKeys.nav_101_label),
            soon(102, Icons.balance_rounded, I18nKeys.nav_102_label),
            soon(103, Icons.functions_rounded, I18nKeys.nav_103_label),
            soon(67, Icons.verified_user_rounded, I18nKeys.nav_67_label),
            soon(68, Icons.format_list_numbered_rounded, I18nKeys.nav_68_label),
          ],
        ),
        _DrawerEntry.group(
          icon: Icons.vibration_rounded,
          label: l10n.t(I18nKeys.nav_group_ch3),
          children: [
            topic(3, Icons.grid_on_rounded, I18nKeys.ui_wronskian),
            soon(104, Icons.push_pin_rounded, I18nKeys.nav_104_label),
            soon(105, Icons.blur_on_rounded, I18nKeys.nav_105_label),
            soon(106, Icons.repeat_rounded, I18nKeys.nav_106_label),
            soon(107, Icons.add_circle_outline_rounded, I18nKeys.nav_107_label),
            soon(108, Icons.tune_rounded, I18nKeys.nav_108_label),
            topic(50, Icons.architecture_rounded, I18nKeys.topic_spring_mass_title),
            topic(
              51,
              Icons.vibration_rounded,
              I18nKeys.topic_damped_oscillation_title,
            ),
            topic(52, Icons.electrical_services_rounded, I18nKeys.topic_circuit_title),
            soon(69, Icons.graphic_eq_rounded, I18nKeys.nav_69_label),
          ],
        ),
        _DrawerEntry.group(
          icon: Icons.stairs_rounded,
          label: l10n.t(I18nKeys.nav_group_ch4),
          children: [
            soon(70, Icons.functions_rounded, I18nKeys.nav_70_label),
            soon(109, Icons.layers_rounded, I18nKeys.nav_109_label),
            soon(110, Icons.layers_clear_rounded, I18nKeys.nav_110_label),
            soon(71, Icons.tune_rounded, I18nKeys.nav_71_label),
          ],
        ),
        _DrawerEntry.group(
          icon: Icons.auto_graph_rounded,
          label: l10n.t(I18nKeys.ui_series_special_functions),
          children: [
            topic(32, Icons.auto_graph_rounded, I18nKeys.topic_series_power_title),
            topic(
              33,
              Icons.adjust_rounded,
              I18nKeys.topic_series_singular_points_title,
            ),
            topic(
              35,
              Icons.legend_toggle_rounded,
              I18nKeys.topic_special_legendre_title,
            ),
            topic(111, Icons.functions_rounded, I18nKeys.topic_euler_equations_title),
            topic(
              34,
              Icons.account_tree_rounded,
              I18nKeys.topic_series_frobenius_title,
            ),
            topic(36, Icons.cyclone_rounded, I18nKeys.topic_special_bessel_title),
          ],
        ),
        _DrawerEntry.group(
          icon: Icons.transform_rounded,
          label: l10n.t(I18nKeys.ui_transforms),
          children: [
            topic(37, Icons.transform_rounded, I18nKeys.topic_laplace_title),
            topic(
              114,
              Icons.linear_scale_rounded,
              I18nKeys.topic_transform_derivatives_title,
            ),
            topic(115, Icons.rule_rounded, I18nKeys.topic_laplace_ivp_title),
            topic(38, Icons.u_turn_left_rounded, I18nKeys.topic_inverse_laplace_title),
            topic(72, Icons.stairs_rounded, I18nKeys.topic_step_functions_title),
            topic(73, Icons.bolt_rounded, I18nKeys.topic_discontinuous_forcing_title),
            topic(74, Icons.flash_on_rounded, I18nKeys.topic_impulse_title),
            topic(39, Icons.join_full_rounded, I18nKeys.topic_convolution_title),
          ],
        ),
        _DrawerEntry.group(
          icon: Icons.account_tree_rounded,
          label: l10n.t(I18nKeys.nav_group_ch7),
          children: [
            topic(27, Icons.hub_rounded, I18nKeys.topic_linear_system_title),
            topic(75, Icons.account_tree_rounded, I18nKeys.topic_system_theory_title),
            topic(
              76,
              Icons.blur_on_rounded,
              I18nKeys.topic_system_complex_eigen_title,
            ),
            topic(77, Icons.grid_4x4_rounded, I18nKeys.topic_system_fundamental_title),
            topic(78, Icons.repeat_rounded, I18nKeys.topic_system_repeated_title),
            topic(
              79,
              Icons.add_circle_outline_rounded,
              I18nKeys.topic_system_nonhomogeneous_title,
            ),
          ],
        ),
        _DrawerEntry.group(
          icon: Icons.scatter_plot_rounded,
          label: l10n.t(I18nKeys.nav_group_ch9),
          children: [
            topic(29, Icons.scatter_plot_rounded, I18nKeys.topic_phase_portrait_title),
            topic(30, Icons.place_rounded, I18nKeys.topic_critical_points_title),
            topic(31, Icons.pets_rounded, I18nKeys.topic_predator_prey_title),
            topic(
              81,
              Icons.compare_arrows_rounded,
              I18nKeys.topic_competing_species_title,
            ),
            topic(82, Icons.trending_down_rounded, I18nKeys.topic_liapunov_title),
            topic(83, Icons.all_inclusive_rounded, I18nKeys.topic_limit_cycle_title),
            topic(
              84,
              Icons.scatter_plot_rounded,
              I18nKeys.topic_chaos_attractor_title,
            ),
            topic(
              112,
              Icons.linear_scale_rounded,
              I18nKeys.topic_local_linearization_title,
            ),
          ],
        ),
        _DrawerEntry.group(
          icon: Icons.calculate_rounded,
          label: l10n.t(I18nKeys.ui_numerical_methods),
          children: [
            topic(42, Icons.straighten_rounded, I18nKeys.topic_euler_title),
            topic(65, Icons.linear_scale_rounded, I18nKeys.topic_heun_title),
            topic(43, Icons.stacked_line_chart_rounded, I18nKeys.topic_rk4_title),
            topic(
              44,
              Icons.format_list_numbered_rounded,
              I18nKeys.topic_multistep_title,
            ),
            topic(
              45,
              Icons.error_outline_rounded,
              I18nKeys.topic_error_convergence_title,
            ),
            topic(
              80,
              Icons.stacked_line_chart_rounded,
              I18nKeys.topic_system_rk4_title,
            ),
          ],
        ),
        _DrawerEntry.group(
          icon: Icons.grid_on_rounded,
          label: l10n.t(I18nKeys.nav_group_ch10),
          children: [
            topic(
              40,
              Icons.multiline_chart_rounded,
              I18nKeys.topic_fourier_series_title,
            ),
            topic(86, Icons.rule_rounded, I18nKeys.topic_fourier_convergence_title),
            topic(87, Icons.balance_rounded, I18nKeys.topic_fourier_even_odd_title),
            topic(57, Icons.call_split_rounded, I18nKeys.topic_pde_separation_title),
            topic(58, Icons.local_fire_department_rounded, I18nKeys.topic_heat_title),
            topic(
              88,
              Icons.local_fire_department_rounded,
              I18nKeys.topic_heat_derivation_title,
            ),
            topic(
              113,
              Icons.local_fire_department_rounded,
              I18nKeys.topic_heat_other_bc_title,
            ),
            topic(59, Icons.waves_rounded, I18nKeys.topic_wave_title),
            topic(89, Icons.waves_rounded, I18nKeys.topic_wave_derivation_title),
            topic(60, Icons.blur_circular_rounded, I18nKeys.topic_laplace_pde_title),
            topic(85, Icons.straighten_rounded, I18nKeys.topic_bvp_two_point_title),
          ],
        ),
        _DrawerEntry.group(
          icon: Icons.auto_graph_rounded,
          label: l10n.t(I18nKeys.nav_group_ch11),
          children: [
            topic(90, Icons.link_rounded, I18nKeys.topic_bvp_occurrence_title),
            topic(91, Icons.auto_graph_rounded, I18nKeys.topic_sturm_liouville_title),
            topic(
              92,
              Icons.add_chart_rounded,
              I18nKeys.topic_bvp_nonhomogeneous_title,
            ),
            topic(
              93,
              Icons.adjust_rounded,
              I18nKeys.topic_sturm_liouville_singular_title,
            ),
            topic(94, Icons.cyclone_rounded, I18nKeys.topic_bessel_series_title),
            topic(95, Icons.functions_rounded, I18nKeys.topic_orthogonal_series_title),
          ],
        ),
        _DrawerEntry.group(
          icon: Icons.science_rounded,
          label: l10n.t(I18nKeys.ui_applications),
          children: [
            topic(46, Icons.trending_up_rounded, I18nKeys.topic_growth_decay_title),
            topic(47, Icons.thermostat_rounded, I18nKeys.topic_cooling_title),
            topic(48, Icons.groups_rounded, I18nKeys.topic_logistic_title),
            topic(49, Icons.science_rounded, I18nKeys.topic_mixing_title),
            topic(53, Icons.arrow_downward_rounded, I18nKeys.topic_falling_body_title),
            _DrawerEntry.link(
              index: 4,
              icon: Icons.join_inner_rounded,
              label: l10n.t(I18nKeys.ui_envelope),
            ),
            _DrawerEntry.link(
              index: 20,
              icon: Icons.swap_calls_rounded,
              label: l10n.t(I18nKeys.ui_orthogonal_trajectories),
              hint: l10n.t(I18nKeys.ui_right_angles),
            ),
          ],
        ),
      ],
    ),
    _DrawerEntry.group(
      icon: Icons.calculate_rounded,
      label: l10n.t(I18nKeys.ui_differential_integral),
      hint: l10n.t(I18nKeys.ui_area_calculus_blurb),
      children: [
        _DrawerEntry.group(
          icon: Icons.category_rounded,
          label: l10n.t(I18nKeys.nav_group_calculus_foundations),
          children: [
            _DrawerEntry.link(
              index: 7,
              icon: Icons.linear_scale_rounded,
              label: l10n.t(I18nKeys.ui_limit),
              hint: l10n.t(I18nKeys.ui_both_sides),
            ),
            _DrawerEntry.link(
              index: 8,
              icon: Icons.timeline_rounded,
              label: l10n.t(I18nKeys.ui_continuity),
            ),
            _DrawerEntry.link(
              index: 9,
              icon: Icons.explore_rounded,
              label: l10n.t(I18nKeys.ui_domain_range),
              hint: l10n.t(I18nKeys.ui_plot),
            ),
          ],
        ),
        _DrawerEntry.group(
          icon: Icons.drive_file_rename_outline_rounded,
          label: l10n.t(I18nKeys.nav_group_calculus_differentiation),
          children: [
            _DrawerEntry.link(
              index: 5,
              icon: Icons.drive_file_rename_outline_rounded,
              label: l10n.t(I18nKeys.ui_derivative),
              hint: l10n.t(I18nKeys.ui_1st_10th_order),
            ),
            _DrawerEntry.group(
              icon: Icons.insights_rounded,
              label: l10n.t(I18nKeys.ui_applications_of_the_derivative),
              children: [
                _DrawerEntry.link(
                  index: 10,
                  icon: Icons.insights_rounded,
                  label: l10n.t(I18nKeys.ui_function_behaviour),
                ),
                _DrawerEntry.link(
                  index: 11,
                  icon: Icons.show_chart_rounded,
                  label: l10n.t(I18nKeys.ui_tangent_normal),
                ),
                _DrawerEntry.link(
                  index: 12,
                  icon: Icons.vertical_align_bottom_rounded,
                  label: l10n.t(I18nKeys.ui_optimisation),
                ),
                _DrawerEntry.link(
                  index: 13,
                  icon: Icons.speed_rounded,
                  label: l10n.t(I18nKeys.ui_related_rates),
                ),
                _DrawerEntry.group(
                  icon: Icons.rule_rounded,
                  label: l10n.t(I18nKeys.ui_important_theorems),
                  children: [
                    _DrawerEntry.link(
                      index: 14,
                      icon: Icons.compare_arrows_rounded,
                      label: l10n.t(I18nKeys.ui_l_h_pital_s_rule),
                    ),
                    _DrawerEntry.link(
                      index: 15,
                      icon: Icons.rule_rounded,
                      label: l10n.t(I18nKeys.ui_mean_value_theorem),
                    ),
                    _DrawerEntry.link(
                      index: 16,
                      icon: Icons.horizontal_rule_rounded,
                      label: l10n.t(I18nKeys.ui_rolle_s_theorem),
                    ),
                    _DrawerEntry.link(
                      index: 18,
                      icon: Icons.menu_book_rounded,
                      label: l10n.t(I18nKeys.ui_derivative_theorems_complete),
                    ),
                  ],
                ),
              ],
            ),
          ],
        ),
        _DrawerEntry.group(
          icon: Icons.integration_instructions_rounded,
          label: l10n.t(I18nKeys.nav_group_calculus_integration),
          children: [
            _DrawerEntry.link(
              index: 6,
              icon: Icons.integration_instructions_rounded,
              label: l10n.t(I18nKeys.ui_integral),
              hint: l10n.t(I18nKeys.ui_1d_2d_3d),
            ),
            _DrawerEntry.link(
              index: 24,
              icon: Icons.architecture_rounded,
              label: l10n.t(I18nKeys.ui_integral_applications),
              hint: l10n.t(I18nKeys.ui_area_volume),
            ),
            topic(
              97,
              Icons.integration_instructions_rounded,
              I18nKeys.topic_integration_techniques_title,
            ),
          ],
        ),
        _DrawerEntry.group(
          icon: Icons.multiline_chart_rounded,
          label: l10n.t(I18nKeys.nav_group_calculus_series),
          children: [
            _DrawerEntry.link(
              index: 23,
              icon: Icons.polyline_rounded,
              label: l10n.t(I18nKeys.ui_taylor_maclaurin),
              hint: l10n.t(I18nKeys.ui_polynomial),
            ),
            _DrawerEntry.link(
              index: 26,
              icon: Icons.waves_rounded,
              label: l10n.t(I18nKeys.ui_series_convergence),
              hint: l10n.t(I18nKeys.ui_tests),
            ),
          ],
        ),
        _DrawerEntry.group(
          icon: Icons.extension_rounded,
          label: l10n.t(I18nKeys.nav_group_calculus_further),
          children: [
            _DrawerEntry.link(
              index: 25,
              icon: Icons.grid_4x4_rounded,
              label: l10n.t(I18nKeys.ui_partial_derivatives),
              hint: l10n.t(I18nKeys.ui_gradient),
            ),
            topic(96, Icons.show_chart_rounded, I18nKeys.topic_transcendental_title),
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
    label: l10n.t(I18nKeys.ui_home),
  ),
  (
    page: kToolsPage,
    icon: Icons.widgets_outlined,
    activeIcon: Icons.widgets_rounded,
    label: l10n.t(I18nKeys.ui_tools),
  ),
  (
    page: kNotebookPage,
    icon: Icons.menu_book_outlined,
    activeIcon: Icons.menu_book_rounded,
    label: l10n.t(I18nKeys.ui_notebook),
  ),
  (
    page: kSavedPage,
    icon: Icons.collections_bookmark_outlined,
    activeIcon: Icons.collections_bookmark_rounded,
    label: l10n.t(I18nKeys.ui_library),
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
            tooltip: l10n.t(I18nKeys.ui_search_modules_ctrl_k),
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
                  tooltip: l10n.t(I18nKeys.ui_settings),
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
                  tooltip: l10n.t(I18nKeys.ui_theme_quick_toggle),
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
              ? (destination?.label ?? l.t(I18nKeys.ui_unknown_workbench))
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
            tooltip: l.t(I18nKeys.ui_toggle_sidebar_shortcut),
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
                        label: l.t(I18nKeys.ui_search_modules_ctrl_k),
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
                          l.t(I18nKeys.ui_pinned),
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
                          _pinnedOpen ? I18nKeys.ui_close_menu : I18nKeys.ui_open_menu,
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
                      label: l.t(I18nKeys.ui_settings),
                      selected: widget.settingsSelected,
                      collapsed: compact,
                      onTap: widget.onSettings,
                    ),
                    _SidebarPaletteSwitch(
                      label: l.t(I18nKeys.ui_theme_quick_toggle),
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
      label: l10n.t(I18nKeys.ui_search_modules_ctrl_k),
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
                    l10n.t(I18nKeys.ui_search_modules_2),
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
