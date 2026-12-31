part of 'topic_catalog.dart';

final Map<String, TopicSpec> _pdeCatalog = {
  'pde_first_order': TopicSpec(
    id: 'pde_first_order',
    icon: Icons.looks_one_rounded,
    fields: [
      TopicField(
        'a',
        labelKey: I18nKeys.topic_pde_first_order_field_a_label,
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'b',
        labelKey: I18nKeys.topic_pde_first_order_field_b_label,
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'c',
        labelKey: I18nKeys.topic_pde_first_order_field_c_label,
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'f',
        labelKey: I18nKeys.topic_pde_first_order_field_f_label,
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
        labelKey: I18nKeys.topic_pde_characteristics_field_a_label,
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'b',
        labelKey: I18nKeys.topic_pde_characteristics_field_b_label,
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'p',
        labelKey: I18nKeys.topic_pde_characteristics_field_p_label,
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'q',
        labelKey: I18nKeys.topic_pde_characteristics_field_q_label,
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'f',
        labelKey: I18nKeys.topic_pde_characteristics_field_f_label,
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
        labelKey: I18nKeys.topic_pde_classify_field_A_label,
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'B',
        labelKey: I18nKeys.topic_pde_classify_field_B_label,
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'C',
        labelKey: I18nKeys.topic_pde_classify_field_C_label,
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'D',
        labelKey: I18nKeys.topic_pde_classify_field_D_label,
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'E',
        labelKey: I18nKeys.topic_pde_classify_field_E_label,
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'F',
        labelKey: I18nKeys.topic_pde_classify_field_F_label,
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
        labelKey: I18nKeys.topic_pde_separation_field_A_label,
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'C',
        labelKey: I18nKeys.topic_pde_separation_field_C_label,
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'L',
        labelKey: I18nKeys.topic_pde_separation_field_L_label,
        initial: '3.141592653589793',
        numeric: true,
      ),
      TopicField(
        'n',
        labelKey: I18nKeys.topic_pde_separation_field_n_label,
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
        labelKey: I18nKeys.topic_heat_field_alpha_label,
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'L',
        labelKey: I18nKeys.topic_heat_field_L_label,
        initial: '3.141592653589793',
        numeric: true,
      ),
      TopicField(
        'n',
        labelKey: I18nKeys.topic_heat_field_n_label,
        initial: '3',
        numeric: true,
      ),
      TopicField(
        'f',
        labelKey: I18nKeys.topic_heat_field_f_label,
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
        labelKey: I18nKeys.topic_wave_field_a_label,
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'L',
        labelKey: I18nKeys.topic_wave_field_L_label,
        initial: '3.141592653589793',
        numeric: true,
      ),
      TopicField(
        'n',
        labelKey: I18nKeys.topic_wave_field_n_label,
        initial: '3',
        numeric: true,
      ),
      TopicField(
        'f',
        labelKey: I18nKeys.topic_wave_field_f_label,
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
        labelKey: I18nKeys.topic_laplace_pde_field_a_label,
        initial: '3.141592653589793',
        numeric: true,
      ),
      TopicField(
        'b',
        labelKey: I18nKeys.topic_laplace_pde_field_b_label,
        initial: '3.141592653589793',
        numeric: true,
      ),
      TopicField(
        'n',
        labelKey: I18nKeys.topic_laplace_pde_field_n_label,
        initial: '3',
        numeric: true,
      ),
      TopicField(
        'f',
        labelKey: I18nKeys.topic_laplace_pde_field_f_label,
        initial: 'sin(pi*x/a)',
      ),
    ],
    examples: ['u_xx + u_yy = 0 on a rectangle'],
  ),
};

final Map<String, TopicSpec> _pdeDerivationsCatalog = {
  'heat_derivation': TopicSpec(
    id: 'heat_derivation',
    icon: Icons.local_fire_department_rounded,
    fields: [
      TopicField(
        'f',
        labelKey: I18nKeys.topic_heat_derivation_field_f_label,
        initial: 'sin(pi*x/L)',
      ),
      TopicField(
        'L',
        labelKey: I18nKeys.topic_heat_derivation_field_L_label,
        initial: '3.141592653589793',
        numeric: true,
      ),
      TopicField(
        'alpha',
        labelKey: I18nKeys.topic_heat_derivation_field_alpha_label,
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'x0',
        labelKey: I18nKeys.topic_heat_derivation_field_x0_label,
        initial: '0.5',
        numeric: true,
      ),
      TopicField(
        'N',
        labelKey: I18nKeys.topic_heat_derivation_field_N_label,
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
        labelKey: I18nKeys.topic_wave_derivation_field_f_label,
        initial: 'sin(pi*x/L)',
      ),
      TopicField(
        'g',
        labelKey: I18nKeys.topic_wave_derivation_field_g_label,
        initial: '0',
      ),
      TopicField(
        'L',
        labelKey: I18nKeys.topic_wave_derivation_field_L_label,
        initial: '3.141592653589793',
        numeric: true,
      ),
      TopicField(
        'c',
        labelKey: I18nKeys.topic_wave_derivation_field_c_label,
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'domain',
        labelKey: I18nKeys.topic_wave_derivation_field_domain_label,
        initial: 'finite',
      ),
      TopicField(
        'x0',
        labelKey: I18nKeys.topic_wave_derivation_field_x0_label,
        initial: '0.5',
        numeric: true,
      ),
      TopicField(
        'N',
        labelKey: I18nKeys.topic_wave_derivation_field_N_label,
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
        labelKey: I18nKeys.topic_heat_other_bc_field_bc_label,
        initial: 'insulated',
      ),
      TopicField(
        'f',
        labelKey: I18nKeys.topic_heat_other_bc_field_f_label,
        initial: 'cos(pi*x/L)',
      ),
      TopicField(
        'L',
        labelKey: I18nKeys.topic_heat_other_bc_field_L_label,
        initial: '3.141592653589793',
        numeric: true,
      ),
      TopicField(
        'alpha',
        labelKey: I18nKeys.topic_heat_other_bc_field_alpha_label,
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'h',
        labelKey: I18nKeys.topic_heat_other_bc_field_h_label,
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'u0',
        labelKey: I18nKeys.topic_heat_other_bc_field_u0_label,
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'u1',
        labelKey: I18nKeys.topic_heat_other_bc_field_u1_label,
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'x0',
        labelKey: I18nKeys.topic_heat_other_bc_field_x0_label,
        initial: '0.5',
        numeric: true,
      ),
      TopicField(
        'N',
        labelKey: I18nKeys.topic_heat_other_bc_field_N_label,
        initial: '10',
        numeric: true,
      ),
    ],
    examples: [
      'insulated ends  →  cosine modes',
      'robin ends  →  roots of μ tan(μL) = h',
    ],
  ),
};
