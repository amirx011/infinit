part of '../../../main.dart';

// ---------------------------------------------------------------- navigation

/// One row of the drawer: either a link to a page or a collapsible group.
class _DrawerEntry {
  const _DrawerEntry.link({
    required this.index,
    required this.icon,
    required this.label,
    this.hint,
  }) : children = const [];

  const _DrawerEntry.group({
    required this.icon,
    required this.label,
    required this.children,
    this.hint,
  }) : index = null;

  /// Destination page, null for a group.
  final int? index;
  final IconData icon;
  final String label;
  final String? hint;
  final List<_DrawerEntry> children;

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

  Widget _row(BuildContext context, _DrawerEntry entry, int depth) {
    final c = context.colors;
    final settings = SettingsScope.of(context);
    if (entry.isGroup) {
      return Column(
        crossAxisAlignment: CrossAxisAlignment.stretch,
        children: [
          Padding(
            padding: EdgeInsetsDirectional.fromSTEB(
              12 + depth * 10.0,
              depth == 0 ? 4 : 14,
              12,
              6,
            ),
            child: Text(
              entry.label,
              style: Theme.of(context).textTheme.bodySmall?.copyWith(
                color: c.muted,
                fontWeight: FontWeight.w700,
                letterSpacing: 0.2,
              ),
            ),
          ),
          for (final child in entry.children) _row(context, child, depth + 1),
        ],
      );
    }
    return InkWell(
      onTap: () => onOpen(entry.index!),
      borderRadius: BorderRadius.circular(OdeRadius.sm),
      child: Padding(
        padding: EdgeInsetsDirectional.fromSTEB(12 + depth * 10.0, 11, 12, 11),
        child: Row(
          children: [
            Icon(entry.icon, size: 19, color: c.accent),
            const SizedBox(width: 11),
            Expanded(
              child: Text(
                entry.label,
                style: Theme.of(context).textTheme.bodyMedium
                    ?.copyWith(fontWeight: FontWeight.w600),
              ),
            ),
            if (entry.hint != null && entry.hint!.isNotEmpty)
              Flexible(
                child: Text(
                  entry.hint!,
                  maxLines: 1,
                  overflow: TextOverflow.ellipsis,
                  textAlign: TextAlign.end,
                  style: Theme.of(context).textTheme.bodySmall
                      ?.copyWith(color: c.muted),
                ),
              ),
            const SizedBox(width: 4),
            IconButton(
              tooltip: settings.isModuleFavorite(entry.index!)
                  ? l10n.t('ui.remove_from_favorites')
                  : l10n.t('ui.add_to_favorites'),
              onPressed: () => settings.toggleModuleFavorite(entry.index!),
              icon: Icon(
                settings.isModuleFavorite(entry.index!)
                    ? Icons.bookmark_rounded
                    : Icons.bookmark_border_rounded,
                size: 18,
                color: settings.isModuleFavorite(entry.index!)
                    ? c.accent
                    : c.muted,
              ),
              visualDensity: VisualDensity.compact,
              padding: EdgeInsets.zero,
              constraints: const BoxConstraints.tightFor(width: 34, height: 34),
            ),
            Icon(Icons.chevron_right_rounded, size: 18, color: c.muted),
          ],
        ),
      ),
    );
  }

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final directLinks = group.children.where((e) => !e.isGroup).toList();
    final groups = group.children.where((e) => e.isGroup).toList();
    return Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        SoftCard(
          child: Column(
            crossAxisAlignment: CrossAxisAlignment.start,
            children: [
              PageTitle(
                tone: c.accent,
                icon: group.icon,
                title: group.label,
                subtitle: group.hint ?? '',
              ),
              if (directLinks.isNotEmpty) ...[
                const SizedBox(height: 12),
                for (final entry in directLinks) _row(context, entry, 0),
              ],
            ],
          ),
        ),
        for (final entry in groups) ...[
          const SizedBox(height: 16),
          SoftCard(
            padding: const EdgeInsets.fromLTRB(8, 10, 8, 12),
            child: _row(context, entry, 0),
          ),
        ],
      ],
    );
  }
}

