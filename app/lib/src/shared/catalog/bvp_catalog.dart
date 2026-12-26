part of 'topic_catalog.dart';

final Map<String, TopicSpec> _bvpCatalog = {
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
};

final Map<String, TopicSpec> _bvpOrthogonalSeriesCatalog = {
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
};
