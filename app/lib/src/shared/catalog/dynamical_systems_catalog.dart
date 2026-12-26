part of 'topic_catalog.dart';

final Map<String, TopicSpec> _dynamicalSystemsCatalog = {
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
};

final Map<String, TopicSpec> _dynamicalSystemsAdvancedCatalog = {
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
};
