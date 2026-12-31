import 'package:flutter/material.dart';

import '../../../../app/shell/app_state.dart';
import '../../../shared/i18n/l10n.dart';
import '../../../shared/ui/theme.dart';
import '../../../shared/widgets/widgets.dart';
import '../../../shared/ui/design.dart';

/// The linear-algebra section home.
///
/// The section is large enough that a single workbench is a poor landing page:
/// this map shows the eleven shelves, how many workbenches each holds, and the
/// article shelf, so the reader picks a chapter instead of scrolling a drawer.
class LinearAlgebraPage extends StatelessWidget {
  const LinearAlgebraPage({
    super.key,
    required this.l10n,
    required this.onOpen,
  });

  final L10n l10n;

  /// Opens one workbench or article by page index.
  final void Function(int page) onOpen;

  static const _shelves = <_Shelf>[
    _Shelf(
      icon: Icons.table_rows_rounded,
      titleKey: 'nav.group.linalg.matrices',
      entries: [
        _Entry(127, 'topic.linalg_rank.title', Icons.table_rows_rounded),
        _Entry(128, 'topic.linalg_det.title', Icons.calculate_rounded),
        _Entry(129, 'topic.linalg_inverse.title', Icons.flip_rounded),
        _Entry(130, 'topic.linalg_lu.title', Icons.call_split_rounded),
        _Entry(126, 'topic.linear_solve.title', Icons.functions_rounded),
      ],
    ),
    _Shelf(
      icon: Icons.blur_on_rounded,
      titleKey: 'nav.group.linalg.vector_spaces',
      entries: [
        _Entry(131, 'topic.linalg_span.title', Icons.blur_on_rounded),
        _Entry(132, 'topic.linalg_independence.title', Icons.rule_rounded),
        _Entry(133, 'topic.linalg_basis.title', Icons.account_tree_rounded),
        _Entry(
          134,
          'topic.linalg_coordinates.title',
          Icons.my_location_rounded,
        ),
        _Entry(
          135,
          'topic.linalg_change_basis.title',
          Icons.swap_horiz_rounded,
        ),
        _Entry(136, 'topic.linalg_subspace.title', Icons.checklist_rounded),
        _Entry(144, 'topic.linalg_graph.title', Icons.hub_rounded),
      ],
    ),
    _Shelf(
      icon: Icons.vertical_align_center_rounded,
      titleKey: 'nav.group.linalg.orthogonality',
      entries: [
        _Entry(
          137,
          'topic.linalg_projection.title',
          Icons.vertical_align_center_rounded,
        ),
        _Entry(
          138,
          'topic.linalg_gram_schmidt.title',
          Icons.auto_fix_high_rounded,
        ),
        _Entry(139, 'topic.linalg_qr.title', Icons.qr_code_2_rounded),
        _Entry(
          140,
          'topic.linalg_least_squares.title',
          Icons.show_chart_rounded,
        ),
        _Entry(
          143,
          'topic.linalg_orthogonal_complement.title',
          Icons.blur_circular_rounded,
        ),
        _Entry(145, 'topic.linalg_fft.title', Icons.graphic_eq_rounded),
      ],
    ),
    _Shelf(
      icon: Icons.filter_center_focus_rounded,
      titleKey: 'nav.group.linalg.eigen',
      entries: [
        _Entry(28, 'topic.matrix_eigen.title', Icons.grid_4x4_rounded),
        _Entry(
          141,
          'topic.linalg_diagonalize.title',
          Icons.filter_center_focus_rounded,
        ),
        _Entry(142, 'topic.linalg_power.title', Icons.bolt_rounded),
        _Entry(
          146,
          'topic.linalg_similarity.title',
          Icons.compare_arrows_rounded,
        ),
        _Entry(147, 'topic.linalg_matrix_exp.title', Icons.timeline_rounded),
        _Entry(156, 'topic.linalg_symmetric.title', Icons.balance_rounded),
      ],
    ),
    _Shelf(
      icon: Icons.check_circle_rounded,
      titleKey: 'nav.group.linalg.positive',
      entries: [
        _Entry(
          148,
          'topic.linalg_positive_definite.title',
          Icons.check_circle_rounded,
        ),
        _Entry(149, 'topic.linalg_svd.title', Icons.auto_graph_rounded),
      ],
    ),
    _Shelf(
      icon: Icons.straighten_rounded,
      titleKey: 'nav.group.linalg.numerical',
      entries: [
        _Entry(150, 'topic.linalg_norm.title', Icons.straighten_rounded),
        _Entry(
          151,
          'topic.linalg_power_iteration.title',
          Icons.trending_up_rounded,
        ),
        _Entry(152, 'topic.linalg_qr_algorithm.title', Icons.qr_code_2_rounded),
        _Entry(153, 'topic.linalg_iterative.title', Icons.sync_rounded),
      ],
    ),
    _Shelf(
      icon: Icons.linear_scale_rounded,
      titleKey: 'nav.group.linalg.optimization',
      entries: [
        _Entry(154, 'topic.linalg_lp.title', Icons.linear_scale_rounded),
        _Entry(155, 'topic.linalg_game.title', Icons.sports_esports_rounded),
      ],
    ),
    _Shelf(
      icon: Icons.calculate_rounded,
      titleKey: 'nav.group.linalg.arithmetic',
      entries: [
        _Entry(275, 'topic.linalg_matrix_add.title', Icons.add_box_rounded),
        _Entry(276, 'topic.linalg_matrix_scalar.title', Icons.exposure_rounded),
        _Entry(
          277,
          'topic.linalg_matrix_multiply.title',
          Icons.grid_view_rounded,
        ),
        _Entry(278, 'topic.linalg_transpose.title', Icons.flip_rounded),
        _Entry(279, 'topic.linalg_trace.title', Icons.drag_handle_rounded),
        _Entry(280, 'topic.linalg_rref.title', Icons.table_chart_rounded),
        _Entry(281, 'topic.linalg_gaussian.title', Icons.functions_rounded),
      ],
    ),
    _Shelf(
      icon: Icons.straighten_rounded,
      titleKey: 'nav.group.linalg.dense_numeric',
      entries: [
        _Entry(
          282,
          'topic.linalg_numeric_solve.title',
          Icons.calculate_rounded,
        ),
        _Entry(283, 'topic.linalg_numeric_inverse.title', Icons.flip_rounded),
        _Entry(284, 'topic.linalg_numeric_lu.title', Icons.call_split_rounded),
        _Entry(285, 'topic.linalg_numeric_qr.title', Icons.qr_code_2_rounded),
        _Entry(
          286,
          'topic.linalg_numeric_cholesky.title',
          Icons.check_circle_rounded,
        ),
        _Entry(287, 'topic.linalg_numeric_svd.title', Icons.auto_graph_rounded),
        _Entry(288, 'topic.linalg_numeric_eigen.title', Icons.blur_on_rounded),
        _Entry(
          289,
          'topic.linalg_numeric_least_squares.title',
          Icons.show_chart_rounded,
        ),
        _Entry(
          290,
          'topic.linalg_numeric_norm.title',
          Icons.straighten_rounded,
        ),
      ],
    ),
    _Shelf(
      icon: Icons.hub_rounded,
      titleKey: 'nav.group.linalg.sparse',
      entries: [
        _Entry(291, 'topic.linalg_sparse_solve.title', Icons.sync_rounded),
        _Entry(
          292,
          'topic.linalg_sparse_power.title',
          Icons.trending_up_rounded,
        ),
      ],
    ),
    _Shelf(
      icon: Icons.blur_on_rounded,
      titleKey: 'nav.group.linalg.advanced',
      entries: [
        _Entry(
          293,
          'topic.linalg_complex_hermitian.title',
          Icons.blur_on_rounded,
        ),
        _Entry(294, 'topic.linalg_schur_polar.title', Icons.grid_on_rounded),
        _Entry(
          295,
          'topic.linalg_generalized_eigen.title',
          Icons.auto_graph_rounded,
        ),
        _Entry(296, 'topic.linalg_jordan.title', Icons.compare_arrows_rounded),
        _Entry(297, 'topic.linalg_preconditioning.title', Icons.tune_rounded),
        _Entry(298, 'topic.linalg_krylov.title', Icons.trending_up_rounded),
        _Entry(299, 'topic.linalg_low_rank.title', Icons.compress_rounded),
        _Entry(
          300,
          'topic.linalg_regularization.title',
          Icons.show_chart_rounded,
        ),
        _Entry(
          301,
          'topic.linalg_matrix_equations.title',
          Icons.functions_rounded,
        ),
        _Entry(
          302,
          'topic.linalg_matrix_functions.title',
          Icons.timeline_rounded,
        ),
      ],
    ),
  ];

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final total = _shelves.fold<int>(0, (sum, s) => sum + s.entries.length);
    return Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        SoftCard(
          child: Column(
            crossAxisAlignment: CrossAxisAlignment.start,
            children: [
              PageTitle(
                tone: c.accent,
                icon: Icons.grid_on_rounded,
                title: l10n.t('ui.linear_algebra'),
                subtitle: l10n.t('linalg.home.subtitle'),
              ),
              const SizedBox(height: 16),
              MathText(
                l10n.t('linalg.home.intro'),
                style: Theme.of(context).textTheme.bodyMedium
                    ?.copyWith(color: c.muted, height: 1.7),
              ),
              const SizedBox(height: 16),
              // Counts are meta: one quiet line, not a row of badges.
              Wrap(
                spacing: 16,
                runSpacing: 6,
                children: [
                  _Meta(
                    icon: Icons.grid_on_rounded,
                    label: l10n.t('linalg.home.topics', {'count': total}),
                  ),
                ],
              ),
            ],
          ),
        ),
        const SizedBox(height: 16),
        LayoutBuilder(
          builder: (context, constraints) {
            final shelves = _shelves;
            if (constraints.maxWidth < 1040) {
              return Column(
                crossAxisAlignment: CrossAxisAlignment.stretch,
                children: [
                  for (var i = 0; i < shelves.length; i++) ...[
                    if (i > 0) const SizedBox(height: 16),
                    _ShelfCard(shelf: shelves[i], l10n: l10n, onOpen: onOpen),
                  ],
                ],
              );
            }
            // Two independent columns: a shelf is a card, so letting each
            // column flow avoids the empty holes a row-aligned grid leaves
            // under the shorter shelf.
            final left = <_Shelf>[];
            final right = <_Shelf>[];
            var leftRows = 0;
            var rightRows = 0;
            for (final shelf in shelves) {
              final rows = shelf.entries.length;
              if (leftRows <= rightRows) {
                left.add(shelf);
                leftRows += rows;
              } else {
                right.add(shelf);
                rightRows += rows;
              }
            }
            Widget column(List<_Shelf> items) => Column(
              crossAxisAlignment: CrossAxisAlignment.stretch,
              children: [
                for (var i = 0; i < items.length; i++) ...[
                  if (i > 0) const SizedBox(height: 16),
                  _ShelfCard(shelf: items[i], l10n: l10n, onOpen: onOpen),
                ],
              ],
            );
            return Row(
              crossAxisAlignment: CrossAxisAlignment.start,
              children: [
                Expanded(child: column(left)),
                const SizedBox(width: 16),
                Expanded(child: column(right)),
              ],
            );
          },
        ),
      ],
    );
  }
}

