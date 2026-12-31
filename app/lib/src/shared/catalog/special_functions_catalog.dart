part of 'topic_catalog.dart';

final Map<String, TopicSpec> _specialFunctionsCatalog = {
  'special_legendre': TopicSpec(
    id: 'special_legendre',
    icon: Icons.legend_toggle_rounded,
    fields: [
      TopicField(
        'n',
        labelKey: I18nKeys.topic_special_legendre_field_n_label,
        initial: '2',
        numeric: true,
      ),
      TopicField(
        'x',
        labelKey: I18nKeys.topic_special_legendre_field_x_label,
        initial: '0.5',
        numeric: true,
      ),
      TopicField(
        'q',
        labelKey: I18nKeys.topic_special_legendre_field_q_label,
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
        labelKey: I18nKeys.topic_special_bessel_field_nu_label,
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'x',
        labelKey: I18nKeys.topic_special_bessel_field_x_label,
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'terms',
        labelKey: I18nKeys.topic_special_bessel_field_terms_label,
        initial: '30',
        numeric: true,
      ),
    ],
    examples: ['J₀(1) ≈ 0.7652', 'ν = 1, x = 2'],
  ),
};

final Map<String, TopicSpec> _specialFunctionSeriesCatalog = {
  'bessel_series': TopicSpec(
    id: 'bessel_series',
    icon: Icons.functions_rounded,
    fields: [
      TopicField(
        'f',
        labelKey: I18nKeys.topic_bessel_series_field_f_label,
        initial: '1 - x^2',
      ),
      TopicField(
        'nu',
        labelKey: I18nKeys.topic_bessel_series_field_nu_label,
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'L',
        labelKey: I18nKeys.topic_bessel_series_field_L_label,
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'x0',
        labelKey: I18nKeys.topic_bessel_series_field_x0_label,
        initial: '0.5',
        numeric: true,
      ),
      TopicField(
        'N',
        labelKey: I18nKeys.topic_bessel_series_field_N_label,
        initial: '12',
        numeric: true,
      ),
    ],
    examples: [
      'f(x) = 1 − x², ν = 0, L = 1',
      'the partial sum vanishes at x = L',
    ],
  ),
};
