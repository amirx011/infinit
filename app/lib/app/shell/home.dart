part of '../../main.dart';

// --------------------------------------------------------------------- home

class _LibrarySection extends StatelessWidget {
  const _LibrarySection({
    required this.l10n,
    required this.onOpen,
    this.onSeeAll,
  });

  final L10n l10n;
  final ValueChanged<LibraryEntry> onOpen;
  final VoidCallback? onSeeAll;

  @override
  Widget build(BuildContext context) {
    final settings = SettingsScope.of(context);
    final favorites = settings.favorites;
    if (favorites.isEmpty) return const SizedBox.shrink();
    final nav = _flattenNav(_navSections(l10n));

    _DrawerEntry? entryFor(int page) {
      if (page == kUniversalSolverPage) {
        return _DrawerEntry.link(
          index: kUniversalSolverPage,
          icon: Icons.auto_awesome_rounded,
          label: l10n.t('ui.solve_anything'),
        );
      }
      if (page == kNotebookPage) {
        return _DrawerEntry.link(
          index: kNotebookPage,
          icon: Icons.menu_book_outlined,
          label: l10n.t('ui.notebook'),
        );
      }
      for (final entry in nav) {
        if (entry.index == page) return entry;
      }
      return null;
    }

    Widget strip(List<LibraryEntry> entries) {
      return SizedBox(
        height: 148,
        child: ListView.separated(
          scrollDirection: Axis.horizontal,
          itemCount: entries.length,
          separatorBuilder: (context, index) => const SizedBox(width: 10),
          itemBuilder: (context, index) {
            final entry = entries[index];
            final target = entryFor(entry.page);
            return SizedBox(
              width: 262,
              child: _LibraryCard(
                entry: entry,
                title: target?.label ?? l10n.t('ui.unknown_workbench'),
                icon: target?.icon ?? Icons.functions_rounded,
                isFavorite: settings.isFavorite(entry),
                onOpen: () => onOpen(entry),
                onToggleFavorite: () => settings.toggleFavorite(entry),
              ),
            );
          },
        ),
      );
    }

    return Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        Row(
          children: [
            Expanded(
              child: SectionLabel(
                l10n.t('ui.favorite_problems'),
                icon: Icons.bookmark_rounded,
              ),
            ),
            if (onSeeAll != null)
              TextButton(
                onPressed: onSeeAll,
                child: Text(l10n.t('ui.see_all')),
              ),
          ],
        ),
        const SizedBox(height: 10),
        strip(favorites),
        const SizedBox(height: 20),
      ],
    );
  }
}

class _LibraryCard extends StatelessWidget {
  const _LibraryCard({
    required this.entry,
    required this.title,
    required this.icon,
    required this.isFavorite,
    required this.onOpen,
    required this.onToggleFavorite,
  });

  final LibraryEntry entry;
  final String title;
  final IconData icon;
  final bool isFavorite;
  final VoidCallback onOpen;
  final VoidCallback onToggleFavorite;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final body = Theme.of(context).textTheme.bodySmall;
    return SoftCard(
      padding: EdgeInsets.zero,
      child: InkWell(
        borderRadius: BorderRadius.circular(20),
        onTap: onOpen,
        child: Padding(
          padding: const EdgeInsets.fromLTRB(14, 12, 8, 12),
          child: Column(
            crossAxisAlignment: CrossAxisAlignment.start,
            children: [
              Row(
                children: [
                  Icon(icon, size: 17, color: c.accent),
                  const SizedBox(width: 8),
                  Expanded(
                    child: Text(
                      title,
                      maxLines: 1,
                      overflow: TextOverflow.ellipsis,
                      style: body?.copyWith(
                        fontWeight: FontWeight.w600,
                        color: c.text,
                      ),
                    ),
                  ),
                  IconButton(
                    visualDensity: VisualDensity.compact,
                    icon: Icon(
                      isFavorite
                          ? Icons.bookmark_rounded
                          : Icons.bookmark_border_rounded,
                      size: 18,
                      color: isFavorite ? c.accent : c.muted,
                    ),
                    onPressed: onToggleFavorite,
                  ),
                ],
              ),
              const SizedBox(height: 4),
              Directionality(
                textDirection: TextDirection.ltr,
                child: Text(
                  entry.input,
                  maxLines: 2,
                  overflow: TextOverflow.ellipsis,
                  style: const TextStyle(
                    fontFamily: 'DejaVu Sans Mono',
                    fontFamilyFallback: ['monospace', 'Vazirmatn'],
                    fontSize: 12.5,
                    height: 1.35,
                  ),
                ),
              ),
              const Spacer(),
              Directionality(
                textDirection: TextDirection.ltr,
                child: Text(
                  entry.answer.isEmpty ? '—' : entry.answer,
                  maxLines: 2,
                  overflow: TextOverflow.ellipsis,
                  style: body?.copyWith(
                    fontSize: 12,
                    height: 1.35,
                    color: c.muted,
                  ),
                ),
              ),
            ],
          ),
        ),
      ),
    );
  }
}