class _Shelf {
  const _Shelf({
    required this.icon,
    required this.titleKey,
    required this.entries,
  });

  final IconData icon;
  final String titleKey;
  final List<_Entry> entries;
}

class _Entry {
  const _Entry(this.page, this.titleKey, this.icon);

  final int page;
  final String titleKey;
  final IconData icon;
}

class _ShelfCard extends StatelessWidget {
  const _ShelfCard({
    required this.shelf,
    required this.l10n,
    required this.onOpen,
  });

  final _Shelf shelf;
  final L10n l10n;
  final void Function(int page) onOpen;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    return SoftCard(
      padding: const EdgeInsets.fromLTRB(20, 20, 20, 20),
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.start,
        mainAxisSize: MainAxisSize.min,
        children: [
          Row(
            children: [
              Container(
                width: 32,
                height: 32,
                decoration: BoxDecoration(
                  color: c.accent.withValues(alpha: 0.1),
                  borderRadius: BorderRadius.circular(8),
                ),
                child: Icon(shelf.icon, size: 18, color: c.accent),
              ),
              const SizedBox(width: 12),
              Expanded(
                child: Text(
                  l10n.t(shelf.titleKey),
                  style: Theme.of(context).textTheme.titleMedium?.copyWith(
                    fontSize: OdeType.title,
                    fontWeight: FontWeight.w600,
                  ),
                ),
              ),
            ],
          ),
          const SizedBox(height: 12),
          for (final entry in shelf.entries)
            _EntryRow(entry: entry, l10n: l10n, onOpen: onOpen),
        ],
      ),
    );
  }
}

