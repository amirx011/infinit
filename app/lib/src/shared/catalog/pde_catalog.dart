part of 'topic_catalog.dart';

final Map<String, TopicSpec> _pdeCatalog = {
  'pde_first_order': TopicSpec(
    id: 'pde_first_order',
    icon: Icons.looks_one_rounded,
    fields: [
      TopicField(
        'a',
        labelKey: 'topic.pde_first_order.field.a.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'b',
        labelKey: 'topic.pde_first_order.field.b.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'c',
        labelKey: 'topic.pde_first_order.field.c.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'f',
        labelKey: 'topic.pde_first_order.field.f.label',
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
        labelKey: 'topic.pde_characteristics.field.a.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'b',
        labelKey: 'topic.pde_characteristics.field.b.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'p',
        labelKey: 'topic.pde_characteristics.field.p.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'q',
        labelKey: 'topic.pde_characteristics.field.q.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'f',
        labelKey: 'topic.pde_characteristics.field.f.label',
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
        labelKey: 'topic.pde_classify.field.A.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'B',
        labelKey: 'topic.pde_classify.field.B.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'C',
        labelKey: 'topic.pde_classify.field.C.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'D',
        labelKey: 'topic.pde_classify.field.D.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'E',
        labelKey: 'topic.pde_classify.field.E.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'F',
        labelKey: 'topic.pde_classify.field.F.label',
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
        labelKey: 'topic.pde_separation.field.A.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'C',
        labelKey: 'topic.pde_separation.field.C.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'L',
        labelKey: 'topic.pde_separation.field.L.label',
        initial: '3.141592653589793',
        numeric: true,
      ),
      TopicField(
        'n',
        labelKey: 'topic.pde_separation.field.n.label',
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
        labelKey: 'topic.heat.field.alpha.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'L',
        labelKey: 'topic.heat.field.L.label',
        initial: '3.141592653589793',
        numeric: true,
      ),
      TopicField(
        'n',
        labelKey: 'topic.heat.field.n.label',
        initial: '3',
        numeric: true,
      ),
      TopicField(
        'f',
        labelKey: 'topic.heat.field.f.label',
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
        labelKey: 'topic.wave.field.a.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'L',
        labelKey: 'topic.wave.field.L.label',
        initial: '3.141592653589793',
        numeric: true,
      ),
      TopicField(
        'n',
        labelKey: 'topic.wave.field.n.label',
        initial: '3',
        numeric: true,
      ),
      TopicField(
        'f',
        labelKey: 'topic.wave.field.f.label',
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
        labelKey: 'topic.laplace_pde.field.a.label',
        initial: '3.141592653589793',
        numeric: true,
      ),
      TopicField(
        'b',
        labelKey: 'topic.laplace_pde.field.b.label',
        initial: '3.141592653589793',
        numeric: true,
      ),
      TopicField(
        'n',
        labelKey: 'topic.laplace_pde.field.n.label',
        initial: '3',
        numeric: true,
      ),
      TopicField(
        'f',
        labelKey: 'topic.laplace_pde.field.f.label',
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
        labelKey: 'topic.heat_derivation.field.f.label',
        initial: 'sin(pi*x/L)',
      ),
      TopicField(
        'L',
        labelKey: 'topic.heat_derivation.field.L.label',
        initial: '3.141592653589793',
        numeric: true,
      ),
      TopicField(
        'alpha',
        labelKey: 'topic.heat_derivation.field.alpha.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'x0',
        labelKey: 'topic.heat_derivation.field.x0.label',
        initial: '0.5',
        numeric: true,
      ),
      TopicField(
        'N',
        labelKey: 'topic.heat_derivation.field.N.label',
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
        labelKey: 'topic.wave_derivation.field.f.label',
        initial: 'sin(pi*x/L)',
      ),
      TopicField(
        'g',
        labelKey: 'topic.wave_derivation.field.g.label',
        initial: '0',
      ),
      TopicField(
        'L',
        labelKey: 'topic.wave_derivation.field.L.label',
        initial: '3.141592653589793',
        numeric: true,
      ),
      TopicField(
        'c',
        labelKey: 'topic.wave_derivation.field.c.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'domain',
        labelKey: 'topic.wave_derivation.field.domain.label',
        initial: 'finite',
      ),
      TopicField(
        'x0',
        labelKey: 'topic.wave_derivation.field.x0.label',
        initial: '0.5',
        numeric: true,
      ),
      TopicField(
        'N',
        labelKey: 'topic.wave_derivation.field.N.label',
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
        labelKey: 'topic.heat_other_bc.field.bc.label',
        initial: 'insulated',
      ),
      TopicField(
        'f',
        labelKey: 'topic.heat_other_bc.field.f.label',
        initial: 'cos(pi*x/L)',
      ),
      TopicField(
        'L',
        labelKey: 'topic.heat_other_bc.field.L.label',
        initial: '3.141592653589793',
        numeric: true,
      ),
      TopicField(
        'alpha',
        labelKey: 'topic.heat_other_bc.field.alpha.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'h',
        labelKey: 'topic.heat_other_bc.field.h.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'u0',
        labelKey: 'topic.heat_other_bc.field.u0.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'u1',
        labelKey: 'topic.heat_other_bc.field.u1.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'x0',
        labelKey: 'topic.heat_other_bc.field.x0.label',
        initial: '0.5',
        numeric: true,
      ),
      TopicField(
        'N',
        labelKey: 'topic.heat_other_bc.field.N.label',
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
