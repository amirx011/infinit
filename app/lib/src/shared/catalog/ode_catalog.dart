part of 'topic_catalog.dart';

final Map<String, TopicSpec> _odeFirstOrderCatalog = {
  'growth_decay': TopicSpec(
    id: 'growth_decay',
    icon: Icons.trending_up_rounded,
    fields: [
      TopicField(
        'k',
        labelKey: 'topic.growth_decay.field.k.label',
        initial: '0.2',
        numeric: true,
      ),
      TopicField(
        'y0',
        labelKey: 'topic.growth_decay.field.y0.label',
        initial: '100',
        numeric: true,
      ),
      TopicField(
        't',
        labelKey: 'topic.growth_decay.field.t.label',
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
        labelKey: 'topic.cooling.field.k.label',
        initial: '0.1',
        numeric: true,
      ),
      TopicField(
        'room',
        labelKey: 'topic.cooling.field.room.label',
        initial: '20',
        numeric: true,
      ),
      TopicField(
        't0',
        labelKey: 'topic.cooling.field.t0.label',
        initial: '90',
        numeric: true,
      ),
      TopicField(
        't',
        labelKey: 'topic.cooling.field.t.label',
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
        labelKey: 'topic.logistic.field.r.label',
        initial: '0.5',
        numeric: true,
      ),
      TopicField(
        'K',
        labelKey: 'topic.logistic.field.K.label',
        initial: '1000',
        numeric: true,
      ),
      TopicField(
        'p0',
        labelKey: 'topic.logistic.field.p0.label',
        initial: '50',
        numeric: true,
      ),
      TopicField(
        't',
        labelKey: 'topic.logistic.field.t.label',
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
        labelKey: 'topic.mixing.field.V0.label',
        initial: '100',
        numeric: true,
      ),
      TopicField(
        'q0',
        labelKey: 'topic.mixing.field.q0.label',
        initial: '10',
        numeric: true,
      ),
      TopicField(
        'rin',
        labelKey: 'topic.mixing.field.rin.label',
        initial: '5',
        numeric: true,
      ),
      TopicField(
        'rout',
        labelKey: 'topic.mixing.field.rout.label',
        initial: '5',
        numeric: true,
      ),
      TopicField(
        'cin',
        labelKey: 'topic.mixing.field.cin.label',
        initial: '0.2',
        numeric: true,
      ),
      TopicField(
        't',
        labelKey: 'topic.mixing.field.t.label',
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
        labelKey: 'topic.circuit.field.m.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'c',
        labelKey: 'topic.circuit.field.c.label',
        initial: '0.5',
        numeric: true,
      ),
      TopicField(
        'k',
        labelKey: 'topic.circuit.field.k.label',
        initial: '4',
        numeric: true,
      ),
      TopicField(
        'f0',
        labelKey: 'topic.circuit.field.f0.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'w',
        labelKey: 'topic.circuit.field.w.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'y0',
        labelKey: 'topic.circuit.field.y0.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'v0',
        labelKey: 'topic.circuit.field.v0.label',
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
        labelKey: 'topic.falling_body.field.m.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'k',
        labelKey: 'topic.falling_body.field.k.label',
        initial: '0.5',
        numeric: true,
      ),
      TopicField(
        'g',
        labelKey: 'topic.falling_body.field.g.label',
        initial: '9.81',
        numeric: true,
      ),
      TopicField(
        'v0',
        labelKey: 'topic.falling_body.field.v0.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        't',
        labelKey: 'topic.falling_body.field.t.label',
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
        labelKey: 'topic.euler.field.f.label',
        hintKey: 'topic.euler.field.f.hint',
        initial: 'x + y',
      ),
      TopicField(
        'x0',
        labelKey: 'topic.euler.field.x0.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'y0',
        labelKey: 'topic.euler.field.y0.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'h',
        labelKey: 'topic.euler.field.h.label',
        initial: '0.1',
        numeric: true,
      ),
      TopicField(
        'n',
        labelKey: 'topic.euler.field.n.label',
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
      TopicField('f', labelKey: 'topic.heun.field.f.label', initial: 'x + y'),
      TopicField(
        'x0',
        labelKey: 'topic.heun.field.x0.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'y0',
        labelKey: 'topic.heun.field.y0.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'h',
        labelKey: 'topic.heun.field.h.label',
        initial: '0.1',
        numeric: true,
      ),
      TopicField(
        'n',
        labelKey: 'topic.heun.field.n.label',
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
      TopicField('f', labelKey: 'topic.rk4.field.f.label', initial: 'x + y'),
      TopicField(
        'x0',
        labelKey: 'topic.rk4.field.x0.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'y0',
        labelKey: 'topic.rk4.field.y0.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'h',
        labelKey: 'topic.rk4.field.h.label',
        initial: '0.1',
        numeric: true,
      ),
      TopicField(
        'n',
        labelKey: 'topic.rk4.field.n.label',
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
        labelKey: 'topic.multistep.field.f.label',
        hintKey: 'topic.multistep.field.f.hint',
        initial: 'x + y',
      ),
      TopicField(
        'x0',
        labelKey: 'topic.multistep.field.x0.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'y0',
        labelKey: 'topic.multistep.field.y0.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'h',
        labelKey: 'topic.multistep.field.h.label',
        initial: '0.1',
        numeric: true,
      ),
      TopicField(
        'n',
        labelKey: 'topic.multistep.field.n.label',
        initial: '10',
        numeric: true,
      ),
      TopicField(
        'order',
        labelKey: 'topic.multistep.field.order.label',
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
        labelKey: 'topic.error_convergence.field.f.label',
        hintKey: 'topic.error_convergence.field.f.hint',
        initial: 'x + y',
      ),
      TopicField(
        'x0',
        labelKey: 'topic.error_convergence.field.x0.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'y0',
        labelKey: 'topic.error_convergence.field.y0.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'h',
        labelKey: 'topic.error_convergence.field.h.label',
        initial: '0.1',
        numeric: true,
      ),
      TopicField(
        'n',
        labelKey: 'topic.error_convergence.field.n.label',
        initial: '10',
        numeric: true,
      ),
      TopicField(
        'method',
        labelKey: 'topic.error_convergence.field.method.label',
        hintKey: 'topic.error_convergence.field.method.hint',
        initial: '3',
        numeric: true,
      ),
      TopicField(
        'exact',
        labelKey: 'topic.error_convergence.field.exact.label',
        hintKey: 'topic.error_convergence.field.exact.hint',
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
        labelKey: 'topic.ode_linear.field.coeffs.label',
        hintKey: 'topic.ode_linear.field.coeffs.hint',
        initial: '1, 0, 1',
      ),
      TopicField(
        'ics',
        labelKey: 'topic.ode_linear.field.ics.label',
        hintKey: 'topic.ode_linear.field.ics.hint',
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
        labelKey: 'topic.ode_stiff.field.f.label',
        initial: '-50*(y - cos(x))',
      ),
      TopicField(
        'x0',
        labelKey: 'topic.ode_stiff.field.x0.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'y0',
        labelKey: 'topic.ode_stiff.field.y0.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'xend',
        labelKey: 'topic.ode_stiff.field.xend.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'h',
        labelKey: 'topic.ode_stiff.field.h.label',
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
        labelKey: 'topic.series_power.field.p.label',
        initial: '0',
      ),
      TopicField(
        'q',
        labelKey: 'topic.series_power.field.q.label',
        initial: '1',
      ),
      TopicField(
        'x0',
        labelKey: 'topic.series_power.field.x0.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'terms',
        labelKey: 'topic.series_power.field.terms.label',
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
        labelKey: 'topic.series_singular_points.field.p.label',
        initial: '-1/(2*x)',
      ),
      TopicField(
        'q',
        labelKey: 'topic.series_singular_points.field.q.label',
        initial: '(1+x)/(2*x^2)',
      ),
      TopicField(
        'x0',
        labelKey: 'topic.series_singular_points.field.x0.label',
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
        labelKey: 'topic.series_frobenius.field.p.label',
        initial: '-1/(2*x)',
      ),
      TopicField(
        'q',
        labelKey: 'topic.series_frobenius.field.q.label',
        initial: '(1+x)/(2*x^2)',
      ),
      TopicField(
        'x0',
        labelKey: 'topic.series_frobenius.field.x0.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'terms',
        labelKey: 'topic.series_frobenius.field.terms.label',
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
        labelKey: 'topic.euler_equations.field.a.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'b',
        labelKey: 'topic.euler_equations.field.b.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'c',
        labelKey: 'topic.euler_equations.field.c.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'd',
        labelKey: 'topic.euler_equations.field.d.label',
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
        labelKey: 'topic.system_theory.field.matrix.label',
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
        labelKey: 'topic.system_complex_eigen.field.matrix.label',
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
        labelKey: 'topic.system_fundamental.field.matrix.label',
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
        labelKey: 'topic.system_repeated.field.matrix.label',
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
        labelKey: 'topic.system_nonhomogeneous.field.matrix.label',
        initial: '1, 0; 0, 2',
        matrix: true,
      ),
      TopicField(
        'f',
        labelKey: 'topic.system_nonhomogeneous.field.f.label',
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
        labelKey: 'topic.system_rk4.field.f.label',
        initial: 'x - 0.5*x*y',
      ),
      TopicField(
        'g',
        labelKey: 'topic.system_rk4.field.g.label',
        initial: '-y + 0.1*x*y',
      ),
      TopicField(
        't0',
        labelKey: 'topic.system_rk4.field.t0.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'T',
        labelKey: 'topic.system_rk4.field.T.label',
        initial: '5',
        numeric: true,
      ),
      TopicField(
        'h',
        labelKey: 'topic.system_rk4.field.h.label',
        initial: '0.05',
        numeric: true,
      ),
      TopicField(
        'x0',
        labelKey: 'topic.system_rk4.field.x0.label',
        initial: '2',
        numeric: true,
      ),
      TopicField(
        'y0',
        labelKey: 'topic.system_rk4.field.y0.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'method',
        labelKey: 'topic.system_rk4.field.method.label',
        initial: 'rk4',
      ),
    ],
    examples: [
      'x′ = x − 0.5xy, y′ = −y + 0.1xy',
      'x₀ = 2, y₀ = 1, T = 5, h = 0.05',
    ],
  ),
};