class _AppDrawer extends StatelessWidget {
  const _AppDrawer({
    required this.l10n,
    required this.selected,
    required this.onSelected,
    required this.onBrowse,
    required this.onSearch,
    required this.onStudySite,
  });

  final L10n l10n;
  final int selected;
  final ValueChanged<int> onSelected;
  final VoidCallback onBrowse;
  final VoidCallback onSearch;
  final VoidCallback onStudySite;

  bool _at(int page) => selected == page;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final settings = SettingsScope.of(context);
    // 340 dp is comfortable on a normal phone; a 320 dp screen would have the
    // panel run past its edge, so the drawer yields to the screen width.
    final drawerWidth = (MediaQuery.sizeOf(context).width - 48).clamp(
      280.0,
      340.0,
    );
    return Drawer(
      width: drawerWidth,
      backgroundColor: Theme.of(context).brightness == Brightness.dark
          ? c.backgroundAlt
          : c.card,
      child: SafeArea(
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.stretch,
          children: [
            Padding(
              padding: const EdgeInsetsDirectional.fromSTEB(18, 12, 8, 10),
              child: Row(
                children: [
                  Expanded(
                    child: Align(
                      alignment: AlignmentDirectional.centerStart,
                      child: Directionality(
                        textDirection: TextDirection.ltr,
                        child: Row(
                          mainAxisSize: MainAxisSize.min,
                          children: [
                            const InfinitMark(size: 32),
                            const SizedBox(width: 10),
                            Flexible(
                              child: Text(
                                'infinit',
                                maxLines: 1,
                                overflow: TextOverflow.ellipsis,
                                style: Theme.of(context).textTheme.titleMedium
                                    ?.copyWith(
                                      fontFamily: 'SpaceGrotesk',
                                      fontSize: 17,
                                      fontWeight: FontWeight.w700,
                                      letterSpacing: -0.3,
                                    ),
                              ),
                            ),
                          ],
                        ),
                      ),
                    ),
                  ),
                  IconButton(
                    tooltip: l10n.t('ui.close_menu'),
                    onPressed: () => Navigator.of(context).pop(),
                    icon: SystemIcon(
                      kind: SystemIconKind.close,
                      fallback: Icons.close_rounded,
                      size: 18,
                      color: c.muted,
                    ),
                    visualDensity: VisualDensity.compact,
                  ),
                ],
              ),
            ),
            Divider(color: c.line, height: 1),
            Expanded(
              child: SingleChildScrollView(
                padding: const EdgeInsets.fromLTRB(10, 10, 10, 16),
                child: Column(
                  crossAxisAlignment: CrossAxisAlignment.stretch,
                  children: [
                    _DrawerTile(
                      icon: Icons.home_outlined,
                      label: l10n.t('ui.home'),
                      selected: _at(0),
                      onTap: () => onSelected(0),
                    ),
                    _DrawerTile(
                      icon: Icons.menu_book_outlined,
                      label: l10n.t('ui.notebook'),
                      selected: _at(kNotebookPage),
                      onTap: () => onSelected(kNotebookPage),
                    ),
                    _DrawerTile(
                      icon: Icons.psychology_alt_rounded,
                      label: l10n.t('ui.assistant'),
                      selected: _at(kAssistantPage),
                      onTap: () => onSelected(kAssistantPage),
                    ),
                    _DrawerTile(
                      icon: Icons.search_rounded,
                      label: l10n.t('ui.search_modules'),
                      hint: _isMobilePlatform ? null : 'Ctrl K',
                      selected: false,
                      onTap: () {
                        Navigator.of(context).pop();
                        onSearch();
                      },
                    ),
                    _DrawerTile(
                      icon: Icons.widgets_outlined,
                      label: l10n.t('ui.all_modules'),
                      selected: false,
                      onTap: onBrowse,
                    ),
                    _DrawerTile(
                      icon: Icons.auto_stories_outlined,
                      label: l10n.t('ui.study_library'),
                      hint: l10n.t('ui.study_notes'),
                      selected: false,
                      onTap: () {
                        Navigator.of(context).pop();
                        onStudySite();
                      },
                    ),
                    _DrawerTile(
                      icon: Icons.bookmark_border_rounded,
                      label: l10n.t('ui.favorite_problems'),
                      selected: _at(kSavedPage),
                      onTap: () => onSelected(kSavedPage),
                    ),
                    Padding(
                      padding: const EdgeInsets.fromLTRB(12, 12, 12, 6),
                      child: Divider(color: c.line, height: 1),
                    ),
                    Padding(
                      padding: const EdgeInsetsDirectional.fromSTEB(
                        13,
                        6,
                        13,
                        6,
                      ),
                      child: Text(
                        l10n.t('ui.quick_areas'),
                        style: Theme.of(context).textTheme.bodySmall?.copyWith(
                          color: c.muted,
                          fontWeight: FontWeight.w700,
                          letterSpacing: 0.2,
                        ),
                      ),
                    ),
                    _quick(
                      context,
                      kDeHomePage,
                      Icons.functions_rounded,
                      'ui.area.de',
                    ),
                    _quick(
                      context,
                      kCalculusHomePage,
                      Icons.architecture_rounded,
                      'ui.area.calculus',
                    ),
                    _quick(context, 1, Icons.grid_on_rounded, 'ui.area.linalg'),
                    _quick(
                      context,
                      kGeometryHomePage,
                      Icons.join_inner_rounded,
                      'ui.area.geometry',
                    ),
                    _quick(
                      context,
                      kDiscreteHomePage,
                      Icons.calculate_rounded,
                      'ui.area.discrete',
                    ),
                    _quick(
                      context,
                      kProbabilityHomePage,
                      Icons.insights_rounded,
                      'ui.area.probability',
                    ),
                    if (_isMobilePlatform) ...[
                      Padding(
                        padding: const EdgeInsets.fromLTRB(12, 12, 12, 6),
                        child: Divider(color: c.line, height: 1),
                      ),
                      Padding(
                        padding: const EdgeInsetsDirectional.fromSTEB(
                          13,
                          6,
                          13,
                          6,
                        ),
                        child: Text(
                          l10n.t('ui.home.tools'),
                          style: Theme.of(context).textTheme.bodySmall
                              ?.copyWith(
                                color: c.muted,
                                fontWeight: FontWeight.w700,
                                letterSpacing: 0.2,
                              ),
                        ),
                      ),
                      for (final tool in _mathTools)
                        _DrawerTile(
                          icon: tool.icon,
                          label: l10n.t(tool.titleKey),
                          selected: _at(tool.page),
                          onTap: () => onSelected(tool.page),
                        ),
                    ],
                    Padding(
                      padding: const EdgeInsets.fromLTRB(12, 12, 12, 6),
                      child: Divider(color: c.line, height: 1),
                    ),
                    _DrawerTile(
                      icon: Icons.settings_outlined,
                      label: l10n.t('ui.settings'),
                      selected: _at(22),
                      onTap: () => onSelected(22),
                    ),
                    _DrawerTile(
                      icon: Icons.info_outline_rounded,
                      label: l10n.t('ui.about'),
                      selected: _at(kAboutPage),
                      onTap: () => onSelected(kAboutPage),
                    ),
                  ],
                ),
              ),
            ),
            Divider(color: c.line, height: 1),
            Padding(
              padding: const EdgeInsets.fromLTRB(14, 10, 14, 12),
              child: Column(
                children: [
                  _ThemeSwitch(l10n: l10n, settings: settings),
                  const SizedBox(height: 8),
                  SizedBox(
                    width: double.infinity,
                    child: OutlinedButton.icon(
                      onPressed: () => _showLanguageDialog(context, l10n),
                      icon: const Icon(Icons.translate_rounded, size: 18),
                      label: Text(
                        '${languageFor(settings.locale.languageCode).nativeName}'
                        '  ·  ${languageFor(settings.locale.languageCode).englishName}',
                        maxLines: 1,
                        overflow: TextOverflow.ellipsis,
                        style: const TextStyle(
                          fontFamily: 'Vazirmatn',
                          fontSize: 12.5,
                          fontWeight: FontWeight.w600,
                        ),
                      ),
                      style: OutlinedButton.styleFrom(
                        foregroundColor: c.text,
                        alignment: AlignmentDirectional.centerStart,
                        padding: const EdgeInsets.symmetric(
                          horizontal: 12,
                          vertical: 11,
                        ),
                        side: BorderSide(color: c.line),
                        shape: RoundedRectangleBorder(
                          borderRadius: BorderRadius.circular(10),
                        ),
                      ),
                    ),
                  ),
                ],
              ),
            ),
          ],
        ),
      ),
    );
  }

  Widget _quick(
    BuildContext context,
    int page,
    IconData icon,
    String labelKey,
  ) {
    return _DrawerTile(
      icon: icon,
      label: l10n.t(labelKey),
      selected: _at(page),
      onTap: () => onSelected(page),
    );
  }
}

