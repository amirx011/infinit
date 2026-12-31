part of 'topic_catalog.dart';

final Map<String, TopicSpec> _bvpCatalog = {
  'bvp_two_point': TopicSpec(
    id: 'bvp_two_point',
    icon: Icons.straighten_rounded,
    fields: [
      TopicField(
        'a',
        labelKey: I18nKeys.topic_bvp_two_point_field_a_label,
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'b',
        labelKey: I18nKeys.topic_bvp_two_point_field_b_label,
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'alpha',
        labelKey: I18nKeys.topic_bvp_two_point_field_alpha_label,
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'beta',
        labelKey: I18nKeys.topic_bvp_two_point_field_beta_label,
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'N',
        labelKey: I18nKeys.topic_bvp_two_point_field_N_label,
        initial: '40',
        numeric: true,
      ),
      TopicField(
        'p',
        labelKey: I18nKeys.topic_bvp_two_point_field_p_label,
        initial: '0',
      ),
      TopicField(
        'q',
        labelKey: I18nKeys.topic_bvp_two_point_field_q_label,
        initial: '0',
      ),
      TopicField(
        'f',
        labelKey: I18nKeys.topic_bvp_two_point_field_f_label,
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
        labelKey: I18nKeys.topic_bvp_occurrence_field_case_label,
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
        labelKey: I18nKeys.topic_sturm_liouville_field_a_label,
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'b',
        labelKey: I18nKeys.topic_sturm_liouville_field_b_label,
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'N',
        labelKey: I18nKeys.topic_sturm_liouville_field_N_label,
        initial: '60',
        numeric: true,
      ),
      TopicField(
        'K',
        labelKey: I18nKeys.topic_sturm_liouville_field_K_label,
        initial: '3',
        numeric: true,
      ),
      TopicField(
        'p',
        labelKey: I18nKeys.topic_sturm_liouville_field_p_label,
        initial: '1',
      ),
      TopicField(
        'q',
        labelKey: I18nKeys.topic_sturm_liouville_field_q_label,
        initial: '0',
      ),
      TopicField(
        'w',
        labelKey: I18nKeys.topic_sturm_liouville_field_w_label,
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
        labelKey: I18nKeys.topic_bvp_nonhomogeneous_field_a_label,
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'b',
        labelKey: I18nKeys.topic_bvp_nonhomogeneous_field_b_label,
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'alpha',
        labelKey: I18nKeys.topic_bvp_nonhomogeneous_field_alpha_label,
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'beta',
        labelKey: I18nKeys.topic_bvp_nonhomogeneous_field_beta_label,
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'N',
        labelKey: I18nKeys.topic_bvp_nonhomogeneous_field_N_label,
        initial: '60',
        numeric: true,
      ),
      TopicField(
        'p',
        labelKey: I18nKeys.topic_bvp_nonhomogeneous_field_p_label,
        initial: '1',
      ),
      TopicField(
        'q',
        labelKey: I18nKeys.topic_bvp_nonhomogeneous_field_q_label,
        initial: '0',
      ),
      TopicField(
        'f',
        labelKey: I18nKeys.topic_bvp_nonhomogeneous_field_f_label,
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
        labelKey: I18nKeys.topic_sturm_liouville_singular_field_family_label,
        initial: 'bessel',
      ),
      TopicField(
        'K',
        labelKey: I18nKeys.topic_sturm_liouville_singular_field_K_label,
        initial: '4',
        numeric: true,
      ),
      TopicField(
        'nu',
        labelKey: I18nKeys.topic_sturm_liouville_singular_field_nu_label,
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'L',
        labelKey: I18nKeys.topic_sturm_liouville_singular_field_L_label,
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'a',
        labelKey: I18nKeys.topic_sturm_liouville_singular_field_a_label,
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'b',
        labelKey: I18nKeys.topic_sturm_liouville_singular_field_b_label,
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'N',
        labelKey: I18nKeys.topic_sturm_liouville_singular_field_N_label,
        initial: '80',
        numeric: true,
      ),
      TopicField(
        'p',
        labelKey: I18nKeys.topic_sturm_liouville_singular_field_p_label,
        initial: 'x*(1 - x)',
      ),
      TopicField(
        'q',
        labelKey: I18nKeys.topic_sturm_liouville_singular_field_q_label,
        initial: '0',
      ),
      TopicField(
        'w',
        labelKey: I18nKeys.topic_sturm_liouville_singular_field_w_label,
        initial: '1',
      ),
    ],
    examples: [
      'bessel, ν = 0, L = 1  →  J₀ zeros',
      'legendre  →  λ = n(n + 1)',
      'laguerre  →  λ = n',
    ],
  ),
};

final Map<String, TopicSpec> _bvpOrthogonalSeriesCatalog = {
  'orthogonal_series': TopicSpec(
    id: 'orthogonal_series',
    icon: Icons.multiline_chart_rounded,
    fields: [
      TopicField(
        'f',
        labelKey: I18nKeys.topic_orthogonal_series_field_f_label,
        initial: 'x',
      ),
      TopicField(
        'family',
        labelKey: I18nKeys.topic_orthogonal_series_field_family_label,
        initial: 'legendre',
      ),
      TopicField(
        'a',
        labelKey: I18nKeys.topic_orthogonal_series_field_a_label,
        initial: '-1',
        numeric: true,
      ),
      TopicField(
        'b',
        labelKey: I18nKeys.topic_orthogonal_series_field_b_label,
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'x0',
        labelKey: I18nKeys.topic_orthogonal_series_field_x0_label,
        initial: '0.5',
        numeric: true,
      ),
      TopicField(
        'N',
        labelKey: I18nKeys.topic_orthogonal_series_field_N_label,
        initial: '8',
        numeric: true,
      ),
      TopicField(
        'nu',
        labelKey: I18nKeys.topic_orthogonal_series_field_nu_label,
        initial: '0',
        numeric: true,
      ),
    ],
    examples: [
      'f(x) = x on [−1, 1]  →  Legendre P₁',
      'chebyshev, sine and cosine families are available',
    ],
  ),
};
