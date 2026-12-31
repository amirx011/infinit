part of 'topic_catalog.dart';

final Map<String, TopicSpec> _dynamicalSystemsCatalog = {
  'phase_portrait': TopicSpec(
    id: 'phase_portrait',
    icon: Icons.scatter_plot_rounded,
    fields: [
      TopicField(
        'a',
        labelKey: I18nKeys.topic_phase_portrait_field_a_label,
        hintKey: I18nKeys.topic_phase_portrait_field_a_hint,
        initial: '-1',
        numeric: true,
      ),
      TopicField(
        'b',
        labelKey: I18nKeys.topic_phase_portrait_field_b_label,
        hintKey: I18nKeys.topic_phase_portrait_field_b_hint,
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'c',
        labelKey: I18nKeys.topic_phase_portrait_field_c_label,
        hintKey: I18nKeys.topic_phase_portrait_field_c_hint,
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'd',
        labelKey: I18nKeys.topic_phase_portrait_field_d_label,
        hintKey: I18nKeys.topic_phase_portrait_field_d_hint,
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
        labelKey: I18nKeys.topic_critical_points_field_f_label,
        hintKey: I18nKeys.topic_critical_points_field_f_hint,
        initial: 'x - x^2 - x*y',
      ),
      TopicField(
        'g',
        labelKey: I18nKeys.topic_critical_points_field_g_label,
        hintKey: I18nKeys.topic_critical_points_field_g_hint,
        initial: 'y*x - 0.5*y',
      ),
      TopicField(
        'xmin',
        labelKey: I18nKeys.topic_critical_points_field_xmin_label,
        initial: '-1',
        numeric: true,
      ),
      TopicField(
        'xmax',
        labelKey: I18nKeys.topic_critical_points_field_xmax_label,
        initial: '2',
        numeric: true,
      ),
      TopicField(
        'ymin',
        labelKey: I18nKeys.topic_critical_points_field_ymin_label,
        initial: '-1',
        numeric: true,
      ),
      TopicField(
        'ymax',
        labelKey: I18nKeys.topic_critical_points_field_ymax_label,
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
        labelKey: I18nKeys.topic_predator_prey_field_a_label,
        initial: '1.1',
        numeric: true,
      ),
      TopicField(
        'b',
        labelKey: I18nKeys.topic_predator_prey_field_b_label,
        initial: '0.4',
        numeric: true,
      ),
      TopicField(
        'c',
        labelKey: I18nKeys.topic_predator_prey_field_c_label,
        initial: '0.4',
        numeric: true,
      ),
      TopicField(
        'd',
        labelKey: I18nKeys.topic_predator_prey_field_d_label,
        initial: '0.1',
        numeric: true,
      ),
      TopicField(
        'x0',
        labelKey: I18nKeys.topic_predator_prey_field_x0_label,
        initial: '10',
        numeric: true,
      ),
      TopicField(
        'y0',
        labelKey: I18nKeys.topic_predator_prey_field_y0_label,
        initial: '5',
        numeric: true,
      ),
      TopicField(
        't',
        labelKey: I18nKeys.topic_predator_prey_field_t_label,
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
};

final Map<String, TopicSpec> _dynamicalSystemsAdvancedCatalog = {
  'competing_species': TopicSpec(
    id: 'competing_species',
    icon: Icons.compare_arrows_rounded,
    fields: [
      TopicField(
        'a',
        labelKey: I18nKeys.topic_competing_species_field_a_label,
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'b',
        labelKey: I18nKeys.topic_competing_species_field_b_label,
        initial: '0.3',
        numeric: true,
      ),
      TopicField(
        'c',
        labelKey: I18nKeys.topic_competing_species_field_c_label,
        initial: '0.2',
        numeric: true,
      ),
      TopicField(
        'd',
        labelKey: I18nKeys.topic_competing_species_field_d_label,
        initial: '0.8',
        numeric: true,
      ),
      TopicField(
        'e',
        labelKey: I18nKeys.topic_competing_species_field_e_label,
        initial: '0.4',
        numeric: true,
      ),
      TopicField(
        'f',
        labelKey: I18nKeys.topic_competing_species_field_f_label,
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
        labelKey: I18nKeys.topic_liapunov_field_f_label,
        initial: '-x + 2*x^2*y',
      ),
      TopicField('g', labelKey: I18nKeys.topic_liapunov_field_g_label, initial: '-y'),
      TopicField(
        'x0',
        labelKey: I18nKeys.topic_liapunov_field_x0_label,
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'y0',
        labelKey: I18nKeys.topic_liapunov_field_y0_label,
        initial: '0',
        numeric: true,
      ),
      TopicField('V', labelKey: I18nKeys.topic_liapunov_field_V_label),
    ],
    examples: ['x′ = −x + 2x²y, y′ = −y', 'V = x² + y²  →  V′ < 0 locally'],
  ),
  'limit_cycle': TopicSpec(
    id: 'limit_cycle',
    icon: Icons.all_inclusive_rounded,
    fields: [
      TopicField(
        'f',
        labelKey: I18nKeys.topic_limit_cycle_field_f_label,
        initial: 'y',
      ),
      TopicField(
        'g',
        labelKey: I18nKeys.topic_limit_cycle_field_g_label,
        initial: '1*(1 - x^2)*y - x',
      ),
      TopicField(
        'x0',
        labelKey: I18nKeys.topic_limit_cycle_field_x0_label,
        initial: '2',
        numeric: true,
      ),
      TopicField(
        'y0',
        labelKey: I18nKeys.topic_limit_cycle_field_y0_label,
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'tmax',
        labelKey: I18nKeys.topic_limit_cycle_field_tmax_label,
        initial: '40',
        numeric: true,
      ),
      TopicField(
        'h',
        labelKey: I18nKeys.topic_limit_cycle_field_h_label,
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
        labelKey: I18nKeys.topic_chaos_attractor_field_system_label,
        initial: 'lorenz',
      ),
      TopicField(
        'x0',
        labelKey: I18nKeys.topic_chaos_attractor_field_x0_label,
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'y0',
        labelKey: I18nKeys.topic_chaos_attractor_field_y0_label,
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'z0',
        labelKey: I18nKeys.topic_chaos_attractor_field_z0_label,
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'tmax',
        labelKey: I18nKeys.topic_chaos_attractor_field_tmax_label,
        initial: '40',
        numeric: true,
      ),
      TopicField(
        'h',
        labelKey: I18nKeys.topic_chaos_attractor_field_h_label,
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
        labelKey: I18nKeys.topic_local_linearization_field_f_label,
        initial: 'x - x^2 - x*y',
      ),
      TopicField(
        'g',
        labelKey: I18nKeys.topic_local_linearization_field_g_label,
        initial: 'y*x - 0.5*y',
      ),
      TopicField(
        'xmin',
        labelKey: I18nKeys.topic_local_linearization_field_xmin_label,
        initial: '-1',
        numeric: true,
      ),
      TopicField(
        'xmax',
        labelKey: I18nKeys.topic_local_linearization_field_xmax_label,
        initial: '2',
        numeric: true,
      ),
      TopicField(
        'ymin',
        labelKey: I18nKeys.topic_local_linearization_field_ymin_label,
        initial: '-1',
        numeric: true,
      ),
      TopicField(
        'ymax',
        labelKey: I18nKeys.topic_local_linearization_field_ymax_label,
        initial: '2',
        numeric: true,
      ),
    ],
    examples: [
      'x′ = x − x² − xy, y′ = xy − 0.5y',
      'compare each Jacobian with the full nonlinear field',
    ],
  ),
};