/// Theme is the setting people change most, so it sits in the drawer footer as
/// three explicit choices instead of a menu that hides the current one.
class _ThemeSwitch extends StatelessWidget {
  const _ThemeSwitch({required this.l10n, required this.settings});

  final L10n l10n;
  final AppSettings settings;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final options = <(ThemeMode, IconData, String)>[
      (ThemeMode.light, Icons.light_mode_outlined, l10n.t('ui.light')),
      (ThemeMode.dark, Icons.dark_mode_outlined, l10n.t('ui.dark')),
      (ThemeMode.system, Icons.brightness_auto_outlined, l10n.t('ui.system')),
    ];
    return Container(
      padding: const EdgeInsets.all(3),
      decoration: BoxDecoration(
        color: c.cardAlt,
        borderRadius: BorderRadius.circular(11),
        border: Border.all(color: c.line),
      ),
      child: Row(
        children: [
          for (final option in options)
            Expanded(
              child: Semantics(
                button: true,
                selected: settings.themeMode == option.$1,
                label: option.$3,
                child: Material(
                  color: settings.themeMode == option.$1
                      ? c.card
                      : Colors.transparent,
                  borderRadius: BorderRadius.circular(8),
                  child: InkWell(
                    onTap: () => settings.setThemeMode(option.$1),
                    borderRadius: BorderRadius.circular(8),
                    child: Padding(
                      padding: const EdgeInsets.symmetric(vertical: 7),
                      child: Row(
                        mainAxisAlignment: MainAxisAlignment.center,
                        children: [
                          Icon(
                            option.$2,
                            size: 16,
                            color: settings.themeMode == option.$1
                                ? c.accent
                                : c.muted,
                          ),
                          const SizedBox(width: 6),
                          Flexible(
                            child: Text(
                              option.$3,
                              maxLines: 1,
                              overflow: TextOverflow.ellipsis,
                              style: TextStyle(
                                fontFamily: 'Vazirmatn',
                                fontSize: 12,
                                fontWeight: settings.themeMode == option.$1
                                    ? FontWeight.w700
                                    : FontWeight.w500,
                                color: settings.themeMode == option.$1
                                    ? c.text
                                    : c.muted,
                              ),
                            ),
                          ),
                        ],
                      ),
                    ),
                  ),
                ),
              ),
            ),
        ],
      ),
    );
  }
}

