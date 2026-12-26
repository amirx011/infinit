part of 'topic_catalog.dart';

final Map<String, TopicSpec> _specialFunctionsCatalog = {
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
};

final Map<String, TopicSpec> _specialFunctionSeriesCatalog = {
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
};