class _HomePage extends StatelessWidget {
  const _HomePage({
    required this.l10n,
    required this.onOpen,
    required this.onScan,
    required this.onSaved,
  });

  final L10n l10n;
  final void Function(int index, {String? seed, Map<String, String>? fields})
  onOpen;
  final ValueChanged<ScanSource> onScan;
  final VoidCallback onSaved;

  @override
  Widget build(BuildContext context) {
    final l = l10n;
    final settings = SettingsScope.of(context);
    final hasLibrary = settings.favorites.isNotEmpty;
    return Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        // One primary action. Everything below is a shortcut into the same
        // Solve screen, never a second way of entering a problem.
        _AskHero(
          l10n: l,
          onType: () => onOpen(kUniversalSolverPage),
          onScan: () => onScan(ScanSource.camera),
          onWrite: () => onScan(ScanSource.ink),
          onUpload: () => onScan(ScanSource.gallery),
        ),
        if (hasLibrary) ...[
          const SizedBox(height: 24),
          _LibrarySection(
            l10n: l,
            onOpen: (entry) =>
                onOpen(entry.page, seed: entry.input, fields: entry.fields),
            onSeeAll: onSaved,
          ),
        ],
        const SizedBox(height: 26),
        // Areas sit before the examples: six compact tiles are a short way to
        // the tool a reader already knows, while the example list is longer.
        SectionLabel(l.t('ui.areas'), icon: Icons.grid_view_rounded),
        const SizedBox(height: 12),
        _Areas(l10n: l, onOpen: onOpen),
        const SizedBox(height: 28),
        SectionLabel(l.t('ui.examples'), icon: Icons.lightbulb_outline_rounded),
        const SizedBox(height: 12),
        _Examples(l10n: l, onOpen: onOpen),
        const SizedBox(height: 30),
        LearningCard(
          l10n: l,
          title: l.t('ui.how_to_read_a_solution'),
          idea: l.t('ui.every_answer_comes_in_three_layers_the_closed_fo'),
          expandLabel: l.t('ui.read_the_workflow'),
          points: [
            l.t('ui.the_answer_card_states_what_was_solved_and_any_a'),
            l.t('ui.the_solution_path_names_each_rule_so_you_can_rep'),
            l.t('ui.validation_substitutes_the_answer_back_a_failed'),
          ],
        ),
      ],
    );
  }
}

/// The home entry: one card that starts a problem three ways.
///
/// The old bar was one 62 dp row with three unlabeled icon buttons. Scan and
/// write looked like decorations, and the entry to a math app was the least
/// legible thing on its first screen. The prompt is now the primary target and
/// the two hands-on paths carry their names.
class _AskHero extends StatelessWidget {
  const _AskHero({
    required this.l10n,
    required this.onType,
    required this.onScan,
    required this.onWrite,
    required this.onUpload,
  });

