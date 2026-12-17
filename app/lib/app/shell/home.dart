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
      if (page == kUniversalSolverPage || page == kNotebookPage) {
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
      final cardHeight = (148 * MediaQuery.textScalerOf(context).scale(1))
          .clamp(148.0, 220.0)
          .toDouble();
      return SizedBox(
        height: cardHeight,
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
              const Expanded(child: SizedBox()),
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
    required this.engine,
    this.engineError,
    this.store,
    this.workspace,
    this.scrollController,
    required this.onOpen,
    required this.onScan,
    required this.onSaved,
    this.onStudySite,
  });

  final L10n l10n;
  final NativeEngine? engine;
  final String? engineError;
  final NotebookStore? store;
  final NotebookWorkspace? workspace;
  final ScrollController? scrollController;
  final void Function(int index, {String? seed, Map<String, String>? fields})
  onOpen;
  final ValueChanged<ScanSource> onScan;
  final VoidCallback onSaved;
  final VoidCallback? onStudySite;

  @override
  Widget build(BuildContext context) {
    final l = l10n;
    final settings = SettingsScope.of(context);
    final hasLibrary = settings.favorites.isNotEmpty;
    final desktop = !_isMobilePlatform;
    // The notebook is the home workspace: the first cell is ready to type in
    // without opening a separate screen first.  The sections below it ride in
    // the notebook's own scroll view so its toolbar can pin and cells can
    // virtualize.
    return NotebookPage(
      key: const ValueKey('home-notebook'),
      engine: engine,
      engineError: engineError,
      l10n: l,
      store: store,
      workspace: workspace,
      scrollController: scrollController,
      scrollKey: const ValueKey('home-scroll'),
      footer: [
        const SizedBox(height: 18),
        _HomeActions(
          l10n: l,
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
        // The notebook is the workspace; the sections below it are optional
        // entry points into the rest of the app.
        SectionLabel(l.t('ui.areas'), icon: Icons.grid_view_rounded),
        const SizedBox(height: 12),
        _Areas(l10n: l, onOpen: onOpen),
        if (desktop) ...[
          const SizedBox(height: 28),
          _HomeToolsSection(l10n: l, onOpen: (page) => onOpen(page)),
          const SizedBox(height: 28),
          _HomeNumericalSection(l10n: l, onOpen: (page) => onOpen(page)),
          const SizedBox(height: 28),
          _HomeVisual3dSection(l10n: l, onOpen: (page) => onOpen(page)),
          if (onStudySite != null) ...[
            const SizedBox(height: 28),
            _HomeStudyCard(l10n: l, onTap: onStudySite!),
          ],
        ],
      ],
    );
  }
}

/// A focused advanced tool that opens one real workbench.  The same catalog
/// feeds the desktop home list and the mobile drawer menu.
class _MathTool {
  const _MathTool(this.icon, this.page, this.titleKey, this.blurbKey);

  final IconData icon;
  final int page;
  final String titleKey;
  final String blurbKey;
}

const _mathTools = <_MathTool>[
  _MathTool(
    Icons.swap_horiz_rounded,
    37,
    'ui.tool.laplace.title',
    'ui.tool.laplace.blurb',
  ),
  _MathTool(
    Icons.timeline_rounded,
    29,
    'ui.tool.systems.title',
    'ui.tool.systems.blurb',
  ),
  _MathTool(
    Icons.show_chart_rounded,
    43,
    'ui.tool.numerical.title',
    'ui.tool.numerical.blurb',
  ),
  _MathTool(
    Icons.grid_on_rounded,
    149,
    'ui.tool.svd.title',
    'ui.tool.svd.blurb',
  ),
  _MathTool(
    Icons.account_tree_rounded,
    291,
    'ui.tool.sparse.title',
    'ui.tool.sparse.blurb',
  ),
  _MathTool(
    Icons.graphic_eq_rounded,
    40,
    'ui.tool.fourier.title',
    'ui.tool.fourier.blurb',
  ),
  _MathTool(
    Icons.thermostat_rounded,
    58,
    'ui.tool.pde.title',
    'ui.tool.pde.blurb',
  ),
  _MathTool(
    Icons.calculate_rounded,
    259,
    'ui.tool.number.title',
    'ui.tool.number.blurb',
  ),
  _MathTool(
    Icons.insights_rounded,
    241,
    'ui.tool.stats.title',
    'ui.tool.stats.blurb',
  ),
];

