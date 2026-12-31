import 'package:flutter/material.dart';

import '../../../../app/shell/app_state.dart';
import '../../../shared/i18n/l10n.dart';
import '../../../shared/ui/theme.dart';
import '../../../shared/widgets/widgets.dart';
import '../../../shared/ui/design.dart';
import 'package:infinit/src/shared/i18n/i18n_keys.g.dart';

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
      titleKey: I18nKeys.nav_group_linalg_matrices,
      entries: [
        _Entry(127, I18nKeys.topic_linalg_rank_title, Icons.table_rows_rounded),
        _Entry(128, I18nKeys.topic_linalg_det_title, Icons.calculate_rounded),
        _Entry(129, I18nKeys.topic_linalg_inverse_title, Icons.flip_rounded),
        _Entry(130, I18nKeys.topic_linalg_lu_title, Icons.call_split_rounded),
        _Entry(126, I18nKeys.topic_linear_solve_title, Icons.functions_rounded),
      ],
    ),
    _Shelf(
      icon: Icons.blur_on_rounded,
      titleKey: I18nKeys.nav_group_linalg_vector_spaces,
      entries: [
        _Entry(131, I18nKeys.topic_linalg_span_title, Icons.blur_on_rounded),
        _Entry(132, I18nKeys.topic_linalg_independence_title, Icons.rule_rounded),
        _Entry(133, I18nKeys.topic_linalg_basis_title, Icons.account_tree_rounded),
        _Entry(
          134,
          I18nKeys.topic_linalg_coordinates_title,
          Icons.my_location_rounded,
        ),
        _Entry(
          135,
          I18nKeys.topic_linalg_change_basis_title,
          Icons.swap_horiz_rounded,
        ),
        _Entry(136, I18nKeys.topic_linalg_subspace_title, Icons.checklist_rounded),
        _Entry(144, I18nKeys.topic_linalg_graph_title, Icons.hub_rounded),
      ],
    ),
    _Shelf(
      icon: Icons.vertical_align_center_rounded,
      titleKey: I18nKeys.nav_group_linalg_orthogonality,
      entries: [
        _Entry(
          137,
          I18nKeys.topic_linalg_projection_title,
          Icons.vertical_align_center_rounded,
        ),
        _Entry(
          138,
          I18nKeys.topic_linalg_gram_schmidt_title,
          Icons.auto_fix_high_rounded,
        ),
        _Entry(139, I18nKeys.topic_linalg_qr_title, Icons.qr_code_2_rounded),
        _Entry(
          140,
          I18nKeys.topic_linalg_least_squares_title,
          Icons.show_chart_rounded,
        ),
        _Entry(
          143,
          I18nKeys.topic_linalg_orthogonal_complement_title,
          Icons.blur_circular_rounded,
        ),
        _Entry(145, I18nKeys.topic_linalg_fft_title, Icons.graphic_eq_rounded),
      ],
    ),
    _Shelf(
      icon: Icons.filter_center_focus_rounded,
      titleKey: I18nKeys.nav_group_linalg_eigen,
      entries: [
        _Entry(28, I18nKeys.topic_matrix_eigen_title, Icons.grid_4x4_rounded),
        _Entry(
          141,
          I18nKeys.topic_linalg_diagonalize_title,
          Icons.filter_center_focus_rounded,
        ),
        _Entry(142, I18nKeys.topic_linalg_power_title, Icons.bolt_rounded),
        _Entry(
          146,
          I18nKeys.topic_linalg_similarity_title,
          Icons.compare_arrows_rounded,
        ),
        _Entry(147, I18nKeys.topic_linalg_matrix_exp_title, Icons.timeline_rounded),
        _Entry(156, I18nKeys.topic_linalg_symmetric_title, Icons.balance_rounded),
      ],
    ),
    _Shelf(
      icon: Icons.check_circle_rounded,
      titleKey: I18nKeys.nav_group_linalg_positive,
      entries: [
        _Entry(
          148,
          I18nKeys.topic_linalg_positive_definite_title,
          Icons.check_circle_rounded,
        ),
        _Entry(149, I18nKeys.topic_linalg_svd_title, Icons.auto_graph_rounded),
      ],
    ),
    _Shelf(
      icon: Icons.straighten_rounded,
      titleKey: I18nKeys.nav_group_linalg_numerical,
      entries: [
        _Entry(150, I18nKeys.topic_linalg_norm_title, Icons.straighten_rounded),
        _Entry(
          151,
          I18nKeys.topic_linalg_power_iteration_title,
          Icons.trending_up_rounded,
        ),
        _Entry(152, I18nKeys.topic_linalg_qr_algorithm_title, Icons.qr_code_2_rounded),
        _Entry(153, I18nKeys.topic_linalg_iterative_title, Icons.sync_rounded),
      ],
    ),
    _Shelf(
      icon: Icons.linear_scale_rounded,
      titleKey: I18nKeys.nav_group_linalg_optimization,
      entries: [
        _Entry(154, I18nKeys.topic_linalg_lp_title, Icons.linear_scale_rounded),
        _Entry(155, I18nKeys.topic_linalg_game_title, Icons.sports_esports_rounded),
      ],
    ),
    _Shelf(
      icon: Icons.calculate_rounded,
      titleKey: I18nKeys.nav_group_linalg_arithmetic,
      entries: [
        _Entry(275, I18nKeys.topic_linalg_matrix_add_title, Icons.add_box_rounded),
        _Entry(276, I18nKeys.topic_linalg_matrix_scalar_title, Icons.exposure_rounded),
        _Entry(
          277,
          I18nKeys.topic_linalg_matrix_multiply_title,
          Icons.grid_view_rounded,
        ),
        _Entry(278, I18nKeys.topic_linalg_transpose_title, Icons.flip_rounded),
        _Entry(279, I18nKeys.topic_linalg_trace_title, Icons.drag_handle_rounded),
        _Entry(280, I18nKeys.topic_linalg_rref_title, Icons.table_chart_rounded),
        _Entry(281, I18nKeys.topic_linalg_gaussian_title, Icons.functions_rounded),
      ],
    ),
    _Shelf(
      icon: Icons.straighten_rounded,
      titleKey: I18nKeys.nav_group_linalg_dense_numeric,
      entries: [
        _Entry(
          282,
          I18nKeys.topic_linalg_numeric_solve_title,
          Icons.calculate_rounded,
        ),
        _Entry(283, I18nKeys.topic_linalg_numeric_inverse_title, Icons.flip_rounded),
        _Entry(284, I18nKeys.topic_linalg_numeric_lu_title, Icons.call_split_rounded),
        _Entry(285, I18nKeys.topic_linalg_numeric_qr_title, Icons.qr_code_2_rounded),
        _Entry(
          286,
          I18nKeys.topic_linalg_numeric_cholesky_title,
          Icons.check_circle_rounded,
        ),
        _Entry(287, I18nKeys.topic_linalg_numeric_svd_title, Icons.auto_graph_rounded),
        _Entry(288, I18nKeys.topic_linalg_numeric_eigen_title, Icons.blur_on_rounded),
        _Entry(
          289,
          I18nKeys.topic_linalg_numeric_least_squares_title,
          Icons.show_chart_rounded,
        ),
        _Entry(
          290,
          I18nKeys.topic_linalg_numeric_norm_title,
          Icons.straighten_rounded,
        ),
      ],
    ),
    _Shelf(
      icon: Icons.hub_rounded,
      titleKey: I18nKeys.nav_group_linalg_sparse,
      entries: [
        _Entry(291, I18nKeys.topic_linalg_sparse_solve_title, Icons.sync_rounded),
        _Entry(
          292,
          I18nKeys.topic_linalg_sparse_power_title,
          Icons.trending_up_rounded,
        ),
      ],
    ),
    _Shelf(
      icon: Icons.blur_on_rounded,
      titleKey: I18nKeys.nav_group_linalg_advanced,
      entries: [
        _Entry(
          293,
          I18nKeys.topic_linalg_complex_hermitian_title,
          Icons.blur_on_rounded,
        ),
        _Entry(294, I18nKeys.topic_linalg_schur_polar_title, Icons.grid_on_rounded),
        _Entry(
          295,
          I18nKeys.topic_linalg_generalized_eigen_title,
          Icons.auto_graph_rounded,
        ),
        _Entry(296, I18nKeys.topic_linalg_jordan_title, Icons.compare_arrows_rounded),
        _Entry(297, I18nKeys.topic_linalg_preconditioning_title, Icons.tune_rounded),
        _Entry(298, I18nKeys.topic_linalg_krylov_title, Icons.trending_up_rounded),
        _Entry(299, I18nKeys.topic_linalg_low_rank_title, Icons.compress_rounded),
        _Entry(
          300,
          I18nKeys.topic_linalg_regularization_title,
          Icons.show_chart_rounded,
        ),
        _Entry(
          301,
          I18nKeys.topic_linalg_matrix_equations_title,
          Icons.functions_rounded,
        ),
        _Entry(
          302,
          I18nKeys.topic_linalg_matrix_functions_title,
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
                title: l10n.t(I18nKeys.ui_linear_algebra),
                subtitle: l10n.t(I18nKeys.linalg_home_subtitle),
              ),
              const SizedBox(height: 16),
              MathText(
                l10n.t(I18nKeys.linalg_home_intro),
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
                    label: l10n.t(I18nKeys.linalg_home_topics, {'count': total}),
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
                    ? l10n.t(I18nKeys.ui_remove_from_favorites)
                    : l10n.t(I18nKeys.ui_add_to_favorites),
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