class _EntryRow extends StatelessWidget {
  const _EntryRow({
    required this.entry,
    required this.l10n,
    required this.onOpen,
  });

  final _Entry entry;
  final L10n l10n;
  final void Function(int page) onOpen;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final settings = SettingsScope.of(context);
    final saved = settings.isModuleFavorite(entry.page);
    return Material(
      color: Colors.transparent,
      child: InkWell(
        borderRadius: BorderRadius.circular(8),
        onTap: () => onOpen(entry.page),
        child: Padding(
          padding: const EdgeInsets.symmetric(horizontal: 8, vertical: 8),
          child: Row(
            children: [
              Icon(entry.icon, size: 16, color: c.muted),
              const SizedBox(width: 10),
              Expanded(
                child: Text(
                  l10n.t(entry.titleKey),
                  maxLines: 1,
                  overflow: TextOverflow.ellipsis,
                  style: Theme.of(context).textTheme.bodyMedium,
                ),
              ),
              IconButton(
                tooltip: saved
                    ? l10n.t('ui.remove_from_favorites')
                    : l10n.t('ui.add_to_favorites'),
                onPressed: () => settings.toggleModuleFavorite(entry.page),
                icon: Icon(
                  saved
                      ? Icons.bookmark_rounded
                      : Icons.bookmark_border_rounded,
                  size: 17,
                  color: saved ? c.accent : c.muted,
                ),
                visualDensity: VisualDensity.compact,
                padding: EdgeInsets.zero,
                constraints: const BoxConstraints.tightFor(
                  width: 32,
                  height: 32,
                ),
              ),
            ],
          ),
        ),
      ),
    );
  }
}

class _Meta extends StatelessWidget {
  const _Meta({required this.icon, required this.label});

  final IconData icon;
  final String label;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    return Row(
      mainAxisSize: MainAxisSize.min,
      children: [
        Icon(icon, size: 14, color: c.muted),
        const SizedBox(width: 6),
        Flexible(
          child: Text(
            label,
            overflow: TextOverflow.ellipsis,
            style: Theme.of(context).textTheme.bodySmall?.copyWith(
              fontSize: OdeType.caption,
              color: c.muted,
              fontFeatures: const [FontFeature.tabularFigures()],
            ),
          ),
        ),
      ],
    );
  }
}
