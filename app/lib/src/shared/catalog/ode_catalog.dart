part of 'topic_catalog.dart';

final Map<String, TopicSpec> _odeFirstOrderCatalog = {
  'growth_decay': TopicSpec(
    id: 'growth_decay',
    icon: Icons.trending_up_rounded,
    fields: [
      TopicField(
        'k',
        labelKey: I18nKeys.topic_growth_decay_field_k_label,
        initial: '0.2',
        numeric: true,
      ),
      TopicField(
        'y0',
        labelKey: I18nKeys.topic_growth_decay_field_y0_label,
        initial: '100',
        numeric: true,
      ),
      TopicField(
        't',
        labelKey: I18nKeys.topic_growth_decay_field_t_label,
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
        labelKey: I18nKeys.topic_cooling_field_k_label,
        initial: '0.1',
        numeric: true,
      ),
      TopicField(
        'room',
        labelKey: I18nKeys.topic_cooling_field_room_label,
        initial: '20',
        numeric: true,
      ),
      TopicField(
        't0',
        labelKey: I18nKeys.topic_cooling_field_t0_label,
        initial: '90',
        numeric: true,
      ),
      TopicField(
        't',
        labelKey: I18nKeys.topic_cooling_field_t_label,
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
        labelKey: I18nKeys.topic_logistic_field_r_label,
        initial: '0.5',
        numeric: true,
      ),
      TopicField(
        'K',
        labelKey: I18nKeys.topic_logistic_field_K_label,
        initial: '1000',
        numeric: true,
      ),
      TopicField(
        'p0',
        labelKey: I18nKeys.topic_logistic_field_p0_label,
        initial: '50',
        numeric: true,
      ),
      TopicField(
        't',
        labelKey: I18nKeys.topic_logistic_field_t_label,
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
        labelKey: I18nKeys.topic_mixing_field_V0_label,
        initial: '100',
        numeric: true,
      ),
      TopicField(
        'q0',
        labelKey: I18nKeys.topic_mixing_field_q0_label,
        initial: '10',
        numeric: true,
      ),
      TopicField(
        'rin',
        labelKey: I18nKeys.topic_mixing_field_rin_label,
        initial: '5',
        numeric: true,
      ),
      TopicField(
        'rout',
        labelKey: I18nKeys.topic_mixing_field_rout_label,
        initial: '5',
        numeric: true,
      ),
      TopicField(
        'cin',
        labelKey: I18nKeys.topic_mixing_field_cin_label,
        initial: '0.2',
        numeric: true,
      ),
      TopicField(
        't',
        labelKey: I18nKeys.topic_mixing_field_t_label,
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
        labelKey: I18nKeys.topic_circuit_field_m_label,
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'c',
        labelKey: I18nKeys.topic_circuit_field_c_label,
        initial: '0.5',
        numeric: true,
      ),
      TopicField(
        'k',
        labelKey: I18nKeys.topic_circuit_field_k_label,
        initial: '4',
        numeric: true,
      ),
      TopicField(
        'f0',
        labelKey: I18nKeys.topic_circuit_field_f0_label,
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'w',
        labelKey: I18nKeys.topic_circuit_field_w_label,
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'y0',
        labelKey: I18nKeys.topic_circuit_field_y0_label,
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'v0',
        labelKey: I18nKeys.topic_circuit_field_v0_label,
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
        labelKey: I18nKeys.topic_falling_body_field_m_label,
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'k',
        labelKey: I18nKeys.topic_falling_body_field_k_label,
        initial: '0.5',
        numeric: true,
      ),
      TopicField(
        'g',
        labelKey: I18nKeys.topic_falling_body_field_g_label,
        initial: '9.81',
        numeric: true,
      ),
      TopicField(
        'v0',
        labelKey: I18nKeys.topic_falling_body_field_v0_label,
        initial: '0',
        numeric: true,
      ),
      TopicField(
        't',
        labelKey: I18nKeys.topic_falling_body_field_t_label,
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
        labelKey: I18nKeys.topic_euler_field_f_label,
        hintKey: I18nKeys.topic_euler_field_f_hint,
        initial: 'x + y',
      ),
      TopicField(
        'x0',
        labelKey: I18nKeys.topic_euler_field_x0_label,
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'y0',
        labelKey: I18nKeys.topic_euler_field_y0_label,
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'h',
        labelKey: I18nKeys.topic_euler_field_h_label,
        initial: '0.1',
        numeric: true,
      ),
      TopicField(
        'n',
        labelKey: I18nKeys.topic_euler_field_n_label,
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
      TopicField('f', labelKey: I18nKeys.topic_heun_field_f_label, initial: 'x + y'),
      TopicField(
        'x0',
        labelKey: I18nKeys.topic_heun_field_x0_label,
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'y0',
        labelKey: I18nKeys.topic_heun_field_y0_label,
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'h',
        labelKey: I18nKeys.topic_heun_field_h_label,
        initial: '0.1',
        numeric: true,
      ),
      TopicField(
        'n',
        labelKey: I18nKeys.topic_heun_field_n_label,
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
      TopicField('f', labelKey: I18nKeys.topic_rk4_field_f_label, initial: 'x + y'),
      TopicField(
        'x0',
        labelKey: I18nKeys.topic_rk4_field_x0_label,
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'y0',
        labelKey: I18nKeys.topic_rk4_field_y0_label,
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'h',
        labelKey: I18nKeys.topic_rk4_field_h_label,
        initial: '0.1',
        numeric: true,
      ),
      TopicField(
        'n',
        labelKey: I18nKeys.topic_rk4_field_n_label,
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
        labelKey: I18nKeys.topic_multistep_field_f_label,
        hintKey: I18nKeys.topic_multistep_field_f_hint,
        initial: 'x + y',
      ),
      TopicField(
        'x0',
        labelKey: I18nKeys.topic_multistep_field_x0_label,
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'y0',
        labelKey: I18nKeys.topic_multistep_field_y0_label,
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'h',
        labelKey: I18nKeys.topic_multistep_field_h_label,
        initial: '0.1',
        numeric: true,
      ),
      TopicField(
        'n',
        labelKey: I18nKeys.topic_multistep_field_n_label,
        initial: '10',
        numeric: true,
      ),
      TopicField(
        'order',
        labelKey: I18nKeys.topic_multistep_field_order_label,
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
        labelKey: I18nKeys.topic_error_convergence_field_f_label,
        hintKey: I18nKeys.topic_error_convergence_field_f_hint,
        initial: 'x + y',
      ),
      TopicField(
        'x0',
        labelKey: I18nKeys.topic_error_convergence_field_x0_label,
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'y0',
        labelKey: I18nKeys.topic_error_convergence_field_y0_label,
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'h',
        labelKey: I18nKeys.topic_error_convergence_field_h_label,
        initial: '0.1',
        numeric: true,
      ),
      TopicField(
        'n',
        labelKey: I18nKeys.topic_error_convergence_field_n_label,
        initial: '10',
        numeric: true,
      ),
      TopicField(
        'method',
        labelKey: I18nKeys.topic_error_convergence_field_method_label,
        hintKey: I18nKeys.topic_error_convergence_field_method_hint,
        initial: '3',
        numeric: true,
      ),
      TopicField(
        'exact',
        labelKey: I18nKeys.topic_error_convergence_field_exact_label,
        hintKey: I18nKeys.topic_error_convergence_field_exact_hint,
      ),
    ],
    examples: ["y' = x + y, y(0) = 1, h = 0.1, RK4"],
  ),
};

final Map<String, TopicSpec> _odeAdvancedCatalog = {
  'ode_linear': TopicSpec(
    id: 'ode_linear',
    icon: Icons.functions_rounded,
    fields: [
      TopicField(
        'coeffs',
        labelKey: I18nKeys.topic_ode_linear_field_coeffs_label,
        hintKey: I18nKeys.topic_ode_linear_field_coeffs_hint,
        initial: '1, 0, 1',
      ),
      TopicField(
        'ics',
        labelKey: I18nKeys.topic_ode_linear_field_ics_label,
        hintKey: I18nKeys.topic_ode_linear_field_ics_hint,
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
        labelKey: I18nKeys.topic_ode_stiff_field_f_label,
        initial: '-50*(y - cos(x))',
      ),
      TopicField(
        'x0',
        labelKey: I18nKeys.topic_ode_stiff_field_x0_label,
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'y0',
        labelKey: I18nKeys.topic_ode_stiff_field_y0_label,
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'xend',
        labelKey: I18nKeys.topic_ode_stiff_field_xend_label,
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'h',
        labelKey: I18nKeys.topic_ode_stiff_field_h_label,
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
        labelKey: I18nKeys.topic_series_power_field_p_label,
        initial: '0',
      ),
      TopicField(
        'q',
        labelKey: I18nKeys.topic_series_power_field_q_label,
        initial: '1',
      ),
      TopicField(
        'x0',
        labelKey: I18nKeys.topic_series_power_field_x0_label,
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'terms',
        labelKey: I18nKeys.topic_series_power_field_terms_label,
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
        labelKey: I18nKeys.topic_series_singular_points_field_p_label,
        initial: '-1/(2*x)',
      ),
      TopicField(
        'q',
        labelKey: I18nKeys.topic_series_singular_points_field_q_label,
        initial: '(1+x)/(2*x^2)',
      ),
      TopicField(
        'x0',
        labelKey: I18nKeys.topic_series_singular_points_field_x0_label,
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
        labelKey: I18nKeys.topic_series_frobenius_field_p_label,
        initial: '-1/(2*x)',
      ),
      TopicField(
        'q',
        labelKey: I18nKeys.topic_series_frobenius_field_q_label,
        initial: '(1+x)/(2*x^2)',
      ),
      TopicField(
        'x0',
        labelKey: I18nKeys.topic_series_frobenius_field_x0_label,
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'terms',
        labelKey: I18nKeys.topic_series_frobenius_field_terms_label,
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
        labelKey: I18nKeys.topic_euler_equations_field_a_label,
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'b',
        labelKey: I18nKeys.topic_euler_equations_field_b_label,
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'c',
        labelKey: I18nKeys.topic_euler_equations_field_c_label,
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'd',
        labelKey: I18nKeys.topic_euler_equations_field_d_label,
        initial: '0',
        numeric: true,
      ),
    ],
    examples: ['x² y″ + x y′ + y = 0', 'x² y″ − 2 y = 1'],
  ),
};

final Map<String, TopicSpec> _odeSystemsCatalog = {
  'system_theory': TopicSpec(
    id: 'system_theory',
    icon: Icons.hub_rounded,
    fields: [
      TopicField(
        'matrix',
        labelKey: I18nKeys.topic_system_theory_field_matrix_label,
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
        labelKey: I18nKeys.topic_system_complex_eigen_field_matrix_label,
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
        labelKey: I18nKeys.topic_system_fundamental_field_matrix_label,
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
        labelKey: I18nKeys.topic_system_repeated_field_matrix_label,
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
        labelKey: I18nKeys.topic_system_nonhomogeneous_field_matrix_label,
        initial: '1, 0; 0, 2',
        matrix: true,
      ),
      TopicField(
        'f',
        labelKey: I18nKeys.topic_system_nonhomogeneous_field_f_label,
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
        labelKey: I18nKeys.topic_system_rk4_field_f_label,
        initial: 'x - 0.5*x*y',
      ),
      TopicField(
        'g',
        labelKey: I18nKeys.topic_system_rk4_field_g_label,
        initial: '-y + 0.1*x*y',
      ),
      TopicField(
        't0',
        labelKey: I18nKeys.topic_system_rk4_field_t0_label,
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'T',
        labelKey: I18nKeys.topic_system_rk4_field_T_label,
        initial: '5',
        numeric: true,
      ),
      TopicField(
        'h',
        labelKey: I18nKeys.topic_system_rk4_field_h_label,
        initial: '0.05',
        numeric: true,
      ),
      TopicField(
        'x0',
        labelKey: I18nKeys.topic_system_rk4_field_x0_label,
        initial: '2',
        numeric: true,
      ),
      TopicField(
        'y0',
        labelKey: I18nKeys.topic_system_rk4_field_y0_label,
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'method',
        labelKey: I18nKeys.topic_system_rk4_field_method_label,
        initial: 'rk4',
      ),
    ],
    examples: [
      'x′ = x − 0.5xy, y′ = −y + 0.1xy',
      'x₀ = 2, y₀ = 1, T = 5, h = 0.05',
    ],
  ),
};
