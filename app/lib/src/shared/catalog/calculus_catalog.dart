part of 'topic_catalog.dart';

final Map<String, TopicSpec> _calculusCatalog = {
  'transcendental': TopicSpec(
    id: 'transcendental',
    icon: Icons.show_chart_rounded,
    fields: [
      TopicField(
        'var',
        labelKey: I18nKeys.topic_transcendental_field_var_label,
        initial: 'x',
      ),
      TopicField(
        'f',
        labelKey: I18nKeys.topic_transcendental_field_f_label,
        initial: 'e^x*sin(x)',
      ),
      TopicField(
        'a',
        labelKey: I18nKeys.topic_transcendental_field_a_label,
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'x0',
        labelKey: I18nKeys.topic_transcendental_field_x0_label,
        initial: '0.5',
        numeric: true,
      ),
      TopicField(
        'N',
        labelKey: I18nKeys.topic_transcendental_field_N_label,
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
        labelKey: I18nKeys.topic_integration_techniques_field_var_label,
        initial: 'x',
      ),
      TopicField(
        'technique',
        labelKey: I18nKeys.topic_integration_techniques_field_technique_label,
        initial: 'parts',
      ),
      TopicField(
        'f',
        labelKey: I18nKeys.topic_integration_techniques_field_f_label,
        initial: 'x*e^x',
      ),
      TopicField(
        'a',
        labelKey: I18nKeys.topic_integration_techniques_field_a_label,
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'b',
        labelKey: I18nKeys.topic_integration_techniques_field_b_label,
        initial: '1',
        numeric: true,
      ),
    ],
    examples: [
      '∫ x eˣ dx  →  integration by parts',
      '∫ 1/(x² − 4) dx  →  partial fractions',
    ],
  ),
};