Future<void> _showLanguageDialog(BuildContext context, L10n l10n) async {
  final settings = SettingsScope.of(context);
  final current = settings.locale.languageCode;
  final chosen = await showDialog<String>(
    context: context,
    builder: (context) => SimpleDialog(
      title: Text(l10n.t('ui.language')),
      children: [
        for (final language in appLanguages)
          SimpleDialogOption(
            onPressed: () => Navigator.of(context).pop(language.code),
            child: Row(
              children: [
                Expanded(
                  child: Column(
                    crossAxisAlignment: CrossAxisAlignment.start,
                    mainAxisSize: MainAxisSize.min,
                    children: [
                      Text(
                        language.nativeName,
                        style: TextStyle(
                          fontFamily: 'Vazirmatn',
                          fontWeight: language.code == current
                              ? FontWeight.w700
                              : FontWeight.w500,
                        ),
                      ),
                      Text(
                        language.englishName,
                        style: Theme.of(context).textTheme.bodySmall,
                      ),
                    ],
                  ),
                ),
                if (language.code == current)
                  Icon(
                    Icons.check_rounded,
                    size: 18,
                    color: context.colors.accent,
                  ),
              ],
            ),
          ),
      ],
    ),
  );
  if (chosen != null) await settings.setLocale(Locale(chosen));
}

