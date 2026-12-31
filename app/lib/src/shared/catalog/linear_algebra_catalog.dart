part of 'topic_catalog.dart';

final Map<String, TopicSpec> _linearAlgebraCatalog = {
  'linear_system': TopicSpec(
    id: 'linear_system',
    icon: Icons.hub_rounded,
    fields: [
      TopicField(
        'a',
        labelKey: I18nKeys.topic_linear_system_field_a_label,
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'b',
        labelKey: I18nKeys.topic_linear_system_field_b_label,
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'c',
        labelKey: I18nKeys.topic_linear_system_field_c_label,
        initial: '-1',
        numeric: true,
      ),
      TopicField(
        'd',
        labelKey: I18nKeys.topic_linear_system_field_d_label,
        initial: '0',
        numeric: true,
      ),
    ],
    examples: ["x' = y, y' = −x (centre)"],
  ),
  'linear_solve': TopicSpec(
    id: 'linear_solve',
    icon: Icons.calculate_rounded,
    fields: [
      TopicField(
        'matrix',
        labelKey: I18nKeys.topic_linear_solve_field_matrix_label,
        hintKey: I18nKeys.topic_linear_solve_field_matrix_hint,
        initial: '2, 1; 1, -1',
        matrix: true,
      ),
      TopicField(
        'rhs',
        labelKey: I18nKeys.topic_linear_solve_field_rhs_label,
        hintKey: I18nKeys.topic_linear_solve_field_rhs_hint,
        initial: '5; 1',
        matrix: true,
      ),
      TopicField(
        'method',
        labelKey: I18nKeys.topic_linear_solve_field_method_label,
        initial: 'gauss',
        choices: [
          TopicChoice('gauss', I18nKeys.topic_linear_solve_method_gauss),
          TopicChoice('cramer', I18nKeys.topic_linear_solve_method_cramer),
        ],
      ),
    ],
    examples: [
      'A = [[2, 1], [1, −1]], b = [5, 1]  →  Gauss',
      'A = [[1, 2], [3, 4]], b = [5, 6]  →  Cramer',
      'A = [[1, 1], [1, 1]], b = [1, 2]  →  no solution',
    ],
  ),
  'linalg_rank': TopicSpec(
    id: 'linalg_rank',
    icon: Icons.table_rows_rounded,
    fields: [
      TopicField(
        'matrix',
        labelKey: I18nKeys.topic_linalg_rank_field_matrix_label,
        hintKey: I18nKeys.topic_linalg_rank_field_matrix_hint,
        initial: '1, 2, 3; 2, 4, 6; 1, 1, 1',
        matrix: true,
      ),
    ],
    examples: [
      'A = [[1, 2, 3], [2, 4, 6], [1, 1, 1]]  →  rank 2',
      'A = [[1, 2], [2, 4]]  →  rank 1, nullity 1',
      'A = [[a, b], [2a, 2b]]  →  symbolic rank 1',
    ],
  ),
  'linalg_det': TopicSpec(
    id: 'linalg_det',
    icon: Icons.calculate_rounded,
    fields: [
      TopicField(
        'matrix',
        labelKey: I18nKeys.topic_linalg_det_field_matrix_label,
        hintKey: I18nKeys.topic_linalg_det_field_matrix_hint,
        initial: '1, 2; 3, 4',
        matrix: true,
      ),
    ],
    examples: [
      'A = [[1, 2], [3, 4]]  →  det = −2',
      'A = [[a, b], [c, d]]  →  det = ad − bc',
      'A = [[1, 2], [2, 4]]  →  det = 0',
    ],
  ),
  'linalg_inverse': TopicSpec(
    id: 'linalg_inverse',
    icon: Icons.flip_rounded,
    fields: [
      TopicField(
        'matrix',
        labelKey: I18nKeys.topic_linalg_inverse_field_matrix_label,
        hintKey: I18nKeys.topic_linalg_inverse_field_matrix_hint,
        initial: '2, 1; 1, 1',
        matrix: true,
      ),
    ],
    examples: [
      'A = [[2, 1], [1, 1]]  →  A⁻¹ = [[1, −1], [−1, 2]]',
      'A = [[a, b], [c, d]]  →  adj(A) / det(A)',
      'A = [[1, 1], [1, 1]]  →  no inverse',
    ],
  ),
  'linalg_lu': TopicSpec(
    id: 'linalg_lu',
    icon: Icons.call_split_rounded,
    fields: [
      TopicField(
        'matrix',
        labelKey: I18nKeys.topic_linalg_lu_field_matrix_label,
        hintKey: I18nKeys.topic_linalg_lu_field_matrix_hint,
        initial: '4, 3; 6, 3',
        matrix: true,
      ),
    ],
    examples: [
      'A = [[4, 3], [6, 3]]  →  PA = LU',
      'A = [[0, 1], [1, 0]]  →  a row swap',
      'A = [[a, b], [c, d]]  →  symbolic factors',
    ],
  ),
  'linalg_span': TopicSpec(
    id: 'linalg_span',
    icon: Icons.blur_on_rounded,
    fields: [
      TopicField(
        'vectors',
        labelKey: I18nKeys.topic_linalg_span_field_vectors_label,
        hintKey: I18nKeys.topic_linalg_span_field_vectors_hint,
        initial: '1, 0; 0, 1',
        matrix: true,
      ),
      TopicField(
        'target',
        labelKey: I18nKeys.topic_linalg_span_field_target_label,
        hintKey: I18nKeys.topic_linalg_span_field_target_hint,
        initial: '3, 5',
      ),
    ],
    examples: [
      'v₁ = (1, 0), v₂ = (0, 1), b = (3, 5)  →  b = 3v₁ + 5v₂',
      'v₁ = (1, 2), v₂ = (2, 4), b = (1, 1)  →  not in the span',
      'v₁ = (1, 2, 3), v₂ = (2, 4, 6)  →  dim span = 1',
    ],
  ),
  'linalg_independence': TopicSpec(
    id: 'linalg_independence',
    icon: Icons.rule_rounded,
    fields: [
      TopicField(
        'vectors',
        labelKey: I18nKeys.topic_linalg_independence_field_vectors_label,
        hintKey: I18nKeys.topic_linalg_independence_field_vectors_hint,
        initial: '1, 2; 2, 4',
        matrix: true,
      ),
    ],
    examples: [
      'v₁ = (1, 2), v₂ = (2, 4)  →  −2v₁ + v₂ = 0',
      'v₁ = (1, 0), v₂ = (0, 1)  →  independent',
      'v₁ = (a, b), v₂ = (c, d)  →  generic answer',
    ],
  ),
  'linalg_basis': TopicSpec(
    id: 'linalg_basis',
    icon: Icons.account_tree_rounded,
    fields: [
      TopicField(
        'vectors',
        labelKey: I18nKeys.topic_linalg_basis_field_vectors_label,
        hintKey: I18nKeys.topic_linalg_basis_field_vectors_hint,
        initial: '1, 2, 3; 2, 4, 6; 1, 1, 1',
        matrix: true,
      ),
    ],
    examples: [
      'v₁ = (1, 2, 3), v₂ = (2, 4, 6), v₃ = (1, 1, 1)  →  dim = 2',
      'v₁ = (1, 0), v₂ = (0, 1), v₃ = (1, 1)  →  dim = 2',
      'v₁ = (0, 0), v₂ = (0, 0)  →  dim = 0',
    ],
  ),
  'linalg_coordinates': TopicSpec(
    id: 'linalg_coordinates',
    icon: Icons.my_location_rounded,
    fields: [
      TopicField(
        'basis',
        labelKey: I18nKeys.topic_linalg_coordinates_field_basis_label,
        hintKey: I18nKeys.topic_linalg_coordinates_field_basis_hint,
        initial: '1, 1; 0, 1',
        matrix: true,
      ),
      TopicField(
        'vector',
        labelKey: I18nKeys.topic_linalg_coordinates_field_vector_label,
        hintKey: I18nKeys.topic_linalg_coordinates_field_vector_hint,
        initial: '3, 5',
      ),
    ],
    examples: [
      'B = {(1, 1), (0, 1)}, v = (3, 5)  →  [v]ᴮ = (3, 2)',
      'B = {(1, 0), (0, 1)}, v = (3, 5)  →  [v]ᴮ = (3, 5)',
      'B = {(1, 1), (2, 2)}  →  not a basis',
    ],
  ),
  'linalg_change_basis': TopicSpec(
    id: 'linalg_change_basis',
    icon: Icons.swap_horiz_rounded,
    fields: [
      TopicField(
        'basis_b',
        labelKey: I18nKeys.topic_linalg_change_basis_field_basis_b_label,
        hintKey: I18nKeys.topic_linalg_change_basis_field_basis_b_hint,
        initial: '1, 0; 0, 1',
        matrix: true,
      ),
      TopicField(
        'basis_c',
        labelKey: I18nKeys.topic_linalg_change_basis_field_basis_c_label,
        hintKey: I18nKeys.topic_linalg_change_basis_field_basis_c_hint,
        initial: '1, 1; 0, 1',
        matrix: true,
      ),
    ],
    examples: [
      'B = {(1, 0), (0, 1)}, C = {(1, 1), (0, 1)}  →  P = [[1, 0], [−1, 1]]',
      'B = {(1, 1), (0, 1)}, C = {(1, 0), (0, 1)}  →  the inverse matrix',
      'C = {(1, 1), (2, 2)}  →  not a basis',
    ],
  ),
  'linalg_subspace': TopicSpec(
    id: 'linalg_subspace',
    icon: Icons.checklist_rounded,
    fields: [
      TopicField(
        'vectors',
        labelKey: I18nKeys.topic_linalg_subspace_field_vectors_label,
        hintKey: I18nKeys.topic_linalg_subspace_field_vectors_hint,
        initial: '1, 0; 0, 1; 1, 1',
        matrix: true,
      ),
    ],
    examples: [
      'v₁ = (1, 0), v₂ = (0, 1), v₃ = (1, 1)  →  a plane, dim = 2',
      'v₁ = (1, 2), v₂ = (2, 4)  →  a line, dim = 1',
      'v₁ = (0, 0), v₂ = (0, 0)  →  {0}, dim = 0',
    ],
  ),
  'linalg_projection': TopicSpec(
    id: 'linalg_projection',
    icon: Icons.vertical_align_center_rounded,
    fields: [
      TopicField(
        'basis',
        labelKey: I18nKeys.topic_linalg_projection_field_basis_label,
        hintKey: I18nKeys.topic_linalg_projection_field_basis_hint,
        initial: '1, 0; 0, 1',
        matrix: true,
      ),
      TopicField(
        'vector',
        labelKey: I18nKeys.topic_linalg_projection_field_vector_label,
        hintKey: I18nKeys.topic_linalg_projection_field_vector_hint,
        initial: '3, 4',
      ),
    ],
    examples: [
      'W = span{(1, 0), (0, 1)}, v = (3, 4)  →  proj = (3, 4)',
      'W = span{(1, 1, 0), (0, 1, 1)}, v = (1, 2, 3)  →  proj = (1/3, 8/3, 7/3)',
      'W = span{(1, 2), (2, 4)}  →  the basis is dependent',
    ],
  ),
  'linalg_gram_schmidt': TopicSpec(
    id: 'linalg_gram_schmidt',
    icon: Icons.auto_fix_high_rounded,
    fields: [
      TopicField(
        'vectors',
        labelKey: I18nKeys.topic_linalg_gram_schmidt_field_vectors_label,
        hintKey: I18nKeys.topic_linalg_gram_schmidt_field_vectors_hint,
        initial: '3, 4; 1, 0',
        matrix: true,
      ),
    ],
    examples: [
      'v₁ = (3, 4), v₂ = (1, 0)  →  q₁ = (3/5, 4/5), q₂ = (4/5, −3/5)',
      'v₁ = (1, 2), v₂ = (2, 4)  →  v₂ is dropped',
      'v₁ = (1, 0), v₂ = (0, 1)  →  already orthonormal',
    ],
  ),
  'linalg_qr': TopicSpec(
    id: 'linalg_qr',
    icon: Icons.qr_code_2_rounded,
    fields: [
      TopicField(
        'matrix',
        labelKey: I18nKeys.topic_linalg_qr_field_matrix_label,
        hintKey: I18nKeys.topic_linalg_qr_field_matrix_hint,
        initial: '1, 1; 1, 0; 0, 1',
        matrix: true,
      ),
    ],
    examples: [
      'A = [[1, 1], [1, 0], [0, 1]]  →  A = QR',
      'A = [[1, 2], [3, 4]]  →  Q with radicals, R upper triangular',
      'A = [[1, 2], [2, 4]]  →  the columns are dependent',
    ],
  ),
  'linalg_least_squares': TopicSpec(
    id: 'linalg_least_squares',
    icon: Icons.show_chart_rounded,
    fields: [
      TopicField(
        'matrix',
        labelKey: I18nKeys.topic_linalg_least_squares_field_matrix_label,
        hintKey: I18nKeys.topic_linalg_least_squares_field_matrix_hint,
        initial: '1, 0; 0, 1; 1, 1',
        matrix: true,
      ),
      TopicField(
        'rhs',
        labelKey: I18nKeys.topic_linalg_least_squares_field_rhs_label,
        hintKey: I18nKeys.topic_linalg_least_squares_field_rhs_hint,
        initial: '1; 2; 3',
        matrix: true,
      ),
    ],
    examples: [
      'A = [[1, 0], [0, 1], [1, 1]], b = (1, 2, 3)  →  exact fit',
      'A = [[1, 0], [0, 1], [1, 1]], b = (1, 2, 4)  →  x = (4/3, 7/3)',
      'A = [[1, 1], [1, 1]], b = (1, 3)  →  not unique',
    ],
  ),
  'linalg_diagonalize': TopicSpec(
    id: 'linalg_diagonalize',
    icon: Icons.filter_center_focus_rounded,
    fields: [
      TopicField(
        'matrix',
        labelKey: I18nKeys.topic_linalg_diagonalize_field_matrix_label,
        hintKey: I18nKeys.topic_linalg_diagonalize_field_matrix_hint,
        initial: '2, 1; 1, 2',
        matrix: true,
      ),
    ],
    examples: [
      'A = [[2, 1], [1, 2]]  →  A = P D P⁻¹, D = diag(1, 3)',
      'A = [[4, 1], [2, 3]]  →  D = diag(2, 5)',
      'A = [[1, 1], [0, 1]]  →  not diagonalizable',
    ],
  ),
  'linalg_power': TopicSpec(
    id: 'linalg_power',
    icon: Icons.bolt_rounded,
    fields: [
      TopicField(
        'matrix',
        labelKey: I18nKeys.topic_linalg_power_field_matrix_label,
        hintKey: I18nKeys.topic_linalg_power_field_matrix_hint,
        initial: '2, 1; 1, 2',
        matrix: true,
      ),
      TopicField(
        'power',
        labelKey: I18nKeys.topic_linalg_power_field_power_label,
        hintKey: I18nKeys.topic_linalg_power_field_power_hint,
        initial: '3',
      ),
    ],
    examples: [
      'A = [[2, 1], [1, 2]], k = 3  →  A³ = [[14, 13], [13, 14]]',
      'A = [[2, 0], [0, 3]], k = −1  →  A⁻¹ = [[1/2, 0], [0, 1/3]]',
      'A = [[1, 1], [0, 1]], k = 3  →  direct multiplication',
    ],
  ),
  'linalg_orthogonal_complement': TopicSpec(
    id: 'linalg_orthogonal_complement',
    icon: Icons.blur_circular_rounded,
    fields: [
      TopicField(
        'matrix',
        labelKey: I18nKeys.topic_linalg_rank_field_matrix_label,
        hintKey: I18nKeys.topic_linalg_rank_field_matrix_hint,
        initial: '1, 2; 2, 4; 3, 6',
        matrix: true,
      ),
    ],
    examples: [
      'A = [[1, 2], [2, 4], [3, 6]]  →  A^⊥ = span{(−2, 1, 0), (−3, 0, 1)}',
      'A = [[1, 0], [0, 1]]  →  A^⊥ = {0}',
      'A = [[1, 1, 1]]  →  a plane orthogonal to (1, 1, 1)',
    ],
  ),
  'linalg_graph': TopicSpec(
    id: 'linalg_graph',
    icon: Icons.hub_rounded,
    fields: [
      TopicField(
        'nodes',
        labelKey: I18nKeys.topic_linalg_graph_field_nodes_label,
        hintKey: I18nKeys.topic_linalg_graph_field_nodes_hint,
        initial: '3',
      ),
      TopicField(
        'edges',
        labelKey: I18nKeys.topic_linalg_graph_field_edges_label,
        hintKey: I18nKeys.topic_linalg_graph_field_edges_hint,
        initial: '1-2, 2-3, 3-1',
      ),
    ],
    examples: [
      '3 nodes, edges 1-2, 2-3, 3-1  →  one cycle',
      '4 nodes, edges 1-2, 3-4  →  two components',
      '3 nodes, edges 1-2, 2-3  →  a tree, no cycle',
    ],
  ),
  'linalg_fft': TopicSpec(
    id: 'linalg_fft',
    icon: Icons.graphic_eq_rounded,
    fields: [
      TopicField(
        'signal',
        labelKey: I18nKeys.topic_linalg_fft_field_signal_label,
        hintKey: I18nKeys.topic_linalg_fft_field_signal_hint,
        initial: '1, 2, 3, 4',
      ),
    ],
    examples: [
      'x = (1, 2, 3, 4)  →  X = (10, −2 + 2i, −2, −2 − 2i)',
      'x = (1, 0, 0, 0)  →  a flat spectrum',
      'x = (1, 1, 1, 1)  →  X = (4, 0, 0, 0)',
    ],
  ),
  'linalg_similarity': TopicSpec(
    id: 'linalg_similarity',
    icon: Icons.compare_arrows_rounded,
    fields: [
      TopicField(
        'matrix',
        labelKey: I18nKeys.topic_linalg_rank_field_matrix_label,
        hintKey: I18nKeys.topic_linalg_rank_field_matrix_hint,
        initial: '1, 2; 3, 4',
        matrix: true,
      ),
      TopicField(
        'change',
        labelKey: I18nKeys.topic_linalg_similarity_field_change_label,
        hintKey: I18nKeys.topic_linalg_similarity_field_change_hint,
        initial: '1, 1; 0, 1',
        matrix: true,
      ),
    ],
    examples: [
      'A = [[1, 2], [3, 4]], P = [[1, 1], [0, 1]]  →  B = P⁻¹AP',
      'A = [[2, 0], [0, 3]], P = [[1, 1], [0, 1]]  →  the same eigenvalues',
      'P singular  →  not a change of basis',
    ],
  ),
  'linalg_matrix_exp': TopicSpec(
    id: 'linalg_matrix_exp',
    icon: Icons.timeline_rounded,
    fields: [
      TopicField(
        'matrix',
        labelKey: I18nKeys.topic_linalg_rank_field_matrix_label,
        hintKey: I18nKeys.topic_linalg_rank_field_matrix_hint,
        initial: '0, 1; -1, 0',
        matrix: true,
      ),
    ],
    examples: [
      'A = [[0, 1], [−1, 0]]  →  a rotation',
      'A = [[1, 1], [0, 1]]  →  e^{At} = e^t [[1, t], [0, 1]]',
      'A = [[0, 1], [0, 0]]  →  e^{At} = [[1, t], [0, 1]]',
    ],
  ),
  'linalg_positive_definite': TopicSpec(
    id: 'linalg_positive_definite',
    icon: Icons.check_circle_rounded,
    fields: [
      TopicField(
        'matrix',
        labelKey: I18nKeys.topic_linalg_rank_field_matrix_label,
        hintKey: I18nKeys.topic_linalg_rank_field_matrix_hint,
        initial: '4, 2; 2, 3',
        matrix: true,
      ),
    ],
    examples: [
      'A = [[4, 2], [2, 3]]  →  A = LLᵀ',
      'A = [[1, 2], [2, 1]]  →  not positive definite',
      'A = [[2, −1], [−1, 2]]  →  a positive definite tridiagonal matrix',
    ],
  ),
  'linalg_svd': TopicSpec(
    id: 'linalg_svd',
    icon: Icons.auto_graph_rounded,
    fields: [
      TopicField(
        'matrix',
        labelKey: I18nKeys.topic_linalg_rank_field_matrix_label,
        hintKey: I18nKeys.topic_linalg_rank_field_matrix_hint,
        initial: '3, 0; 0, 2',
        matrix: true,
      ),
    ],
    examples: [
      'A = [[3, 0], [0, 2]]  →  σ = 3, 2',
      'A = [[1, 0], [0, 0]]  →  rank 1, σ = 1, 0',
      'A = [[1, 2, 3], [4, 5, 6]]  →  a rectangular SVD',
    ],
  ),
  'linalg_norm': TopicSpec(
    id: 'linalg_norm',
    icon: Icons.straighten_rounded,
    fields: [
      TopicField(
        'matrix',
        labelKey: I18nKeys.topic_linalg_rank_field_matrix_label,
        hintKey: I18nKeys.topic_linalg_rank_field_matrix_hint,
        initial: '1, -2; 3, 4',
        matrix: true,
      ),
    ],
    examples: [
      'A = [[1, −2], [3, 4]]  →  ‖A‖₁ = 6, ‖A‖∞ = 7',
      'A = [[2, 0], [0, 1]]  →  cond₂ = 2',
      'A = [[1, 1], [1, 1]]  →  cond₂ = ∞',
    ],
  ),
  'linalg_power_iteration': TopicSpec(
    id: 'linalg_power_iteration',
    icon: Icons.trending_up_rounded,
    fields: [
      TopicField(
        'matrix',
        labelKey: I18nKeys.topic_linalg_rank_field_matrix_label,
        hintKey: I18nKeys.topic_linalg_rank_field_matrix_hint,
        initial: '2, 1; 1, 2',
        matrix: true,
      ),
      TopicField(
        'start',
        labelKey: I18nKeys.topic_linalg_power_iteration_field_start_label,
        hintKey: I18nKeys.topic_linalg_power_iteration_field_start_hint,
        initial: '1, 0',
      ),
    ],
    examples: [
      'A = [[2, 1], [1, 2]], x₀ = (1, 0)  →  λ = 3',
      'A = [[4, 1], [2, 3]], x₀ = (1, 1)  →  λ = 5',
      'A = [[0, 1], [1, 0]]  →  the eigenvalues tie',
    ],
  ),
  'linalg_qr_algorithm': TopicSpec(
    id: 'linalg_qr_algorithm',
    icon: Icons.qr_code_2_rounded,
    fields: [
      TopicField(
        'matrix',
        labelKey: I18nKeys.topic_linalg_rank_field_matrix_label,
        hintKey: I18nKeys.topic_linalg_rank_field_matrix_hint,
        initial: '2, 1; 1, 2',
        matrix: true,
      ),
    ],
    examples: [
      'A = [[2, 1], [1, 2]]  →  λ = 3, 1',
      'A = [[4, 1], [1, 4]]  →  λ = 5, 3',
      'A = [[1, 2], [3, 4]]  →  symmetric input required',
    ],
  ),
  'linalg_iterative': TopicSpec(
    id: 'linalg_iterative',
    icon: Icons.sync_rounded,
    fields: [
      TopicField(
        'matrix',
        labelKey: I18nKeys.topic_linalg_rank_field_matrix_label,
        hintKey: I18nKeys.topic_linalg_rank_field_matrix_hint,
        initial: '4, 1; 1, 3',
        matrix: true,
      ),
      TopicField(
        'rhs',
        labelKey: I18nKeys.topic_linalg_least_squares_field_rhs_label,
        hintKey: I18nKeys.topic_linalg_least_squares_field_rhs_hint,
        initial: '1, 2',
        matrix: true,
      ),
      TopicField(
        'method',
        labelKey: I18nKeys.topic_linalg_iterative_field_method_label,
        initial: 'jacobi',
        choices: [
          TopicChoice('jacobi', I18nKeys.topic_linalg_iterative_method_jacobi),
          TopicChoice(
            'gauss_seidel',
            I18nKeys.topic_linalg_iterative_method_gauss_seidel,
          ),
        ],
      ),
    ],
    examples: [
      'A = [[4, 1], [1, 3]], b = (1, 2)  →  Jacobi',
      'A = [[4, 1], [1, 3]], b = (1, 2)  →  Gauss–Seidel',
      'A = [[1, 2], [2, 1]]  →  the iteration diverges',
    ],
  ),
  'linalg_lp': TopicSpec(
    id: 'linalg_lp',
    icon: Icons.linear_scale_rounded,
    fields: [
      TopicField(
        'objective',
        labelKey: I18nKeys.topic_linalg_lp_field_objective_label,
        hintKey: I18nKeys.topic_linalg_lp_field_objective_hint,
        initial: '3, 2',
      ),
      TopicField(
        'constraints',
        labelKey: I18nKeys.topic_linalg_lp_field_constraints_label,
        hintKey: I18nKeys.topic_linalg_lp_field_constraints_hint,
        initial: '1, 1; 1, 0; 0, 1',
        matrix: true,
      ),
      TopicField(
        'bounds',
        labelKey: I18nKeys.topic_linalg_lp_field_bounds_label,
        hintKey: I18nKeys.topic_linalg_lp_field_bounds_hint,
        initial: '4, 2, 3',
      ),
    ],
    examples: [
      'max 3x + 2y, x + y ≤ 4, x ≤ 2, y ≤ 3  →  (2, 2), z = 10',
      'max x + y, x + y ≤ 5  →  a whole edge of optima',
      'max x + y, x ≥ 0, y ≥ 0  →  unbounded',
    ],
  ),
  'linalg_game': TopicSpec(
    id: 'linalg_game',
    icon: Icons.sports_esports_rounded,
    fields: [
      TopicField(
        'matrix',
        labelKey: I18nKeys.topic_linalg_rank_field_matrix_label,
        hintKey: I18nKeys.topic_linalg_rank_field_matrix_hint,
        initial: '3, 0; 0, 2',
        matrix: true,
      ),
    ],
    examples: [
      'A = [[3, 0], [0, 2]]  →  mixed value 6/5',
      'A = [[3, 1], [2, 1]]  →  a saddle point',
      'A = [[1, −1], [−1, 1]]  →  value 0',
    ],
  ),
  'linalg_symmetric': TopicSpec(
    id: 'linalg_symmetric',
    icon: Icons.balance_rounded,
    fields: [
      TopicField(
        'matrix',
        labelKey: I18nKeys.topic_linalg_rank_field_matrix_label,
        hintKey: I18nKeys.topic_linalg_rank_field_matrix_hint,
        initial: '2, 1; 1, 2',
        matrix: true,
      ),
    ],
    examples: [
      'A = [[2, 1], [1, 2]]  →  Q D Qᵀ',
      'A = [[4, 1], [1, 4]]  →  λ = 5, 3',
      'A = [[1, 2], [3, 4]]  →  symmetric input required',
    ],
  ),
  'linalg_matrix_add': TopicSpec(
    id: 'linalg_matrix_add',
    icon: Icons.add_box_rounded,
    fields: [
      TopicField(
        'matrix_a',
        labelKey: I18nKeys.topic_linalg_rank_field_matrix_label,
        hintKey: I18nKeys.topic_linalg_rank_field_matrix_hint,
        initial: '1, 2; 3, 4',
        matrix: true,
      ),
      TopicField(
        'matrix_b',
        labelKey: I18nKeys.topic_field_matrix_b,
        hintKey: I18nKeys.topic_linalg_rank_field_matrix_hint,
        initial: '5, 6; 7, 8',
        matrix: true,
      ),
      TopicField(
        'operation',
        labelKey: I18nKeys.topic_linalg_matrix_add_field_operation_label,
        initial: 'add',
        choices: [
          TopicChoice('add', I18nKeys.topic_linalg_matrix_add_operation_add),
          TopicChoice('subtract', I18nKeys.topic_linalg_matrix_add_operation_subtract),
        ],
      ),
    ],
    examples: [
      'A = [[1, 2], [3, 4]], B = [[5, 6], [7, 8]]  →  A + B',
      'A = [[1, 2], [3, 4]], B = [[5, 6], [7, 8]]  →  A − B',
    ],
  ),
  'linalg_matrix_scalar': TopicSpec(
    id: 'linalg_matrix_scalar',
    icon: Icons.exposure_rounded,
    fields: [
      TopicField(
        'matrix',
        labelKey: I18nKeys.topic_linalg_rank_field_matrix_label,
        hintKey: I18nKeys.topic_linalg_rank_field_matrix_hint,
        initial: '1, 2; 3, 4',
        matrix: true,
      ),
      TopicField('scalar', labelKey: I18nKeys.topic_field_scalar, initial: '2'),
    ],
    examples: [
      'A = [[1, 2], [3, 4]], c = 2  →  2A',
      'A = [[1, 2], [3, 4]], c = −1/2  →  a rational multiple',
    ],
  ),
  'linalg_matrix_multiply': TopicSpec(
    id: 'linalg_matrix_multiply',
    icon: Icons.grid_view_rounded,
    fields: [
      TopicField(
        'matrix_a',
        labelKey: I18nKeys.topic_linalg_rank_field_matrix_label,
        hintKey: I18nKeys.topic_linalg_rank_field_matrix_hint,
        initial: '1, 2; 3, 4',
        matrix: true,
      ),
      TopicField(
        'matrix_b',
        labelKey: I18nKeys.topic_field_matrix_b,
        hintKey: I18nKeys.topic_linalg_rank_field_matrix_hint,
        initial: '5, 6; 7, 8',
        matrix: true,
      ),
    ],
    examples: [
      'A = [[1, 2], [3, 4]], B = [[5, 6], [7, 8]]  →  AB',
      'A = [[1, 2, 3]], B = [[1], [2], [3]]  →  a 1×1 product',
    ],
  ),
  'linalg_transpose': TopicSpec(
    id: 'linalg_transpose',
    icon: Icons.flip_rounded,
    fields: [
      TopicField(
        'matrix',
        labelKey: I18nKeys.topic_linalg_rank_field_matrix_label,
        hintKey: I18nKeys.topic_linalg_rank_field_matrix_hint,
        initial: '1, 2, 3; 4, 5, 6',
        matrix: true,
      ),
    ],
    examples: [
      'A = [[1, 2, 3], [4, 5, 6]]  →  Aᵀ',
      'A = [[1, 2], [3, 4]]  →  the transpose of a square matrix',
    ],
  ),
  'linalg_trace': TopicSpec(
    id: 'linalg_trace',
    icon: Icons.drag_handle_rounded,
    fields: [
      TopicField(
        'matrix',
        labelKey: I18nKeys.topic_linalg_rank_field_matrix_label,
        hintKey: I18nKeys.topic_linalg_rank_field_matrix_hint,
        initial: '1, 2; 3, 4',
        matrix: true,
      ),
    ],
    examples: [
      'A = [[1, 2], [3, 4]]  →  tr(A) = 5',
      'A = [[a, b], [c, d]]  →  tr(A) = a + d',
    ],
  ),
  'linalg_rref': TopicSpec(
    id: 'linalg_rref',
    icon: Icons.table_chart_rounded,
    fields: [
      TopicField(
        'matrix',
        labelKey: I18nKeys.topic_linalg_rank_field_matrix_label,
        hintKey: I18nKeys.topic_linalg_rank_field_matrix_hint,
        initial: '1, 2, 3; 2, 4, 6; 1, 1, 1',
        matrix: true,
      ),
    ],
    examples: [
      'A = [[1, 2, 3], [2, 4, 6], [1, 1, 1]]  →  rref(A)',
      'A = [[1, 2], [3, 4]]  →  the identity',
    ],
  ),
  'linalg_gaussian': TopicSpec(
    id: 'linalg_gaussian',
    icon: Icons.functions_rounded,
    fields: [
      TopicField(
        'matrix',
        labelKey: I18nKeys.topic_linalg_rank_field_matrix_label,
        hintKey: I18nKeys.topic_linalg_rank_field_matrix_hint,
        initial: '2, 1; 1, -1',
        matrix: true,
      ),
      TopicField(
        'rhs',
        labelKey: I18nKeys.topic_linalg_least_squares_field_rhs_label,
        hintKey: I18nKeys.topic_linalg_least_squares_field_rhs_hint,
        initial: '5; 1',
        matrix: true,
      ),
    ],
    examples: [
      'A = [[2, 1], [1, −1]], b = [5, 1]  →  x = (2, 1)',
      'A = [[1, 1], [1, 1]], b = [1, 2]  →  no solution',
    ],
  ),
  'linalg_numeric_solve': TopicSpec(
    id: 'linalg_numeric_solve',
    icon: Icons.calculate_rounded,
    fields: [
      TopicField(
        'matrix',
        labelKey: I18nKeys.topic_field_matrix_numeric,
        hintKey: I18nKeys.topic_field_matrix_numeric_hint,
        initial: '4, 1; 1, 3',
      ),
      TopicField(
        'rhs',
        labelKey: I18nKeys.topic_linalg_least_squares_field_rhs_label,
        hintKey: I18nKeys.topic_linalg_least_squares_field_rhs_hint,
        initial: '1; 2',
      ),
    ],
    examples: [
      'A = [[4, 1], [1, 3]], b = (1, 2)  →  a dense LU solve',
      'A 200×200  →  the same residual certificate at scale',
    ],
  ),
  'linalg_numeric_inverse': TopicSpec(
    id: 'linalg_numeric_inverse',
    icon: Icons.flip_rounded,
    fields: [
      TopicField(
        'matrix',
        labelKey: I18nKeys.topic_field_matrix_numeric,
        hintKey: I18nKeys.topic_field_matrix_numeric_hint,
        initial: '2, 1; 1, 1',
      ),
    ],
    examples: [
      'A = [[2, 1], [1, 1]]  →  A⁻¹',
      'A = [[1, 1], [1, 1]]  →  singular',
    ],
  ),
  'linalg_numeric_lu': TopicSpec(
    id: 'linalg_numeric_lu',
    icon: Icons.call_split_rounded,
    fields: [
      TopicField(
        'matrix',
        labelKey: I18nKeys.topic_field_matrix_numeric,
        hintKey: I18nKeys.topic_field_matrix_numeric_hint,
        initial: '4, 3; 6, 3',
      ),
    ],
    examples: [
      'A = [[4, 3], [6, 3]]  →  PA = LU',
      'A = [[0, 1], [1, 0]]  →  a row swap',
    ],
  ),
  'linalg_numeric_qr': TopicSpec(
    id: 'linalg_numeric_qr',
    icon: Icons.qr_code_2_rounded,
    fields: [
      TopicField(
        'matrix',
        labelKey: I18nKeys.topic_field_matrix_numeric,
        hintKey: I18nKeys.topic_field_matrix_numeric_hint,
        initial: '1, 1; 1, 0; 0, 1',
      ),
    ],
    examples: [
      'A = [[1, 1], [1, 0], [0, 1]]  →  Q R',
      'A 200×50  →  a tall dense factorization',
    ],
  ),
  'linalg_numeric_cholesky': TopicSpec(
    id: 'linalg_numeric_cholesky',
    icon: Icons.check_circle_rounded,
    fields: [
      TopicField(
        'matrix',
        labelKey: I18nKeys.topic_field_matrix_numeric,
        hintKey: I18nKeys.topic_field_matrix_numeric_hint,
        initial: '4, 2; 2, 3',
      ),
    ],
    examples: [
      'A = [[4, 2], [2, 3]]  →  A = L Lᵀ',
      'A = [[1, 2], [2, 1]]  →  not positive definite',
    ],
  ),
  'linalg_numeric_svd': TopicSpec(
    id: 'linalg_numeric_svd',
    icon: Icons.auto_graph_rounded,
    fields: [
      TopicField(
        'matrix',
        labelKey: I18nKeys.topic_field_matrix_numeric,
        hintKey: I18nKeys.topic_field_matrix_numeric_hint,
        initial: '3, 0; 0, 2',
      ),
    ],
    examples: [
      'A = [[3, 0], [0, 2]]  →  σ = 3, 2',
      'A = [[1, 2, 3], [4, 5, 6]]  →  a rectangular SVD',
    ],
  ),
  'linalg_numeric_eigen': TopicSpec(
    id: 'linalg_numeric_eigen',
    icon: Icons.blur_on_rounded,
    fields: [
      TopicField(
        'matrix',
        labelKey: I18nKeys.topic_field_matrix_numeric,
        hintKey: I18nKeys.topic_field_matrix_numeric_hint,
        initial: '2, 1; 1, 2',
      ),
    ],
    examples: [
      'A = [[2, 1], [1, 2]]  →  λ = 3, 1',
      'A = [[0, −1], [1, 0]]  →  λ = ±i',
    ],
  ),
  'linalg_numeric_least_squares': TopicSpec(
    id: 'linalg_numeric_least_squares',
    icon: Icons.show_chart_rounded,
    fields: [
      TopicField(
        'matrix',
        labelKey: I18nKeys.topic_field_matrix_numeric,
        hintKey: I18nKeys.topic_field_matrix_numeric_hint,
        initial: '1, 0; 0, 1; 1, 1',
      ),
      TopicField(
        'rhs',
        labelKey: I18nKeys.topic_linalg_least_squares_field_rhs_label,
        hintKey: I18nKeys.topic_linalg_least_squares_field_rhs_hint,
        initial: '1; 2; 3',
      ),
    ],
    examples: [
      'A = [[1, 0], [0, 1], [1, 1]], b = (1, 2, 3)  →  the least-squares fit',
      'A 200×20  →  an overdetermined system at scale',
    ],
  ),
  'linalg_numeric_norm': TopicSpec(
    id: 'linalg_numeric_norm',
    icon: Icons.straighten_rounded,
    fields: [
      TopicField(
        'matrix',
        labelKey: I18nKeys.topic_field_matrix_numeric,
        hintKey: I18nKeys.topic_field_matrix_numeric_hint,
        initial: '1, -2; 3, 4',
      ),
    ],
    examples: [
      'A = [[1, −2], [3, 4]]  →  ‖A‖₁ = 6, ‖A‖∞ = 7',
      'A = [[2, 0], [0, 1]]  →  cond₂ = 2',
    ],
  ),
  'linalg_sparse_solve': TopicSpec(
    id: 'linalg_sparse_solve',
    icon: Icons.sync_rounded,
    fields: [
      TopicField(
        'matrix',
        labelKey: I18nKeys.topic_field_sparse_matrix,
        hintKey: I18nKeys.topic_field_sparse_matrix_hint,
        initial: '1 1 4; 1 2 1; 2 1 1; 2 2 3',
      ),
      TopicField(
        'rhs',
        labelKey: I18nKeys.topic_linalg_least_squares_field_rhs_label,
        hintKey: I18nKeys.topic_linalg_least_squares_field_rhs_hint,
        initial: '5; 4',
      ),
      TopicField(
        'method',
        labelKey: I18nKeys.topic_linalg_iterative_field_method_label,
        initial: 'bicgstab',
        choices: [
          TopicChoice('cg', I18nKeys.topic_linalg_sparse_method_cg),
          TopicChoice('bicgstab', I18nKeys.topic_linalg_sparse_method_bicgstab),
          TopicChoice('gmres', I18nKeys.topic_linalg_sparse_method_gmres),
          TopicChoice('jacobi', I18nKeys.topic_linalg_iterative_method_jacobi),
          TopicChoice(
            'gauss_seidel',
            I18nKeys.topic_linalg_iterative_method_gauss_seidel,
          ),
        ],
      ),
      TopicField(
        'max_iter',
        labelKey: I18nKeys.topic_field_max_iter,
        initial: '2000',
        numeric: true,
      ),
      TopicField(
        'tol',
        labelKey: I18nKeys.topic_field_tolerance,
        initial: '1e-8',
        numeric: true,
      ),
    ],
    examples: [
      'A = [[4, 1], [1, 3]], b = (5, 4)  →  BiCGSTAB',
      'A 1000×1000 Laplacian  →  a sparse iterative solve',
    ],
  ),
  'linalg_sparse_power': TopicSpec(
    id: 'linalg_sparse_power',
    icon: Icons.trending_up_rounded,
    fields: [
      TopicField(
        'matrix',
        labelKey: I18nKeys.topic_field_sparse_matrix,
        hintKey: I18nKeys.topic_field_sparse_matrix_hint,
        initial: '1 1 2; 1 2 1; 2 1 1; 2 2 2',
      ),
      TopicField(
        'method',
        labelKey: I18nKeys.topic_linalg_iterative_field_method_label,
        initial: 'power',
        choices: [
          TopicChoice('power', I18nKeys.topic_linalg_sparse_power_method_power),
          TopicChoice('inverse', I18nKeys.topic_linalg_sparse_power_method_inverse),
        ],
      ),
      TopicField(
        'max_iter',
        labelKey: I18nKeys.topic_field_max_iter,
        initial: '1000',
        numeric: true,
      ),
      TopicField(
        'tol',
        labelKey: I18nKeys.topic_field_tolerance,
        initial: '1e-8',
        numeric: true,
      ),
    ],
    examples: [
      'A = [[2, 1], [1, 2]]  →  λ = 3',
      'A 1000×1000 stencil  →  the dominant eigenpair',
    ],
  ),
  'linalg_complex_hermitian': TopicSpec(
    id: 'linalg_complex_hermitian',
    icon: Icons.blur_on_rounded,
    fields: [
      TopicField(
        'matrix',
        labelKey: I18nKeys.topic_field_complex_matrix,
        hintKey: I18nKeys.topic_field_complex_matrix_hint,
        initial: '1, i; -i, 2',
      ),
    ],
    chart: 'linalg',
    chartFamily: 'complex_hermitian',
    examples: [
      'A = [[1, i], [-i, 2]]  →  A is Hermitian and its eigenvalues are real',
      'A = [[0, i], [i, 0]]  →  A is unitary',
    ],
  ),
  'linalg_schur_polar': TopicSpec(
    id: 'linalg_schur_polar',
    icon: Icons.grid_on_rounded,
    fields: [
      TopicField(
        'matrix',
        labelKey: I18nKeys.topic_field_complex_matrix,
        hintKey: I18nKeys.topic_field_complex_matrix_hint,
        initial: '1, 2; 3, 4',
      ),
      TopicField(
        'operation',
        labelKey: I18nKeys.topic_field_operation,
        initial: 'schur',
        choices: [
          TopicChoice('schur', I18nKeys.topic_linalg_schur_polar_operation_schur),
          TopicChoice('polar', I18nKeys.topic_linalg_schur_polar_operation_polar),
        ],
      ),
    ],
    chart: 'linalg',
    chartFamily: 'schur_polar',
    examples: [
      'A = [[1, 2], [3, 4]]  →  A = Q T Q^H',
      'A = [[1, 2], [3, 4]]  →  the polar factor U and P',
    ],
  ),
  'linalg_generalized_eigen': TopicSpec(
    id: 'linalg_generalized_eigen',
    icon: Icons.auto_graph_rounded,
    fields: [
      TopicField(
        'matrix_a',
        labelKey: I18nKeys.topic_field_matrix_a,
        hintKey: I18nKeys.topic_field_complex_matrix_hint,
        initial: '1, 0; 0, 2',
      ),
      TopicField(
        'matrix_b',
        labelKey: I18nKeys.topic_field_matrix_b,
        hintKey: I18nKeys.topic_field_complex_matrix_hint,
        initial: '2, 1; 0, 1',
      ),
    ],
    chart: 'linalg',
    chartFamily: 'generalized_eigen',
    examples: [
      'A = [[1, 0], [0, 2]], B = [[2, 1], [0, 1]]  →  A x = λ B x',
      'A = [[1, 2], [3, 4]], B = [[2, 0], [0, 1]]  →  QZ factors',
    ],
  ),
  'linalg_jordan': TopicSpec(
    id: 'linalg_jordan',
    icon: Icons.compare_arrows_rounded,
    fields: [
      TopicField(
        'matrix',
        labelKey: I18nKeys.topic_field_complex_matrix,
        hintKey: I18nKeys.topic_field_complex_matrix_hint,
        initial: '2, 1; 0, 2',
      ),
    ],
    chart: 'linalg',
    chartFamily: 'jordan',
    examples: [
      'A = [[2, 1], [0, 2]]  →  A = P J P^{-1}',
      'A = [[0, -1], [1, 0]]  →  complex conjugate eigenpair',
    ],
  ),
  'linalg_preconditioning': TopicSpec(
    id: 'linalg_preconditioning',
    icon: Icons.tune_rounded,
    fields: [
      TopicField(
        'matrix',
        labelKey: I18nKeys.topic_field_matrix_numeric,
        hintKey: I18nKeys.topic_field_matrix_numeric_hint,
        initial: '4, 1; 1, 3',
      ),
      TopicField(
        'rhs',
        labelKey: I18nKeys.topic_field_rhs,
        hintKey: I18nKeys.topic_field_rhs_hint,
        initial: '5, 4',
      ),
    ],
    chart: 'linalg',
    chartFamily: 'preconditioning',
    examples: [
      'A = [[4, 1], [1, 3]], b = (5, 4)  →  diagonal preconditioning',
      'A = [[100000000, 1], [1, 1]]  →  condition number reduction',
    ],
  ),
  'linalg_krylov': TopicSpec(
    id: 'linalg_krylov',
    icon: Icons.trending_up_rounded,
    fields: [
      TopicField(
        'matrix',
        labelKey: I18nKeys.topic_field_complex_matrix,
        hintKey: I18nKeys.topic_field_complex_matrix_hint,
        initial: '4, 1; 1, 3',
      ),
      TopicField(
        'method',
        labelKey: I18nKeys.topic_field_method,
        initial: 'lanczos',
        choices: [
          TopicChoice('lanczos', I18nKeys.topic_linalg_krylov_method_lanczos),
          TopicChoice('arnoldi', I18nKeys.topic_linalg_krylov_method_arnoldi),
        ],
      ),
      TopicField(
        'max_iter',
        labelKey: I18nKeys.topic_field_max_iter,
        initial: '50',
        numeric: true,
      ),
      TopicField(
        'tol',
        labelKey: I18nKeys.topic_field_tolerance,
        initial: '1e-10',
        numeric: true,
      ),
    ],
    chart: 'linalg',
    chartFamily: 'krylov',
    examples: [
      'A = [[4, 1], [1, 3]]  →  Lanczos eigenpairs',
      'A = [[1, 2], [3, 4]]  →  Arnoldi eigenpairs',
    ],
  ),
  'linalg_low_rank': TopicSpec(
    id: 'linalg_low_rank',
    icon: Icons.compress_rounded,
    fields: [
      TopicField(
        'matrix',
        labelKey: I18nKeys.topic_field_complex_matrix,
        hintKey: I18nKeys.topic_field_complex_matrix_hint,
        initial: '1, 2, 3; 4, 5, 6; 7, 8, 9',
      ),
      TopicField(
        'target_rank',
        labelKey: I18nKeys.topic_field_target_rank,
        initial: '2',
        numeric: true,
      ),
      TopicField(
        'oversample',
        labelKey: I18nKeys.topic_field_oversample,
        initial: '2',
        numeric: true,
      ),
      TopicField(
        'power_iterations',
        labelKey: I18nKeys.topic_field_power_iterations,
        initial: '1',
        numeric: true,
      ),
    ],
    chart: 'linalg',
    chartFamily: 'low_rank',
    examples: [
      'A = [[1, 2, 3], [4, 5, 6], [7, 8, 9]]  →  rank-2 approximation',
      'A = [[1, 2], [2, 4]]  →  rank-1 approximation',
    ],
  ),
  'linalg_regularization': TopicSpec(
    id: 'linalg_regularization',
    icon: Icons.show_chart_rounded,
    fields: [
      TopicField(
        'matrix',
        labelKey: I18nKeys.topic_field_complex_matrix,
        hintKey: I18nKeys.topic_field_complex_matrix_hint,
        initial: '1, 0; 0, 0.01; 0, 0',
      ),
      TopicField(
        'rhs',
        labelKey: I18nKeys.topic_field_rhs,
        hintKey: I18nKeys.topic_field_rhs_hint,
        initial: '1, 1, 0',
      ),
      TopicField(
        'method',
        labelKey: I18nKeys.topic_field_method,
        initial: 'tikhonov',
        choices: [
          TopicChoice(
            'tikhonov',
            I18nKeys.topic_linalg_regularization_method_tikhonov,
          ),
          TopicChoice('tsvd', I18nKeys.topic_linalg_regularization_method_tsvd),
        ],
      ),
      TopicField(
        'lambda',
        labelKey: I18nKeys.topic_field_regularization_lambda,
        initial: '0.1',
        numeric: true,
      ),
      TopicField(
        'rel_tol',
        labelKey: I18nKeys.topic_field_rel_tol,
        initial: '1e-2',
        numeric: true,
      ),
    ],
    chart: 'linalg',
    chartFamily: 'regularization',
    examples: [
      'A = [[1, 0], [0, 0.01], [0, 0]], b = (1, 1, 0)  →  Tikhonov solution',
      'A = [[1, 0], [0, 0.01], [0, 0]], b = (1, 1, 0)  →  TSVD solution',
    ],
  ),
  'linalg_matrix_equations': TopicSpec(
    id: 'linalg_matrix_equations',
    icon: Icons.functions_rounded,
    fields: [
      TopicField(
        'method',
        labelKey: I18nKeys.topic_field_method,
        initial: 'sylvester',
        choices: [
          TopicChoice(
            'sylvester',
            I18nKeys.topic_linalg_matrix_equations_method_sylvester,
          ),
          TopicChoice(
            'riccati',
            I18nKeys.topic_linalg_matrix_equations_method_riccati,
          ),
        ],
      ),
      TopicField(
        'matrix_a',
        labelKey: I18nKeys.topic_field_matrix_a,
        hintKey: I18nKeys.topic_field_complex_matrix_hint,
        initial: '1, 2; 0, 3',
      ),
      TopicField(
        'matrix_b',
        labelKey: I18nKeys.topic_field_matrix_b,
        hintKey: I18nKeys.topic_field_complex_matrix_hint,
        initial: '-2, 1; 0, -4',
      ),
      TopicField(
        'matrix_c',
        labelKey: I18nKeys.topic_field_matrix_c,
        hintKey: I18nKeys.topic_field_complex_matrix_hint,
        initial: '1, 0; 0, 1',
      ),
      TopicField(
        'matrix_q',
        labelKey: I18nKeys.topic_field_matrix_q,
        hintKey: I18nKeys.topic_field_complex_matrix_hint,
        initial: '1, 0; 0, 1',
      ),
      TopicField(
        'matrix_r',
        labelKey: I18nKeys.topic_field_matrix_r,
        hintKey: I18nKeys.topic_field_complex_matrix_hint,
        initial: '1, 0; 0, 1',
      ),
    ],
    chart: 'linalg',
    chartFamily: 'matrix_equations',
    examples: [
      'A = [[1, 2], [0, 3]], B = [[-2, 1], [0, -4]], C = I  →  Sylvester equation',
      'A = [[-1, 1], [0, -2]], B = I, Q = R = I  →  Riccati equation',
    ],
  ),
  'linalg_matrix_functions': TopicSpec(
    id: 'linalg_matrix_functions',
    icon: Icons.timeline_rounded,
    fields: [
      TopicField(
        'matrix',
        labelKey: I18nKeys.topic_field_complex_matrix,
        hintKey: I18nKeys.topic_field_complex_matrix_hint,
        initial: '4, 1; 1, 3',
      ),
      TopicField(
        'method',
        labelKey: I18nKeys.topic_field_method,
        initial: 'sqrt',
        choices: [
          TopicChoice('sqrt', I18nKeys.topic_linalg_matrix_functions_method_sqrt),
          TopicChoice('log', I18nKeys.topic_linalg_matrix_functions_method_log),
        ],
      ),
    ],
    chart: 'linalg',
    chartFamily: 'matrix_functions',
    examples: [
      'A = [[4, 1], [1, 3]]  →  principal square root S',
      'A = [[4, 1], [1, 3]]  →  principal logarithm L',
      'A = [[-1, 0], [0, 1]]  →  the negative-real branch cut fails cleanly',
    ],
  ),
  'matrix_eigen': TopicSpec(
    id: 'matrix_eigen',
    icon: Icons.grid_4x4_rounded,
    fields: [
      TopicField(
        'matrix',
        labelKey: I18nKeys.topic_matrix_eigen_field_matrix_label,
        hintKey: I18nKeys.topic_matrix_eigen_field_matrix_hint,
        initial: '4, 1; 2, 3',
        matrix: true,
      ),
    ],
    examples: [
      'A = [[4, 1], [2, 3]]  →  λ = 2, 5',
      'A = [[2, 1], [0, 2]]  →  λ = 2 (×2), det = 4',
      'A = [[0, −1], [1, 0]]  →  λ = ±i',
    ],
  ),
};
