import 'package:flutter/material.dart';

part 'models.dart';

final kTopicCatalog = <String, TopicSpec>{
  'growth_decay': TopicSpec(
    id: 'growth_decay',
    icon: Icons.trending_up_rounded,
    fields: [
      TopicField(
        'k',
        labelKey: 'topic.growth_decay.field.k.label',
        initial: '0.2',
        numeric: true,
      ),
      TopicField(
        'y0',
        labelKey: 'topic.growth_decay.field.y0.label',
        initial: '100',
        numeric: true,
      ),
      TopicField(
        't',
        labelKey: 'topic.growth_decay.field.t.label',
        initial: '5',
        numeric: true,
      ),
    ],
    examples: ['k = 0.2, y₀ = 100, t = 5'],
  ),
  'cooling': TopicSpec(
    id: 'cooling',
    icon: Icons.thermostat_rounded,
    fields: [
      TopicField(
        'k',
        labelKey: 'topic.cooling.field.k.label',
        initial: '0.1',
        numeric: true,
      ),
      TopicField(
        'room',
        labelKey: 'topic.cooling.field.room.label',
        initial: '20',
        numeric: true,
      ),
      TopicField(
        't0',
        labelKey: 'topic.cooling.field.t0.label',
        initial: '90',
        numeric: true,
      ),
      TopicField(
        't',
        labelKey: 'topic.cooling.field.t.label',
        initial: '10',
        numeric: true,
      ),
    ],
    examples: ['k = 0.1, room = 20, T₀ = 90, t = 10'],
  ),
  'logistic': TopicSpec(
    id: 'logistic',
    icon: Icons.groups_rounded,
    fields: [
      TopicField(
        'r',
        labelKey: 'topic.logistic.field.r.label',
        initial: '0.5',
        numeric: true,
      ),
      TopicField(
        'K',
        labelKey: 'topic.logistic.field.K.label',
        initial: '1000',
        numeric: true,
      ),
      TopicField(
        'p0',
        labelKey: 'topic.logistic.field.p0.label',
        initial: '50',
        numeric: true,
      ),
      TopicField(
        't',
        labelKey: 'topic.logistic.field.t.label',
        initial: '10',
        numeric: true,
      ),
    ],
    examples: ['r = 0.5, K = 1000, P₀ = 50, t = 10'],
  ),
  'mixing': TopicSpec(
    id: 'mixing',
    icon: Icons.science_rounded,
    fields: [
      TopicField(
        'V0',
        labelKey: 'topic.mixing.field.V0.label',
        initial: '100',
        numeric: true,
      ),
      TopicField(
        'q0',
        labelKey: 'topic.mixing.field.q0.label',
        initial: '10',
        numeric: true,
      ),
      TopicField(
        'rin',
        labelKey: 'topic.mixing.field.rin.label',
        initial: '5',
        numeric: true,
      ),
      TopicField(
        'rout',
        labelKey: 'topic.mixing.field.rout.label',
        initial: '5',
        numeric: true,
      ),
      TopicField(
        'cin',
        labelKey: 'topic.mixing.field.cin.label',
        initial: '0.2',
        numeric: true,
      ),
      TopicField(
        't',
        labelKey: 'topic.mixing.field.t.label',
        initial: '10',
        numeric: true,
      ),
    ],
    examples: ['V₀ = 100, Q₀ = 10, r = 5, c = 0.2'],
  ),
  'spring_mass': TopicSpec(
    id: 'spring_mass',
    icon: Icons.architecture_rounded,
    fields: _oscillatorFields,
    examples: ['m = 1, c = 0.5, k = 4, F₀ = 0'],
  ),
  'damped_oscillation': TopicSpec(
    id: 'damped_oscillation',
    icon: Icons.vibration_rounded,
    fields: _oscillatorFields,
    examples: [
      'm = 1, c = 0.5, k = 4  →  underdamped',
      'm = 1, c = 4, k = 4  →  critically damped',
      'm = 1, c = 0, k = 4, F₀ = 1, ω = 1  →  forced',
    ],
    backendId: 'spring_mass',
  ),
  'circuit': TopicSpec(
    id: 'circuit',
    icon: Icons.electrical_services_rounded,
    fields: [
      TopicField(
        'm',
        labelKey: 'topic.circuit.field.m.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'c',
        labelKey: 'topic.circuit.field.c.label',
        initial: '0.5',
        numeric: true,
      ),
      TopicField(
        'k',
        labelKey: 'topic.circuit.field.k.label',
        initial: '4',
        numeric: true,
      ),
      TopicField(
        'f0',
        labelKey: 'topic.circuit.field.f0.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'w',
        labelKey: 'topic.circuit.field.w.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'y0',
        labelKey: 'topic.circuit.field.y0.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'v0',
        labelKey: 'topic.circuit.field.v0.label',
        initial: '0',
        numeric: true,
      ),
    ],
    examples: ['L = 1, R = 0.5, 1/C = 4, E₀ = 0'],
  ),
  'falling_body': TopicSpec(
    id: 'falling_body',
    icon: Icons.arrow_downward_rounded,
    fields: [
      TopicField(
        'm',
        labelKey: 'topic.falling_body.field.m.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'k',
        labelKey: 'topic.falling_body.field.k.label',
        initial: '0.5',
        numeric: true,
      ),
      TopicField(
        'g',
        labelKey: 'topic.falling_body.field.g.label',
        initial: '9.81',
        numeric: true,
      ),
      TopicField(
        'v0',
        labelKey: 'topic.falling_body.field.v0.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        't',
        labelKey: 'topic.falling_body.field.t.label',
        initial: '5',
        numeric: true,
      ),
    ],
    examples: ['m = 1, k = 0.5, g = 9.81, v₀ = 0'],
  ),
  'euler': TopicSpec(
    id: 'euler',
    icon: Icons.straighten_rounded,
    fields: [
      TopicField(
        'f',
        labelKey: 'topic.euler.field.f.label',
        hintKey: 'topic.euler.field.f.hint',
        initial: 'x + y',
      ),
      TopicField(
        'x0',
        labelKey: 'topic.euler.field.x0.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'y0',
        labelKey: 'topic.euler.field.y0.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'h',
        labelKey: 'topic.euler.field.h.label',
        initial: '0.1',
        numeric: true,
      ),
      TopicField(
        'n',
        labelKey: 'topic.euler.field.n.label',
        initial: '10',
        numeric: true,
      ),
    ],
    examples: ["y' = x + y, y(0) = 1, h = 0.1"],
  ),
  'heun': TopicSpec(
    id: 'heun',
    icon: Icons.linear_scale_rounded,
    fields: [
      TopicField('f', labelKey: 'topic.heun.field.f.label', initial: 'x + y'),
      TopicField(
        'x0',
        labelKey: 'topic.heun.field.x0.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'y0',
        labelKey: 'topic.heun.field.y0.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'h',
        labelKey: 'topic.heun.field.h.label',
        initial: '0.1',
        numeric: true,
      ),
      TopicField(
        'n',
        labelKey: 'topic.heun.field.n.label',
        initial: '10',
        numeric: true,
      ),
    ],
    examples: ["y' = x + y, y(0) = 1, h = 0.1"],
  ),
  'rk4': TopicSpec(
    id: 'rk4',
    icon: Icons.stacked_line_chart_rounded,
    fields: [
      TopicField('f', labelKey: 'topic.rk4.field.f.label', initial: 'x + y'),
      TopicField(
        'x0',
        labelKey: 'topic.rk4.field.x0.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'y0',
        labelKey: 'topic.rk4.field.y0.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'h',
        labelKey: 'topic.rk4.field.h.label',
        initial: '0.1',
        numeric: true,
      ),
      TopicField(
        'n',
        labelKey: 'topic.rk4.field.n.label',
        initial: '10',
        numeric: true,
      ),
    ],
    examples: ["y' = x + y, y(0) = 1, h = 0.1"],
  ),
  'multistep': TopicSpec(
    id: 'multistep',
    icon: Icons.format_list_numbered_rounded,
    fields: [
      TopicField(
        'f',
        labelKey: 'topic.multistep.field.f.label',
        hintKey: 'topic.multistep.field.f.hint',
        initial: 'x + y',
      ),
      TopicField(
        'x0',
        labelKey: 'topic.multistep.field.x0.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'y0',
        labelKey: 'topic.multistep.field.y0.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'h',
        labelKey: 'topic.multistep.field.h.label',
        initial: '0.1',
        numeric: true,
      ),
      TopicField(
        'n',
        labelKey: 'topic.multistep.field.n.label',
        initial: '10',
        numeric: true,
      ),
      TopicField(
        'order',
        labelKey: 'topic.multistep.field.order.label',
        initial: '4',
        numeric: true,
      ),
    ],
    examples: ["y' = x + y, y(0) = 1, h = 0.1, order 4"],
  ),
  'error_convergence': TopicSpec(
    id: 'error_convergence',
    icon: Icons.error_outline_rounded,
    fields: [
      TopicField(
        'f',
        labelKey: 'topic.error_convergence.field.f.label',
        hintKey: 'topic.error_convergence.field.f.hint',
        initial: 'x + y',
      ),
      TopicField(
        'x0',
        labelKey: 'topic.error_convergence.field.x0.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'y0',
        labelKey: 'topic.error_convergence.field.y0.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'h',
        labelKey: 'topic.error_convergence.field.h.label',
        initial: '0.1',
        numeric: true,
      ),
      TopicField(
        'n',
        labelKey: 'topic.error_convergence.field.n.label',
        initial: '10',
        numeric: true,
      ),
      TopicField(
        'method',
        labelKey: 'topic.error_convergence.field.method.label',
        hintKey: 'topic.error_convergence.field.method.hint',
        initial: '3',
        numeric: true,
      ),
      TopicField(
        'exact',
        labelKey: 'topic.error_convergence.field.exact.label',
        hintKey: 'topic.error_convergence.field.exact.hint',
      ),
    ],
    examples: ["y' = x + y, y(0) = 1, h = 0.1, RK4"],
  ),
  'linear_system': TopicSpec(
    id: 'linear_system',
    icon: Icons.hub_rounded,
    fields: [
      TopicField(
        'a',
        labelKey: 'topic.linear_system.field.a.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'b',
        labelKey: 'topic.linear_system.field.b.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'c',
        labelKey: 'topic.linear_system.field.c.label',
        initial: '-1',
        numeric: true,
      ),
      TopicField(
        'd',
        labelKey: 'topic.linear_system.field.d.label',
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
        labelKey: 'topic.linear_solve.field.matrix.label',
        hintKey: 'topic.linear_solve.field.matrix.hint',
        initial: '2, 1; 1, -1',
        matrix: true,
      ),
      TopicField(
        'rhs',
        labelKey: 'topic.linear_solve.field.rhs.label',
        hintKey: 'topic.linear_solve.field.rhs.hint',
        initial: '5; 1',
        matrix: true,
      ),
      TopicField(
        'method',
        labelKey: 'topic.linear_solve.field.method.label',
        initial: 'gauss',
        choices: [
          TopicChoice('gauss', 'topic.linear_solve.method.gauss'),
          TopicChoice('cramer', 'topic.linear_solve.method.cramer'),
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
        labelKey: 'topic.linalg_rank.field.matrix.label',
        hintKey: 'topic.linalg_rank.field.matrix.hint',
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
        labelKey: 'topic.linalg_det.field.matrix.label',
        hintKey: 'topic.linalg_det.field.matrix.hint',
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
        labelKey: 'topic.linalg_inverse.field.matrix.label',
        hintKey: 'topic.linalg_inverse.field.matrix.hint',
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
        labelKey: 'topic.linalg_lu.field.matrix.label',
        hintKey: 'topic.linalg_lu.field.matrix.hint',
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
        labelKey: 'topic.linalg_span.field.vectors.label',
        hintKey: 'topic.linalg_span.field.vectors.hint',
        initial: '1, 0; 0, 1',
        matrix: true,
      ),
      TopicField(
        'target',
        labelKey: 'topic.linalg_span.field.target.label',
        hintKey: 'topic.linalg_span.field.target.hint',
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
        labelKey: 'topic.linalg_independence.field.vectors.label',
        hintKey: 'topic.linalg_independence.field.vectors.hint',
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
        labelKey: 'topic.linalg_basis.field.vectors.label',
        hintKey: 'topic.linalg_basis.field.vectors.hint',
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
        labelKey: 'topic.linalg_coordinates.field.basis.label',
        hintKey: 'topic.linalg_coordinates.field.basis.hint',
        initial: '1, 1; 0, 1',
        matrix: true,
      ),
      TopicField(
        'vector',
        labelKey: 'topic.linalg_coordinates.field.vector.label',
        hintKey: 'topic.linalg_coordinates.field.vector.hint',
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
        labelKey: 'topic.linalg_change_basis.field.basis_b.label',
        hintKey: 'topic.linalg_change_basis.field.basis_b.hint',
        initial: '1, 0; 0, 1',
        matrix: true,
      ),
      TopicField(
        'basis_c',
        labelKey: 'topic.linalg_change_basis.field.basis_c.label',
        hintKey: 'topic.linalg_change_basis.field.basis_c.hint',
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
        labelKey: 'topic.linalg_subspace.field.vectors.label',
        hintKey: 'topic.linalg_subspace.field.vectors.hint',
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
        labelKey: 'topic.linalg_projection.field.basis.label',
        hintKey: 'topic.linalg_projection.field.basis.hint',
        initial: '1, 0; 0, 1',
        matrix: true,
      ),
      TopicField(
        'vector',
        labelKey: 'topic.linalg_projection.field.vector.label',
        hintKey: 'topic.linalg_projection.field.vector.hint',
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
        labelKey: 'topic.linalg_gram_schmidt.field.vectors.label',
        hintKey: 'topic.linalg_gram_schmidt.field.vectors.hint',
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
        labelKey: 'topic.linalg_qr.field.matrix.label',
        hintKey: 'topic.linalg_qr.field.matrix.hint',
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
        labelKey: 'topic.linalg_least_squares.field.matrix.label',
        hintKey: 'topic.linalg_least_squares.field.matrix.hint',
        initial: '1, 0; 0, 1; 1, 1',
        matrix: true,
      ),
      TopicField(
        'rhs',
        labelKey: 'topic.linalg_least_squares.field.rhs.label',
        hintKey: 'topic.linalg_least_squares.field.rhs.hint',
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
        labelKey: 'topic.linalg_diagonalize.field.matrix.label',
        hintKey: 'topic.linalg_diagonalize.field.matrix.hint',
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
        labelKey: 'topic.linalg_power.field.matrix.label',
        hintKey: 'topic.linalg_power.field.matrix.hint',
        initial: '2, 1; 1, 2',
        matrix: true,
      ),
      TopicField(
        'power',
        labelKey: 'topic.linalg_power.field.power.label',
        hintKey: 'topic.linalg_power.field.power.hint',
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
        labelKey: 'topic.linalg_rank.field.matrix.label',
        hintKey: 'topic.linalg_rank.field.matrix.hint',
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
        labelKey: 'topic.linalg_graph.field.nodes.label',
        hintKey: 'topic.linalg_graph.field.nodes.hint',
        initial: '3',
      ),
      TopicField(
        'edges',
        labelKey: 'topic.linalg_graph.field.edges.label',
        hintKey: 'topic.linalg_graph.field.edges.hint',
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
        labelKey: 'topic.linalg_fft.field.signal.label',
        hintKey: 'topic.linalg_fft.field.signal.hint',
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
        labelKey: 'topic.linalg_rank.field.matrix.label',
        hintKey: 'topic.linalg_rank.field.matrix.hint',
        initial: '1, 2; 3, 4',
        matrix: true,
      ),
      TopicField(
        'change',
        labelKey: 'topic.linalg_similarity.field.change.label',
        hintKey: 'topic.linalg_similarity.field.change.hint',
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
        labelKey: 'topic.linalg_rank.field.matrix.label',
        hintKey: 'topic.linalg_rank.field.matrix.hint',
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
        labelKey: 'topic.linalg_rank.field.matrix.label',
        hintKey: 'topic.linalg_rank.field.matrix.hint',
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
        labelKey: 'topic.linalg_rank.field.matrix.label',
        hintKey: 'topic.linalg_rank.field.matrix.hint',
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
        labelKey: 'topic.linalg_rank.field.matrix.label',
        hintKey: 'topic.linalg_rank.field.matrix.hint',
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
        labelKey: 'topic.linalg_rank.field.matrix.label',
        hintKey: 'topic.linalg_rank.field.matrix.hint',
        initial: '2, 1; 1, 2',
        matrix: true,
      ),
      TopicField(
        'start',
        labelKey: 'topic.linalg_power_iteration.field.start.label',
        hintKey: 'topic.linalg_power_iteration.field.start.hint',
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
        labelKey: 'topic.linalg_rank.field.matrix.label',
        hintKey: 'topic.linalg_rank.field.matrix.hint',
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
        labelKey: 'topic.linalg_rank.field.matrix.label',
        hintKey: 'topic.linalg_rank.field.matrix.hint',
        initial: '4, 1; 1, 3',
        matrix: true,
      ),
      TopicField(
        'rhs',
        labelKey: 'topic.linalg_least_squares.field.rhs.label',
        hintKey: 'topic.linalg_least_squares.field.rhs.hint',
        initial: '1, 2',
        matrix: true,
      ),
      TopicField(
        'method',
        labelKey: 'topic.linalg_iterative.field.method.label',
        initial: 'jacobi',
        choices: [
          TopicChoice('jacobi', 'topic.linalg_iterative.method.jacobi'),
          TopicChoice(
            'gauss_seidel',
            'topic.linalg_iterative.method.gauss_seidel',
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
        labelKey: 'topic.linalg_lp.field.objective.label',
        hintKey: 'topic.linalg_lp.field.objective.hint',
        initial: '3, 2',
      ),
      TopicField(
        'constraints',
        labelKey: 'topic.linalg_lp.field.constraints.label',
        hintKey: 'topic.linalg_lp.field.constraints.hint',
        initial: '1, 1; 1, 0; 0, 1',
        matrix: true,
      ),
      TopicField(
        'bounds',
        labelKey: 'topic.linalg_lp.field.bounds.label',
        hintKey: 'topic.linalg_lp.field.bounds.hint',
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
        labelKey: 'topic.linalg_rank.field.matrix.label',
        hintKey: 'topic.linalg_rank.field.matrix.hint',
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
        labelKey: 'topic.linalg_rank.field.matrix.label',
        hintKey: 'topic.linalg_rank.field.matrix.hint',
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
        labelKey: 'topic.linalg_rank.field.matrix.label',
        hintKey: 'topic.linalg_rank.field.matrix.hint',
        initial: '1, 2; 3, 4',
        matrix: true,
      ),
      TopicField(
        'matrix_b',
        labelKey: 'topic.field.matrix_b',
        hintKey: 'topic.linalg_rank.field.matrix.hint',
        initial: '5, 6; 7, 8',
        matrix: true,
      ),
      TopicField(
        'operation',
        labelKey: 'topic.linalg_matrix_add.field.operation.label',
        initial: 'add',
        choices: [
          TopicChoice('add', 'topic.linalg_matrix_add.operation.add'),
          TopicChoice('subtract', 'topic.linalg_matrix_add.operation.subtract'),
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
        labelKey: 'topic.linalg_rank.field.matrix.label',
        hintKey: 'topic.linalg_rank.field.matrix.hint',
        initial: '1, 2; 3, 4',
        matrix: true,
      ),
      TopicField('scalar', labelKey: 'topic.field.scalar', initial: '2'),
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
        labelKey: 'topic.linalg_rank.field.matrix.label',
        hintKey: 'topic.linalg_rank.field.matrix.hint',
        initial: '1, 2; 3, 4',
        matrix: true,
      ),
      TopicField(
        'matrix_b',
        labelKey: 'topic.field.matrix_b',
        hintKey: 'topic.linalg_rank.field.matrix.hint',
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
        labelKey: 'topic.linalg_rank.field.matrix.label',
        hintKey: 'topic.linalg_rank.field.matrix.hint',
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
        labelKey: 'topic.linalg_rank.field.matrix.label',
        hintKey: 'topic.linalg_rank.field.matrix.hint',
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
        labelKey: 'topic.linalg_rank.field.matrix.label',
        hintKey: 'topic.linalg_rank.field.matrix.hint',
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
        labelKey: 'topic.linalg_rank.field.matrix.label',
        hintKey: 'topic.linalg_rank.field.matrix.hint',
        initial: '2, 1; 1, -1',
        matrix: true,
      ),
      TopicField(
        'rhs',
        labelKey: 'topic.linalg_least_squares.field.rhs.label',
        hintKey: 'topic.linalg_least_squares.field.rhs.hint',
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
        labelKey: 'topic.field.matrix_numeric',
        hintKey: 'topic.field.matrix_numeric.hint',
        initial: '4, 1; 1, 3',
      ),
      TopicField(
        'rhs',
        labelKey: 'topic.linalg_least_squares.field.rhs.label',
        hintKey: 'topic.linalg_least_squares.field.rhs.hint',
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
        labelKey: 'topic.field.matrix_numeric',
        hintKey: 'topic.field.matrix_numeric.hint',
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
        labelKey: 'topic.field.matrix_numeric',
        hintKey: 'topic.field.matrix_numeric.hint',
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
        labelKey: 'topic.field.matrix_numeric',
        hintKey: 'topic.field.matrix_numeric.hint',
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
        labelKey: 'topic.field.matrix_numeric',
        hintKey: 'topic.field.matrix_numeric.hint',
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
        labelKey: 'topic.field.matrix_numeric',
        hintKey: 'topic.field.matrix_numeric.hint',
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
        labelKey: 'topic.field.matrix_numeric',
        hintKey: 'topic.field.matrix_numeric.hint',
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
        labelKey: 'topic.field.matrix_numeric',
        hintKey: 'topic.field.matrix_numeric.hint',
        initial: '1, 0; 0, 1; 1, 1',
      ),
      TopicField(
        'rhs',
        labelKey: 'topic.linalg_least_squares.field.rhs.label',
        hintKey: 'topic.linalg_least_squares.field.rhs.hint',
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
        labelKey: 'topic.field.matrix_numeric',
        hintKey: 'topic.field.matrix_numeric.hint',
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
        labelKey: 'topic.field.sparse_matrix',
        hintKey: 'topic.field.sparse_matrix.hint',
        initial: '1 1 4; 1 2 1; 2 1 1; 2 2 3',
      ),
      TopicField(
        'rhs',
        labelKey: 'topic.linalg_least_squares.field.rhs.label',
        hintKey: 'topic.linalg_least_squares.field.rhs.hint',
        initial: '5; 4',
      ),
      TopicField(
        'method',
        labelKey: 'topic.linalg_iterative.field.method.label',
        initial: 'bicgstab',
        choices: [
          TopicChoice('cg', 'topic.linalg_sparse.method.cg'),
          TopicChoice('bicgstab', 'topic.linalg_sparse.method.bicgstab'),
          TopicChoice('gmres', 'topic.linalg_sparse.method.gmres'),
          TopicChoice('jacobi', 'topic.linalg_iterative.method.jacobi'),
          TopicChoice(
            'gauss_seidel',
            'topic.linalg_iterative.method.gauss_seidel',
          ),
        ],
      ),
      TopicField(
        'max_iter',
        labelKey: 'topic.field.max_iter',
        initial: '2000',
        numeric: true,
      ),
      TopicField(
        'tol',
        labelKey: 'topic.field.tolerance',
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
        labelKey: 'topic.field.sparse_matrix',
        hintKey: 'topic.field.sparse_matrix.hint',
        initial: '1 1 2; 1 2 1; 2 1 1; 2 2 2',
      ),
      TopicField(
        'method',
        labelKey: 'topic.linalg_iterative.field.method.label',
        initial: 'power',
        choices: [
          TopicChoice('power', 'topic.linalg_sparse_power.method.power'),
          TopicChoice('inverse', 'topic.linalg_sparse_power.method.inverse'),
        ],
      ),
      TopicField(
        'max_iter',
        labelKey: 'topic.field.max_iter',
        initial: '1000',
        numeric: true,
      ),
      TopicField(
        'tol',
        labelKey: 'topic.field.tolerance',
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
        labelKey: 'topic.field.complex_matrix',
        hintKey: 'topic.field.complex_matrix.hint',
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
        labelKey: 'topic.field.complex_matrix',
        hintKey: 'topic.field.complex_matrix.hint',
        initial: '1, 2; 3, 4',
      ),
      TopicField(
        'operation',
        labelKey: 'topic.field.operation',
        initial: 'schur',
        choices: [
          TopicChoice('schur', 'topic.linalg_schur_polar.operation.schur'),
          TopicChoice('polar', 'topic.linalg_schur_polar.operation.polar'),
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
        labelKey: 'topic.field.matrix_a',
        hintKey: 'topic.field.complex_matrix.hint',
        initial: '1, 0; 0, 2',
      ),
      TopicField(
        'matrix_b',
        labelKey: 'topic.field.matrix_b',
        hintKey: 'topic.field.complex_matrix.hint',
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
        labelKey: 'topic.field.complex_matrix',
        hintKey: 'topic.field.complex_matrix.hint',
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
        labelKey: 'topic.field.matrix_numeric',
        hintKey: 'topic.field.matrix_numeric.hint',
        initial: '4, 1; 1, 3',
      ),
      TopicField(
        'rhs',
        labelKey: 'topic.field.rhs',
        hintKey: 'topic.field.rhs.hint',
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
        labelKey: 'topic.field.complex_matrix',
        hintKey: 'topic.field.complex_matrix.hint',
        initial: '4, 1; 1, 3',
      ),
      TopicField(
        'method',
        labelKey: 'topic.field.method',
        initial: 'lanczos',
        choices: [
          TopicChoice('lanczos', 'topic.linalg_krylov.method.lanczos'),
          TopicChoice('arnoldi', 'topic.linalg_krylov.method.arnoldi'),
        ],
      ),
      TopicField(
        'max_iter',
        labelKey: 'topic.field.max_iter',
        initial: '50',
        numeric: true,
      ),
      TopicField(
        'tol',
        labelKey: 'topic.field.tolerance',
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
        labelKey: 'topic.field.complex_matrix',
        hintKey: 'topic.field.complex_matrix.hint',
        initial: '1, 2, 3; 4, 5, 6; 7, 8, 9',
      ),
      TopicField(
        'target_rank',
        labelKey: 'topic.field.target_rank',
        initial: '2',
        numeric: true,
      ),
      TopicField(
        'oversample',
        labelKey: 'topic.field.oversample',
        initial: '2',
        numeric: true,
      ),
      TopicField(
        'power_iterations',
        labelKey: 'topic.field.power_iterations',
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
        labelKey: 'topic.field.complex_matrix',
        hintKey: 'topic.field.complex_matrix.hint',
        initial: '1, 0; 0, 0.01; 0, 0',
      ),
      TopicField(
        'rhs',
        labelKey: 'topic.field.rhs',
        hintKey: 'topic.field.rhs.hint',
        initial: '1, 1, 0',
      ),
      TopicField(
        'method',
        labelKey: 'topic.field.method',
        initial: 'tikhonov',
        choices: [
          TopicChoice(
            'tikhonov',
            'topic.linalg_regularization.method.tikhonov',
          ),
          TopicChoice('tsvd', 'topic.linalg_regularization.method.tsvd'),
        ],
      ),
      TopicField(
        'lambda',
        labelKey: 'topic.field.regularization_lambda',
        initial: '0.1',
        numeric: true,
      ),
      TopicField(
        'rel_tol',
        labelKey: 'topic.field.rel_tol',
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
        labelKey: 'topic.field.method',
        initial: 'sylvester',
        choices: [
          TopicChoice(
            'sylvester',
            'topic.linalg_matrix_equations.method.sylvester',
          ),
          TopicChoice(
            'riccati',
            'topic.linalg_matrix_equations.method.riccati',
          ),
        ],
      ),
      TopicField(
        'matrix_a',
        labelKey: 'topic.field.matrix_a',
        hintKey: 'topic.field.complex_matrix.hint',
        initial: '1, 2; 0, 3',
      ),
      TopicField(
        'matrix_b',
        labelKey: 'topic.field.matrix_b',
        hintKey: 'topic.field.complex_matrix.hint',
        initial: '-2, 1; 0, -4',
      ),
      TopicField(
        'matrix_c',
        labelKey: 'topic.field.matrix_c',
        hintKey: 'topic.field.complex_matrix.hint',
        initial: '1, 0; 0, 1',
      ),
      TopicField(
        'matrix_q',
        labelKey: 'topic.field.matrix_q',
        hintKey: 'topic.field.complex_matrix.hint',
        initial: '1, 0; 0, 1',
      ),
      TopicField(
        'matrix_r',
        labelKey: 'topic.field.matrix_r',
        hintKey: 'topic.field.complex_matrix.hint',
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
        labelKey: 'topic.field.complex_matrix',
        hintKey: 'topic.field.complex_matrix.hint',
        initial: '4, 1; 1, 3',
      ),
      TopicField(
        'method',
        labelKey: 'topic.field.method',
        initial: 'sqrt',
        choices: [
          TopicChoice('sqrt', 'topic.linalg_matrix_functions.method.sqrt'),
          TopicChoice('log', 'topic.linalg_matrix_functions.method.log'),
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
        labelKey: 'topic.matrix_eigen.field.matrix.label',
        hintKey: 'topic.matrix_eigen.field.matrix.hint',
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
  'phase_portrait': TopicSpec(
    id: 'phase_portrait',
    icon: Icons.scatter_plot_rounded,
    fields: [
      TopicField(
        'a',
        labelKey: 'topic.phase_portrait.field.a.label',
        hintKey: 'topic.phase_portrait.field.a.hint',
        initial: '-1',
        numeric: true,
      ),
      TopicField(
        'b',
        labelKey: 'topic.phase_portrait.field.b.label',
        hintKey: 'topic.phase_portrait.field.b.hint',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'c',
        labelKey: 'topic.phase_portrait.field.c.label',
        hintKey: 'topic.phase_portrait.field.c.hint',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'd',
        labelKey: 'topic.phase_portrait.field.d.label',
        hintKey: 'topic.phase_portrait.field.d.hint',
        initial: '-2',
        numeric: true,
      ),
    ],
    examples: [
      "a = −1, b = 0, c = 0, d = −2  →  stable node",
      "a = 1, b = 0, c = 0, d = −1  →  saddle",
      "a = 0, b = 1, c = −1, d = 0  →  centre",
    ],
  ),
  'critical_points': TopicSpec(
    id: 'critical_points',
    icon: Icons.place_rounded,
    fields: [
      TopicField(
        'f',
        labelKey: 'topic.critical_points.field.f.label',
        hintKey: 'topic.critical_points.field.f.hint',
        initial: 'x - x^2 - x*y',
      ),
      TopicField(
        'g',
        labelKey: 'topic.critical_points.field.g.label',
        hintKey: 'topic.critical_points.field.g.hint',
        initial: 'y*x - 0.5*y',
      ),
      TopicField(
        'xmin',
        labelKey: 'topic.critical_points.field.xmin.label',
        initial: '-1',
        numeric: true,
      ),
      TopicField(
        'xmax',
        labelKey: 'topic.critical_points.field.xmax.label',
        initial: '2',
        numeric: true,
      ),
      TopicField(
        'ymin',
        labelKey: 'topic.critical_points.field.ymin.label',
        initial: '-1',
        numeric: true,
      ),
      TopicField(
        'ymax',
        labelKey: 'topic.critical_points.field.ymax.label',
        initial: '2',
        numeric: true,
      ),
    ],
    examples: [
      "x′ = x − x² − xy,  y′ = xy − 0.5y",
      'three critical points: (0, 0), (0.5, 0.5), (1, 0)',
      'the middle one is a stable spiral',
    ],
  ),
  'predator_prey': TopicSpec(
    id: 'predator_prey',
    icon: Icons.pets_rounded,
    fields: [
      TopicField(
        'a',
        labelKey: 'topic.predator_prey.field.a.label',
        initial: '1.1',
        numeric: true,
      ),
      TopicField(
        'b',
        labelKey: 'topic.predator_prey.field.b.label',
        initial: '0.4',
        numeric: true,
      ),
      TopicField(
        'c',
        labelKey: 'topic.predator_prey.field.c.label',
        initial: '0.4',
        numeric: true,
      ),
      TopicField(
        'd',
        labelKey: 'topic.predator_prey.field.d.label',
        initial: '0.1',
        numeric: true,
      ),
      TopicField(
        'x0',
        labelKey: 'topic.predator_prey.field.x0.label',
        initial: '10',
        numeric: true,
      ),
      TopicField(
        'y0',
        labelKey: 'topic.predator_prey.field.y0.label',
        initial: '5',
        numeric: true,
      ),
      TopicField(
        't',
        labelKey: 'topic.predator_prey.field.t.label',
        initial: '10',
        numeric: true,
      ),
    ],
    examples: [
      "x′ = 1.1x − 0.4xy,  y′ = −0.4y + 0.1xy",
      'coexistence equilibrium: (4, 2.75), a centre',
      'the conserved quantity keeps each orbit closed',
    ],
  ),
  'fourier_series': TopicSpec(
    id: 'fourier_series',
    icon: Icons.multiline_chart_rounded,
    fields: [
      TopicField(
        'f',
        labelKey: 'topic.fourier_series.field.f.label',
        initial: 'x',
      ),
      TopicField(
        'L',
        labelKey: 'topic.fourier_series.field.L.label',
        initial: '3.141592653589793',
        numeric: true,
      ),
      TopicField(
        'n',
        labelKey: 'topic.fourier_series.field.n.label',
        initial: '5',
        numeric: true,
      ),
    ],
    examples: ['f(x) = x on [−π, π]'],
  ),
  'pde_first_order': TopicSpec(
    id: 'pde_first_order',
    icon: Icons.looks_one_rounded,
    fields: [
      TopicField(
        'a',
        labelKey: 'topic.pde_first_order.field.a.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'b',
        labelKey: 'topic.pde_first_order.field.b.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'c',
        labelKey: 'topic.pde_first_order.field.c.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'f',
        labelKey: 'topic.pde_first_order.field.f.label',
        initial: 'sin(x)',
      ),
    ],
    examples: [
      'u_x + u_y = 0, u(x, 0) = sin(x)',
      '2 u_x − 3 u_y = 1, u(x, 0) = x²',
    ],
  ),
  'pde_characteristics': TopicSpec(
    id: 'pde_characteristics',
    icon: Icons.alt_route_rounded,
    fields: [
      TopicField(
        'a',
        labelKey: 'topic.pde_characteristics.field.a.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'b',
        labelKey: 'topic.pde_characteristics.field.b.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'p',
        labelKey: 'topic.pde_characteristics.field.p.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'q',
        labelKey: 'topic.pde_characteristics.field.q.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'f',
        labelKey: 'topic.pde_characteristics.field.f.label',
        initial: 'sin(x)',
      ),
    ],
    examples: [
      'u_x + u_y = u, u(x, 0) = sin(x)',
      '2 u_x + u_y = 3u + 1, u(x, 0) = x²',
    ],
  ),
  'pde_classify': TopicSpec(
    id: 'pde_classify',
    icon: Icons.category_rounded,
    fields: [
      TopicField(
        'A',
        labelKey: 'topic.pde_classify.field.A.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'B',
        labelKey: 'topic.pde_classify.field.B.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'C',
        labelKey: 'topic.pde_classify.field.C.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'D',
        labelKey: 'topic.pde_classify.field.D.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'E',
        labelKey: 'topic.pde_classify.field.E.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'F',
        labelKey: 'topic.pde_classify.field.F.label',
        initial: '0',
        numeric: true,
      ),
    ],
    examples: [
      'u_xx + u_yy = 0  →  elliptic',
      'u_xx + 2u_xy + u_yy = 0  →  parabolic',
      'u_xx + 4u_xy + u_yy = 0  →  hyperbolic',
    ],
  ),
  'pde_separation': TopicSpec(
    id: 'pde_separation',
    icon: Icons.call_split_rounded,
    fields: [
      TopicField(
        'A',
        labelKey: 'topic.pde_separation.field.A.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'C',
        labelKey: 'topic.pde_separation.field.C.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'L',
        labelKey: 'topic.pde_separation.field.L.label',
        initial: '3.141592653589793',
        numeric: true,
      ),
      TopicField(
        'n',
        labelKey: 'topic.pde_separation.field.n.label',
        initial: '1',
        numeric: true,
      ),
    ],
    examples: [
      'A u_xx + C u_yy = 0, u(0, y) = u(L, y) = 0',
      'A = 1, C = 1  →  sinh and cosh in y',
      'A = −1, C = 1  →  sine and cosine in y',
    ],
  ),
  'heat': TopicSpec(
    id: 'heat',
    icon: Icons.local_fire_department_rounded,
    fields: [
      TopicField(
        'alpha',
        labelKey: 'topic.heat.field.alpha.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'L',
        labelKey: 'topic.heat.field.L.label',
        initial: '3.141592653589793',
        numeric: true,
      ),
      TopicField(
        'n',
        labelKey: 'topic.heat.field.n.label',
        initial: '3',
        numeric: true,
      ),
      TopicField(
        'f',
        labelKey: 'topic.heat.field.f.label',
        initial: 'sin(pi*x/L)',
      ),
    ],
    examples: ['u_t = u_xx, u(0,t) = u(L,t) = 0'],
  ),
  'wave': TopicSpec(
    id: 'wave',
    icon: Icons.waves_rounded,
    fields: [
      TopicField(
        'a',
        labelKey: 'topic.wave.field.a.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'L',
        labelKey: 'topic.wave.field.L.label',
        initial: '3.141592653589793',
        numeric: true,
      ),
      TopicField(
        'n',
        labelKey: 'topic.wave.field.n.label',
        initial: '3',
        numeric: true,
      ),
      TopicField(
        'f',
        labelKey: 'topic.wave.field.f.label',
        initial: 'sin(pi*x/L)',
      ),
    ],
    examples: ['u_tt = a² u_xx, fixed ends'],
  ),
  'laplace_pde': TopicSpec(
    id: 'laplace_pde',
    icon: Icons.blur_circular_rounded,
    fields: [
      TopicField(
        'a',
        labelKey: 'topic.laplace_pde.field.a.label',
        initial: '3.141592653589793',
        numeric: true,
      ),
      TopicField(
        'b',
        labelKey: 'topic.laplace_pde.field.b.label',
        initial: '3.141592653589793',
        numeric: true,
      ),
      TopicField(
        'n',
        labelKey: 'topic.laplace_pde.field.n.label',
        initial: '3',
        numeric: true,
      ),
      TopicField(
        'f',
        labelKey: 'topic.laplace_pde.field.f.label',
        initial: 'sin(pi*x/a)',
      ),
    ],
    examples: ['u_xx + u_yy = 0 on a rectangle'],
  ),
  'laplace': TopicSpec(
    id: 'laplace',
    icon: Icons.transform_rounded,
    fields: [
      TopicField(
        'f',
        labelKey: 'topic.laplace.field.f.label',
        initial: 'e^(2*t)*sin(3*t)',
      ),
    ],
    examples: ['f(t) = e^{2t} sin(3t)', 'f(t) = t² e^{2t}'],
  ),
  'inverse_laplace': TopicSpec(
    id: 'inverse_laplace',
    icon: Icons.u_turn_left_rounded,
    fields: [
      TopicField(
        'F',
        labelKey: 'topic.inverse_laplace.field.F.label',
        initial: '1/(s^2+4)',
      ),
    ],
    examples: ['F(s) = s/(s² + 4)', 'F(s) = 1/(s − 2)³'],
  ),
  'convolution': TopicSpec(
    id: 'convolution',
    icon: Icons.join_full_rounded,
    fields: [
      TopicField(
        'f',
        labelKey: 'topic.convolution.field.f.label',
        initial: 't',
      ),
      TopicField(
        'g',
        labelKey: 'topic.convolution.field.g.label',
        initial: 'sin(t)',
      ),
      TopicField(
        't',
        labelKey: 'topic.convolution.field.t.label',
        initial: '1',
        numeric: true,
      ),
    ],
    examples: ['f(t) = t, g(t) = sin(t), t = 1', 'f(t) = e^t, g(t) = cos(t)'],
  ),
  'transform_derivatives': TopicSpec(
    id: 'transform_derivatives',
    icon: Icons.linear_scale_rounded,
    fields: [
      TopicField(
        'f',
        labelKey: 'topic.transform_derivatives.field.f.label',
        initial: 't',
      ),
      TopicField(
        'y0',
        labelKey: 'topic.transform_derivatives.field.y0.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'v0',
        labelKey: 'topic.transform_derivatives.field.v0.label',
        initial: '0',
        numeric: true,
      ),
    ],
    examples: [
      "f(t) = t, y(0) = 0, y'(0) = 0",
      "f(t) = sin(t), y(0) = 0, y'(0) = 1",
    ],
  ),
  'laplace_ivp': TopicSpec(
    id: 'laplace_ivp',
    icon: Icons.rule_rounded,
    fields: [
      TopicField(
        'a',
        labelKey: 'topic.laplace_ivp.field.a.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'b',
        labelKey: 'topic.laplace_ivp.field.b.label',
        initial: '3',
        numeric: true,
      ),
      TopicField(
        'c',
        labelKey: 'topic.laplace_ivp.field.c.label',
        initial: '2',
        numeric: true,
      ),
      TopicField(
        'g',
        labelKey: 'topic.laplace_ivp.field.g.label',
        initial: 'e^t',
      ),
      TopicField(
        'y0',
        labelKey: 'topic.laplace_ivp.field.y0.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'v0',
        labelKey: 'topic.laplace_ivp.field.v0.label',
        initial: '0',
        numeric: true,
      ),
    ],
    examples: [
      "y'' + 3y' + 2y = e^t, y(0) = 1, y'(0) = 0",
      "y'' + y = sin(t), y(0) = 0, y'(0) = 0",
    ],
  ),
  'step_functions': TopicSpec(
    id: 'step_functions',
    icon: Icons.stairs_rounded,
    fields: [
      TopicField(
        'f',
        labelKey: 'topic.step_functions.field.f.label',
        initial: 't',
      ),
      TopicField(
        'shift',
        labelKey: 'topic.step_functions.field.shift.label',
        initial: '1',
        numeric: true,
      ),
    ],
    examples: ['f(t) = t, a = 1', 'f(t) = e^{2t}, a = 2'],
  ),
  'discontinuous_forcing': TopicSpec(
    id: 'discontinuous_forcing',
    icon: Icons.bolt_rounded,
    fields: [
      TopicField(
        'a',
        labelKey: 'topic.discontinuous_forcing.field.a.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'b',
        labelKey: 'topic.discontinuous_forcing.field.b.label',
        initial: '2',
        numeric: true,
      ),
      TopicField(
        'c',
        labelKey: 'topic.discontinuous_forcing.field.c.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'f',
        labelKey: 'topic.discontinuous_forcing.field.f.label',
        initial: '1',
      ),
      TopicField(
        'shift',
        labelKey: 'topic.discontinuous_forcing.field.shift.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'y0',
        labelKey: 'topic.discontinuous_forcing.field.y0.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'v0',
        labelKey: 'topic.discontinuous_forcing.field.v0.label',
        initial: '0',
        numeric: true,
      ),
    ],
    examples: [
      "y'' + 2y' + y = 1 − u(t − 1)",
      "y'' + 3y' + 2y = t − t u(t − 2)",
    ],
  ),
  'impulse': TopicSpec(
    id: 'impulse',
    icon: Icons.flash_on_rounded,
    fields: [
      TopicField(
        'a',
        labelKey: 'topic.impulse.field.a.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'b',
        labelKey: 'topic.impulse.field.b.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'c',
        labelKey: 'topic.impulse.field.c.label',
        initial: '4',
        numeric: true,
      ),
      TopicField(
        'k',
        labelKey: 'topic.impulse.field.k.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'shift',
        labelKey: 'topic.impulse.field.shift.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'y0',
        labelKey: 'topic.impulse.field.y0.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'v0',
        labelKey: 'topic.impulse.field.v0.label',
        initial: '0',
        numeric: true,
      ),
    ],
    examples: ["y'' + 4y = δ(t − 1)", "y'' + 2y' + y = 2δ(t − 1)"],
  ),
  'fourier_transform': TopicSpec(
    id: 'fourier_transform',
    icon: Icons.ssid_chart_rounded,
    fields: [
      TopicField(
        'f',
        labelKey: 'topic.fourier_transform.field.f.label',
        initial: 'e^(-abs(x))',
      ),
      TopicField(
        'w',
        labelKey: 'topic.fourier_transform.field.w.label',
        initial: '1',
        numeric: true,
      ),
    ],
    examples: ['f(x) = e^{−|x|} at ω = 1', 'f(x) = e^{−x²} at ω = 0'],
  ),
  'ode_linear': TopicSpec(
    id: 'ode_linear',
    icon: Icons.functions_rounded,
    fields: [
      TopicField(
        'coeffs',
        labelKey: 'topic.ode_linear.field.coeffs.label',
        hintKey: 'topic.ode_linear.field.coeffs.hint',
        initial: '1, 0, 1',
      ),
      TopicField(
        'ics',
        labelKey: 'topic.ode_linear.field.ics.label',
        hintKey: 'topic.ode_linear.field.ics.hint',
        initial: '1, 0',
      ),
    ],
    examples: ["y'' + y = 0, y(0)=1, y'(0)=0", "y'' + 3y' + 2y = 0"],
  ),
  'ode_stiff': TopicSpec(
    id: 'ode_stiff',
    icon: Icons.speed_rounded,
    fields: [
      TopicField(
        'f',
        labelKey: 'topic.ode_stiff.field.f.label',
        initial: '-50*(y - cos(x))',
      ),
      TopicField(
        'x0',
        labelKey: 'topic.ode_stiff.field.x0.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'y0',
        labelKey: 'topic.ode_stiff.field.y0.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'xend',
        labelKey: 'topic.ode_stiff.field.xend.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'h',
        labelKey: 'topic.ode_stiff.field.h.label',
        initial: '0.01',
        numeric: true,
      ),
    ],
    examples: ["y' = −50(y − cos x), y(0) = 0"],
  ),
  'series_power': TopicSpec(
    id: 'series_power',
    icon: Icons.auto_graph_rounded,
    fields: [
      TopicField(
        'p',
        labelKey: 'topic.series_power.field.p.label',
        initial: '0',
      ),
      TopicField(
        'q',
        labelKey: 'topic.series_power.field.q.label',
        initial: '1',
      ),
      TopicField(
        'x0',
        labelKey: 'topic.series_power.field.x0.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'terms',
        labelKey: 'topic.series_power.field.terms.label',
        initial: '8',
        numeric: true,
      ),
    ],
    examples: [
      'y\'\' − y = 0 about x₀ = 0',
      'y\'\' + x y\' + y = 0 about x₀ = 0',
    ],
  ),
  'series_singular_points': TopicSpec(
    id: 'series_singular_points',
    icon: Icons.adjust_rounded,
    fields: [
      TopicField(
        'p',
        labelKey: 'topic.series_singular_points.field.p.label',
        initial: '-1/(2*x)',
      ),
      TopicField(
        'q',
        labelKey: 'topic.series_singular_points.field.q.label',
        initial: '(1+x)/(2*x^2)',
      ),
      TopicField(
        'x0',
        labelKey: 'topic.series_singular_points.field.x0.label',
        initial: '0',
        numeric: true,
      ),
    ],
    examples: [
      'p = −1/(2x), q = (1 + x)/(2x²) at x₀ = 0',
      'p = 0, q = 1 at x₀ = 0  →  ordinary',
    ],
  ),
  'series_frobenius': TopicSpec(
    id: 'series_frobenius',
    icon: Icons.account_tree_rounded,
    fields: [
      TopicField(
        'p',
        labelKey: 'topic.series_frobenius.field.p.label',
        initial: '-1/(2*x)',
      ),
      TopicField(
        'q',
        labelKey: 'topic.series_frobenius.field.q.label',
        initial: '(1+x)/(2*x^2)',
      ),
      TopicField(
        'x0',
        labelKey: 'topic.series_frobenius.field.x0.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'terms',
        labelKey: 'topic.series_frobenius.field.terms.label',
        initial: '8',
        numeric: true,
      ),
    ],
    examples: [
      '2x² y″ − x y′ + (1 + x) y = 0 at x₀ = 0',
      'indicial roots r = 1 and r = 1/2',
    ],
  ),
  'euler_equations': TopicSpec(
    id: 'euler_equations',
    icon: Icons.functions_rounded,
    fields: [
      TopicField(
        'a',
        labelKey: 'topic.euler_equations.field.a.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'b',
        labelKey: 'topic.euler_equations.field.b.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'c',
        labelKey: 'topic.euler_equations.field.c.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'd',
        labelKey: 'topic.euler_equations.field.d.label',
        initial: '0',
        numeric: true,
      ),
    ],
    examples: ['x² y″ + x y′ + y = 0', 'x² y″ − 2 y = 1'],
  ),
  'special_legendre': TopicSpec(
    id: 'special_legendre',
    icon: Icons.legend_toggle_rounded,
    fields: [
      TopicField(
        'n',
        labelKey: 'topic.special_legendre.field.n.label',
        initial: '2',
        numeric: true,
      ),
      TopicField(
        'x',
        labelKey: 'topic.special_legendre.field.x.label',
        initial: '0.5',
        numeric: true,
      ),
      TopicField(
        'q',
        labelKey: 'topic.special_legendre.field.q.label',
        initial: '0',
        numeric: true,
      ),
    ],
    examples: ['P₂(0.5) = −0.125', 'n = 3, x = 0.5  →  P₃(0.5)'],
  ),
  'special_bessel': TopicSpec(
    id: 'special_bessel',
    icon: Icons.cyclone_rounded,
    fields: [
      TopicField(
        'nu',
        labelKey: 'topic.special_bessel.field.nu.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'x',
        labelKey: 'topic.special_bessel.field.x.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'terms',
        labelKey: 'topic.special_bessel.field.terms.label',
        initial: '30',
        numeric: true,
      ),
    ],
    examples: ['J₀(1) ≈ 0.7652', 'ν = 1, x = 2'],
  ),
  'system_theory': TopicSpec(
    id: 'system_theory',
    icon: Icons.hub_rounded,
    fields: [
      TopicField(
        'matrix',
        labelKey: 'topic.system_theory.field.matrix.label',
        initial: '1, 1; 4, 1',
        matrix: true,
      ),
    ],
    examples: [
      'A = [[1, 1], [4, 1]]  →  λ = 3, −1',
      'A = [[0, 1], [−1, 0]]  →  λ = ±i',
    ],
  ),
  'system_complex_eigen': TopicSpec(
    id: 'system_complex_eigen',
    icon: Icons.grain_rounded,
    fields: [
      TopicField(
        'matrix',
        labelKey: 'topic.system_complex_eigen.field.matrix.label',
        initial: '1, -1; 1, 1',
        matrix: true,
      ),
    ],
    examples: [
      'A = [[1, −1], [1, 1]]  →  λ = 1 ± i',
      'A = [[0, −4], [1, 0]]  →  pure rotation',
    ],
  ),
  'system_fundamental': TopicSpec(
    id: 'system_fundamental',
    icon: Icons.grid_on_rounded,
    fields: [
      TopicField(
        'matrix',
        labelKey: 'topic.system_fundamental.field.matrix.label',
        initial: '0, 1; -2, -3',
        matrix: true,
      ),
    ],
    examples: ['A = [[0, 1], [−2, −3]]  →  λ = −1, −2', 'A = [[1, 0], [0, 2]]'],
  ),
  'system_repeated': TopicSpec(
    id: 'system_repeated',
    icon: Icons.repeat_rounded,
    fields: [
      TopicField(
        'matrix',
        labelKey: 'topic.system_repeated.field.matrix.label',
        initial: '3, 1; 0, 3',
        matrix: true,
      ),
    ],
    examples: [
      'A = [[3, 1], [0, 3]]  →  λ = 3 (defective)',
      'A = [[2, 0], [0, 2]]  →  diagonalizable',
    ],
  ),
  'system_nonhomogeneous': TopicSpec(
    id: 'system_nonhomogeneous',
    icon: Icons.add_circle_outline_rounded,
    fields: [
      TopicField(
        'matrix',
        labelKey: 'topic.system_nonhomogeneous.field.matrix.label',
        initial: '1, 0; 0, 2',
        matrix: true,
      ),
      TopicField(
        'f',
        labelKey: 'topic.system_nonhomogeneous.field.f.label',
        initial: '1, 0',
      ),
    ],
    examples: [
      'A = [[1, 0], [0, 2]], f = [1, 0]',
      'A = [[0, 1], [−1, 0]], f = [0, eᵗ]',
    ],
  ),
  'system_rk4': TopicSpec(
    id: 'system_rk4',
    icon: Icons.stacked_line_chart_rounded,
    fields: [
      TopicField(
        'f',
        labelKey: 'topic.system_rk4.field.f.label',
        initial: 'x - 0.5*x*y',
      ),
      TopicField(
        'g',
        labelKey: 'topic.system_rk4.field.g.label',
        initial: '-y + 0.1*x*y',
      ),
      TopicField(
        't0',
        labelKey: 'topic.system_rk4.field.t0.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'T',
        labelKey: 'topic.system_rk4.field.T.label',
        initial: '5',
        numeric: true,
      ),
      TopicField(
        'h',
        labelKey: 'topic.system_rk4.field.h.label',
        initial: '0.05',
        numeric: true,
      ),
      TopicField(
        'x0',
        labelKey: 'topic.system_rk4.field.x0.label',
        initial: '2',
        numeric: true,
      ),
      TopicField(
        'y0',
        labelKey: 'topic.system_rk4.field.y0.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'method',
        labelKey: 'topic.system_rk4.field.method.label',
        initial: 'rk4',
      ),
    ],
    examples: [
      'x′ = x − 0.5xy, y′ = −y + 0.1xy',
      'x₀ = 2, y₀ = 1, T = 5, h = 0.05',
    ],
  ),
  'competing_species': TopicSpec(
    id: 'competing_species',
    icon: Icons.compare_arrows_rounded,
    fields: [
      TopicField(
        'a',
        labelKey: 'topic.competing_species.field.a.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'b',
        labelKey: 'topic.competing_species.field.b.label',
        initial: '0.3',
        numeric: true,
      ),
      TopicField(
        'c',
        labelKey: 'topic.competing_species.field.c.label',
        initial: '0.2',
        numeric: true,
      ),
      TopicField(
        'd',
        labelKey: 'topic.competing_species.field.d.label',
        initial: '0.8',
        numeric: true,
      ),
      TopicField(
        'e',
        labelKey: 'topic.competing_species.field.e.label',
        initial: '0.4',
        numeric: true,
      ),
      TopicField(
        'f',
        labelKey: 'topic.competing_species.field.f.label',
        initial: '0.3',
        numeric: true,
      ),
    ],
    examples: [
      'x′ = x(1 − 0.3x − 0.2y), y′ = y(0.8 − 0.4x − 0.3y)',
      'one species is eventually excluded',
    ],
  ),
  'liapunov': TopicSpec(
    id: 'liapunov',
    icon: Icons.trending_down_rounded,
    fields: [
      TopicField(
        'f',
        labelKey: 'topic.liapunov.field.f.label',
        initial: '-x + 2*x^2*y',
      ),
      TopicField('g', labelKey: 'topic.liapunov.field.g.label', initial: '-y'),
      TopicField(
        'x0',
        labelKey: 'topic.liapunov.field.x0.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'y0',
        labelKey: 'topic.liapunov.field.y0.label',
        initial: '0',
        numeric: true,
      ),
      TopicField('V', labelKey: 'topic.liapunov.field.V.label'),
    ],
    examples: ['x′ = −x + 2x²y, y′ = −y', 'V = x² + y²  →  V′ < 0 locally'],
  ),
  'limit_cycle': TopicSpec(
    id: 'limit_cycle',
    icon: Icons.all_inclusive_rounded,
    fields: [
      TopicField(
        'f',
        labelKey: 'topic.limit_cycle.field.f.label',
        initial: 'y',
      ),
      TopicField(
        'g',
        labelKey: 'topic.limit_cycle.field.g.label',
        initial: '1*(1 - x^2)*y - x',
      ),
      TopicField(
        'x0',
        labelKey: 'topic.limit_cycle.field.x0.label',
        initial: '2',
        numeric: true,
      ),
      TopicField(
        'y0',
        labelKey: 'topic.limit_cycle.field.y0.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'tmax',
        labelKey: 'topic.limit_cycle.field.tmax.label',
        initial: '40',
        numeric: true,
      ),
      TopicField(
        'h',
        labelKey: 'topic.limit_cycle.field.h.label',
        initial: '0.005',
        numeric: true,
      ),
    ],
    examples: [
      'Van der Pol: x′ = y, y′ = (1 − x²)y − x',
      'the orbit settles on a stable limit cycle',
    ],
  ),
  'chaos_attractor': TopicSpec(
    id: 'chaos_attractor',
    icon: Icons.scatter_plot_rounded,
    fields: [
      TopicField(
        'system',
        labelKey: 'topic.chaos_attractor.field.system.label',
        initial: 'lorenz',
      ),
      TopicField(
        'x0',
        labelKey: 'topic.chaos_attractor.field.x0.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'y0',
        labelKey: 'topic.chaos_attractor.field.y0.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'z0',
        labelKey: 'topic.chaos_attractor.field.z0.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'tmax',
        labelKey: 'topic.chaos_attractor.field.tmax.label',
        initial: '40',
        numeric: true,
      ),
      TopicField(
        'h',
        labelKey: 'topic.chaos_attractor.field.h.label',
        initial: '0.005',
        numeric: true,
      ),
    ],
    examples: [
      'Lorenz: x′ = 10(y − x), y′ = x(28 − z) − y, z′ = xy − 8z/3',
      'a positive exponent is numerical evidence of sensitive dependence',
    ],
  ),
  'local_linearization': TopicSpec(
    id: 'local_linearization',
    icon: Icons.linear_scale_rounded,
    fields: [
      TopicField(
        'f',
        labelKey: 'topic.local_linearization.field.f.label',
        initial: 'x - x^2 - x*y',
      ),
      TopicField(
        'g',
        labelKey: 'topic.local_linearization.field.g.label',
        initial: 'y*x - 0.5*y',
      ),
      TopicField(
        'xmin',
        labelKey: 'topic.local_linearization.field.xmin.label',
        initial: '-1',
        numeric: true,
      ),
      TopicField(
        'xmax',
        labelKey: 'topic.local_linearization.field.xmax.label',
        initial: '2',
        numeric: true,
      ),
      TopicField(
        'ymin',
        labelKey: 'topic.local_linearization.field.ymin.label',
        initial: '-1',
        numeric: true,
      ),
      TopicField(
        'ymax',
        labelKey: 'topic.local_linearization.field.ymax.label',
        initial: '2',
        numeric: true,
      ),
    ],
    examples: [
      'x′ = x − x² − xy, y′ = xy − 0.5y',
      'compare each Jacobian with the full nonlinear field',
    ],
  ),
  'bvp_two_point': TopicSpec(
    id: 'bvp_two_point',
    icon: Icons.straighten_rounded,
    fields: [
      TopicField(
        'a',
        labelKey: 'topic.bvp_two_point.field.a.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'b',
        labelKey: 'topic.bvp_two_point.field.b.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'alpha',
        labelKey: 'topic.bvp_two_point.field.alpha.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'beta',
        labelKey: 'topic.bvp_two_point.field.beta.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'N',
        labelKey: 'topic.bvp_two_point.field.N.label',
        initial: '40',
        numeric: true,
      ),
      TopicField(
        'p',
        labelKey: 'topic.bvp_two_point.field.p.label',
        initial: '0',
      ),
      TopicField(
        'q',
        labelKey: 'topic.bvp_two_point.field.q.label',
        initial: '0',
      ),
      TopicField(
        'f',
        labelKey: 'topic.bvp_two_point.field.f.label',
        initial: '1',
      ),
    ],
    examples: ['−y″ = 1, y(0) = y(1) = 0', '−y″ + y = x, y(0) = 0, y(1) = 1'],
  ),
  'bvp_occurrence': TopicSpec(
    id: 'bvp_occurrence',
    icon: Icons.category_rounded,
    fields: [
      TopicField(
        'case',
        labelKey: 'topic.bvp_occurrence.field.case.label',
        initial: 'heat_rod',
      ),
    ],
    examples: [
      'heat_rod  →  steady heat in a rod',
      'string  →  steady hanging string',
      'beam  →  fourth-order Euler–Bernoulli beam',
    ],
  ),
  'sturm_liouville': TopicSpec(
    id: 'sturm_liouville',
    icon: Icons.tune_rounded,
    fields: [
      TopicField(
        'a',
        labelKey: 'topic.sturm_liouville.field.a.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'b',
        labelKey: 'topic.sturm_liouville.field.b.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'N',
        labelKey: 'topic.sturm_liouville.field.N.label',
        initial: '60',
        numeric: true,
      ),
      TopicField(
        'K',
        labelKey: 'topic.sturm_liouville.field.K.label',
        initial: '3',
        numeric: true,
      ),
      TopicField(
        'p',
        labelKey: 'topic.sturm_liouville.field.p.label',
        initial: '1',
      ),
      TopicField(
        'q',
        labelKey: 'topic.sturm_liouville.field.q.label',
        initial: '0',
      ),
      TopicField(
        'w',
        labelKey: 'topic.sturm_liouville.field.w.label',
        initial: '1',
      ),
    ],
    examples: ['−y″ = λ y, y(0) = y(1) = 0', '−y″ + x y = λ y on [0, 1]'],
  ),
  'bvp_nonhomogeneous': TopicSpec(
    id: 'bvp_nonhomogeneous',
    icon: Icons.add_chart_rounded,
    fields: [
      TopicField(
        'a',
        labelKey: 'topic.bvp_nonhomogeneous.field.a.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'b',
        labelKey: 'topic.bvp_nonhomogeneous.field.b.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'alpha',
        labelKey: 'topic.bvp_nonhomogeneous.field.alpha.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'beta',
        labelKey: 'topic.bvp_nonhomogeneous.field.beta.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'N',
        labelKey: 'topic.bvp_nonhomogeneous.field.N.label',
        initial: '60',
        numeric: true,
      ),
      TopicField(
        'p',
        labelKey: 'topic.bvp_nonhomogeneous.field.p.label',
        initial: '1',
      ),
      TopicField(
        'q',
        labelKey: 'topic.bvp_nonhomogeneous.field.q.label',
        initial: '0',
      ),
      TopicField(
        'f',
        labelKey: 'topic.bvp_nonhomogeneous.field.f.label',
        initial: '1',
      ),
    ],
    examples: [
      '−y″ + y = 1, y(0) = y(1) = 0',
      '−y″ = sin(πx), y(0) = y(1) = 0',
    ],
  ),
  'sturm_liouville_singular': TopicSpec(
    id: 'sturm_liouville_singular',
    icon: Icons.adjust_rounded,
    fields: [
      TopicField(
        'family',
        labelKey: 'topic.sturm_liouville_singular.field.family.label',
        initial: 'bessel',
      ),
      TopicField(
        'K',
        labelKey: 'topic.sturm_liouville_singular.field.K.label',
        initial: '4',
        numeric: true,
      ),
      TopicField(
        'nu',
        labelKey: 'topic.sturm_liouville_singular.field.nu.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'L',
        labelKey: 'topic.sturm_liouville_singular.field.L.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'a',
        labelKey: 'topic.sturm_liouville_singular.field.a.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'b',
        labelKey: 'topic.sturm_liouville_singular.field.b.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'N',
        labelKey: 'topic.sturm_liouville_singular.field.N.label',
        initial: '80',
        numeric: true,
      ),
      TopicField(
        'p',
        labelKey: 'topic.sturm_liouville_singular.field.p.label',
        initial: 'x*(1 - x)',
      ),
      TopicField(
        'q',
        labelKey: 'topic.sturm_liouville_singular.field.q.label',
        initial: '0',
      ),
      TopicField(
        'w',
        labelKey: 'topic.sturm_liouville_singular.field.w.label',
        initial: '1',
      ),
    ],
    examples: [
      'bessel, ν = 0, L = 1  →  J₀ zeros',
      'legendre  →  λ = n(n + 1)',
      'laguerre  →  λ = n',
    ],
  ),
  'bessel_series': TopicSpec(
    id: 'bessel_series',
    icon: Icons.functions_rounded,
    fields: [
      TopicField(
        'f',
        labelKey: 'topic.bessel_series.field.f.label',
        initial: '1 - x^2',
      ),
      TopicField(
        'nu',
        labelKey: 'topic.bessel_series.field.nu.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'L',
        labelKey: 'topic.bessel_series.field.L.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'x0',
        labelKey: 'topic.bessel_series.field.x0.label',
        initial: '0.5',
        numeric: true,
      ),
      TopicField(
        'N',
        labelKey: 'topic.bessel_series.field.N.label',
        initial: '12',
        numeric: true,
      ),
    ],
    examples: [
      'f(x) = 1 − x², ν = 0, L = 1',
      'the partial sum vanishes at x = L',
    ],
  ),
  'orthogonal_series': TopicSpec(
    id: 'orthogonal_series',
    icon: Icons.multiline_chart_rounded,
    fields: [
      TopicField(
        'f',
        labelKey: 'topic.orthogonal_series.field.f.label',
        initial: 'x',
      ),
      TopicField(
        'family',
        labelKey: 'topic.orthogonal_series.field.family.label',
        initial: 'legendre',
      ),
      TopicField(
        'a',
        labelKey: 'topic.orthogonal_series.field.a.label',
        initial: '-1',
        numeric: true,
      ),
      TopicField(
        'b',
        labelKey: 'topic.orthogonal_series.field.b.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'x0',
        labelKey: 'topic.orthogonal_series.field.x0.label',
        initial: '0.5',
        numeric: true,
      ),
      TopicField(
        'N',
        labelKey: 'topic.orthogonal_series.field.N.label',
        initial: '8',
        numeric: true,
      ),
      TopicField(
        'nu',
        labelKey: 'topic.orthogonal_series.field.nu.label',
        initial: '0',
        numeric: true,
      ),
    ],
    examples: [
      'f(x) = x on [−1, 1]  →  Legendre P₁',
      'chebyshev, sine and cosine families are available',
    ],
  ),
  'fourier_convergence': TopicSpec(
    id: 'fourier_convergence',
    icon: Icons.rule_rounded,
    fields: [
      TopicField(
        'f',
        labelKey: 'topic.fourier_convergence.field.f.label',
        initial: 'x',
      ),
      TopicField(
        'L',
        labelKey: 'topic.fourier_convergence.field.L.label',
        initial: '3.141592653589793',
        numeric: true,
      ),
      TopicField(
        'x0',
        labelKey: 'topic.fourier_convergence.field.x0.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'N',
        labelKey: 'topic.fourier_convergence.field.N.label',
        initial: '20',
        numeric: true,
      ),
    ],
    examples: [
      'f(x) = x on [−π, π]',
      'the jump at the endpoints produces a Gibbs overshoot',
    ],
  ),
  'fourier_even_odd': TopicSpec(
    id: 'fourier_even_odd',
    icon: Icons.balance_rounded,
    fields: [
      TopicField(
        'f',
        labelKey: 'topic.fourier_even_odd.field.f.label',
        initial: 'x^2',
      ),
      TopicField(
        'L',
        labelKey: 'topic.fourier_even_odd.field.L.label',
        initial: '3.141592653589793',
        numeric: true,
      ),
      TopicField(
        'x0',
        labelKey: 'topic.fourier_even_odd.field.x0.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'N',
        labelKey: 'topic.fourier_even_odd.field.N.label',
        initial: '10',
        numeric: true,
      ),
    ],
    examples: [
      'f(x) = x²  →  cosine series only',
      'f(x) = x  →  sine series only',
    ],
  ),
  'heat_derivation': TopicSpec(
    id: 'heat_derivation',
    icon: Icons.local_fire_department_rounded,
    fields: [
      TopicField(
        'f',
        labelKey: 'topic.heat_derivation.field.f.label',
        initial: 'sin(pi*x/L)',
      ),
      TopicField(
        'L',
        labelKey: 'topic.heat_derivation.field.L.label',
        initial: '3.141592653589793',
        numeric: true,
      ),
      TopicField(
        'alpha',
        labelKey: 'topic.heat_derivation.field.alpha.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'x0',
        labelKey: 'topic.heat_derivation.field.x0.label',
        initial: '0.5',
        numeric: true,
      ),
      TopicField(
        'N',
        labelKey: 'topic.heat_derivation.field.N.label',
        initial: '10',
        numeric: true,
      ),
    ],
    examples: ['u_t = α u_xx, u(0, t) = u(L, t) = 0', 'u(x, 0) = sin(πx/L)'],
  ),
  'wave_derivation': TopicSpec(
    id: 'wave_derivation',
    icon: Icons.waves_rounded,
    fields: [
      TopicField(
        'f',
        labelKey: 'topic.wave_derivation.field.f.label',
        initial: 'sin(pi*x/L)',
      ),
      TopicField(
        'g',
        labelKey: 'topic.wave_derivation.field.g.label',
        initial: '0',
      ),
      TopicField(
        'L',
        labelKey: 'topic.wave_derivation.field.L.label',
        initial: '3.141592653589793',
        numeric: true,
      ),
      TopicField(
        'c',
        labelKey: 'topic.wave_derivation.field.c.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'domain',
        labelKey: 'topic.wave_derivation.field.domain.label',
        initial: 'finite',
      ),
      TopicField(
        'x0',
        labelKey: 'topic.wave_derivation.field.x0.label',
        initial: '0.5',
        numeric: true,
      ),
      TopicField(
        'N',
        labelKey: 'topic.wave_derivation.field.N.label',
        initial: '10',
        numeric: true,
      ),
    ],
    examples: [
      'u_tt = c² u_xx, fixed ends',
      'd\'Alembert solution on the infinite line',
    ],
  ),
  'heat_other_bc': TopicSpec(
    id: 'heat_other_bc',
    icon: Icons.thermostat_rounded,
    fields: [
      TopicField(
        'bc',
        labelKey: 'topic.heat_other_bc.field.bc.label',
        initial: 'insulated',
      ),
      TopicField(
        'f',
        labelKey: 'topic.heat_other_bc.field.f.label',
        initial: 'cos(pi*x/L)',
      ),
      TopicField(
        'L',
        labelKey: 'topic.heat_other_bc.field.L.label',
        initial: '3.141592653589793',
        numeric: true,
      ),
      TopicField(
        'alpha',
        labelKey: 'topic.heat_other_bc.field.alpha.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'h',
        labelKey: 'topic.heat_other_bc.field.h.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'u0',
        labelKey: 'topic.heat_other_bc.field.u0.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'u1',
        labelKey: 'topic.heat_other_bc.field.u1.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'x0',
        labelKey: 'topic.heat_other_bc.field.x0.label',
        initial: '0.5',
        numeric: true,
      ),
      TopicField(
        'N',
        labelKey: 'topic.heat_other_bc.field.N.label',
        initial: '10',
        numeric: true,
      ),
    ],
    examples: [
      'insulated ends  →  cosine modes',
      'robin ends  →  roots of μ tan(μL) = h',
    ],
  ),
  'transcendental': TopicSpec(
    id: 'transcendental',
    icon: Icons.show_chart_rounded,
    fields: [
      TopicField(
        'var',
        labelKey: 'topic.transcendental.field.var.label',
        initial: 'x',
      ),
      TopicField(
        'f',
        labelKey: 'topic.transcendental.field.f.label',
        initial: 'e^x*sin(x)',
      ),
      TopicField(
        'a',
        labelKey: 'topic.transcendental.field.a.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'x0',
        labelKey: 'topic.transcendental.field.x0.label',
        initial: '0.5',
        numeric: true,
      ),
      TopicField(
        'N',
        labelKey: 'topic.transcendental.field.N.label',
        initial: '5',
        numeric: true,
      ),
    ],
    examples: [
      'f(x) = eˣ sin x at a = 0',
      'compare the polynomial with the function at x₀',
    ],
  ),
  'integration_techniques': TopicSpec(
    id: 'integration_techniques',
    icon: Icons.calculate_rounded,
    fields: [
      TopicField(
        'var',
        labelKey: 'topic.integration_techniques.field.var.label',
        initial: 'x',
      ),
      TopicField(
        'technique',
        labelKey: 'topic.integration_techniques.field.technique.label',
        initial: 'parts',
      ),
      TopicField(
        'f',
        labelKey: 'topic.integration_techniques.field.f.label',
        initial: 'x*e^x',
      ),
      TopicField(
        'a',
        labelKey: 'topic.integration_techniques.field.a.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'b',
        labelKey: 'topic.integration_techniques.field.b.label',
        initial: '1',
        numeric: true,
      ),
    ],
    examples: [
      '∫ x eˣ dx  →  integration by parts',
      '∫ 1/(x² − 4) dx  →  partial fractions',
    ],
  ),
  'geom_line_2d': TopicSpec(
    id: 'geom_line_2d',
    icon: Icons.straighten_rounded,
    scene: true,
    fields: [
      TopicField(
        'a1',
        labelKey: 'topic.geom_line_2d.field.a1.label',
        initial: '1',
      ),
      TopicField(
        'b1',
        labelKey: 'topic.geom_line_2d.field.b1.label',
        initial: '-1',
      ),
      TopicField(
        'c1',
        labelKey: 'topic.geom_line_2d.field.c1.label',
        initial: '0',
      ),
      TopicField(
        'a2',
        labelKey: 'topic.geom_line_2d.field.a2.label',
        initial: '1',
      ),
      TopicField(
        'b2',
        labelKey: 'topic.geom_line_2d.field.b2.label',
        initial: '1',
      ),
      TopicField(
        'c2',
        labelKey: 'topic.geom_line_2d.field.c2.label',
        initial: '-2',
      ),
      TopicField(
        'x0',
        labelKey: 'topic.geom_line_2d.field.x0.label',
        initial: '3',
      ),
      TopicField(
        'y0',
        labelKey: 'topic.geom_line_2d.field.y0.label',
        initial: '0',
      ),
    ],
    examples: [
      'L₁: x − y = 0,  L₂: x + y = 2,  Q = (3, 0)',
      'parallel lines  →  no intersection',
      'coincident lines  →  infinitely many points',
    ],
  ),
  'geom_triangle_solver': TopicSpec(
    id: 'geom_triangle_solver',
    icon: Icons.change_history_rounded,
    fields: [
      TopicField(
        'givens',
        labelKey: 'topic.geom_triangle_solver.field.givens.label',
        initial: 'sss',
        choices: [
          TopicChoice('sss', 'topic.geom_triangle_solver.givens.sss'),
          TopicChoice('sas', 'topic.geom_triangle_solver.givens.sas'),
          TopicChoice('asa', 'topic.geom_triangle_solver.givens.asa'),
          TopicChoice('aas', 'topic.geom_triangle_solver.givens.aas'),
          TopicChoice('ssa', 'topic.geom_triangle_solver.givens.ssa'),
        ],
      ),
      TopicField(
        'a',
        labelKey: 'topic.geom_triangle_solver.field.a.label',
        initial: '3',
        numeric: true,
      ),
      TopicField(
        'b',
        labelKey: 'topic.geom_triangle_solver.field.b.label',
        initial: '4',
        numeric: true,
      ),
      TopicField(
        'c',
        labelKey: 'topic.geom_triangle_solver.field.c.label',
        initial: '5',
        numeric: true,
      ),
      TopicField(
        'alpha',
        labelKey: 'topic.geom_triangle_solver.field.alpha.label',
        initial: '60',
        numeric: true,
      ),
      TopicField(
        'beta',
        labelKey: 'topic.geom_triangle_solver.field.beta.label',
        initial: '60',
        numeric: true,
      ),
    ],
    examples: [
      'a = 3, b = 4, c = 5  →  right triangle',
      'b = 4, c = 5, A = 60°  →  SAS',
      'a = 3, b = 4, A = 30°  →  ambiguous SSA',
    ],
  ),
  'geom_triangle_centers': TopicSpec(
    id: 'geom_triangle_centers',
    icon: Icons.scatter_plot_rounded,
    scene: true,
    fields: [
      TopicField(
        'x1',
        labelKey: 'topic.geom_triangle_centers.field.x1.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'y1',
        labelKey: 'topic.geom_triangle_centers.field.y1.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'x2',
        labelKey: 'topic.geom_triangle_centers.field.x2.label',
        initial: '4',
        numeric: true,
      ),
      TopicField(
        'y2',
        labelKey: 'topic.geom_triangle_centers.field.y2.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'x3',
        labelKey: 'topic.geom_triangle_centers.field.x3.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'y3',
        labelKey: 'topic.geom_triangle_centers.field.y3.label',
        initial: '3',
        numeric: true,
      ),
    ],
    examples: [
      'A(0, 0), B(4, 0), C(0, 3)  →  G, O, I, H, N',
      'an equilateral triangle  →  all centres coincide',
      'three collinear points  →  no triangle',
    ],
  ),
  'geom_circle_theorems': TopicSpec(
    id: 'geom_circle_theorems',
    icon: Icons.circle_outlined,
    scene: true,
    fields: [
      TopicField(
        'h1',
        labelKey: 'topic.geom_circle_theorems.field.h1.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'k1',
        labelKey: 'topic.geom_circle_theorems.field.k1.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'r1',
        labelKey: 'topic.geom_circle_theorems.field.r1.label',
        initial: '5',
        numeric: true,
      ),
      TopicField(
        'h2',
        labelKey: 'topic.geom_circle_theorems.field.h2.label',
        initial: '4',
        numeric: true,
      ),
      TopicField(
        'k2',
        labelKey: 'topic.geom_circle_theorems.field.k2.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'r2',
        labelKey: 'topic.geom_circle_theorems.field.r2.label',
        initial: '3',
        numeric: true,
      ),
      TopicField(
        'h3',
        labelKey: 'topic.geom_circle_theorems.field.h3.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'k3',
        labelKey: 'topic.geom_circle_theorems.field.k3.label',
        initial: '4',
        numeric: true,
      ),
      TopicField(
        'r3',
        labelKey: 'topic.geom_circle_theorems.field.r3.label',
        initial: '3',
        numeric: true,
      ),
      TopicField(
        'x0',
        labelKey: 'topic.geom_circle_theorems.field.x0.label',
        initial: '6',
        numeric: true,
      ),
      TopicField(
        'y0',
        labelKey: 'topic.geom_circle_theorems.field.y0.label',
        initial: '8',
        numeric: true,
      ),
    ],
    examples: [
      'two intersecting circles  →  common chord',
      'three circles  →  radical centre',
      'a point outside the circle  →  tangent length',
    ],
  ),
  'geom_polygon_metrics': TopicSpec(
    id: 'geom_polygon_metrics',
    icon: Icons.hexagon_outlined,
    scene: true,
    fields: [
      TopicField(
        'n',
        labelKey: 'topic.geom_polygon_metrics.field.n.label',
        initial: '5',
        choices: [
          TopicChoice('3', 'topic.geom_polygon_metrics.n.3'),
          TopicChoice('4', 'topic.geom_polygon_metrics.n.4'),
          TopicChoice('5', 'topic.geom_polygon_metrics.n.5'),
        ],
      ),
      TopicField(
        'x1',
        labelKey: 'topic.geom_polygon_metrics.field.x1.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'y1',
        labelKey: 'topic.geom_polygon_metrics.field.y1.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'x2',
        labelKey: 'topic.geom_polygon_metrics.field.x2.label',
        initial: '4',
        numeric: true,
      ),
      TopicField(
        'y2',
        labelKey: 'topic.geom_polygon_metrics.field.y2.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'x3',
        labelKey: 'topic.geom_polygon_metrics.field.x3.label',
        initial: '4',
        numeric: true,
      ),
      TopicField(
        'y3',
        labelKey: 'topic.geom_polygon_metrics.field.y3.label',
        initial: '3',
        numeric: true,
      ),
      TopicField(
        'x4',
        labelKey: 'topic.geom_polygon_metrics.field.x4.label',
        initial: '2',
        numeric: true,
      ),
      TopicField(
        'y4',
        labelKey: 'topic.geom_polygon_metrics.field.y4.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'x5',
        labelKey: 'topic.geom_polygon_metrics.field.x5.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'y5',
        labelKey: 'topic.geom_polygon_metrics.field.y5.label',
        initial: '3',
        numeric: true,
      ),
      TopicField(
        'px',
        labelKey: 'topic.geom_polygon_metrics.field.px.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'py',
        labelKey: 'topic.geom_polygon_metrics.field.py.label',
        initial: '1.5',
        numeric: true,
      ),
    ],
    examples: [
      'a concave pentagon  →  shoelace area and hull',
      'a square  →  centroid at its centre',
      'a query point outside  →  winding number 0',
    ],
  ),
  'geom_similarity_ratios': TopicSpec(
    id: 'geom_similarity_ratios',
    icon: Icons.percent_rounded,
    scene: true,
    fields: [
      TopicField(
        'x1',
        labelKey: 'topic.geom_similarity_ratios.field.x1.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'y1',
        labelKey: 'topic.geom_similarity_ratios.field.y1.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'x2',
        labelKey: 'topic.geom_similarity_ratios.field.x2.label',
        initial: '6',
        numeric: true,
      ),
      TopicField(
        'y2',
        labelKey: 'topic.geom_similarity_ratios.field.y2.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'x3',
        labelKey: 'topic.geom_similarity_ratios.field.x3.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'y3',
        labelKey: 'topic.geom_similarity_ratios.field.y3.label',
        initial: '8',
        numeric: true,
      ),
      TopicField(
        'm',
        labelKey: 'topic.geom_similarity_ratios.field.m.label',
        initial: '2',
        numeric: true,
      ),
      TopicField(
        'n',
        labelKey: 'topic.geom_similarity_ratios.field.n.label',
        initial: '1',
        numeric: true,
      ),
    ],
    examples: [
      'A(0, 0), B(6, 0), m : n = 2 : 1  →  section point',
      'm = n  →  the midpoint',
      'medial triangle  →  homothety centre G, k = −1/2',
    ],
  ),
  'geom_solids_3d': TopicSpec(
    id: 'geom_solids_3d',
    icon: Icons.view_in_ar_rounded,
    solid: true,
    fields: [
      TopicField(
        'solid',
        labelKey: 'topic.geom_solids_3d.field.solid.label',
        hintKey: 'topic.geom_solids_3d.field.solid.hint',
        initial: 'prism',
      ),
      TopicField(
        'a',
        labelKey: 'topic.geom_solids_3d.field.a.label',
        initial: '3',
        numeric: true,
      ),
      TopicField(
        'b',
        labelKey: 'topic.geom_solids_3d.field.b.label',
        initial: '4',
        numeric: true,
      ),
      TopicField(
        'h',
        labelKey: 'topic.geom_solids_3d.field.h.label',
        initial: '5',
        numeric: true,
      ),
      TopicField(
        'r',
        labelKey: 'topic.geom_solids_3d.field.r.label',
        initial: '2',
        numeric: true,
      ),
      TopicField(
        'r1',
        labelKey: 'topic.geom_solids_3d.field.r1.label',
        initial: '3',
        numeric: true,
      ),
      TopicField(
        'r2',
        labelKey: 'topic.geom_solids_3d.field.r2.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'R',
        labelKey: 'topic.geom_solids_3d.field.r_outer.label',
        initial: '5',
        numeric: true,
      ),
    ],
    examples: [
      'prism 3 × 4 × 5  →  S, V and space diagonal',
      'sphere r = 2  →  4πr² and 4/3 πr³',
      'regular icosahedron  →  V − E + F = 2',
    ],
  ),
  'geom_vectors_3d': TopicSpec(
    id: 'geom_vectors_3d',
    icon: Icons.threed_rotation_rounded,
    fields: [
      TopicField(
        'u1',
        labelKey: 'topic.geom_vectors_3d.field.u1.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'u2',
        labelKey: 'topic.geom_vectors_3d.field.u2.label',
        initial: '2',
        numeric: true,
      ),
      TopicField(
        'u3',
        labelKey: 'topic.geom_vectors_3d.field.u3.label',
        initial: '3',
        numeric: true,
      ),
      TopicField(
        'v1',
        labelKey: 'topic.geom_vectors_3d.field.v1.label',
        initial: '4',
        numeric: true,
      ),
      TopicField(
        'v2',
        labelKey: 'topic.geom_vectors_3d.field.v2.label',
        initial: '5',
        numeric: true,
      ),
      TopicField(
        'v3',
        labelKey: 'topic.geom_vectors_3d.field.v3.label',
        initial: '6',
        numeric: true,
      ),
      TopicField(
        'w1',
        labelKey: 'topic.geom_vectors_3d.field.w1.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'w2',
        labelKey: 'topic.geom_vectors_3d.field.w2.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'w3',
        labelKey: 'topic.geom_vectors_3d.field.w3.label',
        initial: '2',
        numeric: true,
      ),
    ],
    examples: [
      'u = (1, 2, 3), v = (4, 5, 6)  →  dot, cross, angle',
      'u × (v × w)  →  vector triple product',
      'projᵥ u and rejᵥ u  →  proj + rej = u',
    ],
  ),
  'geom_line_plane_3d': TopicSpec(
    id: 'geom_line_plane_3d',
    icon: Icons.linear_scale_rounded,
    fields: [
      TopicField(
        'case',
        labelKey: 'topic.geom_line_plane_3d.field.case.label',
        initial: 'plane3points',
        choices: [
          TopicChoice(
            'plane3points',
            'topic.geom_line_plane_3d.case.plane3points',
          ),
          TopicChoice(
            'plane_normal',
            'topic.geom_line_plane_3d.case.plane_normal',
          ),
          TopicChoice(
            'plane2lines',
            'topic.geom_line_plane_3d.case.plane2lines',
          ),
          TopicChoice('line_plane', 'topic.geom_line_plane_3d.case.line_plane'),
          TopicChoice(
            'plane_plane',
            'topic.geom_line_plane_3d.case.plane_plane',
          ),
          TopicChoice('skew', 'topic.geom_line_plane_3d.case.skew'),
        ],
      ),
      TopicField(
        'x1',
        labelKey: 'topic.geom_line_plane_3d.field.x1.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'y1',
        labelKey: 'topic.geom_line_plane_3d.field.y1.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'z1',
        labelKey: 'topic.geom_line_plane_3d.field.z1.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'x2',
        labelKey: 'topic.geom_line_plane_3d.field.x2.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'y2',
        labelKey: 'topic.geom_line_plane_3d.field.y2.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'z2',
        labelKey: 'topic.geom_line_plane_3d.field.z2.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'x3',
        labelKey: 'topic.geom_line_plane_3d.field.x3.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'y3',
        labelKey: 'topic.geom_line_plane_3d.field.y3.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'z3',
        labelKey: 'topic.geom_line_plane_3d.field.z3.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'nx',
        labelKey: 'topic.geom_line_plane_3d.field.nx.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'ny',
        labelKey: 'topic.geom_line_plane_3d.field.ny.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'nz',
        labelKey: 'topic.geom_line_plane_3d.field.nz.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'lx',
        labelKey: 'topic.geom_line_plane_3d.field.lx.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'ly',
        labelKey: 'topic.geom_line_plane_3d.field.ly.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'lz',
        labelKey: 'topic.geom_line_plane_3d.field.lz.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'dx',
        labelKey: 'topic.geom_line_plane_3d.field.dx.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'dy',
        labelKey: 'topic.geom_line_plane_3d.field.dy.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'dz',
        labelKey: 'topic.geom_line_plane_3d.field.dz.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'mx',
        labelKey: 'topic.geom_line_plane_3d.field.mx.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'my',
        labelKey: 'topic.geom_line_plane_3d.field.my.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'mz',
        labelKey: 'topic.geom_line_plane_3d.field.mz.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'ex',
        labelKey: 'topic.geom_line_plane_3d.field.ex.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'ey',
        labelKey: 'topic.geom_line_plane_3d.field.ey.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'ez',
        labelKey: 'topic.geom_line_plane_3d.field.ez.label',
        initial: '0',
        numeric: true,
      ),
    ],
    examples: [
      'three points  →  the plane through them',
      'line ∩ plane  →  the intersection point',
      'two planes  →  their intersection line',
      'two skew lines  →  shortest distance',
    ],
  ),
  'geom_sphere_3d': TopicSpec(
    id: 'geom_sphere_3d',
    icon: Icons.public_rounded,
    fields: [
      TopicField(
        'case',
        labelKey: 'topic.geom_sphere_3d.field.case.label',
        initial: 'from_equation',
        choices: [
          TopicChoice(
            'from_equation',
            'topic.geom_sphere_3d.case.from_equation',
          ),
          TopicChoice('through4', 'topic.geom_sphere_3d.case.through4'),
          TopicChoice(
            'tangent_plane',
            'topic.geom_sphere_3d.case.tangent_plane',
          ),
          TopicChoice('plane_circle', 'topic.geom_sphere_3d.case.plane_circle'),
          TopicChoice(
            'sphere_circle',
            'topic.geom_sphere_3d.case.sphere_circle',
          ),
        ],
      ),
      TopicField(
        'D',
        labelKey: 'topic.geom_sphere_3d.field.d.label',
        initial: '-2',
        numeric: true,
      ),
      TopicField(
        'E',
        labelKey: 'topic.geom_sphere_3d.field.e.label',
        initial: '-4',
        numeric: true,
      ),
      TopicField(
        'F',
        labelKey: 'topic.geom_sphere_3d.field.f.label',
        initial: '-6',
        numeric: true,
      ),
      TopicField(
        'G',
        labelKey: 'topic.geom_sphere_3d.field.g.label',
        initial: '10',
        numeric: true,
      ),
      TopicField(
        'cx',
        labelKey: 'topic.geom_sphere_3d.field.cx.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'cy',
        labelKey: 'topic.geom_sphere_3d.field.cy.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'cz',
        labelKey: 'topic.geom_sphere_3d.field.cz.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'r',
        labelKey: 'topic.geom_sphere_3d.field.r.label',
        initial: '5',
        numeric: true,
      ),
      TopicField(
        'px1',
        labelKey: 'topic.geom_sphere_3d.field.px1.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'py1',
        labelKey: 'topic.geom_sphere_3d.field.py1.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'pz1',
        labelKey: 'topic.geom_sphere_3d.field.pz1.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'px2',
        labelKey: 'topic.geom_sphere_3d.field.px2.label',
        initial: '2',
        numeric: true,
      ),
      TopicField(
        'py2',
        labelKey: 'topic.geom_sphere_3d.field.py2.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'pz2',
        labelKey: 'topic.geom_sphere_3d.field.pz2.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'px3',
        labelKey: 'topic.geom_sphere_3d.field.px3.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'py3',
        labelKey: 'topic.geom_sphere_3d.field.py3.label',
        initial: '2',
        numeric: true,
      ),
      TopicField(
        'pz3',
        labelKey: 'topic.geom_sphere_3d.field.pz3.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'px4',
        labelKey: 'topic.geom_sphere_3d.field.px4.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'py4',
        labelKey: 'topic.geom_sphere_3d.field.py4.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'pz4',
        labelKey: 'topic.geom_sphere_3d.field.pz4.label',
        initial: '2',
        numeric: true,
      ),
      TopicField(
        'x0',
        labelKey: 'topic.geom_sphere_3d.field.x0.label',
        initial: '3',
        numeric: true,
      ),
      TopicField(
        'y0',
        labelKey: 'topic.geom_sphere_3d.field.y0.label',
        initial: '4',
        numeric: true,
      ),
      TopicField(
        'z0',
        labelKey: 'topic.geom_sphere_3d.field.z0.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'nx',
        labelKey: 'topic.geom_sphere_3d.field.nx.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'ny',
        labelKey: 'topic.geom_sphere_3d.field.ny.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'nz',
        labelKey: 'topic.geom_sphere_3d.field.nz.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'plane_d',
        labelKey: 'topic.geom_sphere_3d.field.plane_d.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'cx2',
        labelKey: 'topic.geom_sphere_3d.field.cx2.label',
        initial: '4',
        numeric: true,
      ),
      TopicField(
        'cy2',
        labelKey: 'topic.geom_sphere_3d.field.cy2.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'cz2',
        labelKey: 'topic.geom_sphere_3d.field.cz2.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'r2',
        labelKey: 'topic.geom_sphere_3d.field.r2.label',
        initial: '3',
        numeric: true,
      ),
    ],
    examples: [
      'x² + y² + z² − 2x − 4y − 6z + 10 = 0  →  C, R',
      'four non-coplanar points  →  the sphere through them',
      'sphere ∩ plane  →  a circle',
      'two spheres  →  their intersection circle',
    ],
  ),
  'geom_coords_convert': TopicSpec(
    id: 'geom_coords_convert',
    icon: Icons.swap_horiz_rounded,
    fields: [
      TopicField(
        'system',
        labelKey: 'topic.geom_coords_convert.field.system.label',
        initial: 'polar',
        choices: [
          TopicChoice('polar', 'topic.geom_coords_convert.system.polar'),
          TopicChoice(
            'cylindrical',
            'topic.geom_coords_convert.system.cylindrical',
          ),
          TopicChoice(
            'spherical',
            'topic.geom_coords_convert.system.spherical',
          ),
        ],
      ),
      TopicField(
        'r',
        labelKey: 'topic.geom_coords_convert.field.r.label',
        initial: '2',
        numeric: true,
      ),
      TopicField(
        'theta',
        labelKey: 'topic.geom_coords_convert.field.theta.label',
        initial: '60',
        numeric: true,
      ),
      TopicField(
        'z',
        labelKey: 'topic.geom_coords_convert.field.z.label',
        initial: '3',
        numeric: true,
      ),
      TopicField(
        'rho',
        labelKey: 'topic.geom_coords_convert.field.rho.label',
        initial: '2',
        numeric: true,
      ),
      TopicField(
        'phi',
        labelKey: 'topic.geom_coords_convert.field.phi.label',
        initial: '60',
        numeric: true,
      ),
    ],
    examples: [
      'polar (r, θ)  →  (x, y) and back',
      'cylindrical (r, θ, z)  →  dV = r dr dθ dz',
      'spherical (ρ, θ, φ)  →  dV = ρ² sin φ dρ dθ dφ',
    ],
  ),
  'geom_curve_2d_diff': TopicSpec(
    id: 'geom_curve_2d_diff',
    icon: Icons.timeline_rounded,
    scene: true,
    sceneMode: 'curve',
    profile: true,
    fields: [
      TopicField(
        'form',
        labelKey: 'topic.geom_curve_2d_diff.field.form.label',
        initial: 'parametric',
        choices: [
          TopicChoice('parametric', 'topic.geom_curve_2d_diff.form.parametric'),
          TopicChoice('explicit', 'topic.geom_curve_2d_diff.form.explicit'),
          TopicChoice('polar', 'topic.geom_curve_2d_diff.form.polar'),
        ],
      ),
      TopicField(
        'x',
        labelKey: 'topic.geom_curve_2d_diff.field.x.label',
        initial: 'cos(t)',
      ),
      TopicField(
        'y',
        labelKey: 'topic.geom_curve_2d_diff.field.y.label',
        initial: 'sin(t)',
      ),
      TopicField(
        'r',
        labelKey: 'topic.geom_curve_2d_diff.field.r.label',
        initial: '1+cos(t)',
      ),
      TopicField(
        'var',
        labelKey: 'topic.geom_curve_2d_diff.field.var.label',
        initial: 't',
      ),
      TopicField(
        'at',
        labelKey: 'topic.geom_curve_2d_diff.field.at.label',
        initial: '0',
      ),
    ],
    examples: [
      'circle r(t) = (cos t, sin t)  →  κ = 1',
      'parabola y = x²  →  κ(1) = 2/5^{3/2}',
      'cardioid r = 1 + cos θ  →  κ at θ = π/2',
    ],
  ),
  'geom_osculating_evolute': TopicSpec(
    id: 'geom_osculating_evolute',
    icon: Icons.blur_circular_rounded,
    scene: true,
    sceneMode: 'evolute',
    profile: true,
    fields: [
      TopicField(
        'form',
        labelKey: 'topic.geom_osculating_evolute.field.form.label',
        initial: 'parametric',
        choices: [
          TopicChoice(
            'parametric',
            'topic.geom_osculating_evolute.form.parametric',
          ),
          TopicChoice(
            'explicit',
            'topic.geom_osculating_evolute.form.explicit',
          ),
          TopicChoice('polar', 'topic.geom_osculating_evolute.form.polar'),
        ],
      ),
      TopicField(
        'x',
        labelKey: 'topic.geom_osculating_evolute.field.x.label',
        initial: 'cos(t)',
      ),
      TopicField(
        'y',
        labelKey: 'topic.geom_osculating_evolute.field.y.label',
        initial: 'sin(t)',
      ),
      TopicField(
        'r',
        labelKey: 'topic.geom_osculating_evolute.field.r.label',
        initial: '1+cos(t)',
      ),
      TopicField(
        'var',
        labelKey: 'topic.geom_osculating_evolute.field.var.label',
        initial: 't',
      ),
      TopicField(
        'at',
        labelKey: 'topic.geom_osculating_evolute.field.at.label',
        initial: '0',
      ),
    ],
    examples: [
      'circle  →  evolute collapses to the centre',
      'parabola y = x²  →  evolute and involute',
      'cardioid  →  osculating circle at θ = π/2',
    ],
  ),
  'geom_frenet_3d': TopicSpec(
    id: 'geom_frenet_3d',
    icon: Icons.threed_rotation_rounded,
    profile: true,
    fields: [
      TopicField(
        'x',
        labelKey: 'topic.geom_frenet_3d.field.x.label',
        initial: 'cos(t)',
      ),
      TopicField(
        'y',
        labelKey: 'topic.geom_frenet_3d.field.y.label',
        initial: 'sin(t)',
      ),
      TopicField(
        'z',
        labelKey: 'topic.geom_frenet_3d.field.z.label',
        initial: 't',
      ),
      TopicField(
        'var',
        labelKey: 'topic.geom_frenet_3d.field.var.label',
        initial: 't',
      ),
      TopicField(
        'at',
        labelKey: 'topic.geom_frenet_3d.field.at.label',
        initial: '0',
      ),
    ],
    examples: [
      'helix (cos t, sin t, t)  →  κ = τ = 1/2',
      'straight line  →  κ = 0, frame undefined',
      'planar curve  →  τ = 0',
    ],
  ),
  'geom_arc_reparam': TopicSpec(
    id: 'geom_arc_reparam',
    icon: Icons.straighten_rounded,
    fields: [
      TopicField(
        'x',
        labelKey: 'topic.geom_arc_reparam.field.x.label',
        initial: 'cos(t)',
      ),
      TopicField(
        'y',
        labelKey: 'topic.geom_arc_reparam.field.y.label',
        initial: 'sin(t)',
      ),
      TopicField(
        'z',
        labelKey: 'topic.geom_arc_reparam.field.z.label',
        initial: '0',
      ),
      TopicField(
        'var',
        labelKey: 'topic.geom_arc_reparam.field.var.label',
        initial: 't',
      ),
      TopicField(
        't0',
        labelKey: 'topic.geom_arc_reparam.field.t0.label',
        initial: '0',
      ),
      TopicField(
        't1',
        labelKey: 'topic.geom_arc_reparam.field.t1.label',
        initial: '2*pi',
      ),
    ],
    examples: [
      'circle  →  s = t',
      'helix  →  s = √2 t',
      'parabola  →  s(t) with asinh, inversion numeric',
    ],
  ),
  'geom_isoclines': TopicSpec(
    id: 'geom_isoclines',
    icon: Icons.grid_on_rounded,
    scene: true,
    sceneMode: 'isoclines',
    fields: [
      TopicField(
        'p',
        labelKey: 'topic.geom_isoclines.field.p.label',
        initial: '1',
      ),
      TopicField(
        'q',
        labelKey: 'topic.geom_isoclines.field.q.label',
        initial: 'y - x',
      ),
      TopicField(
        'f',
        labelKey: 'topic.geom_isoclines.field.f.label',
        initial: '',
      ),
      TopicField(
        'm',
        labelKey: 'topic.geom_isoclines.field.m.label',
        initial: '0,1,-1',
      ),
    ],
    examples: [
      'y′ = y − x  →  parallel isoclines',
      'y′ = x² + y²  →  concentric circles',
      'y′ = y² − x  →  parabolas',
    ],
  ),
  'geom_phase_geometry': TopicSpec(
    id: 'geom_phase_geometry',
    icon: Icons.scatter_plot_rounded,
    scene: true,
    sceneMode: 'phase',
    fields: [
      TopicField(
        'a',
        labelKey: 'topic.geom_phase_geometry.field.a.label',
        initial: '0',
      ),
      TopicField(
        'b',
        labelKey: 'topic.geom_phase_geometry.field.b.label',
        initial: '1',
      ),
      TopicField(
        'c',
        labelKey: 'topic.geom_phase_geometry.field.c.label',
        initial: '-1',
      ),
      TopicField(
        'd',
        labelKey: 'topic.geom_phase_geometry.field.d.label',
        initial: '0',
      ),
      TopicField(
        'f',
        labelKey: 'topic.geom_phase_geometry.field.f.label',
        initial: '',
      ),
      TopicField(
        'g',
        labelKey: 'topic.geom_phase_geometry.field.g.label',
        initial: '',
      ),
      TopicField(
        'x0',
        labelKey: 'topic.geom_phase_geometry.field.x0.label',
        initial: '0',
      ),
      TopicField(
        'y0',
        labelKey: 'topic.geom_phase_geometry.field.y0.label',
        initial: '0',
      ),
    ],
    examples: [
      'A = [[0, 1], [−1, 0]]  →  centre',
      'A = [[1, 0], [0, −1]]  →  saddle',
      'A = [[−1, 1], [0, −2]]  →  stable node',
    ],
  ),
  'geom_transform_2d': TopicSpec(
    id: 'geom_transform_2d',
    icon: Icons.transform_rounded,
    fields: [
      TopicField(
        'kind',
        labelKey: 'topic.geom_transform_2d.field.kind.label',
        initial: 'rotate',
        choices: [
          TopicChoice('matrix', 'topic.geom_transform_2d.kind.matrix'),
          TopicChoice('rotate', 'topic.geom_transform_2d.kind.rotate'),
          TopicChoice('scale', 'topic.geom_transform_2d.kind.scale'),
          TopicChoice('shear', 'topic.geom_transform_2d.kind.shear'),
          TopicChoice('translate', 'topic.geom_transform_2d.kind.translate'),
          TopicChoice('reflect', 'topic.geom_transform_2d.kind.reflect'),
        ],
      ),
      TopicField(
        'angle',
        labelKey: 'topic.geom_transform_2d.field.angle.label',
        initial: '90',
        numeric: true,
      ),
      TopicField(
        'a',
        labelKey: 'topic.geom_transform_2d.field.a.label',
        initial: '',
      ),
      TopicField(
        'b',
        labelKey: 'topic.geom_transform_2d.field.b.label',
        initial: '',
      ),
      TopicField(
        'c',
        labelKey: 'topic.geom_transform_2d.field.c.label',
        initial: '',
      ),
      TopicField(
        'd',
        labelKey: 'topic.geom_transform_2d.field.d.label',
        initial: '',
      ),
      TopicField(
        'sx',
        labelKey: 'topic.geom_transform_2d.field.sx.label',
        initial: '',
      ),
      TopicField(
        'sy',
        labelKey: 'topic.geom_transform_2d.field.sy.label',
        initial: '',
      ),
      TopicField(
        'kx',
        labelKey: 'topic.geom_transform_2d.field.kx.label',
        initial: '',
      ),
      TopicField(
        'ky',
        labelKey: 'topic.geom_transform_2d.field.ky.label',
        initial: '',
      ),
      TopicField(
        'axis',
        labelKey: 'topic.geom_transform_2d.field.axis.label',
        initial: '',
      ),
      TopicField(
        'tx',
        labelKey: 'topic.geom_transform_2d.field.tx.label',
        initial: '',
      ),
      TopicField(
        'ty',
        labelKey: 'topic.geom_transform_2d.field.ty.label',
        initial: '',
      ),
      TopicField(
        'px',
        labelKey: 'topic.geom_transform_2d.field.px.label',
        initial: '1',
      ),
      TopicField(
        'py',
        labelKey: 'topic.geom_transform_2d.field.py.label',
        initial: '2',
      ),
    ],
    examples: [
      'rotate 90° about the origin',
      'scale by (2, 3)',
      'reflect in the line y = x',
    ],
  ),
  'geom_transform_3d': TopicSpec(
    id: 'geom_transform_3d',
    icon: Icons.threed_rotation_rounded,
    fields: [
      TopicField(
        'kind',
        labelKey: 'topic.geom_transform_3d.field.kind.label',
        initial: 'axis_angle',
        choices: [
          TopicChoice('matrix', 'topic.geom_transform_3d.kind.matrix'),
          TopicChoice('axis_angle', 'topic.geom_transform_3d.kind.axis_angle'),
          TopicChoice('euler', 'topic.geom_transform_3d.kind.euler'),
          TopicChoice('quaternion', 'topic.geom_transform_3d.kind.quaternion'),
          TopicChoice('scale', 'topic.geom_transform_3d.kind.scale'),
          TopicChoice('reflect', 'topic.geom_transform_3d.kind.reflect'),
          TopicChoice('translate', 'topic.geom_transform_3d.kind.translate'),
        ],
      ),
      TopicField(
        'axis',
        labelKey: 'topic.geom_transform_3d.field.axis.label',
        initial: 'z',
      ),
      TopicField(
        'angle',
        labelKey: 'topic.geom_transform_3d.field.angle.label',
        initial: '90',
        numeric: true,
      ),
      TopicField(
        'm',
        labelKey: 'topic.geom_transform_3d.field.m.label',
        initial: '',
        matrix: true,
      ),
      TopicField(
        'order',
        labelKey: 'topic.geom_transform_3d.field.order.label',
        initial: '',
      ),
      TopicField(
        'yaw',
        labelKey: 'topic.geom_transform_3d.field.yaw.label',
        initial: '',
      ),
      TopicField(
        'pitch',
        labelKey: 'topic.geom_transform_3d.field.pitch.label',
        initial: '',
      ),
      TopicField(
        'roll',
        labelKey: 'topic.geom_transform_3d.field.roll.label',
        initial: '',
      ),
      TopicField(
        'qw',
        labelKey: 'topic.geom_transform_3d.field.qw.label',
        initial: '',
      ),
      TopicField(
        'qx',
        labelKey: 'topic.geom_transform_3d.field.qx.label',
        initial: '',
      ),
      TopicField(
        'qy',
        labelKey: 'topic.geom_transform_3d.field.qy.label',
        initial: '',
      ),
      TopicField(
        'qz',
        labelKey: 'topic.geom_transform_3d.field.qz.label',
        initial: '',
      ),
      TopicField(
        'sx',
        labelKey: 'topic.geom_transform_3d.field.sx.label',
        initial: '',
      ),
      TopicField(
        'sy',
        labelKey: 'topic.geom_transform_3d.field.sy.label',
        initial: '',
      ),
      TopicField(
        'sz',
        labelKey: 'topic.geom_transform_3d.field.sz.label',
        initial: '',
      ),
      TopicField(
        'tx',
        labelKey: 'topic.geom_transform_3d.field.tx.label',
        initial: '',
      ),
      TopicField(
        'ty',
        labelKey: 'topic.geom_transform_3d.field.ty.label',
        initial: '',
      ),
      TopicField(
        'tz',
        labelKey: 'topic.geom_transform_3d.field.tz.label',
        initial: '',
      ),
      TopicField(
        'px',
        labelKey: 'topic.geom_transform_3d.field.px.label',
        initial: '1',
      ),
      TopicField(
        'py',
        labelKey: 'topic.geom_transform_3d.field.py.label',
        initial: '2',
      ),
      TopicField(
        'pz',
        labelKey: 'topic.geom_transform_3d.field.pz.label',
        initial: '3',
      ),
    ],
    examples: [
      '90° about the z-axis',
      'Euler angles yaw–pitch–roll',
      'unit quaternion (w, x, y, z)',
    ],
  ),
  'geom_riemann_metric': TopicSpec(
    id: 'geom_riemann_metric',
    icon: Icons.public_rounded,
    fields: [
      _choiceFieldWithKey(
        'task',
        'all',
        _riemannTaskChoices,
        'topic.field.task',
      ),
      _textFieldWithKey('guu', '1', 'topic.geom_riemann_metric.field.guu'),
      _textFieldWithKey('guv', '0', 'topic.geom_riemann_metric.field.guv'),
      _textFieldWithKey(
        'gvv',
        'sin(u)^2',
        'topic.geom_riemann_metric.field.gvv',
      ),
      _textFieldWithKey('u0', '1', 'topic.geom_riemann_metric.field.u0'),
      _textFieldWithKey('v0', '0.5', 'topic.geom_riemann_metric.field.v0'),
    ],
    examples: [
      'unit sphere metric: K = 1',
      'Poincare half-plane: K = -1',
      'flat polar chart: K = 0',
    ],
  ),
  'geom_conic_properties': TopicSpec(
    id: 'geom_conic_properties',
    icon: Icons.architecture_rounded,
    fields: [
      _choiceFieldWithKey(
        'task',
        'elements',
        _conicPropertyChoices,
        'topic.field.task',
      ),
      _textFieldWithKey('a', '1', 'topic.field.a'),
      _textFieldWithKey('b', '0', 'topic.field.b'),
      _textFieldWithKey('c', '4', 'topic.field.c'),
      _textFieldWithKey('d', '0', 'topic.field.conic_d'),
      _textFieldWithKey('e', '0', 'topic.field.conic_e'),
      _textFieldWithKey('f', '-4', 'topic.field.conic_f'),
      _textFieldWithKey('px', '3', 'topic.field.point_x'),
      _textFieldWithKey('py', '0', 'topic.field.point_y'),
    ],
    examples: [
      'x^2/4 + y^2 = 1: e = 0.8660, latus rectum 1',
      'polar of (3, 0): 3x = 4',
      'tangents from (3, 0) touch at y = +-sqrt(5)/3',
    ],
  ),
  'geom_conic_classify': TopicSpec(
    id: 'geom_conic_classify',
    icon: Icons.adjust_rounded,
    fields: [
      TopicField(
        'a',
        labelKey: 'topic.geom_conic_classify.field.a.label',
        initial: '1',
      ),
      TopicField(
        'b',
        labelKey: 'topic.geom_conic_classify.field.b.label',
        initial: '0',
      ),
      TopicField(
        'c',
        labelKey: 'topic.geom_conic_classify.field.c.label',
        initial: '1',
      ),
      TopicField(
        'd',
        labelKey: 'topic.geom_conic_classify.field.d.label',
        initial: '-2',
      ),
      TopicField(
        'e',
        labelKey: 'topic.geom_conic_classify.field.e.label',
        initial: '0',
      ),
      TopicField(
        'f',
        labelKey: 'topic.geom_conic_classify.field.f.label',
        initial: '0',
      ),
    ],
    examples: [
      'x² + y² − 2x = 0  →  circle',
      'x² − y² = 1  →  hyperbola',
      'y² − x = 0  →  parabola',
    ],
  ),
  'geom_quadric_classify': TopicSpec(
    id: 'geom_quadric_classify',
    icon: Icons.blur_circular_rounded,
    fields: [
      TopicField(
        'a',
        labelKey: 'topic.geom_quadric_classify.field.a.label',
        initial: '1',
      ),
      TopicField(
        'b',
        labelKey: 'topic.geom_quadric_classify.field.b.label',
        initial: '1',
      ),
      TopicField(
        'c',
        labelKey: 'topic.geom_quadric_classify.field.c.label',
        initial: '1',
      ),
      TopicField(
        'd',
        labelKey: 'topic.geom_quadric_classify.field.d.label',
        initial: '0',
      ),
      TopicField(
        'e',
        labelKey: 'topic.geom_quadric_classify.field.e.label',
        initial: '0',
      ),
      TopicField(
        'f',
        labelKey: 'topic.geom_quadric_classify.field.f.label',
        initial: '0',
      ),
      TopicField(
        'g',
        labelKey: 'topic.geom_quadric_classify.field.g.label',
        initial: '0',
      ),
      TopicField(
        'h',
        labelKey: 'topic.geom_quadric_classify.field.h.label',
        initial: '0',
      ),
      TopicField(
        'i',
        labelKey: 'topic.geom_quadric_classify.field.i.label',
        initial: '0',
      ),
      TopicField(
        'j',
        labelKey: 'topic.geom_quadric_classify.field.j.label',
        initial: '-1',
      ),
    ],
    examples: [
      'x² + y² + z² = 1  →  ellipsoid',
      'x² + y² − z² = 1  →  one sheet',
      'x² + y² − z² = 0  →  cone',
    ],
  ),
  'geom_quadratic_form': TopicSpec(
    id: 'geom_quadratic_form',
    icon: Icons.grid_4x4_rounded,
    fields: [
      TopicField(
        'n',
        labelKey: 'topic.geom_quadratic_form.field.n.label',
        initial: '2',
        numeric: true,
      ),
      TopicField(
        'm',
        labelKey: 'topic.geom_quadratic_form.field.m.label',
        initial: '1, 2; 2, 1',
        matrix: true,
      ),
    ],
    examples: [
      '[[1, 2], [2, 1]]  →  indefinite',
      'diag(1, 2, 3)  →  positive definite',
      '[[0, 1], [1, 0]]  →  indefinite',
    ],
  ),
  'geom_least_squares_fit': TopicSpec(
    id: 'geom_least_squares_fit',
    icon: Icons.show_chart_rounded,
    fields: [
      TopicField(
        'xs',
        labelKey: 'topic.geom_least_squares_fit.field.xs.label',
        initial: '0, 1, 2, 3',
      ),
      TopicField(
        'ys',
        labelKey: 'topic.geom_least_squares_fit.field.ys.label',
        initial: '1, 3, 2, 5',
      ),
      TopicField(
        'degree',
        labelKey: 'topic.geom_least_squares_fit.field.degree.label',
        initial: '1',
        numeric: true,
      ),
    ],
    examples: [
      'line through (0, 1), (1, 3), (2, 2), (3, 5)',
      'exact quadratic through four points',
      'degree 3 with too few points  →  refused',
    ],
  ),
  'geom_surface_tangent': TopicSpec(
    id: 'geom_surface_tangent',
    icon: Icons.architecture_rounded,
    fields: [
      TopicField(
        'form',
        labelKey: 'topic.geom_surface_tangent.field.form.label',
        initial: 'parametric',
        choices: [
          TopicChoice(
            'parametric',
            'topic.geom_surface_tangent.form.parametric',
          ),
          TopicChoice('graph', 'topic.geom_surface_tangent.form.graph'),
        ],
      ),
      TopicField(
        'x',
        labelKey: 'topic.geom_surface_tangent.field.x.label',
        initial: 'sin(u)*cos(v)',
      ),
      TopicField(
        'y',
        labelKey: 'topic.geom_surface_tangent.field.y.label',
        initial: 'sin(u)*sin(v)',
      ),
      TopicField(
        'z',
        labelKey: 'topic.geom_surface_tangent.field.z.label',
        initial: 'cos(u)',
      ),
      TopicField(
        'f',
        labelKey: 'topic.geom_surface_tangent.field.f.label',
        initial: 'x^2 + y^2',
      ),
      TopicField(
        'u0',
        labelKey: 'topic.geom_surface_tangent.field.u0.label',
        initial: 'pi/2',
      ),
      TopicField(
        'v0',
        labelKey: 'topic.geom_surface_tangent.field.v0.label',
        initial: '0',
      ),
    ],
    examples: [
      'unit sphere at (π/2, 0)',
      'z = x² + y² at (1, 0)',
      'normal and tangent plane',
    ],
  ),
  'geom_first_fundamental': TopicSpec(
    id: 'geom_first_fundamental',
    icon: Icons.straighten_rounded,
    fields: [
      TopicField(
        'form',
        labelKey: 'topic.geom_first_fundamental.field.form.label',
        initial: 'parametric',
        choices: [
          TopicChoice(
            'parametric',
            'topic.geom_first_fundamental.form.parametric',
          ),
          TopicChoice('graph', 'topic.geom_first_fundamental.form.graph'),
        ],
      ),
      TopicField(
        'x',
        labelKey: 'topic.geom_first_fundamental.field.x.label',
        initial: 'sin(u)*cos(v)',
      ),
      TopicField(
        'y',
        labelKey: 'topic.geom_first_fundamental.field.y.label',
        initial: 'sin(u)*sin(v)',
      ),
      TopicField(
        'z',
        labelKey: 'topic.geom_first_fundamental.field.z.label',
        initial: 'cos(u)',
      ),
      TopicField(
        'f',
        labelKey: 'topic.geom_first_fundamental.field.f.label',
        initial: 'x^2 + y^2',
      ),
      TopicField(
        'u0',
        labelKey: 'topic.geom_first_fundamental.field.u0.label',
        initial: 'pi/2',
      ),
      TopicField(
        'v0',
        labelKey: 'topic.geom_first_fundamental.field.v0.label',
        initial: '0',
      ),
    ],
    examples: [
      'E, F, G of the unit sphere',
      'line element and area element',
      'angle between the parameter curves',
    ],
  ),
  'geom_second_fundamental': TopicSpec(
    id: 'geom_second_fundamental',
    icon: Icons.layers_rounded,
    fields: [
      TopicField(
        'form',
        labelKey: 'topic.geom_second_fundamental.field.form.label',
        initial: 'parametric',
        choices: [
          TopicChoice(
            'parametric',
            'topic.geom_second_fundamental.form.parametric',
          ),
          TopicChoice('graph', 'topic.geom_second_fundamental.form.graph'),
        ],
      ),
      TopicField(
        'x',
        labelKey: 'topic.geom_second_fundamental.field.x.label',
        initial: 'sin(u)*cos(v)',
      ),
      TopicField(
        'y',
        labelKey: 'topic.geom_second_fundamental.field.y.label',
        initial: 'sin(u)*sin(v)',
      ),
      TopicField(
        'z',
        labelKey: 'topic.geom_second_fundamental.field.z.label',
        initial: 'cos(u)',
      ),
      TopicField(
        'f',
        labelKey: 'topic.geom_second_fundamental.field.f.label',
        initial: 'x^2 + y^2',
      ),
      TopicField(
        'u0',
        labelKey: 'topic.geom_second_fundamental.field.u0.label',
        initial: 'pi/2',
      ),
      TopicField(
        'v0',
        labelKey: 'topic.geom_second_fundamental.field.v0.label',
        initial: '0',
      ),
    ],
    examples: [
      'e, f, g of the unit sphere',
      'Weingarten map',
      'mixed partials agree',
    ],
  ),
  'geom_surface_curvature': TopicSpec(
    id: 'geom_surface_curvature',
    icon: Icons.blur_on_rounded,
    fields: [
      TopicField(
        'form',
        labelKey: 'topic.geom_surface_curvature.field.form.label',
        initial: 'parametric',
        choices: [
          TopicChoice(
            'parametric',
            'topic.geom_surface_curvature.form.parametric',
          ),
          TopicChoice('graph', 'topic.geom_surface_curvature.form.graph'),
        ],
      ),
      TopicField(
        'x',
        labelKey: 'topic.geom_surface_curvature.field.x.label',
        initial: 'sin(u)*cos(v)',
      ),
      TopicField(
        'y',
        labelKey: 'topic.geom_surface_curvature.field.y.label',
        initial: 'sin(u)*sin(v)',
      ),
      TopicField(
        'z',
        labelKey: 'topic.geom_surface_curvature.field.z.label',
        initial: 'cos(u)',
      ),
      TopicField(
        'f',
        labelKey: 'topic.geom_surface_curvature.field.f.label',
        initial: 'x^2 + y^2',
      ),
      TopicField(
        'u0',
        labelKey: 'topic.geom_surface_curvature.field.u0.label',
        initial: 'pi/2',
      ),
      TopicField(
        'v0',
        labelKey: 'topic.geom_surface_curvature.field.v0.label',
        initial: '0',
      ),
    ],
    examples: [
      'unit sphere  →  K = 1, H = −1',
      'saddle z = x² − y²  →  K < 0',
      'cylinder  →  parabolic',
    ],
  ),
  'geom_surface_curves': TopicSpec(
    id: 'geom_surface_curves',
    icon: Icons.gesture_rounded,
    fields: [
      TopicField(
        'form',
        labelKey: 'topic.geom_surface_curves.field.form.label',
        initial: 'parametric',
        choices: [
          TopicChoice(
            'parametric',
            'topic.geom_surface_curves.form.parametric',
          ),
          TopicChoice('graph', 'topic.geom_surface_curves.form.graph'),
        ],
      ),
      TopicField(
        'x',
        labelKey: 'topic.geom_surface_curves.field.x.label',
        initial: 'sin(u)*cos(v)',
      ),
      TopicField(
        'y',
        labelKey: 'topic.geom_surface_curves.field.y.label',
        initial: 'sin(u)*sin(v)',
      ),
      TopicField(
        'z',
        labelKey: 'topic.geom_surface_curves.field.z.label',
        initial: 'cos(u)',
      ),
      TopicField(
        'f',
        labelKey: 'topic.geom_surface_curves.field.f.label',
        initial: 'x^2 + y^2',
      ),
      TopicField(
        'u0',
        labelKey: 'topic.geom_surface_curves.field.u0.label',
        initial: 'pi/2',
      ),
      TopicField(
        'v0',
        labelKey: 'topic.geom_surface_curves.field.v0.label',
        initial: '0',
      ),
      TopicField(
        'theta',
        labelKey: 'topic.geom_surface_curves.field.theta.label',
        initial: '0',
        numeric: true,
      ),
    ],
    examples: [
      'normal section at 0°',
      'principal curvatures',
      'asymptotic directions of a saddle',
    ],
  ),
  'geom_christoffel': TopicSpec(
    id: 'geom_christoffel',
    icon: Icons.grid_on_rounded,
    fields: [
      TopicField(
        'form',
        labelKey: 'topic.geom_christoffel.field.form.label',
        initial: 'parametric',
        choices: [
          TopicChoice('parametric', 'topic.geom_christoffel.form.parametric'),
          TopicChoice('graph', 'topic.geom_christoffel.form.graph'),
        ],
      ),
      TopicField(
        'x',
        labelKey: 'topic.geom_christoffel.field.x.label',
        initial: 'sin(u)*cos(v)',
      ),
      TopicField(
        'y',
        labelKey: 'topic.geom_christoffel.field.y.label',
        initial: 'sin(u)*sin(v)',
      ),
      TopicField(
        'z',
        labelKey: 'topic.geom_christoffel.field.z.label',
        initial: 'cos(u)',
      ),
      TopicField(
        'f',
        labelKey: 'topic.geom_christoffel.field.f.label',
        initial: 'x^2 + y^2',
      ),
      TopicField(
        'u0',
        labelKey: 'topic.geom_christoffel.field.u0.label',
        initial: 'pi/2',
      ),
      TopicField(
        'v0',
        labelKey: 'topic.geom_christoffel.field.v0.label',
        initial: '0',
      ),
    ],
    examples: [
      'six symbols of the unit sphere',
      'metric compatibility',
      'paraboloid symbols',
    ],
  ),
  'geom_geodesics': TopicSpec(
    id: 'geom_geodesics',
    icon: Icons.route_rounded,
    fields: [
      TopicField(
        'form',
        labelKey: 'topic.geom_geodesics.field.form.label',
        initial: 'parametric',
        choices: [
          TopicChoice('parametric', 'topic.geom_geodesics.form.parametric'),
          TopicChoice('graph', 'topic.geom_geodesics.form.graph'),
        ],
      ),
      TopicField(
        'x',
        labelKey: 'topic.geom_geodesics.field.x.label',
        initial: 'sin(u)*cos(v)',
      ),
      TopicField(
        'y',
        labelKey: 'topic.geom_geodesics.field.y.label',
        initial: 'sin(u)*sin(v)',
      ),
      TopicField(
        'z',
        labelKey: 'topic.geom_geodesics.field.z.label',
        initial: 'cos(u)',
      ),
      TopicField(
        'f',
        labelKey: 'topic.geom_geodesics.field.f.label',
        initial: 'x^2 + y^2',
      ),
      TopicField(
        'u0',
        labelKey: 'topic.geom_geodesics.field.u0.label',
        initial: 'pi/2',
      ),
      TopicField(
        'v0',
        labelKey: 'topic.geom_geodesics.field.v0.label',
        initial: '0',
      ),
      TopicField(
        'theta',
        labelKey: 'topic.geom_geodesics.field.theta.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'speed',
        labelKey: 'topic.geom_geodesics.field.speed.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'tmax',
        labelKey: 'topic.geom_geodesics.field.tmax.label',
        initial: '3',
        numeric: true,
      ),
      TopicField(
        'steps',
        labelKey: 'topic.geom_geodesics.field.steps.label',
        initial: '60',
        numeric: true,
      ),
    ],
    examples: [
      'great circle on the sphere',
      'helix on the cylinder',
      'constant-speed numeric path',
    ],
  ),
  'geom_global_surface': TopicSpec(
    id: 'geom_global_surface',
    icon: Icons.travel_explore_rounded,
    fields: [
      TopicField(
        'case',
        labelKey: 'topic.geom_global_surface.field.case.label',
        initial: 'gauss_bonnet',
        choices: [
          TopicChoice(
            'gauss_bonnet',
            'topic.geom_global_surface.case.gauss_bonnet',
          ),
          TopicChoice(
            'parallel_transport',
            'topic.geom_global_surface.case.parallel_transport',
          ),
          TopicChoice(
            'minimal_surface',
            'topic.geom_global_surface.case.minimal_surface',
          ),
        ],
      ),
      TopicField(
        'form',
        labelKey: 'topic.geom_global_surface.field.form.label',
        initial: 'parametric',
        choices: [
          TopicChoice(
            'parametric',
            'topic.geom_global_surface.form.parametric',
          ),
          TopicChoice('graph', 'topic.geom_global_surface.form.graph'),
        ],
      ),
      TopicField(
        'x',
        labelKey: 'topic.geom_global_surface.field.x.label',
        initial: 'sin(u)*cos(v)',
      ),
      TopicField(
        'y',
        labelKey: 'topic.geom_global_surface.field.y.label',
        initial: 'sin(u)*sin(v)',
      ),
      TopicField(
        'z',
        labelKey: 'topic.geom_global_surface.field.z.label',
        initial: 'cos(u)',
      ),
      TopicField(
        'f',
        labelKey: 'topic.geom_global_surface.field.f.label',
        initial: 'x^2 + y^2',
      ),
      TopicField(
        'u1',
        labelKey: 'topic.geom_global_surface.field.u1.label',
        initial: '0',
      ),
      TopicField(
        'u2',
        labelKey: 'topic.geom_global_surface.field.u2.label',
        initial: 'pi',
      ),
      TopicField(
        'v1',
        labelKey: 'topic.geom_global_surface.field.v1.label',
        initial: '0',
      ),
      TopicField(
        'v2',
        labelKey: 'topic.geom_global_surface.field.v2.label',
        initial: '2*pi',
      ),
      TopicField(
        'chi',
        labelKey: 'topic.geom_global_surface.field.chi.label',
        initial: '2',
        numeric: true,
      ),
      TopicField(
        'samples',
        labelKey: 'topic.geom_global_surface.field.samples.label',
        initial: '64',
        numeric: true,
      ),
      TopicField(
        'curve_u',
        labelKey: 'topic.geom_global_surface.field.curve_u.label',
        initial: 'pi/3',
      ),
      TopicField(
        'curve_v',
        labelKey: 'topic.geom_global_surface.field.curve_v.label',
        initial: 't',
      ),
      TopicField(
        't0',
        labelKey: 'topic.geom_global_surface.field.t0.label',
        initial: '0',
      ),
      TopicField(
        't1',
        labelKey: 'topic.geom_global_surface.field.t1.label',
        initial: '2*pi',
      ),
      TopicField(
        'vector_u',
        labelKey: 'topic.geom_global_surface.field.vector_u.label',
        initial: '0',
      ),
      TopicField(
        'vector_v',
        labelKey: 'topic.geom_global_surface.field.vector_v.label',
        initial: '1',
      ),
      TopicField(
        'steps',
        labelKey: 'topic.geom_global_surface.field.steps.label',
        initial: '480',
        numeric: true,
      ),
    ],
    examples: [
      'unit sphere  →  total curvature 4π',
      'torus  →  total curvature 0',
      'latitude circle  →  holonomy = solid angle',
      'catenoid  →  H = 0',
    ],
  ),
  'geom_projective_2d': TopicSpec(
    id: 'geom_projective_2d',
    icon: Icons.filter_center_focus_rounded,
    fields: [
      TopicField(
        'case',
        labelKey: 'topic.geom_projective_2d.field.case.label',
        initial: 'homography',
        choices: [
          TopicChoice('homography', 'topic.geom_projective_2d.case.homography'),
          TopicChoice('duality', 'topic.geom_projective_2d.case.duality'),
        ],
      ),
      TopicField(
        'givens',
        labelKey: 'topic.geom_projective_2d.field.givens.label',
        initial: 'matrix',
        choices: [
          TopicChoice('matrix', 'topic.geom_projective_2d.givens.matrix'),
          TopicChoice(
            'correspondences',
            'topic.geom_projective_2d.givens.correspondences',
          ),
        ],
      ),
      TopicField(
        'conic',
        labelKey: 'topic.geom_projective_2d.field.conic.label',
        initial: '1, 0, 0; 0, 1, 0; 0, 0, -1',
        matrix: true,
      ),
      TopicField(
        'h',
        labelKey: 'topic.geom_projective_2d.field.h.label',
        initial: '1, 0, 0; 0, 1, 0; 1, 0, 1',
        matrix: true,
      ),
      TopicField(
        'src',
        labelKey: 'topic.geom_projective_2d.field.src.label',
        initial: '0,0; 1,0; 1,1; 0,1',
      ),
      TopicField(
        'dst',
        labelKey: 'topic.geom_projective_2d.field.dst.label',
        initial: '0,0; 2,0; 3,2; 0,1',
      ),
      TopicField(
        'p',
        labelKey: 'topic.geom_projective_2d.field.p.label',
        initial: '0, 1',
      ),
      TopicField(
        'line',
        labelKey: 'topic.geom_projective_2d.field.line.label',
        initial: '1, 0, 0',
      ),
      TopicField(
        'points',
        labelKey: 'topic.geom_projective_2d.field.points.label',
        initial: '0,0; 1,0; 2,0; 4,0',
      ),
    ],
    examples: [
      'point and line images under a homography',
      'cross ratio of four collinear points',
      'incidence is preserved',
    ],
  ),
  'geom_barycentric': TopicSpec(
    id: 'geom_barycentric',
    icon: Icons.pie_chart_outline_rounded,
    fields: [
      TopicField(
        'case',
        labelKey: 'topic.geom_barycentric.field.case.label',
        initial: 'point',
        choices: [
          TopicChoice('point', 'topic.geom_barycentric.case.point'),
          TopicChoice('weights', 'topic.geom_barycentric.case.weights'),
          TopicChoice('trilinear', 'topic.geom_barycentric.case.trilinear'),
        ],
      ),
      TopicField(
        'a',
        labelKey: 'topic.geom_barycentric.field.a.label',
        initial: '0, 0',
      ),
      TopicField(
        'b',
        labelKey: 'topic.geom_barycentric.field.b.label',
        initial: '1, 0',
      ),
      TopicField(
        'c',
        labelKey: 'topic.geom_barycentric.field.c.label',
        initial: '0, 1',
      ),
      TopicField(
        'p',
        labelKey: 'topic.geom_barycentric.field.p.label',
        initial: '1/4, 1/4',
      ),
      TopicField(
        'weights',
        labelKey: 'topic.geom_barycentric.field.weights.label',
        initial: '1/3, 1/3, 1/3',
      ),
      TopicField(
        'tri',
        labelKey: 'topic.geom_barycentric.field.tri.label',
        initial: '1, 1, 1',
      ),
    ],
    examples: [
      'centroid of the reference triangle',
      'point on an edge',
      'trilinears 1 : 1 : 1 give the incenter',
    ],
  ),
  'geom_resultant_elim': TopicSpec(
    id: 'geom_resultant_elim',
    icon: Icons.functions_rounded,
    fields: [
      TopicField(
        'case',
        labelKey: 'topic.geom_resultant_elim.field.case.label',
        initial: 'resultant',
        choices: [
          TopicChoice('resultant', 'topic.geom_resultant_elim.case.resultant'),
          TopicChoice(
            'implicitize',
            'topic.geom_resultant_elim.case.implicitize',
          ),
        ],
      ),
      TopicField(
        'var',
        labelKey: 'topic.geom_resultant_elim.field.var.label',
        initial: 'x',
      ),
      TopicField(
        'param',
        labelKey: 'topic.geom_resultant_elim.field.param.label',
        initial: 't',
      ),
      TopicField(
        'x_expr',
        labelKey: 'topic.geom_resultant_elim.field.x_expr.label',
        initial: 't',
      ),
      TopicField(
        'y_expr',
        labelKey: 'topic.geom_resultant_elim.field.y_expr.label',
        initial: 't^2',
      ),
      TopicField(
        'p',
        labelKey: 'topic.geom_resultant_elim.field.p.label',
        initial: 'x^2 - 1',
      ),
      TopicField(
        'q',
        labelKey: 'topic.geom_resultant_elim.field.q.label',
        initial: 'x - 2',
      ),
    ],
    examples: [
      'Res(x² − 1, x − 2) = 3',
      'a shared root gives Res = 0',
      'eliminate x from x² + y and x + 1',
    ],
  ),
  'geom_bezier_spline': TopicSpec(
    id: 'geom_bezier_spline',
    icon: Icons.draw_rounded,
    fields: [
      TopicField(
        'points',
        labelKey: 'topic.geom_bezier_spline.field.points.label',
        initial: '0,0; 1,2; 2,2; 3,0',
      ),
      TopicField(
        't',
        labelKey: 'topic.geom_bezier_spline.field.t.label',
        initial: '1/2',
      ),
      _numField('degree', ''),
      _textField('knots', ''),
      _textField('weights', ''),
      _numField('insert', ''),
    ],
    chart: 'spline',
    examples: [
      'cubic Bézier and its derivative',
      'de Casteljau subdivision',
      'numeric arc length',
      'quadratic B-spline with a knot',
      'rational NURBS weights',
      'knot insertion and degree elevation',
    ],
  ),
  'geom_voronoi_delaunay': TopicSpec(
    id: 'geom_voronoi_delaunay',
    icon: Icons.hub_rounded,
    fields: [
      TopicField(
        'points',
        labelKey: 'topic.geom_voronoi_delaunay.field.points.label',
        initial: '0,0; 1,0; 1,1; 0,1',
      ),
    ],
    examples: [
      'Delaunay triangulation of a square',
      'Voronoi vertices are circumcentres',
      'Euler formula T = 2n − 2 − h',
    ],
  ),
  'geom_polygon_clip': TopicSpec(
    id: 'geom_polygon_clip',
    icon: Icons.crop_rounded,
    fields: [
      TopicField(
        'subject',
        labelKey: 'topic.geom_polygon_clip.field.subject.label',
        initial: '0,0; 4,0; 4,4; 0,4',
      ),
      TopicField(
        'window',
        labelKey: 'topic.geom_polygon_clip.field.window.label',
        initial: '1,1; 3,1; 3,3; 1,3',
      ),
    ],
    examples: [
      'clip a square to a smaller window',
      'a triangle cut by a square window',
      'a concave subject polygon',
    ],
  ),
  'geom_convex_hull': TopicSpec(
    id: 'geom_convex_hull',
    icon: Icons.scatter_plot_rounded,
    fields: [
      TopicField(
        'points',
        labelKey: 'topic.geom_convex_hull.field.points.label',
        initial: '0,0; 4,0; 4,4; 0,4; 2,2',
      ),
    ],
    examples: [
      'hull of a square with a centre point',
      'collinear points give a segment',
      'duplicate points are removed',
    ],
  ),
  'geom_mesh_simplify': TopicSpec(
    id: 'geom_mesh_simplify',
    icon: Icons.deblur_rounded,
    fields: [
      TopicField(
        'vertices',
        labelKey: 'topic.geom_mesh_simplify.field.vertices.label',
        initial:
            '-1,-1,-1; 1,-1,-1; 1,1,-1; -1,1,-1; '
            '-1,-1,1; 1,-1,1; 1,1,1; -1,1,1',
      ),
      TopicField(
        'faces',
        labelKey: 'topic.geom_mesh_simplify.field.faces.label',
        initial:
            '1,3,2; 1,4,3; 5,6,7; 5,7,8; 1,2,6; 1,6,5; '
            '4,7,3; 4,8,7; 1,5,8; 1,8,4; 2,3,7; 2,7,6',
      ),
      TopicField(
        'target',
        labelKey: 'topic.geom_mesh_simplify.field.target.label',
        initial: '8',
        numeric: true,
      ),
    ],
    examples: [
      'simplify a triangulated cube',
      'target face count eight',
      'closed mesh with quadric error',
    ],
  ),

  'discrete_combinations': TopicSpec(
    id: 'discrete_combinations',
    icon: Icons.calculate_rounded,
    fields: [_numField('n', '10'), _numField('k', '3')],
    examples: ['C(10, 3) = 120'],
  ),
  'discrete_permutations': TopicSpec(
    id: 'discrete_permutations',
    icon: Icons.swap_horiz_rounded,
    fields: [_numField('n', '10'), _numField('r', '3')],
    examples: ['P(10, 3) = 720'],
  ),
  'discrete_derangements': TopicSpec(
    id: 'discrete_derangements',
    icon: Icons.shuffle_rounded,
    fields: [_numField('n', '5')],
    examples: ['!5 = 44'],
  ),
  'discrete_stirling': TopicSpec(
    id: 'discrete_stirling',
    icon: Icons.account_tree_rounded,
    fields: [
      _numField('n', '6'),
      _numField('k', '3'),
      _choiceField('kind', 'second', _stirlingKindChoices),
    ],
    examples: ['S(6, 3) = 90'],
  ),
  'discrete_bell': TopicSpec(
    id: 'discrete_bell',
    icon: Icons.bubble_chart_rounded,
    fields: [_numField('n', '8')],
    examples: ['B(8) = 4140'],
  ),
  'discrete_catalan': TopicSpec(
    id: 'discrete_catalan',
    icon: Icons.polyline_rounded,
    fields: [_numField('n', '8')],
    examples: ['C₈ = 1430'],
  ),
  'discrete_partitions': TopicSpec(
    id: 'discrete_partitions',
    icon: Icons.grid_view_rounded,
    fields: [
      _numField('n', '20'),
      _choiceField('restriction', 'none', _partitionRestrictionChoices),
      _numField('k', '3'),
    ],
    examples: ['p(20) = 627', 'q(20) = 64'],
  ),
  'discrete_recurrence': TopicSpec(
    id: 'discrete_recurrence',
    icon: Icons.repeat_rounded,
    fields: [
      _choiceField('task', 'linear', _recurrenceTaskChoices),
      _textFieldWithKey('coeffs', '1,1', 'ui.coefficients'),
      _textField('initials', '0,1'),
      _numField('index', '10'),
      _textField('a', '2'),
      _textField('b', '2'),
      _textField('p', '1'),
      _numField('log_power', '0'),
    ],
    examples: [
      'Fibonacci, n = 10 → 55',
      'Master: 2T(n/2) + n → Θ(n log n)',
      'Akra–Bazzi: a = 2, b = 1/2 → Θ(n log n)',
    ],
  ),
  'discrete_crt': TopicSpec(
    id: 'discrete_crt',
    icon: Icons.rule_rounded,
    fields: [_textField('moduli', '3,5,7'), _textField('residues', '2,3,2')],
    examples: ['x ≡ 23 (mod 105)'],
  ),
  'discrete_modinv': TopicSpec(
    id: 'discrete_modinv',
    icon: Icons.lock_rounded,
    fields: [_numField('a', '3'), _numField('m', '11')],
    examples: ['3⁻¹ ≡ 4 (mod 11)'],
  ),
  'discrete_boolean': TopicSpec(
    id: 'discrete_boolean',
    icon: Icons.toggle_on_rounded,
    fields: [_textField('formula', 'p & (q | !p)')],
    examples: ['p & (q | !p)'],
  ),
  'discrete_graph_paths': TopicSpec(
    id: 'discrete_graph_paths',
    icon: Icons.route_rounded,
    fields: [
      _numField('n', '4'),
      _textField('edges', '0-1:1,1-2:1,2-3:1,0-2:4'),
      _numField('source', '0'),
      _numField('sink', '3'),
      _choiceField('task', 'shortest', _graphTaskChoices),
    ],
    chart: 'graph',
    examples: [
      'shortest 0 → 3 = 3',
      'MST: Kruskal or Prim = 3',
      'DFS order of a DAG: 0, 1, 2, 3',
    ],
  ),
  'discrete_graph_structure': TopicSpec(
    id: 'discrete_graph_structure',
    icon: Icons.hub_rounded,
    fields: [
      _numField('n', '4'),
      _textField('edges', '0-1,1-2,2-3,3-0'),
      _choiceField('task', 'connectivity', _structTaskChoices),
    ],
    chart: 'graph',
    examples: ['a square is connected'],
  ),
  'discrete_isprime': TopicSpec(
    id: 'discrete_isprime',
    icon: Icons.verified_rounded,
    fields: [_numField('n', '97')],
    examples: ['97 is prime'],
  ),
  'discrete_factorize': TopicSpec(
    id: 'discrete_factorize',
    icon: Icons.call_split_rounded,
    fields: [_numField('n', '360')],
    examples: ['360 = 2³ · 3² · 5'],
  ),
  'discrete_phi': TopicSpec(
    id: 'discrete_phi',
    icon: Icons.percent_rounded,
    fields: [_numField('n', '36')],
    examples: ['φ(36) = 12'],
  ),
  'discrete_gcd': TopicSpec(
    id: 'discrete_gcd',
    icon: Icons.sync_alt_rounded,
    fields: [_numField('a', '48'), _numField('b', '18'), _numField('c', '6')],
    examples: ['gcd(48, 18) = 6, 48x + 18y = 6'],
  ),
  'discrete_genfunc': TopicSpec(
    id: 'discrete_genfunc',
    icon: Icons.functions_rounded,
    fields: [
      _choiceField('task', 'recurrence', _genfuncTaskChoices),
      _textFieldWithKey('coeffs', '1,1', 'ui.coefficients'),
      _textField('initials', '0,1'),
      _numField('index', '10'),
      _textField('num', '1'),
      _textField('den', '1,-3,2'),
      _textField('seq', '1,1,1'),
      _textField('seq2', '1,1'),
      _choiceField('kind', 'ogf', _genfuncKindChoices),
    ],
    examples: [
      'Fibonacci: 1/(1 - x - x^2) → 55',
      '1/(1 - 3x + 2x^2) → 2^{n+1} - 1',
      'Convolution 1,1,1 * 1,1 → 1, 2, 2, 1',
    ],
  ),
  'discrete_group': TopicSpec(
    id: 'discrete_group',
    icon: Icons.groups_rounded,
    fields: [
      _choiceField('task', 'cayley', _groupTaskChoices),
      _choiceField('family', 'zn', _groupFamilyChoices),
      _numField('n', '4'),
      _textField('perm', '(1 2 3)'),
      _textField('perm2', '(1 2)'),
      _textField('gens', '2'),
      _textFieldWithKey('table', '0,1;1,0', 'topic.field.cayley'),
    ],
    examples: [
      'Z_4: cyclic, generated by 1',
      'S_3: six elements, non-abelian',
      'Subgroup <2> in Z_8 has index 2',
    ],
  ),
  'discrete_relation': TopicSpec(
    id: 'discrete_relation',
    icon: Icons.account_tree_outlined,
    fields: [
      TopicField(
        'matrix',
        labelKey: 'topic.field.relation',
        initial: '1,0;0,1',
        matrix: true,
      ),
    ],
    examples: ['the diagonal relation is an equivalence'],
  ),
  'prob_bayes': TopicSpec(
    id: 'prob_bayes',
    icon: Icons.call_split_rounded,
    fields: [
      _textField('priors', '1/2,1/3,1/6'),
      _textField('likelihoods', '1/5,1/4,1/2'),
      _textField('evidence', ''),
    ],
    examples: ['three hypotheses'],
  ),
  'prob_total': TopicSpec(
    id: 'prob_total',
    icon: Icons.merge_type_rounded,
    fields: [
      _textField('priors', '1/2,1/3,1/6'),
      _textField('likelihoods', '1/5,1/4,1/2'),
      _textField('evidence', ''),
    ],
    examples: ['P(E) = 4/15'],
  ),
  'prob_binomial': TopicSpec(
    id: 'prob_binomial',
    icon: Icons.bar_chart_rounded,
    fields: [
      _numField('n', '10'),
      _numField('k', '5'),
      _textField('p', '1/2'),
      _choiceField('kind', 'pmf', _binomialPoissonChoices),
      _choiceField('correction', 'true', _correctionChoices),
      _choiceField('tail', 'lower', _tailChoices),
    ],
    chart: 'discrete',
    chartFamily: 'binomial',
    examples: ['Binomial(10, ½) at 5'],
  ),
  'prob_geometric': TopicSpec(
    id: 'prob_geometric',
    icon: Icons.stairs_rounded,
    fields: [
      _numField('k', '5'),
      _textField('p', '1/3'),
      _choiceField('kind', 'pmf', _pmfCdfChoices),
    ],
    chart: 'discrete',
    chartFamily: 'geometric',
    examples: ['Geometric(⅓) at 5'],
  ),
  'prob_negbinom': TopicSpec(
    id: 'prob_negbinom',
    icon: Icons.repeat_on_rounded,
    fields: [
      _numField('failures', '4'),
      _numField('successes', '2'),
      _textField('p', '1/2'),
      _choiceField('kind', 'pmf', _pmfCdfChoices),
    ],
    chart: 'discrete',
    chartFamily: 'negbinom',
    examples: ['4 failures before 2 successes'],
  ),
  'prob_hypergeometric': TopicSpec(
    id: 'prob_hypergeometric',
    icon: Icons.inventory_2_rounded,
    fields: [
      _numField('population', '50'),
      _numField('successes', '10'),
      _numField('draws', '5'),
      _numField('k', '2'),
      _choiceField('kind', 'pmf', _pmfCdfChoices),
    ],
    chart: 'discrete',
    chartFamily: 'hypergeometric',
    examples: ['N = 50, K = 10, n = 5, k = 2'],
  ),
  'prob_poisson': TopicSpec(
    id: 'prob_poisson',
    icon: Icons.scatter_plot_rounded,
    fields: [
      _numField('k', '3'),
      _numField('lambda', '2.5'),
      _choiceField('kind', 'pmf', _binomialPoissonChoices),
      _choiceField('correction', 'true', _correctionChoices),
      _choiceField('tail', 'lower', _tailChoices),
    ],
    chart: 'discrete',
    chartFamily: 'poisson',
    examples: ['Poisson(2.5) at 3'],
  ),
  'prob_normal': TopicSpec(
    id: 'prob_normal',
    icon: Icons.ssid_chart_rounded,
    fields: [
      _textField('x', '1'),
      _numField('mu', '0'),
      _numField('sigma', '1'),
      _choiceField('kind', 'cdf', _normalKindChoices),
      _numField('lower', ''),
      _numField('upper', ''),
      _numField('t', ''),
    ],
    chart: 'continuous',
    chartFamily: 'normal',
    examples: ['Φ(1) ≈ 0.8413'],
  ),
  'prob_gamma': TopicSpec(
    id: 'prob_gamma',
    icon: Icons.waves_rounded,
    fields: [
      _textField('x', '2'),
      _numField('shape', '3'),
      _numField('rate', '2'),
      _choiceField('kind', 'cdf', _normalKindChoices),
      _numField('lower', ''),
      _numField('upper', ''),
      _numField('t', ''),
    ],
    chart: 'continuous',
    chartFamily: 'gamma',
    examples: ['Gamma(3, 2) at 2'],
  ),
  'prob_beta': TopicSpec(
    id: 'prob_beta',
    icon: Icons.water_drop_rounded,
    fields: [
      _textField('x', '0.4'),
      _numField('a', '2'),
      _numField('b', '3'),
      _choiceField('kind', 'cdf', _normalKindChoices),
      _numField('lower', ''),
      _numField('upper', ''),
      _numField('t', ''),
    ],
    chart: 'continuous',
    chartFamily: 'beta',
    examples: ['Beta(2, 3) at 0.4'],
  ),
  'prob_chi2': TopicSpec(
    id: 'prob_chi2',
    icon: Icons.functions_rounded,
    fields: [
      _textField('x', '3.5'),
      _numField('df', '4'),
      _choiceField('kind', 'cdf', _normalKindChoices),
      _numField('lower', ''),
      _numField('upper', ''),
      _numField('t', ''),
    ],
    chart: 'continuous',
    chartFamily: 'chi2',
    examples: ['χ²(4) at 3.5'],
  ),
  'prob_t': TopicSpec(
    id: 'prob_t',
    icon: Icons.compare_arrows_rounded,
    fields: [
      _textField('x', '1.5'),
      _numField('df', '10'),
      _choiceField('kind', 'cdf', _normalKindChoices),
      _numField('lower', ''),
      _numField('upper', ''),
      _numField('t', ''),
    ],
    chart: 'continuous',
    chartFamily: 't',
    examples: ['t(10) at 1.5'],
  ),
  'prob_f': TopicSpec(
    id: 'prob_f',
    icon: Icons.balance_rounded,
    fields: [
      _textField('x', '2'),
      _numField('df1', '5'),
      _numField('df2', '10'),
      _choiceField('kind', 'cdf', _normalKindChoices),
      _numField('lower', ''),
      _numField('upper', ''),
      _numField('t', ''),
    ],
    chart: 'continuous',
    chartFamily: 'f',
    examples: ['F(5, 10) at 2'],
  ),
  'prob_describe': TopicSpec(
    id: 'prob_describe',
    icon: Icons.summarize_rounded,
    fields: [
      _textField('data', '2,4,4,4,5,5,7,9', sample: true),
      _choiceField('method', 'linear', _quantileMethodChoices),
      _choiceField('bin_rule', 'fd', _binRuleChoices),
    ],
    examples: ['eight observations'],
  ),
  'prob_correlation': TopicSpec(
    id: 'prob_correlation',
    icon: Icons.timeline_rounded,
    fields: [
      _textField('x', '1,2,3,4,5', sample: true),
      _textField('y', '2,4,5,4,5', sample: true),
      _choiceField('method', 'pearson', _corrMethodChoices),
    ],
    chart: 'regression',
    examples: ['r ≈ 0.775'],
  ),
  'prob_regression': TopicSpec(
    id: 'prob_regression',
    icon: Icons.show_chart_rounded,
    fields: [
      _textField('x', '1,2,3,4,5', sample: true),
      _textField('y', '2,4,5,4,5', sample: true),
      _numField('x0', ''),
    ],
    chart: 'regression',
    examples: ['y = 0.6x + 2.2'],
  ),
  'prob_ztest': TopicSpec(
    id: 'prob_ztest',
    icon: Icons.straighten_rounded,
    fields: [
      _textField('data', '1,2,3,4,5', sample: true),
      _numField('mu0', '0'),
      _numField('sigma', '1'),
      _choiceField('alternative', 'two_sided', _testSideChoices),
      _numField('alpha', '0.05'),
    ],
    chart: 'rejection',
    examples: ['z-test for the mean'],
  ),
  'prob_ttest': TopicSpec(
    id: 'prob_ttest',
    icon: Icons.linear_scale_rounded,
    fields: [
      _textField('data', '1,2,3,4,5', sample: true),
      _numField('mu0', '0'),
      _choiceField('alternative', 'two_sided', _testSideChoices),
      _numField('alpha', '0.05'),
    ],
    chart: 'rejection',
    examples: ['one-sample t-test'],
  ),
  'prob_ttest2': TopicSpec(
    id: 'prob_ttest2',
    icon: Icons.swap_horiz_rounded,
    fields: [
      _textField('data', '1,2,3,4,5', sample: true),
      _textField('data2', '2,3,4,5,6', sample: true),
      _choiceField('method', 'welch', _twoSampleMethodChoices),
      _choiceField('alternative', 'two_sided', _testSideChoices),
      _numField('alpha', '0.05'),
    ],
    chart: 'rejection',
    examples: ['two-sample t-test'],
  ),
  'prob_chisq_gof': TopicSpec(
    id: 'prob_chisq_gof',
    icon: Icons.checklist_rounded,
    fields: [
      _textField('observed', '10,20,30,40', sample: true),
      _textField('expected', '25,25,25,25', sample: true),
    ],
    examples: ['goodness of fit'],
  ),
  'prob_chisq_indep': TopicSpec(
    id: 'prob_chisq_indep',
    icon: Icons.grid_on_rounded,
    fields: [
      TopicField(
        'table',
        labelKey: 'topic.field.table',
        initial: '10,20;30,40',
        matrix: true,
      ),
    ],
    examples: ['a 2 × 2 contingency table'],
  ),
  'prob_joint': TopicSpec(
    id: 'prob_joint',
    icon: Icons.table_chart_rounded,
    fields: [
      _choiceField('task', 'summary', _jointTaskChoices),
      _textFieldWithKey('table', '1/2,1/4;0,1/4', 'topic.field.joint_table'),
      _textFieldWithKey('x', '0,1', 'topic.field.x_values'),
      _textFieldWithKey('y', '0,1', 'topic.field.y_values'),
      _textFieldWithKey('given', '1', 'topic.field.given'),
      _textFieldWithKey('g', 'x*y', 'topic.field.formula'),
    ],
    examples: [
      'E[X] = 1/4, Cov = 1/8, corr ≈ 0.577',
      'P(Y | X = 1) for the default table',
      'E[x^2 + y^2] = 3/4',
    ],
  ),
  'prob_expectation': TopicSpec(
    id: 'prob_expectation',
    icon: Icons.calculate_rounded,
    fields: [
      _choiceField('task', 'moments', _expectationTaskChoices),
      _choiceField('source', 'pmf', _expectationSourceChoices),
      _textFieldWithKey('values', '0,1,2', 'topic.field.pmf_values'),
      _textFieldWithKey('probs', '1/4,1/2,1/4', 'topic.field.pmf_probs'),
      _textFieldWithKey('pdf', '3*x^2', 'topic.field.pdf'),
      _textFieldWithKey('a', '0', 'topic.field.a'),
      _textFieldWithKey('b', '1', 'topic.field.b'),
      _textFieldWithKey('g', 'x^2', 'topic.field.formula'),
      _textFieldWithKey('t', '1', 'topic.field.t'),
    ],
    examples: [
      'E[X] = 1, Var(X) = 1/2 for the default pmf',
      'E[x^2] = 3/5 for the density 3x^2 on [0, 1]',
      'M(t) = 1/4 (e^{2t} + 2e^t + 1) for the default pmf',
    ],
  ),
  'prob_more_distributions': TopicSpec(
    id: 'prob_more_distributions',
    icon: Icons.functions_rounded,
    fields: [
      _choiceFieldWithKey(
        'family',
        'exponential',
        _moreFamilyChoices,
        'topic.field.dist_family',
      ),
      _choiceField('task', 'density', _moreTaskChoices),
      _textFieldWithKey('x', '1', 'topic.field.x'),
      _textFieldWithKey('y', '0', 'topic.field.y'),
      _textFieldWithKey('a', '0', 'topic.field.a'),
      _textFieldWithKey('b', '1', 'topic.field.b'),
      _textFieldWithKey('rate', '2', 'topic.field.rate'),
      _textFieldWithKey('shape', '3', 'topic.field.shape'),
      _textFieldWithKey('scale', '1', 'topic.field.scale'),
      _textFieldWithKey('mu', '0', 'topic.field.mu'),
      _textFieldWithKey('sigma', '1', 'topic.field.sigma'),
      _textFieldWithKey('mu2', '0', 'topic.field.mu2'),
      _textFieldWithKey('sigma2', '1', 'topic.field.sigma2'),
      _textFieldWithKey('rho', '0', 'topic.field.rho'),
      _textFieldWithKey('n', '10', 'topic.field.n'),
      _textFieldWithKey('probs', '1/2,1/3,1/6', 'topic.field.pmf_probs'),
      _textFieldWithKey('counts', '5,3,2', 'topic.field.counts'),
    ],
    examples: [
      'f(1) = 2e^{-2} for the exponential with rate 2',
      'E[X] = 3/2, Var(X) = 3/4 for the Pareto(1, 3)',
      '35/432 for Multinomial(10; 1/2, 1/3, 1/6) at (5, 3, 2)',
    ],
  ),
  'prob_estimation': TopicSpec(
    id: 'prob_estimation',
    icon: Icons.query_stats_rounded,
    fields: [
      _choiceFieldWithKey(
        'family',
        'normal',
        _estimationFamilyChoices,
        'topic.field.dist_family',
      ),
      _choiceFieldWithKey(
        'parameter',
        'mean',
        _estimationParameterChoices,
        'topic.field.parameter',
      ),
      _choiceField('task', 'mle', _estimationTaskChoices),
      _textFieldWithKey('data', '1,2,3,4,5,6', 'topic.field.data'),
    ],
    examples: [
      'xbar = 7/2 for the default sample',
      'bias = -sigma^2/n for the MLE of the variance',
      'efficiency = 5/6 for S^2 with six observations',
    ],
  ),
  'prob_regression_multiple': TopicSpec(
    id: 'prob_regression_multiple',
    icon: Icons.multiline_chart_rounded,
    fields: [
      _choiceFieldWithKey(
        'task',
        'fit',
        _regressionTaskChoices,
        'topic.field.task',
      ),
      _textFieldWithKey(
        'x',
        '1,2;2,1;2,3;3,2;3,4;4,3;4,5;5,4',
        'topic.field.predictors',
      ),
      _textFieldWithKey('y', '0,1,1,0,1,0,1,1', 'topic.field.response'),
      _numField('degree', '2'),
      _numField('alpha', '0.05'),
    ],
    examples: [
      'two predictors, b = (0.175, -0.05, 0.2), R^2 = 0.1867',
      't-tests and the overall F on five residual degrees of freedom',
      'logistic IRLS with deviance 8.9663',
    ],
  ),
  'prob_tests_proportion': TopicSpec(
    id: 'prob_tests_proportion',
    icon: Icons.rule_rounded,
    fields: [
      _choiceFieldWithKey(
        'test',
        'one_proportion',
        _proportionTestChoices,
        'topic.field.test',
      ),
      _choiceField('alternative', 'two_sided', _testSideChoices),
      _textFieldWithKey('successes', '55', 'topic.field.successes'),
      _textFieldWithKey('n', '100', 'topic.field.n'),
      _textFieldWithKey('successes2', '60', 'topic.field.successes2'),
      _textFieldWithKey('n2', '120', 'topic.field.n2'),
      _textFieldWithKey('p0', '1/2', 'topic.field.p0'),
      _textFieldWithKey('table', '3,1;1,3', 'topic.field.table'),
      _textFieldWithKey('discordant', '12,3', 'topic.field.discordant'),
      _numField('alpha', '0.05'),
    ],
    examples: [
      'p = 0.3173 for 55 of 100 against p0 = 1/2',
      '7/64 for the exact binomial test on 8 of 10',
      '17/35 for Fisher on the table 3,1;1,3',
    ],
  ),
  'prob_anova': TopicSpec(
    id: 'prob_anova',
    icon: Icons.stacked_bar_chart_rounded,
    fields: [
      _textField('groups', '1,2,3;4,5,6;7,8,9', sample: true),
      _choiceField('posthoc', 'none', _posthocChoices),
      _numField('level', '0.95'),
    ],
    examples: ['three groups'],
  ),
  'prob_ci': TopicSpec(
    id: 'prob_ci',
    icon: Icons.vertical_align_center_rounded,
    fields: [
      _choiceField('parameter', 'mean', _ciParameterChoices),
      _textField('data', '1,2,3,4,5', sample: true),
      _textField('data2', '2,3,4,5,6', sample: true),
      _numField('level', '0.95'),
      _numField('sigma', ''),
      _numField('successes', '8'),
      _numField('n', '10'),
      _choiceField('method', 'wilson', _proportionMethodChoices),
    ],
    examples: ['95% interval'],
  ),
  'prob_markov': TopicSpec(
    id: 'prob_markov',
    icon: Icons.alt_route_rounded,
    fields: [
      TopicField(
        'matrix',
        labelKey: 'topic.field.matrix',
        initial: '1/2,1/2;1/3,2/3',
        matrix: true,
      ),
      _numField('steps', ''),
      _textField('initial', ''),
    ],
    examples: ['π = (2/5, 3/5)'],
  ),
  'prob_mgf': TopicSpec(
    id: 'prob_mgf',
    icon: Icons.functions_rounded,
    fields: [_numField('n', '2'), _textField('p', '1/2')],
    examples: ['M_X(t) = ¼(e^t + 1)²'],
  ),
};