/// Desktop-only home list of advanced tools, presented as plugin rows so the
/// tools read as one installable toolset rather than another menu tree.
class _HomeToolsSection extends StatelessWidget {
  const _HomeToolsSection({required this.l10n, required this.onOpen});

  final L10n l10n;
  final ValueChanged<int> onOpen;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final tones = <Color>[
      c.accent,
      c.success,
      c.warning,
      c.creative,
      c.accentAlt,
      c.info,
    ];
    return Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        SectionLabel(l10n.t('ui.home.tools'), icon: Icons.extension_rounded),
        const SizedBox(height: 12),
        Container(
          key: const ValueKey('home-tools'),
          decoration: BoxDecoration(
            color: c.card,
            borderRadius: BorderRadius.circular(OdeRadius.lg),
            border: Border.all(color: c.line),
          ),
          clipBehavior: Clip.antiAlias,
          child: Column(
            children: [
              for (var i = 0; i < _mathTools.length; i++) ...[
                if (i > 0) Divider(height: 1, color: c.line),
                _HomeToolRow(
                  tool: _mathTools[i],
                  tone: tones[i % tones.length],
                  title: l10n.t(_mathTools[i].titleKey),
                  blurb: l10n.t(_mathTools[i].blurbKey),
                  onTap: () => onOpen(_mathTools[i].page),
                ),
              ],
            ],
          ),
        ),
      ],
    );
  }
}

class _HomeToolRow extends StatelessWidget {
  const _HomeToolRow({
    required this.tool,
    required this.tone,
    required this.title,
    required this.blurb,
    required this.onTap,
  });

  final _MathTool tool;
  final Color tone;
  final String title;
  final String blurb;
  final VoidCallback onTap;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final rtl = Directionality.of(context) == TextDirection.rtl;
    final body = Theme.of(context).textTheme;
    return InkWell(
      onTap: onTap,
      child: ConstrainedBox(
        constraints: const BoxConstraints(minHeight: 64),
        child: Padding(
          padding: const EdgeInsetsDirectional.fromSTEB(14, 12, 12, 12),
          child: Row(
            children: [
              Container(
                width: 42,
                height: 42,
                decoration: BoxDecoration(
                  color: tone.withValues(alpha: 0.13),
                  borderRadius: BorderRadius.circular(12),
                  border: Border.all(color: tone.withValues(alpha: 0.32)),
                ),
                child: Icon(tool.icon, size: 21, color: tone),
              ),
              const SizedBox(width: 12),
              Expanded(
                child: Column(
                  crossAxisAlignment: CrossAxisAlignment.start,
                  children: [
                    Text(
                      title,
                      style: body.titleSmall?.copyWith(
                        fontWeight: FontWeight.w700,
                        height: 1.25,
                      ),
                    ),
                    const SizedBox(height: 3),
                    Text(
                      blurb,
                      maxLines: 2,
                      overflow: TextOverflow.ellipsis,
                      style: body.bodySmall?.copyWith(
                        color: c.muted,
                        height: 1.4,
                      ),
                    ),
                  ],
                ),
              ),
              const SizedBox(width: 8),
              Icon(
                rtl ? Icons.arrow_back_rounded : Icons.arrow_forward_rounded,
                size: 17,
                color: c.muted,
              ),
            ],
          ),
        ),
      ),
    );
  }
}

class _HomeCardGrid extends StatelessWidget {
  const _HomeCardGrid({required this.children});

  final List<Widget> children;

  @override
  Widget build(BuildContext context) {
    return LayoutBuilder(
      builder: (context, constraints) {
        final width = constraints.maxWidth;
        final columns = width >= 900 ? 3 : (width < 420 ? 1 : 2);
        const gap = 10.0;
        final itemWidth = (width - gap * (columns - 1)) / columns;
        return Wrap(
          spacing: gap,
          runSpacing: gap,
          children: [
            for (final child in children)
              SizedBox(width: itemWidth, child: child),
          ],
        );
      },
    );
  }
}