/// One top-level section of the module directory.
class _ModuleGroup {
  const _ModuleGroup({this.title, required this.icon, required this.entries});

  final String? title;
  final IconData icon;
  final List<_DrawerEntry> entries;
}

/// Every reachable workbench, grouped the same way as the navigation tree and
/// deduplicated by page index, so the directory and the drawer cannot disagree.
List<_ModuleGroup> _moduleGroups(L10n l10n) {
  final seen = <int>{};
  final groups = <_ModuleGroup>[];
  for (final section in _navSections(l10n)) {
    final entries = <_DrawerEntry>[];
    for (final entry in _flattenNav([section])) {
      final index = entry.index;
      if (index == null || index == 0 || index == 22) continue;
      if (!seen.add(index)) continue;
      entries.add(entry);
    }
    if (entries.isNotEmpty) {
      groups.add(
        _ModuleGroup(
          title: section.isGroup ? section.label : null,
          icon: section.icon,
          entries: entries,
        ),
      );
    }
  }
  return groups;
}

/// Every page index the directory offers, in display order. It must cover the
/// navigation tree exactly once; the navigation test compares the two sets.
@visibleForTesting
List<int> moduleDirectoryIndices(L10n l10n) => [
  for (final group in _moduleGroups(l10n))
    for (final entry in group.entries) entry.index!,
];

/// A searchable, grouped list of every module. It returns the chosen page index
/// to the shell, which owns navigation and the scroll position.
class _ModuleDirectoryPage extends StatefulWidget {
  const _ModuleDirectoryPage({required this.l10n});

  final L10n l10n;

  @override
  State<_ModuleDirectoryPage> createState() => _ModuleDirectoryPageState();
}

class _ModuleDirectoryPageState extends State<_ModuleDirectoryPage> {
  final _search = TextEditingController();
  String _query = '';

  @override
  void dispose() {
    _search.dispose();
    super.dispose();
  }

