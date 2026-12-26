part of 'topic_catalog.dart';

final Map<String, TopicSpec> _geometryAnalyticCatalog = {
  'geom_riemann_metric': TopicSpec(
    id: 'geom_riemann_metric',
    icon: Icons.public_rounded,
    fields: [
      _choiceFieldWithKey(
        'task',
        'all',
        _riemannTaskChoices,
        'topic.field.task',
      ),
      _textFieldWithKey('guu', '1', 'topic.geom_riemann_metric.field.guu'),
      _textFieldWithKey('guv', '0', 'topic.geom_riemann_metric.field.guv'),
      _textFieldWithKey(
        'gvv',
        'sin(u)^2',
        'topic.geom_riemann_metric.field.gvv',
      ),
      _textFieldWithKey('u0', '1', 'topic.geom_riemann_metric.field.u0'),
      _textFieldWithKey('v0', '0.5', 'topic.geom_riemann_metric.field.v0'),
    ],
    examples: [
      'unit sphere metric: K = 1',
      'Poincare half-plane: K = -1',
      'flat polar chart: K = 0',
    ],
  ),
  'geom_conic_properties': TopicSpec(
    id: 'geom_conic_properties',
    icon: Icons.architecture_rounded,
    fields: [
      _choiceFieldWithKey(
        'task',
        'elements',
        _conicPropertyChoices,
        'topic.field.task',
      ),
      _textFieldWithKey('a', '1', 'topic.field.a'),
      _textFieldWithKey('b', '0', 'topic.field.b'),
      _textFieldWithKey('c', '4', 'topic.field.c'),
      _textFieldWithKey('d', '0', 'topic.field.conic_d'),
      _textFieldWithKey('e', '0', 'topic.field.conic_e'),
      _textFieldWithKey('f', '-4', 'topic.field.conic_f'),
      _textFieldWithKey('px', '3', 'topic.field.point_x'),
      _textFieldWithKey('py', '0', 'topic.field.point_y'),
    ],
    examples: [
      'x^2/4 + y^2 = 1: e = 0.8660, latus rectum 1',
      'polar of (3, 0): 3x = 4',
      'tangents from (3, 0) touch at y = +-sqrt(5)/3',
    ],
  ),
  'geom_conic_classify': TopicSpec(
    id: 'geom_conic_classify',
    icon: Icons.adjust_rounded,
    fields: [
      TopicField(
        'a',
        labelKey: 'topic.geom_conic_classify.field.a.label',
        initial: '1',
      ),
      TopicField(
        'b',
        labelKey: 'topic.geom_conic_classify.field.b.label',
        initial: '0',
      ),
      TopicField(
        'c',
        labelKey: 'topic.geom_conic_classify.field.c.label',
        initial: '1',
      ),
      TopicField(
        'd',
        labelKey: 'topic.geom_conic_classify.field.d.label',
        initial: '-2',
      ),
      TopicField(
        'e',
        labelKey: 'topic.geom_conic_classify.field.e.label',
        initial: '0',
      ),
      TopicField(
        'f',
        labelKey: 'topic.geom_conic_classify.field.f.label',
        initial: '0',
      ),
    ],
    examples: [
      'x² + y² − 2x = 0  →  circle',
      'x² − y² = 1  →  hyperbola',
      'y² − x = 0  →  parabola',
    ],
  ),
  'geom_quadric_classify': TopicSpec(
    id: 'geom_quadric_classify',
    icon: Icons.blur_circular_rounded,
    fields: [
      TopicField(
        'a',
        labelKey: 'topic.geom_quadric_classify.field.a.label',
        initial: '1',
      ),
      TopicField(
        'b',
        labelKey: 'topic.geom_quadric_classify.field.b.label',
        initial: '1',
      ),
      TopicField(
        'c',
        labelKey: 'topic.geom_quadric_classify.field.c.label',
        initial: '1',
      ),
      TopicField(
        'd',
        labelKey: 'topic.geom_quadric_classify.field.d.label',
        initial: '0',
      ),
      TopicField(
        'e',
        labelKey: 'topic.geom_quadric_classify.field.e.label',
        initial: '0',
      ),
      TopicField(
        'f',
        labelKey: 'topic.geom_quadric_classify.field.f.label',
        initial: '0',
      ),
      TopicField(
        'g',
        labelKey: 'topic.geom_quadric_classify.field.g.label',
        initial: '0',
      ),
      TopicField(
        'h',
        labelKey: 'topic.geom_quadric_classify.field.h.label',
        initial: '0',
      ),
      TopicField(
        'i',
        labelKey: 'topic.geom_quadric_classify.field.i.label',
        initial: '0',
      ),
      TopicField(
        'j',
        labelKey: 'topic.geom_quadric_classify.field.j.label',
        initial: '-1',
      ),
    ],
    examples: [
      'x² + y² + z² = 1  →  ellipsoid',
      'x² + y² − z² = 1  →  one sheet',
      'x² + y² − z² = 0  →  cone',
    ],
  ),
  'geom_quadratic_form': TopicSpec(
    id: 'geom_quadratic_form',
    icon: Icons.grid_4x4_rounded,
    fields: [
      TopicField(
        'n',
        labelKey: 'topic.geom_quadratic_form.field.n.label',
        initial: '2',
        numeric: true,
      ),
      TopicField(
        'm',
        labelKey: 'topic.geom_quadratic_form.field.m.label',
        initial: '1, 2; 2, 1',
        matrix: true,
      ),
    ],
    examples: [
      '[[1, 2], [2, 1]]  →  indefinite',
      'diag(1, 2, 3)  →  positive definite',
      '[[0, 1], [1, 0]]  →  indefinite',
    ],
  ),
  'geom_least_squares_fit': TopicSpec(
    id: 'geom_least_squares_fit',
    icon: Icons.show_chart_rounded,
    fields: [
      TopicField(
        'xs',
        labelKey: 'topic.geom_least_squares_fit.field.xs.label',
        initial: '0, 1, 2, 3',
      ),
      TopicField(
        'ys',
        labelKey: 'topic.geom_least_squares_fit.field.ys.label',
        initial: '1, 3, 2, 5',
      ),
      TopicField(
        'degree',
        labelKey: 'topic.geom_least_squares_fit.field.degree.label',
        initial: '1',
        numeric: true,
      ),
    ],
    examples: [
      'line through (0, 1), (1, 3), (2, 2), (3, 5)',
      'exact quadratic through four points',
      'degree 3 with too few points  →  refused',
    ],
  ),
  'geom_surface_tangent': TopicSpec(
    id: 'geom_surface_tangent',
    icon: Icons.architecture_rounded,
    fields: [
      TopicField(
        'form',
        labelKey: 'topic.geom_surface_tangent.field.form.label',
        initial: 'parametric',
        choices: [
          TopicChoice(
            'parametric',
            'topic.geom_surface_tangent.form.parametric',
          ),
          TopicChoice('graph', 'topic.geom_surface_tangent.form.graph'),
        ],
      ),
      TopicField(
        'x',
        labelKey: 'topic.geom_surface_tangent.field.x.label',
        initial: 'sin(u)*cos(v)',
      ),
      TopicField(
        'y',
        labelKey: 'topic.geom_surface_tangent.field.y.label',
        initial: 'sin(u)*sin(v)',
      ),
      TopicField(
        'z',
        labelKey: 'topic.geom_surface_tangent.field.z.label',
        initial: 'cos(u)',
      ),
      TopicField(
        'f',
        labelKey: 'topic.geom_surface_tangent.field.f.label',
        initial: 'x^2 + y^2',
      ),
      TopicField(
        'u0',
        labelKey: 'topic.geom_surface_tangent.field.u0.label',
        initial: 'pi/2',
      ),
      TopicField(
        'v0',
        labelKey: 'topic.geom_surface_tangent.field.v0.label',
        initial: '0',
      ),
    ],
    examples: [
      'unit sphere at (π/2, 0)',
      'z = x² + y² at (1, 0)',
      'normal and tangent plane',
    ],
  ),
  'geom_first_fundamental': TopicSpec(
    id: 'geom_first_fundamental',
    icon: Icons.straighten_rounded,
    fields: [
      TopicField(
        'form',
        labelKey: 'topic.geom_first_fundamental.field.form.label',
        initial: 'parametric',
        choices: [
          TopicChoice(
            'parametric',
            'topic.geom_first_fundamental.form.parametric',
          ),
          TopicChoice('graph', 'topic.geom_first_fundamental.form.graph'),
        ],
      ),
      TopicField(
        'x',
        labelKey: 'topic.geom_first_fundamental.field.x.label',
        initial: 'sin(u)*cos(v)',
      ),
      TopicField(
        'y',
        labelKey: 'topic.geom_first_fundamental.field.y.label',
        initial: 'sin(u)*sin(v)',
      ),
      TopicField(
        'z',
        labelKey: 'topic.geom_first_fundamental.field.z.label',
        initial: 'cos(u)',
      ),
      TopicField(
        'f',
        labelKey: 'topic.geom_first_fundamental.field.f.label',
        initial: 'x^2 + y^2',
      ),
      TopicField(
        'u0',
        labelKey: 'topic.geom_first_fundamental.field.u0.label',
        initial: 'pi/2',
      ),
      TopicField(
        'v0',
        labelKey: 'topic.geom_first_fundamental.field.v0.label',
        initial: '0',
      ),
    ],
    examples: [
      'E, F, G of the unit sphere',
      'line element and area element',
      'angle between the parameter curves',
    ],
  ),
  'geom_second_fundamental': TopicSpec(
    id: 'geom_second_fundamental',
    icon: Icons.layers_rounded,
    fields: [
      TopicField(
        'form',
        labelKey: 'topic.geom_second_fundamental.field.form.label',
        initial: 'parametric',
        choices: [
          TopicChoice(
            'parametric',
            'topic.geom_second_fundamental.form.parametric',
          ),
          TopicChoice('graph', 'topic.geom_second_fundamental.form.graph'),
        ],
      ),
      TopicField(
        'x',
        labelKey: 'topic.geom_second_fundamental.field.x.label',
        initial: 'sin(u)*cos(v)',
      ),
      TopicField(
        'y',
        labelKey: 'topic.geom_second_fundamental.field.y.label',
        initial: 'sin(u)*sin(v)',
      ),
      TopicField(
        'z',
        labelKey: 'topic.geom_second_fundamental.field.z.label',
        initial: 'cos(u)',
      ),
      TopicField(
        'f',
        labelKey: 'topic.geom_second_fundamental.field.f.label',
        initial: 'x^2 + y^2',
      ),
      TopicField(
        'u0',
        labelKey: 'topic.geom_second_fundamental.field.u0.label',
        initial: 'pi/2',
      ),
      TopicField(
        'v0',
        labelKey: 'topic.geom_second_fundamental.field.v0.label',
        initial: '0',
      ),
    ],
    examples: [
      'e, f, g of the unit sphere',
      'Weingarten map',
      'mixed partials agree',
    ],
  ),
  'geom_surface_curvature': TopicSpec(
    id: 'geom_surface_curvature',
    icon: Icons.blur_on_rounded,
    fields: [
      TopicField(
        'form',
        labelKey: 'topic.geom_surface_curvature.field.form.label',
        initial: 'parametric',
        choices: [
          TopicChoice(
            'parametric',
            'topic.geom_surface_curvature.form.parametric',
          ),
          TopicChoice('graph', 'topic.geom_surface_curvature.form.graph'),
        ],
      ),
      TopicField(
        'x',
        labelKey: 'topic.geom_surface_curvature.field.x.label',
        initial: 'sin(u)*cos(v)',
      ),
      TopicField(
        'y',
        labelKey: 'topic.geom_surface_curvature.field.y.label',
        initial: 'sin(u)*sin(v)',
      ),
      TopicField(
        'z',
        labelKey: 'topic.geom_surface_curvature.field.z.label',
        initial: 'cos(u)',
      ),
      TopicField(
        'f',
        labelKey: 'topic.geom_surface_curvature.field.f.label',
        initial: 'x^2 + y^2',
      ),
      TopicField(
        'u0',
        labelKey: 'topic.geom_surface_curvature.field.u0.label',
        initial: 'pi/2',
      ),
      TopicField(
        'v0',
        labelKey: 'topic.geom_surface_curvature.field.v0.label',
        initial: '0',
      ),
    ],
    examples: [
      'unit sphere  →  K = 1, H = −1',
      'saddle z = x² − y²  →  K < 0',
      'cylinder  →  parabolic',
    ],
  ),
  'geom_surface_curves': TopicSpec(
    id: 'geom_surface_curves',
    icon: Icons.gesture_rounded,
    fields: [
      TopicField(
        'form',
        labelKey: 'topic.geom_surface_curves.field.form.label',
        initial: 'parametric',
        choices: [
          TopicChoice(
            'parametric',
            'topic.geom_surface_curves.form.parametric',
          ),
          TopicChoice('graph', 'topic.geom_surface_curves.form.graph'),
        ],
      ),
      TopicField(
        'x',
        labelKey: 'topic.geom_surface_curves.field.x.label',
        initial: 'sin(u)*cos(v)',
      ),
      TopicField(
        'y',
        labelKey: 'topic.geom_surface_curves.field.y.label',
        initial: 'sin(u)*sin(v)',
      ),
      TopicField(
        'z',
        labelKey: 'topic.geom_surface_curves.field.z.label',
        initial: 'cos(u)',
      ),
      TopicField(
        'f',
        labelKey: 'topic.geom_surface_curves.field.f.label',
        initial: 'x^2 + y^2',
      ),
      TopicField(
        'u0',
        labelKey: 'topic.geom_surface_curves.field.u0.label',
        initial: 'pi/2',
      ),
      TopicField(
        'v0',
        labelKey: 'topic.geom_surface_curves.field.v0.label',
        initial: '0',
      ),
      TopicField(
        'theta',
        labelKey: 'topic.geom_surface_curves.field.theta.label',
        initial: '0',
        numeric: true,
      ),
    ],
    examples: [
      'normal section at 0°',
      'principal curvatures',
      'asymptotic directions of a saddle',
    ],
  ),
  'geom_christoffel': TopicSpec(
    id: 'geom_christoffel',
    icon: Icons.grid_on_rounded,
    fields: [
      TopicField(
        'form',
        labelKey: 'topic.geom_christoffel.field.form.label',
        initial: 'parametric',
        choices: [
          TopicChoice('parametric', 'topic.geom_christoffel.form.parametric'),
          TopicChoice('graph', 'topic.geom_christoffel.form.graph'),
        ],
      ),
      TopicField(
        'x',
        labelKey: 'topic.geom_christoffel.field.x.label',
        initial: 'sin(u)*cos(v)',
      ),
      TopicField(
        'y',
        labelKey: 'topic.geom_christoffel.field.y.label',
        initial: 'sin(u)*sin(v)',
      ),
      TopicField(
        'z',
        labelKey: 'topic.geom_christoffel.field.z.label',
        initial: 'cos(u)',
      ),
      TopicField(
        'f',
        labelKey: 'topic.geom_christoffel.field.f.label',
        initial: 'x^2 + y^2',
      ),
      TopicField(
        'u0',
        labelKey: 'topic.geom_christoffel.field.u0.label',
        initial: 'pi/2',
      ),
      TopicField(
        'v0',
        labelKey: 'topic.geom_christoffel.field.v0.label',
        initial: '0',
      ),
    ],
    examples: [
      'six symbols of the unit sphere',
      'metric compatibility',
      'paraboloid symbols',
    ],
  ),
  'geom_geodesics': TopicSpec(
    id: 'geom_geodesics',
    icon: Icons.route_rounded,
    fields: [
      TopicField(
        'form',
        labelKey: 'topic.geom_geodesics.field.form.label',
        initial: 'parametric',
        choices: [
          TopicChoice('parametric', 'topic.geom_geodesics.form.parametric'),
          TopicChoice('graph', 'topic.geom_geodesics.form.graph'),
        ],
      ),
      TopicField(
        'x',
        labelKey: 'topic.geom_geodesics.field.x.label',
        initial: 'sin(u)*cos(v)',
      ),
      TopicField(
        'y',
        labelKey: 'topic.geom_geodesics.field.y.label',
        initial: 'sin(u)*sin(v)',
      ),
      TopicField(
        'z',
        labelKey: 'topic.geom_geodesics.field.z.label',
        initial: 'cos(u)',
      ),
      TopicField(
        'f',
        labelKey: 'topic.geom_geodesics.field.f.label',
        initial: 'x^2 + y^2',
      ),
      TopicField(
        'u0',
        labelKey: 'topic.geom_geodesics.field.u0.label',
        initial: 'pi/2',
      ),
      TopicField(
        'v0',
        labelKey: 'topic.geom_geodesics.field.v0.label',
        initial: '0',
      ),
      TopicField(
        'theta',
        labelKey: 'topic.geom_geodesics.field.theta.label',
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'speed',
        labelKey: 'topic.geom_geodesics.field.speed.label',
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'tmax',
        labelKey: 'topic.geom_geodesics.field.tmax.label',
        initial: '3',
        numeric: true,
      ),
      TopicField(
        'steps',
        labelKey: 'topic.geom_geodesics.field.steps.label',
        initial: '60',
        numeric: true,
      ),
    ],
    examples: [
      'great circle on the sphere',
      'helix on the cylinder',
      'constant-speed numeric path',
    ],
  ),
  'geom_global_surface': TopicSpec(
    id: 'geom_global_surface',
    icon: Icons.travel_explore_rounded,
    fields: [
      TopicField(
        'case',
        labelKey: 'topic.geom_global_surface.field.case.label',
        initial: 'gauss_bonnet',
        choices: [
          TopicChoice(
            'gauss_bonnet',
            'topic.geom_global_surface.case.gauss_bonnet',
          ),
          TopicChoice(
            'parallel_transport',
            'topic.geom_global_surface.case.parallel_transport',
          ),
          TopicChoice(
            'minimal_surface',
            'topic.geom_global_surface.case.minimal_surface',
          ),
        ],
      ),
      TopicField(
        'form',
        labelKey: 'topic.geom_global_surface.field.form.label',
        initial: 'parametric',
        choices: [
          TopicChoice(
            'parametric',
            'topic.geom_global_surface.form.parametric',
          ),
          TopicChoice('graph', 'topic.geom_global_surface.form.graph'),
        ],
      ),
      TopicField(
        'x',
        labelKey: 'topic.geom_global_surface.field.x.label',
        initial: 'sin(u)*cos(v)',
      ),
      TopicField(
        'y',
        labelKey: 'topic.geom_global_surface.field.y.label',
        initial: 'sin(u)*sin(v)',
      ),
      TopicField(
        'z',
        labelKey: 'topic.geom_global_surface.field.z.label',
        initial: 'cos(u)',
      ),
      TopicField(
        'f',
        labelKey: 'topic.geom_global_surface.field.f.label',
        initial: 'x^2 + y^2',
      ),
      TopicField(
        'u1',
        labelKey: 'topic.geom_global_surface.field.u1.label',
        initial: '0',
      ),
      TopicField(
        'u2',
        labelKey: 'topic.geom_global_surface.field.u2.label',
        initial: 'pi',
      ),
      TopicField(
        'v1',
        labelKey: 'topic.geom_global_surface.field.v1.label',
        initial: '0',
      ),
      TopicField(
        'v2',
        labelKey: 'topic.geom_global_surface.field.v2.label',
        initial: '2*pi',
      ),
      TopicField(
        'chi',
        labelKey: 'topic.geom_global_surface.field.chi.label',
        initial: '2',
        numeric: true,
      ),
      TopicField(
        'samples',
        labelKey: 'topic.geom_global_surface.field.samples.label',
        initial: '64',
        numeric: true,
      ),
      TopicField(
        'curve_u',
        labelKey: 'topic.geom_global_surface.field.curve_u.label',
        initial: 'pi/3',
      ),
      TopicField(
        'curve_v',
        labelKey: 'topic.geom_global_surface.field.curve_v.label',
        initial: 't',
      ),
      TopicField(
        't0',
        labelKey: 'topic.geom_global_surface.field.t0.label',
        initial: '0',
      ),
      TopicField(
        't1',
        labelKey: 'topic.geom_global_surface.field.t1.label',
        initial: '2*pi',
      ),
      TopicField(
        'vector_u',
        labelKey: 'topic.geom_global_surface.field.vector_u.label',
        initial: '0',
      ),
      TopicField(
        'vector_v',
        labelKey: 'topic.geom_global_surface.field.vector_v.label',
        initial: '1',
      ),
      TopicField(
        'steps',
        labelKey: 'topic.geom_global_surface.field.steps.label',
        initial: '480',
        numeric: true,
      ),
    ],
    examples: [
      'unit sphere  →  total curvature 4π',
      'torus  →  total curvature 0',
      'latitude circle  →  holonomy = solid angle',
      'catenoid  →  H = 0',
    ],
  ),
  'geom_projective_2d': TopicSpec(
    id: 'geom_projective_2d',
    icon: Icons.filter_center_focus_rounded,
    fields: [
      TopicField(
        'case',
        labelKey: 'topic.geom_projective_2d.field.case.label',
        initial: 'homography',
        choices: [
          TopicChoice('homography', 'topic.geom_projective_2d.case.homography'),
          TopicChoice('duality', 'topic.geom_projective_2d.case.duality'),
        ],
      ),
      TopicField(
        'givens',
        labelKey: 'topic.geom_projective_2d.field.givens.label',
        initial: 'matrix',
        choices: [
          TopicChoice('matrix', 'topic.geom_projective_2d.givens.matrix'),
          TopicChoice(
            'correspondences',
            'topic.geom_projective_2d.givens.correspondences',
          ),
        ],
      ),
      TopicField(
        'conic',
        labelKey: 'topic.geom_projective_2d.field.conic.label',
        initial: '1, 0, 0; 0, 1, 0; 0, 0, -1',
        matrix: true,
      ),
      TopicField(
        'h',
        labelKey: 'topic.geom_projective_2d.field.h.label',
        initial: '1, 0, 0; 0, 1, 0; 1, 0, 1',
        matrix: true,
      ),
      TopicField(
        'src',
        labelKey: 'topic.geom_projective_2d.field.src.label',
        initial: '0,0; 1,0; 1,1; 0,1',
      ),
      TopicField(
        'dst',
        labelKey: 'topic.geom_projective_2d.field.dst.label',
        initial: '0,0; 2,0; 3,2; 0,1',
      ),
      TopicField(
        'p',
        labelKey: 'topic.geom_projective_2d.field.p.label',
        initial: '0, 1',
      ),
      TopicField(
        'line',
        labelKey: 'topic.geom_projective_2d.field.line.label',
        initial: '1, 0, 0',
      ),
      TopicField(
        'points',
        labelKey: 'topic.geom_projective_2d.field.points.label',
        initial: '0,0; 1,0; 2,0; 4,0',
      ),
    ],
    examples: [
      'point and line images under a homography',
      'cross ratio of four collinear points',
      'incidence is preserved',
    ],
  ),
  'geom_barycentric': TopicSpec(
    id: 'geom_barycentric',
    icon: Icons.pie_chart_outline_rounded,
    fields: [
      TopicField(
        'case',
        labelKey: 'topic.geom_barycentric.field.case.label',
        initial: 'point',
        choices: [
          TopicChoice('point', 'topic.geom_barycentric.case.point'),
          TopicChoice('weights', 'topic.geom_barycentric.case.weights'),
          TopicChoice('trilinear', 'topic.geom_barycentric.case.trilinear'),
        ],
      ),
      TopicField(
        'a',
        labelKey: 'topic.geom_barycentric.field.a.label',
        initial: '0, 0',
      ),
      TopicField(
        'b',
        labelKey: 'topic.geom_barycentric.field.b.label',
        initial: '1, 0',
      ),
      TopicField(
        'c',
        labelKey: 'topic.geom_barycentric.field.c.label',
        initial: '0, 1',
      ),
      TopicField(
        'p',
        labelKey: 'topic.geom_barycentric.field.p.label',
        initial: '1/4, 1/4',
      ),
      TopicField(
        'weights',
        labelKey: 'topic.geom_barycentric.field.weights.label',
        initial: '1/3, 1/3, 1/3',
      ),
      TopicField(
        'tri',
        labelKey: 'topic.geom_barycentric.field.tri.label',
        initial: '1, 1, 1',
      ),
    ],
    examples: [
      'centroid of the reference triangle',
      'point on an edge',
      'trilinears 1 : 1 : 1 give the incenter',
    ],
  ),
  'geom_resultant_elim': TopicSpec(
    id: 'geom_resultant_elim',
    icon: Icons.functions_rounded,
    fields: [
      TopicField(
        'case',
        labelKey: 'topic.geom_resultant_elim.field.case.label',
        initial: 'resultant',
        choices: [
          TopicChoice('resultant', 'topic.geom_resultant_elim.case.resultant'),
          TopicChoice(
            'implicitize',
            'topic.geom_resultant_elim.case.implicitize',
          ),
        ],
      ),
      TopicField(
        'var',
        labelKey: 'topic.geom_resultant_elim.field.var.label',
        initial: 'x',
      ),
      TopicField(
        'param',
        labelKey: 'topic.geom_resultant_elim.field.param.label',
        initial: 't',
      ),
      TopicField(
        'x_expr',
        labelKey: 'topic.geom_resultant_elim.field.x_expr.label',
        initial: 't',
      ),
      TopicField(
        'y_expr',
        labelKey: 'topic.geom_resultant_elim.field.y_expr.label',
        initial: 't^2',
      ),
      TopicField(
        'p',
        labelKey: 'topic.geom_resultant_elim.field.p.label',
        initial: 'x^2 - 1',
      ),
      TopicField(
        'q',
        labelKey: 'topic.geom_resultant_elim.field.q.label',
        initial: 'x - 2',
      ),
    ],
    examples: [
      'Res(x² − 1, x − 2) = 3',
      'a shared root gives Res = 0',
      'eliminate x from x² + y and x + 1',
    ],
  ),
  'geom_bezier_spline': TopicSpec(
    id: 'geom_bezier_spline',
    icon: Icons.draw_rounded,
    fields: [
      TopicField(
        'points',
        labelKey: 'topic.geom_bezier_spline.field.points.label',
        initial: '0,0; 1,2; 2,2; 3,0',
      ),
      TopicField(
        't',
        labelKey: 'topic.geom_bezier_spline.field.t.label',
        initial: '1/2',
      ),
      _numField('degree', ''),
      _textField('knots', ''),
      _textField('weights', ''),
      _numField('insert', ''),
    ],
    chart: 'spline',
    examples: [
      'cubic Bézier and its derivative',
      'de Casteljau subdivision',
      'numeric arc length',
      'quadratic B-spline with a knot',
      'rational NURBS weights',
      'knot insertion and degree elevation',
    ],
  ),
  'geom_voronoi_delaunay': TopicSpec(
    id: 'geom_voronoi_delaunay',
    icon: Icons.hub_rounded,
    fields: [
      TopicField(
        'points',
        labelKey: 'topic.geom_voronoi_delaunay.field.points.label',
        initial: '0,0; 1,0; 1,1; 0,1',
      ),
    ],
    examples: [
      'Delaunay triangulation of a square',
      'Voronoi vertices are circumcentres',
      'Euler formula T = 2n − 2 − h',
    ],
  ),
  'geom_polygon_clip': TopicSpec(
    id: 'geom_polygon_clip',
    icon: Icons.crop_rounded,
    fields: [
      TopicField(
        'subject',
        labelKey: 'topic.geom_polygon_clip.field.subject.label',
        initial: '0,0; 4,0; 4,4; 0,4',
      ),
      TopicField(
        'window',
        labelKey: 'topic.geom_polygon_clip.field.window.label',
        initial: '1,1; 3,1; 3,3; 1,3',
      ),
    ],
    examples: [
      'clip a square to a smaller window',
      'a triangle cut by a square window',
      'a concave subject polygon',
    ],
  ),
  'geom_convex_hull': TopicSpec(
    id: 'geom_convex_hull',
    icon: Icons.scatter_plot_rounded,
    fields: [
      TopicField(
        'points',
        labelKey: 'topic.geom_convex_hull.field.points.label',
        initial: '0,0; 4,0; 4,4; 0,4; 2,2',
      ),
    ],
    examples: [
      'hull of a square with a centre point',
      'collinear points give a segment',
      'duplicate points are removed',
    ],
  ),
  'geom_mesh_simplify': TopicSpec(
    id: 'geom_mesh_simplify',
    icon: Icons.deblur_rounded,
    fields: [
      TopicField(
        'vertices',
        labelKey: 'topic.geom_mesh_simplify.field.vertices.label',
        initial:
            '-1,-1,-1; 1,-1,-1; 1,1,-1; -1,1,-1; '
            '-1,-1,1; 1,-1,1; 1,1,1; -1,1,1',
      ),
      TopicField(
        'faces',
        labelKey: 'topic.geom_mesh_simplify.field.faces.label',
        initial:
            '1,3,2; 1,4,3; 5,6,7; 5,7,8; 1,2,6; 1,6,5; '
            '4,7,3; 4,8,7; 1,5,8; 1,8,4; 2,3,7; 2,7,6',
      ),
      TopicField(
        'target',
        labelKey: 'topic.geom_mesh_simplify.field.target.label',
        initial: '8',
        numeric: true,
      ),
    ],
    examples: [
      'simplify a triangulated cube',
      'target face count eight',
      'closed mesh with quadric error',
    ],
  ),
};