  final L10n l10n;
  final VoidCallback onType;
  final VoidCallback onScan;
  final VoidCallback onWrite;
  final VoidCallback onUpload;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final prompt = Semantics(
      button: true,
      label: l10n.t('ui.ask_hint'),
      child: Material(
        color: Colors.transparent,
        child: InkWell(
          onTap: onType,
          child: Padding(
            padding: const EdgeInsets.fromLTRB(
              OdeSpace.lg,
              18,
              OdeSpace.md,
              18,
            ),
            child: Row(
              key: const ValueKey('ask-hero-prompt-row'),
              // The entry prompt is an English typing target in every
              // language, so it keeps a physical left-to-right layout even
              // when the surrounding app switches to Persian RTL.
              textDirection: TextDirection.ltr,
              children: [
                Container(
                  width: 46,
                  height: 46,
                  decoration: BoxDecoration(
                    color: c.accentSoft,
                    borderRadius: BorderRadius.circular(12),
                  ),
                  child: Icon(
                    Icons.functions_rounded,
                    size: 23,
                    color: c.accent,
                  ),
                ),
                const SizedBox(width: OdeSpace.md),
                Expanded(
                  child: Align(
                    // Physical left, not AlignmentDirectional: in Persian the
                    // placeholder must not jump to the right edge.
                    alignment: Alignment.centerLeft,
                    child: Text(
                      l10n.t('ui.ask_hint'),
                      // One English placeholder in every language: the field
                      // is a typing target first, and the two labelled
                      // actions below already name scan and write.
                      textDirection: TextDirection.ltr,
                      maxLines: 2,
                      overflow: TextOverflow.ellipsis,
                      style: Theme.of(context).textTheme.bodyMedium?.copyWith(
                        color: c.text,
                        fontSize: 16,
                        fontWeight: FontWeight.w500,
                        height: 1.4,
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
    final scan = _PathAction(
      icon: Icons.photo_camera_outlined,
      label: l10n.t('ui.ask_scan'),
      onTap: onScan,
    );
    final write = _PathAction(
      icon: Icons.draw_outlined,
      label: l10n.t('ui.ask_write'),
      onTap: onWrite,
    );
    final upload = _PathAction(
      icon: Icons.image_outlined,
      label: l10n.t('ui.ask_upload'),
      onTap: onUpload,
    );
    return Container(
      decoration: BoxDecoration(
        color: c.card,
        borderRadius: BorderRadius.circular(OdeRadius.lg),
        border: Border.all(color: c.line, width: 1.2),
      ),
      clipBehavior: Clip.antiAlias,
      child: LayoutBuilder(
        builder: (context, constraints) {
          // A wide window gets one command bar; the labels are still the
          // primary affordance, so scan, write and upload never shrink back to
          // icons. The three actions are compact so the prompt keeps the room.
          if (constraints.maxWidth >= 720) {
            return IntrinsicHeight(
              child: Row(
                // Keep the English physical order in every locale: prompt on
                // the left, scan/write/upload on the right.
                textDirection: TextDirection.ltr,
                crossAxisAlignment: CrossAxisAlignment.stretch,
                children: [
                  Expanded(child: prompt),
                  VerticalDivider(color: c.line, width: 1),
                  SizedBox(width: 104, child: scan),
                  VerticalDivider(color: c.line, width: 1),
                  SizedBox(width: 104, child: write),
                  VerticalDivider(color: c.line, width: 1),
                  SizedBox(width: 104, child: upload),
                ],
              ),
            );
          }
          return Column(
            crossAxisAlignment: CrossAxisAlignment.stretch,
            children: [
              prompt,
              Divider(color: c.line, height: 1),
              IntrinsicHeight(
                child: Row(
                  textDirection: TextDirection.ltr,
                  crossAxisAlignment: CrossAxisAlignment.stretch,
                  children: [
                    Expanded(child: scan),
                    VerticalDivider(color: c.line, width: 1),
                    Expanded(child: write),
                    VerticalDivider(color: c.line, width: 1),
                    Expanded(child: upload),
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

/// One labeled secondary input path inside the entry card.
class _PathAction extends StatelessWidget {
  const _PathAction({
    required this.icon,
    required this.label,
    required this.onTap,
  });

  final IconData icon;
  final String label;
  final VoidCallback onTap;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    return Semantics(
      button: true,
      label: label,
      child: Material(
        color: Colors.transparent,
        child: InkWell(
          onTap: onTap,
          hoverColor: c.accentSoft,
          child: ConstrainedBox(
            constraints: const BoxConstraints(minHeight: 48),
            child: Padding(
              padding: const EdgeInsets.symmetric(vertical: 8, horizontal: 6),
              child: Row(
                mainAxisAlignment: MainAxisAlignment.center,
                children: [
                  Icon(icon, size: 18, color: c.accent),
                  const SizedBox(width: OdeSpace.sm),
                  Flexible(
                    child: Text(
                      label,
                      maxLines: 1,
                      overflow: TextOverflow.ellipsis,
                      style: Theme.of(context).textTheme.bodyMedium?.copyWith(
                        color: c.text,
                        fontWeight: FontWeight.w600,
                        fontSize: 13,
                      ),
                    ),
                  ),
                ],
              ),
            ),
          ),
        ),
      ),
    );
  }
}

/// Six areas, each with the plain-language one-liner the plan asks for.
///
/// The entry page is the subject map, not a directory: discrete mathematics
/// and probability share it with the original four areas. Calculus keeps its
/// drawer and quick-area links but no longer takes a card here.
class _Areas extends StatelessWidget {
  const _Areas({required this.l10n, required this.onOpen});

  final L10n l10n;
  final void Function(int index, {String? seed, Map<String, String>? fields})
  onOpen;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final areas = <_Area>[
      _Area(
        Icons.functions_rounded,
        l10n.t('ui.area.de'),
        l10n.t('ui.area.de.blurb'),
        c.accent,
        () => onOpen(kDeHomePage),
      ),
      _Area(
        Icons.grid_on_rounded,
        l10n.t('ui.area.linalg'),
        l10n.t('ui.area.linalg.blurb'),
        c.success,
        () => onOpen(1),
      ),
      _Area(
        Icons.timeline_rounded,
        l10n.t('ui.area.applications'),
        l10n.t('ui.area.applications.blurb'),
        c.warning,
        () => onOpen(kApplicationsHomePage),
      ),
      _Area(
        Icons.join_inner_rounded,
        l10n.t('ui.area.geometry'),
        l10n.t('ui.area.geometry.blurb'),
        c.creative,
        () => onOpen(kGeometryHomePage),
      ),
      _Area(
        Icons.calculate_rounded,
        l10n.t('ui.area.discrete'),
        l10n.t('ui.area.discrete.blurb'),
        c.accentAlt,
        () => onOpen(kDiscreteHomePage),
      ),
      _Area(
        Icons.insights_rounded,
        l10n.t('ui.area.probability'),
        l10n.t('ui.area.probability.blurb'),
        c.info,
        () => onOpen(kProbabilityHomePage),
      ),
    ];
    return LayoutBuilder(
      builder: (context, constraints) {
        final width = constraints.maxWidth;
        // Two word columns inside a 272 dp content box clip long area names,
        // so the narrowest phones get full-width rows instead.
        final columns = width >= 900 ? 3 : (width < 300 ? 1 : 2);
        // On a phone the six blurbs were six extra lines of prose between the
        // reader and the thing they tapped. The icon and the name survive; the
        // sentence is still on the section home behind each card.
        final compact = width < 600;
        const gap = 10.0;
        final itemWidth = (width - gap * (columns - 1)) / columns;
        return Wrap(
          spacing: gap,
          runSpacing: gap,
          children: [
            for (final area in areas)
              SizedBox(
                width: itemWidth,
                child: _AreaCard(area: area, compact: compact),
              ),
          ],
        );
      },
    );
  }
}

class _Area {
  const _Area(this.icon, this.title, this.blurb, this.tone, this.onTap);

  final IconData icon;
  final String title;
  final String blurb;
  final Color tone;
  final VoidCallback onTap;
}

class _AreaCard extends StatelessWidget {
  const _AreaCard({required this.area, this.compact = false});

  final _Area area;
  final bool compact;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final blurbStyle = Theme.of(context).textTheme.bodySmall
        ?.copyWith(color: c.muted, height: 1.5);
    // Two lines hold every blurb at the normal size; larger text needs more
    // room, and the hidden ruler below keeps the row even in that case too.
    final scale = MediaQuery.textScalerOf(context).scale(1);
    final blurbLines = scale >= 1.8 ? 4 : (scale >= 1.3 ? 3 : 2);
    if (compact) {
      return SizedBox(
        height: 86,
        child: Material(
          color: c.card,
          borderRadius: BorderRadius.circular(OdeRadius.lg),
          child: InkWell(
            onTap: area.onTap,
            borderRadius: BorderRadius.circular(OdeRadius.lg),
            child: Container(
              padding: const EdgeInsets.all(OdeSpace.md),
              decoration: BoxDecoration(
                borderRadius: BorderRadius.circular(OdeRadius.lg),
                border: Border.all(color: c.line),
              ),
              child: Row(
                children: [
                  Container(
                    width: 34,
                    height: 34,
                    decoration: BoxDecoration(
                      color: area.tone.withValues(alpha: 0.13),
                      borderRadius: BorderRadius.circular(10),
                      border: Border.all(
                        color: area.tone.withValues(alpha: 0.3),
                      ),
                    ),
                    child: Icon(area.icon, size: 18, color: area.tone),
                  ),
                  const SizedBox(width: OdeSpace.sm),
                  Expanded(
                    child: Text(
                      area.title,
                      maxLines: 3,
                      overflow: TextOverflow.ellipsis,
                      textAlign: TextAlign.start,
                      style: Theme.of(context).textTheme.titleSmall?.copyWith(
                        fontWeight: FontWeight.w700,
                        letterSpacing: -0.1,
                        fontSize: 12.5,
                        height: 1.2,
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
    return Material(
      color: c.card,
      borderRadius: BorderRadius.circular(OdeRadius.lg),
      child: InkWell(
        onTap: area.onTap,
        borderRadius: BorderRadius.circular(OdeRadius.lg),
        child: Container(
          padding: const EdgeInsets.all(OdeSpace.lg),
          decoration: BoxDecoration(
            borderRadius: BorderRadius.circular(OdeRadius.lg),
            border: Border.all(color: c.line),
          ),
          child: Row(
            crossAxisAlignment: CrossAxisAlignment.start,
            children: [
              Container(
                width: 38,
                height: 38,
                decoration: BoxDecoration(
                  color: area.tone.withValues(alpha: 0.13),
                  borderRadius: BorderRadius.circular(11),
                  border: Border.all(color: area.tone.withValues(alpha: 0.3)),
                ),
                child: Icon(area.icon, size: 20, color: area.tone),
              ),
              const SizedBox(width: OdeSpace.md),
              Expanded(
                child: Column(
                  crossAxisAlignment: CrossAxisAlignment.start,
                  children: [
                    Text(
                      area.title,
                      style: Theme.of(context).textTheme.titleSmall?.copyWith(
                        fontWeight: FontWeight.w700,
                        letterSpacing: -0.1,
                      ),
                    ),
                    const SizedBox(height: 3),
                    // Reserve the same number of lines for every blurb so the
                    // six cards keep one height in every locale.  A one-line
                    // blurb used to leave its row shorter than the rest.
                    Stack(
                      children: [
                        Text(
                          area.blurb,
                          maxLines: blurbLines,
                          overflow: TextOverflow.ellipsis,
                          style: blurbStyle,
                        ),
                        Visibility(
                          visible: false,
                          maintainSize: true,
                          maintainAnimation: true,
                          maintainState: true,
                          child: Text(
                            List.filled(blurbLines, 'M').join('\n'),
                            maxLines: blurbLines,
                            style: blurbStyle,
                          ),
                        ),
                      ],
                    ),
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

class _Examples extends StatelessWidget {
  const _Examples({required this.l10n, required this.onOpen});

  final L10n l10n;
  final void Function(int index, {String? seed, Map<String, String>? fields})
  onOpen;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final rows = <(int, String, String, Map<String, String>?)>[
      (2, 'y\' = x*y', 'ui.example.separable', null),
      (2, 'y\'\' + 3*y\' + 2*y = 0', 'ui.example.second_order', null),
      (42, 'y\' = x + y', 'topic.euler.title', {'f': 'x + y'}),
      (
        128,
        r'\det\begin{bmatrix}1&2\\3&4\end{bmatrix}',
        'topic.linalg_det.title',
        {'matrix': '1, 2; 3, 4'},
      ),
      (
        129,
        r'\begin{bmatrix}2&1\\1&1\end{bmatrix}^{-1}',
        'topic.linalg_inverse.title',
        {'matrix': '2, 1; 1, 1'},
      ),
      (
        kGeomTriangleSolverPage,
        r'a = 3,\ b = 4,\ c = 5',
        'topic.geom_triangle_solver.title',
        {'givens': 'sss', 'a': '3', 'b': '4', 'c': '5'},
      ),
      (
        kGeomTriangleCentersPage,
        r'A(0,0),\ B(4,0),\ C(0,3)',
        'topic.geom_triangle_centers.title',
        {'x1': '0', 'y1': '0', 'x2': '4', 'y2': '0', 'x3': '0', 'y3': '3'},
      ),
      (
        kGeomCircleTheoremsPage,
        r'r_1 = 5,\ r_2 = 3,\ r_3 = 3',
        'topic.geom_circle_theorems.title',
        null,
      ),
      (23, 'sin(x)', 'ui.example.series', null),
    ];
    return Container(
      decoration: BoxDecoration(
        color: c.card,
        borderRadius: BorderRadius.circular(OdeRadius.lg),
        border: Border.all(color: c.line),
      ),
      child: Column(
        children: [
          for (var i = 0; i < rows.length; i++) ...[
            if (i > 0)
              Divider(color: c.line, height: 1, indent: 16, endIndent: 16),
            Material(
              color: Colors.transparent,
              child: InkWell(
                onTap: () =>
                    onOpen(rows[i].$1, seed: rows[i].$2, fields: rows[i].$4),
                borderRadius: BorderRadius.circular(OdeRadius.lg),
                child: Padding(
                  padding: const EdgeInsetsDirectional.fromSTEB(
                    OdeSpace.lg,
                    13,
                    OdeSpace.md,
                    13,
                  ),
                  child: Row(
                    children: [
                      Expanded(
                        child: Column(
                          crossAxisAlignment: CrossAxisAlignment.start,
                          children: [
                            Text(
                              l10n.t(rows[i].$3),
                              style: Theme.of(context).textTheme.bodySmall
                                  ?.copyWith(
                                    color: c.muted,
                                    fontWeight: FontWeight.w600,
                                    fontSize: 11.5,
                                  ),
                            ),
                            const SizedBox(height: 4),
                            // A formula cannot break mid-expression, so at
                            // 200% text it scales down rather than overflowing.
                            FittedBox(
                              fit: BoxFit.scaleDown,
                              alignment: AlignmentDirectional.centerStart,
                              child: MathText(
                                '\$${rows[i].$2}\$',
                                // The row itself opens the example; a second
                                // tap target on the formula would be both
                                // ambiguous and under the 48 dp guideline.
                                interactive: false,
                                style: Theme.of(context).textTheme.bodyMedium
                                    ?.copyWith(
                                      fontFamily: 'SpaceGrotesk',
                                      fontSize: 14,
                                    ),
                              ),
                            ),
                          ],
                        ),
                      ),
                      Icon(
                        Icons.arrow_forward_rounded,
                        size: 17,
                        color: c.muted,
                      ),
                    ],
                  ),
                ),
              ),
            ),
          ],
        ],
      ),
    );
  }
}

class _WideCard extends StatelessWidget {
  const _WideCard({
    required this.page,
    required this.l10n,
    required this.icon,
    required this.title,
    required this.subtitle,
    required this.onTap,
  });

  final int page;
  final L10n l10n;
  final IconData icon;
  final String title;
  final String subtitle;
  final VoidCallback onTap;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final settings = SettingsScope.of(context);
    final saved = settings.isModuleFavorite(page);
    return _HoverSurface(
      onTap: onTap,
      radius: 16,
      childBuilder: (context, hovered) => Padding(
        padding: const EdgeInsets.fromLTRB(16, 16, 10, 16),
        child: Row(
          children: [
            Container(
              width: 38,
              height: 38,
              decoration: BoxDecoration(
                color: hovered ? c.accentSoft : c.cardAlt,
                borderRadius: BorderRadius.circular(12),
                border: Border.all(
                  color: hovered
                      ? c.accent.withValues(alpha: 0.4)
                      : c.accent.withValues(alpha: 0.18),
                ),
              ),
              child: Icon(icon, color: c.accent, size: 20),
            ),
            const SizedBox(width: 12),
            Expanded(
              child: Column(
                crossAxisAlignment: CrossAxisAlignment.start,
                mainAxisSize: MainAxisSize.min,
                children: [
                  Text(
                    title,
                    style: Theme.of(context).textTheme.titleMedium?.copyWith(
                      fontSize: 14.5,
                      fontWeight: FontWeight.w700,
                      color: hovered ? c.accent : c.text,
                    ),
                  ),
                  const SizedBox(height: 4),
                  MathText(
                    subtitle,
                    maxLines: 2,
                    overflow: TextOverflow.ellipsis,
                    style: Theme.of(context).textTheme.bodySmall
                        ?.copyWith(fontSize: 12),
                  ),
                ],
              ),
            ),
            IconButton(
              tooltip: saved
                  ? l10n.t('ui.remove_from_favorites')
                  : l10n.t('ui.add_to_favorites'),
              onPressed: () => settings.toggleModuleFavorite(page),
              icon: Icon(
                saved ? Icons.bookmark_rounded : Icons.bookmark_border_rounded,
                size: 18,
                color: saved ? c.accent : c.muted,
              ),
              visualDensity: VisualDensity.compact,
              padding: EdgeInsets.zero,
              constraints: const BoxConstraints.tightFor(width: 34, height: 34),
            ),
            Icon(
              l10nDirection(context) == TextDirection.rtl
                  ? Icons.arrow_back_rounded
                  : Icons.arrow_forward_rounded,
              size: 16,
              color: hovered ? c.accent : c.muted,
            ),
          ],
        ),
      ),
    );
  }
}

/// A card that lifts and glows slightly on pointer hover. Pointer hover is a
/// desktop affordance, so touch devices simply get the resting state.
class _HoverSurface extends StatefulWidget {
  const _HoverSurface({
    required this.onTap,
    required this.radius,
    required this.childBuilder,
  });

  final VoidCallback onTap;
  final double radius;
  final Widget Function(BuildContext context, bool hovered) childBuilder;

  @override
  State<_HoverSurface> createState() => _HoverSurfaceState();
}

class _HoverSurfaceState extends State<_HoverSurface> {
  bool _hovered = false;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final reduceMotion =
        MediaQuery.maybeOf(context)?.disableAnimations ?? false;
    return MouseRegion(
      cursor: SystemMouseCursors.click,
      onEnter: (_) => setState(() => _hovered = true),
      onExit: (_) => setState(() => _hovered = false),
      child: AnimatedContainer(
        duration: reduceMotion
            ? Duration.zero
            : const Duration(milliseconds: 150),
        curve: Curves.easeOutCubic,
        transform: Matrix4.translationValues(
          0,
          _hovered && !reduceMotion ? -1 : 0,
          0,
        ),
        decoration: BoxDecoration(
          color: _hovered ? c.cardAlt : c.card,
          borderRadius: BorderRadius.circular(widget.radius),
          border: Border.all(
            color: _hovered ? c.accent.withValues(alpha: 0.42) : c.line,
          ),
        ),
        child: Material(
          color: Colors.transparent,
          child: InkWell(
            onTap: widget.onTap,
            borderRadius: BorderRadius.circular(widget.radius),
            child: widget.childBuilder(context, _hovered),
          ),
        ),
      ),
    );
  }
}

TextDirection l10nDirection(BuildContext context) => Directionality.of(context);