  @override
  Widget build(BuildContext context) {
    final l = widget.l10n;
    final c = context.colors;
    final query = _query.trim().toLowerCase();
    final groups = <_ModuleGroup>[];
    for (final group in _moduleGroups(l)) {
      final matches = group.entries
          .where(
            (entry) =>
                query.isEmpty ||
                entry.label.toLowerCase().contains(query) ||
                (entry.hint ?? '').toLowerCase().contains(query),
          )
          .toList();
      if (matches.isNotEmpty) {
        groups.add(
          _ModuleGroup(title: group.title, icon: group.icon, entries: matches),
        );
      }
    }

    return Scaffold(
      backgroundColor: c.background,
      appBar: AppBar(
        title: Text(l.t('ui.modules')),
        backgroundColor: c.background,
        surfaceTintColor: Colors.transparent,
      ),
      body: Container(
        decoration: pageBackground(c),
        child: SafeArea(
          top: false,
          child: Center(
            child: ConstrainedBox(
              constraints: const BoxConstraints(maxWidth: 1120),
              child: ListView(
                padding: const EdgeInsets.fromLTRB(20, 8, 20, 40),
                children: [
                  TextField(
                    controller: _search,
                    autofocus: false,
                    decoration: InputDecoration(
                      hintText: l.t('ui.search_modules'),
                      prefixIcon: const Icon(Icons.search_rounded, size: 20),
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
                  const SizedBox(height: 18),
                  if (groups.isEmpty)
                    SoftCard(
                      child: Row(
                        children: [
                          Icon(
                            Icons.search_off_rounded,
                            size: 20,
                            color: c.muted,
                          ),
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
                    for (final group in groups) ...[
                      if (group.title != null) ...[
                        SectionLabel(group.title!, icon: group.icon),
                        const SizedBox(height: 10),
                      ],
                      LayoutBuilder(
                        builder: (context, constraints) {
                          final width = constraints.maxWidth;
                          final columns = width >= 900
                              ? 3
                              : (width >= 580 ? 2 : 1);
                          const gap = 10.0;
                          final itemWidth =
                              (width - gap * (columns - 1)) / columns;
                          return Wrap(
                            spacing: gap,
                            runSpacing: gap,
                            children: [
                              for (final entry in group.entries)
                                SizedBox(
                                  width: itemWidth,
                                  child: _WideCard(
                                    page: entry.index!,
                                    l10n: l,
                                    icon: entry.icon,
                                    title: entry.label,
                                    subtitle: entry.hint ?? '',
                                    onTap: () =>
                                        Navigator.of(context).pop(entry.index),
                                  ),
                                ),
                            ],
                          );
                        },
                      ),
                      const SizedBox(height: 24),
                    ],
                ],
              ),
            ),
          ),
        ),
      ),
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
      link(
        273,
        Icons.architecture_rounded,
        'topic.geom_conic_properties.title',
      ),
      link(274, Icons.public_rounded, 'topic.geom_riemann_metric.title'),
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

/// One destination row in the drawer. Icon plus label, never icon alone: the
/// subject does not depend on colour memory.
class _DrawerTile extends StatelessWidget {
  const _DrawerTile({
    required this.icon,
    required this.label,
    required this.selected,
    required this.onTap,
    this.hint,
  });

  final IconData icon;
  final String label;
  final String? hint;
  final bool selected;
  final VoidCallback onTap;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    return Padding(
      padding: const EdgeInsets.symmetric(vertical: 2),
      child: Material(
        color: selected ? c.accentSoft : Colors.transparent,
        borderRadius: BorderRadius.circular(12),
        child: InkWell(
          onTap: onTap,
          borderRadius: BorderRadius.circular(12),
          child: Padding(
            padding: const EdgeInsets.symmetric(horizontal: 13, vertical: 12),
            child: Row(
              children: [
                Icon(icon, size: 19, color: selected ? c.accent : c.muted),
                const SizedBox(width: 11),
                Expanded(
                  child: Column(
                    crossAxisAlignment: CrossAxisAlignment.start,
                    children: [
                      Text(
                        label,
                        style: TextStyle(
                          fontFamily: 'Vazirmatn',
                          fontSize: 13,
                          fontWeight: selected
                              ? FontWeight.w700
                              : FontWeight.w500,
                          color: selected ? c.accent : c.text,
                        ),
                      ),
                    ],
                  ),
                ),
                if (selected)
                  Container(
                    width: 5,
                    height: 5,
                    decoration: BoxDecoration(
                      color: c.accent,
                      shape: BoxShape.circle,
                    ),
                  )
                else if (hint != null && hint!.isNotEmpty)
                  Flexible(
                    child: Padding(
                      padding: const EdgeInsetsDirectional.only(start: 6),
                      child: Text(
                        hint!,
                        maxLines: 1,
                        overflow: TextOverflow.ellipsis,
                        textAlign: TextAlign.end,
                        style: TextStyle(
                          fontFamily: 'Vazirmatn',
                          fontSize: 12,
                          color: c.muted,
                        ),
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
