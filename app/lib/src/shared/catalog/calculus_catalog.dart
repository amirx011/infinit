part of 'topic_catalog.dart';

final Map<String, TopicSpec> _calculusCatalog = {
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
};