class _HomeMiniCard extends StatelessWidget {
  const _HomeMiniCard({
    required this.icon,
    required this.tone,
    required this.title,
    required this.onTap,
    this.blurb,
  });

  final IconData icon;
  final Color tone;
  final String title;
  final String? blurb;
  final VoidCallback onTap;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final body = Theme.of(context).textTheme;
    return _HoverSurface(
      onTap: onTap,
      radius: 16,
      childBuilder: (context, hovered) => ConstrainedBox(
        constraints: const BoxConstraints(minHeight: 64),
        child: Padding(
          padding: const EdgeInsets.symmetric(horizontal: 14, vertical: 12),
          child: Row(
            crossAxisAlignment: CrossAxisAlignment.start,
            children: [
              Container(
                width: 36,
                height: 36,
                decoration: BoxDecoration(
                  color: tone.withValues(alpha: 0.13),
                  borderRadius: BorderRadius.circular(10),
                  border: Border.all(color: tone.withValues(alpha: 0.3)),
                ),
                child: Icon(icon, size: 19, color: tone),
              ),
              const SizedBox(width: 11),
              Expanded(
                child: Column(
                  crossAxisAlignment: CrossAxisAlignment.start,
                  children: [
                    Text(
                      title,
                      style: body.titleSmall?.copyWith(
                        fontSize: 13.5,
                        fontWeight: FontWeight.w700,
                        height: 1.25,
                        color: hovered ? c.accent : c.text,
                      ),
                    ),
                    if (blurb != null) ...[
                      const SizedBox(height: 3),
                      Text(
                        blurb!,
                        maxLines: 3,
                        overflow: TextOverflow.ellipsis,
                        style: body.bodySmall?.copyWith(
                          color: c.muted,
                          height: 1.4,
                        ),
                      ),
                    ],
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

class _HomeNumericalSection extends StatelessWidget {
  const _HomeNumericalSection({required this.l10n, required this.onOpen});

  final L10n l10n;
  final ValueChanged<int> onOpen;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final methods = <(IconData, Color, int, String)>[
      (Icons.show_chart_rounded, c.accent, 42, 'topic.euler.title'),
      (Icons.trending_up_rounded, c.success, 65, 'topic.heun.title'),
      (Icons.timeline_rounded, c.info, 43, 'topic.rk4.title'),
      (
        Icons.stacked_line_chart_rounded,
        c.creative,
        44,
        'topic.multistep.title',
      ),
      (Icons.speed_rounded, c.warning, 45, 'topic.error_convergence.title'),
    ];
    return Column(
      key: const ValueKey('home-numerical'),
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        SectionLabel(
          l10n.t('ui.home.numerical'),
          icon: Icons.functions_rounded,
        ),
        const SizedBox(height: 12),
        _HomeCardGrid(
          children: [
            for (final method in methods)
              _HomeMiniCard(
                icon: method.$1,
                tone: method.$2,
                title: l10n.t(method.$4),
                onTap: () => onOpen(method.$3),
              ),
          ],
        ),
      ],
    );
  }
}

class _HomeVisual3dSection extends StatelessWidget {
  const _HomeVisual3dSection({required this.l10n, required this.onOpen});

  final L10n l10n;
  final ValueChanged<int> onOpen;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final cards = <(IconData, Color, int, String, String)>[
      (
        Icons.grid_3x3_rounded,
        c.accent,
        kParamSurfacePage,
        'ui.home.visual3d.param.title',
        'ui.home.visual3d.param.blurb',
      ),
      (
        Icons.blur_on_rounded,
        c.accentAlt,
        kImplicitSurfacePage,
        'ui.home.visual3d.implicit.title',
        'ui.home.visual3d.implicit.blurb',
      ),
      (
        Icons.timeline_rounded,
        c.creative,
        kCurve3DPage,
        'ui.home.visual3d.curve.title',
        'ui.home.visual3d.curve.blurb',
      ),
    ];
    return Column(
      key: const ValueKey('home-visual3d'),
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        SectionLabel(
          l10n.t('ui.home.visual3d'),
          icon: Icons.view_in_ar_rounded,
        ),
        const SizedBox(height: 12),
        _HomeCardGrid(
          children: [
            for (final card in cards)
              _HomeMiniCard(
                icon: card.$1,
                tone: card.$2,
                title: l10n.t(card.$4),
                blurb: l10n.t(card.$5),
                onTap: () => onOpen(card.$3),
              ),
          ],
        ),
      ],
    );
  }
}

class _HomeStudyCard extends StatelessWidget {
  const _HomeStudyCard({required this.l10n, required this.onTap});

  final L10n l10n;
  final VoidCallback onTap;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final body = Theme.of(context).textTheme;
    final rtl = Directionality.of(context) == TextDirection.rtl;
    return _HoverSurface(
      onTap: onTap,
      radius: 18,
      childBuilder: (context, hovered) => ConstrainedBox(
        key: const ValueKey('home-study'),
        constraints: const BoxConstraints(minHeight: 72),
        child: Padding(
          padding: const EdgeInsets.all(16),
          child: Row(
            children: [
              Container(
                width: 44,
                height: 44,
                decoration: BoxDecoration(
                  color: c.accentAltSoft,
                  borderRadius: BorderRadius.circular(13),
                  border: Border.all(color: c.accentAlt.withValues(alpha: 0.3)),
                ),
                child: Icon(
                  Icons.auto_stories_outlined,
                  size: 22,
                  color: c.accentAlt,
                ),
              ),
              const SizedBox(width: 13),
              Expanded(
                child: Column(
                  crossAxisAlignment: CrossAxisAlignment.start,
                  children: [
                    Text(
                      l10n.t('ui.home.study'),
                      style: body.titleSmall?.copyWith(
                        fontWeight: FontWeight.w700,
                        color: hovered ? c.accent : c.text,
                      ),
                    ),
                    const SizedBox(height: 3),
                    Text(
                      l10n.t('ui.home.study.blurb'),
                      maxLines: 3,
                      overflow: TextOverflow.ellipsis,
                      style: body.bodySmall?.copyWith(
                        color: c.muted,
                        height: 1.4,
                      ),
                    ),
                  ],
                ),
              ),
              const SizedBox(width: 8),
              Icon(
                rtl ? Icons.arrow_back_rounded : Icons.arrow_forward_rounded,
                size: 18,
                color: hovered ? c.accent : c.muted,
              ),
            ],
          ),
        ),
      ),
    );
  }
}

/// Secondary input paths for a notebook cell: scan, handwrite or upload.
class _HomeActions extends StatelessWidget {
  const _HomeActions({
    required this.l10n,
    required this.onScan,
    required this.onWrite,
    required this.onUpload,
  });

  final L10n l10n;
  final VoidCallback onScan;
  final VoidCallback onWrite;
  final VoidCallback onUpload;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    return Container(
      decoration: BoxDecoration(
        color: c.card,
        borderRadius: BorderRadius.circular(OdeRadius.lg),
        border: Border.all(color: c.line, width: 1.2),
      ),
      clipBehavior: Clip.antiAlias,
      child: IntrinsicHeight(
        child: Row(
          crossAxisAlignment: CrossAxisAlignment.stretch,
          children: [
            Expanded(
              child: _PathAction(
                icon: Icons.photo_camera_outlined,
                label: l10n.t('ui.ask_scan'),
                onTap: onScan,
              ),
            ),
            VerticalDivider(color: c.line, width: 1),
            Expanded(
              child: _PathAction(
                icon: Icons.draw_outlined,
                label: l10n.t('ui.ask_write'),
                onTap: onWrite,
              ),
            ),
            VerticalDivider(color: c.line, width: 1),
            Expanded(
              child: _PathAction(
                icon: Icons.image_outlined,
                label: l10n.t('ui.ask_upload'),
                onTap: onUpload,
              ),
            ),
          ],
        ),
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
