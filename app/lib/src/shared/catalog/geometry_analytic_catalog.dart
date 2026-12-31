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
        I18nKeys.topic_field_task,
      ),
      _textFieldWithKey('guu', '1', I18nKeys.topic_geom_riemann_metric_field_guu),
      _textFieldWithKey('guv', '0', I18nKeys.topic_geom_riemann_metric_field_guv),
      _textFieldWithKey(
        'gvv',
        'sin(u)^2',
        I18nKeys.topic_geom_riemann_metric_field_gvv,
      ),
      _textFieldWithKey('u0', '1', I18nKeys.topic_geom_riemann_metric_field_u0),
      _textFieldWithKey('v0', '0.5', I18nKeys.topic_geom_riemann_metric_field_v0),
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
        I18nKeys.topic_field_task,
      ),
      _textFieldWithKey('a', '1', I18nKeys.topic_field_a),
      _textFieldWithKey('b', '0', I18nKeys.topic_field_b),
      _textFieldWithKey('c', '4', I18nKeys.topic_field_c),
      _textFieldWithKey('d', '0', I18nKeys.topic_field_conic_d),
      _textFieldWithKey('e', '0', I18nKeys.topic_field_conic_e),
      _textFieldWithKey('f', '-4', I18nKeys.topic_field_conic_f),
      _textFieldWithKey('px', '3', I18nKeys.topic_field_point_x),
      _textFieldWithKey('py', '0', I18nKeys.topic_field_point_y),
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
        labelKey: I18nKeys.topic_geom_conic_classify_field_a_label,
        initial: '1',
      ),
      TopicField(
        'b',
        labelKey: I18nKeys.topic_geom_conic_classify_field_b_label,
        initial: '0',
      ),
      TopicField(
        'c',
        labelKey: I18nKeys.topic_geom_conic_classify_field_c_label,
        initial: '1',
      ),
      TopicField(
        'd',
        labelKey: I18nKeys.topic_geom_conic_classify_field_d_label,
        initial: '-2',
      ),
      TopicField(
        'e',
        labelKey: I18nKeys.topic_geom_conic_classify_field_e_label,
        initial: '0',
      ),
      TopicField(
        'f',
        labelKey: I18nKeys.topic_geom_conic_classify_field_f_label,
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
        labelKey: I18nKeys.topic_geom_quadric_classify_field_a_label,
        initial: '1',
      ),
      TopicField(
        'b',
        labelKey: I18nKeys.topic_geom_quadric_classify_field_b_label,
        initial: '1',
      ),
      TopicField(
        'c',
        labelKey: I18nKeys.topic_geom_quadric_classify_field_c_label,
        initial: '1',
      ),
      TopicField(
        'd',
        labelKey: I18nKeys.topic_geom_quadric_classify_field_d_label,
        initial: '0',
      ),
      TopicField(
        'e',
        labelKey: I18nKeys.topic_geom_quadric_classify_field_e_label,
        initial: '0',
      ),
      TopicField(
        'f',
        labelKey: I18nKeys.topic_geom_quadric_classify_field_f_label,
        initial: '0',
      ),
      TopicField(
        'g',
        labelKey: I18nKeys.topic_geom_quadric_classify_field_g_label,
        initial: '0',
      ),
      TopicField(
        'h',
        labelKey: I18nKeys.topic_geom_quadric_classify_field_h_label,
        initial: '0',
      ),
      TopicField(
        'i',
        labelKey: I18nKeys.topic_geom_quadric_classify_field_i_label,
        initial: '0',
      ),
      TopicField(
        'j',
        labelKey: I18nKeys.topic_geom_quadric_classify_field_j_label,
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
        labelKey: I18nKeys.topic_geom_quadratic_form_field_n_label,
        initial: '2',
        numeric: true,
      ),
      TopicField(
        'm',
        labelKey: I18nKeys.topic_geom_quadratic_form_field_m_label,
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
        labelKey: I18nKeys.topic_geom_least_squares_fit_field_xs_label,
        initial: '0, 1, 2, 3',
      ),
      TopicField(
        'ys',
        labelKey: I18nKeys.topic_geom_least_squares_fit_field_ys_label,
        initial: '1, 3, 2, 5',
      ),
      TopicField(
        'degree',
        labelKey: I18nKeys.topic_geom_least_squares_fit_field_degree_label,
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
        labelKey: I18nKeys.topic_geom_surface_tangent_field_form_label,
        initial: 'parametric',
        choices: [
          TopicChoice(
            'parametric',
            I18nKeys.topic_geom_surface_tangent_form_parametric,
          ),
          TopicChoice('graph', I18nKeys.topic_geom_surface_tangent_form_graph),
        ],
      ),
      TopicField(
        'x',
        labelKey: I18nKeys.topic_geom_surface_tangent_field_x_label,
        initial: 'sin(u)*cos(v)',
      ),
      TopicField(
        'y',
        labelKey: I18nKeys.topic_geom_surface_tangent_field_y_label,
        initial: 'sin(u)*sin(v)',
      ),
      TopicField(
        'z',
        labelKey: I18nKeys.topic_geom_surface_tangent_field_z_label,
        initial: 'cos(u)',
      ),
      TopicField(
        'f',
        labelKey: I18nKeys.topic_geom_surface_tangent_field_f_label,
        initial: 'x^2 + y^2',
      ),
      TopicField(
        'u0',
        labelKey: I18nKeys.topic_geom_surface_tangent_field_u0_label,
        initial: 'pi/2',
      ),
      TopicField(
        'v0',
        labelKey: I18nKeys.topic_geom_surface_tangent_field_v0_label,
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
        labelKey: I18nKeys.topic_geom_first_fundamental_field_form_label,
        initial: 'parametric',
        choices: [
          TopicChoice(
            'parametric',
            I18nKeys.topic_geom_first_fundamental_form_parametric,
          ),
          TopicChoice('graph', I18nKeys.topic_geom_first_fundamental_form_graph),
        ],
      ),
      TopicField(
        'x',
        labelKey: I18nKeys.topic_geom_first_fundamental_field_x_label,
        initial: 'sin(u)*cos(v)',
      ),
      TopicField(
        'y',
        labelKey: I18nKeys.topic_geom_first_fundamental_field_y_label,
        initial: 'sin(u)*sin(v)',
      ),
      TopicField(
        'z',
        labelKey: I18nKeys.topic_geom_first_fundamental_field_z_label,
        initial: 'cos(u)',
      ),
      TopicField(
        'f',
        labelKey: I18nKeys.topic_geom_first_fundamental_field_f_label,
        initial: 'x^2 + y^2',
      ),
      TopicField(
        'u0',
        labelKey: I18nKeys.topic_geom_first_fundamental_field_u0_label,
        initial: 'pi/2',
      ),
      TopicField(
        'v0',
        labelKey: I18nKeys.topic_geom_first_fundamental_field_v0_label,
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
        labelKey: I18nKeys.topic_geom_second_fundamental_field_form_label,
        initial: 'parametric',
        choices: [
          TopicChoice(
            'parametric',
            I18nKeys.topic_geom_second_fundamental_form_parametric,
          ),
          TopicChoice('graph', I18nKeys.topic_geom_second_fundamental_form_graph),
        ],
      ),
      TopicField(
        'x',
        labelKey: I18nKeys.topic_geom_second_fundamental_field_x_label,
        initial: 'sin(u)*cos(v)',
      ),
      TopicField(
        'y',
        labelKey: I18nKeys.topic_geom_second_fundamental_field_y_label,
        initial: 'sin(u)*sin(v)',
      ),
      TopicField(
        'z',
        labelKey: I18nKeys.topic_geom_second_fundamental_field_z_label,
        initial: 'cos(u)',
      ),
      TopicField(
        'f',
        labelKey: I18nKeys.topic_geom_second_fundamental_field_f_label,
        initial: 'x^2 + y^2',
      ),
      TopicField(
        'u0',
        labelKey: I18nKeys.topic_geom_second_fundamental_field_u0_label,
        initial: 'pi/2',
      ),
      TopicField(
        'v0',
        labelKey: I18nKeys.topic_geom_second_fundamental_field_v0_label,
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
        labelKey: I18nKeys.topic_geom_surface_curvature_field_form_label,
        initial: 'parametric',
        choices: [
          TopicChoice(
            'parametric',
            I18nKeys.topic_geom_surface_curvature_form_parametric,
          ),
          TopicChoice('graph', I18nKeys.topic_geom_surface_curvature_form_graph),
        ],
      ),
      TopicField(
        'x',
        labelKey: I18nKeys.topic_geom_surface_curvature_field_x_label,
        initial: 'sin(u)*cos(v)',
      ),
      TopicField(
        'y',
        labelKey: I18nKeys.topic_geom_surface_curvature_field_y_label,
        initial: 'sin(u)*sin(v)',
      ),
      TopicField(
        'z',
        labelKey: I18nKeys.topic_geom_surface_curvature_field_z_label,
        initial: 'cos(u)',
      ),
      TopicField(
        'f',
        labelKey: I18nKeys.topic_geom_surface_curvature_field_f_label,
        initial: 'x^2 + y^2',
      ),
      TopicField(
        'u0',
        labelKey: I18nKeys.topic_geom_surface_curvature_field_u0_label,
        initial: 'pi/2',
      ),
      TopicField(
        'v0',
        labelKey: I18nKeys.topic_geom_surface_curvature_field_v0_label,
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
        labelKey: I18nKeys.topic_geom_surface_curves_field_form_label,
        initial: 'parametric',
        choices: [
          TopicChoice(
            'parametric',
            I18nKeys.topic_geom_surface_curves_form_parametric,
          ),
          TopicChoice('graph', I18nKeys.topic_geom_surface_curves_form_graph),
        ],
      ),
      TopicField(
        'x',
        labelKey: I18nKeys.topic_geom_surface_curves_field_x_label,
        initial: 'sin(u)*cos(v)',
      ),
      TopicField(
        'y',
        labelKey: I18nKeys.topic_geom_surface_curves_field_y_label,
        initial: 'sin(u)*sin(v)',
      ),
      TopicField(
        'z',
        labelKey: I18nKeys.topic_geom_surface_curves_field_z_label,
        initial: 'cos(u)',
      ),
      TopicField(
        'f',
        labelKey: I18nKeys.topic_geom_surface_curves_field_f_label,
        initial: 'x^2 + y^2',
      ),
      TopicField(
        'u0',
        labelKey: I18nKeys.topic_geom_surface_curves_field_u0_label,
        initial: 'pi/2',
      ),
      TopicField(
        'v0',
        labelKey: I18nKeys.topic_geom_surface_curves_field_v0_label,
        initial: '0',
      ),
      TopicField(
        'theta',
        labelKey: I18nKeys.topic_geom_surface_curves_field_theta_label,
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
        labelKey: I18nKeys.topic_geom_christoffel_field_form_label,
        initial: 'parametric',
        choices: [
          TopicChoice('parametric', I18nKeys.topic_geom_christoffel_form_parametric),
          TopicChoice('graph', I18nKeys.topic_geom_christoffel_form_graph),
        ],
      ),
      TopicField(
        'x',
        labelKey: I18nKeys.topic_geom_christoffel_field_x_label,
        initial: 'sin(u)*cos(v)',
      ),
      TopicField(
        'y',
        labelKey: I18nKeys.topic_geom_christoffel_field_y_label,
        initial: 'sin(u)*sin(v)',
      ),
      TopicField(
        'z',
        labelKey: I18nKeys.topic_geom_christoffel_field_z_label,
        initial: 'cos(u)',
      ),
      TopicField(
        'f',
        labelKey: I18nKeys.topic_geom_christoffel_field_f_label,
        initial: 'x^2 + y^2',
      ),
      TopicField(
        'u0',
        labelKey: I18nKeys.topic_geom_christoffel_field_u0_label,
        initial: 'pi/2',
      ),
      TopicField(
        'v0',
        labelKey: I18nKeys.topic_geom_christoffel_field_v0_label,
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
        labelKey: I18nKeys.topic_geom_geodesics_field_form_label,
        initial: 'parametric',
        choices: [
          TopicChoice('parametric', I18nKeys.topic_geom_geodesics_form_parametric),
          TopicChoice('graph', I18nKeys.topic_geom_geodesics_form_graph),
        ],
      ),
      TopicField(
        'x',
        labelKey: I18nKeys.topic_geom_geodesics_field_x_label,
        initial: 'sin(u)*cos(v)',
      ),
      TopicField(
        'y',
        labelKey: I18nKeys.topic_geom_geodesics_field_y_label,
        initial: 'sin(u)*sin(v)',
      ),
      TopicField(
        'z',
        labelKey: I18nKeys.topic_geom_geodesics_field_z_label,
        initial: 'cos(u)',
      ),
      TopicField(
        'f',
        labelKey: I18nKeys.topic_geom_geodesics_field_f_label,
        initial: 'x^2 + y^2',
      ),
      TopicField(
        'u0',
        labelKey: I18nKeys.topic_geom_geodesics_field_u0_label,
        initial: 'pi/2',
      ),
      TopicField(
        'v0',
        labelKey: I18nKeys.topic_geom_geodesics_field_v0_label,
        initial: '0',
      ),
      TopicField(
        'theta',
        labelKey: I18nKeys.topic_geom_geodesics_field_theta_label,
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'speed',
        labelKey: I18nKeys.topic_geom_geodesics_field_speed_label,
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'tmax',
        labelKey: I18nKeys.topic_geom_geodesics_field_tmax_label,
        initial: '3',
        numeric: true,
      ),
      TopicField(
        'steps',
        labelKey: I18nKeys.topic_geom_geodesics_field_steps_label,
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
        labelKey: I18nKeys.topic_geom_global_surface_field_case_label,
        initial: 'gauss_bonnet',
        choices: [
          TopicChoice(
            'gauss_bonnet',
            I18nKeys.topic_geom_global_surface_case_gauss_bonnet,
          ),
          TopicChoice(
            'parallel_transport',
            I18nKeys.topic_geom_global_surface_case_parallel_transport,
          ),
          TopicChoice(
            'minimal_surface',
            I18nKeys.topic_geom_global_surface_case_minimal_surface,
          ),
        ],
      ),
      TopicField(
        'form',
        labelKey: I18nKeys.topic_geom_global_surface_field_form_label,
        initial: 'parametric',
        choices: [
          TopicChoice(
            'parametric',
            I18nKeys.topic_geom_global_surface_form_parametric,
          ),
          TopicChoice('graph', I18nKeys.topic_geom_global_surface_form_graph),
        ],
      ),
      TopicField(
        'x',
        labelKey: I18nKeys.topic_geom_global_surface_field_x_label,
        initial: 'sin(u)*cos(v)',
      ),
      TopicField(
        'y',
        labelKey: I18nKeys.topic_geom_global_surface_field_y_label,
        initial: 'sin(u)*sin(v)',
      ),
      TopicField(
        'z',
        labelKey: I18nKeys.topic_geom_global_surface_field_z_label,
        initial: 'cos(u)',
      ),
      TopicField(
        'f',
        labelKey: I18nKeys.topic_geom_global_surface_field_f_label,
        initial: 'x^2 + y^2',
      ),
      TopicField(
        'u1',
        labelKey: I18nKeys.topic_geom_global_surface_field_u1_label,
        initial: '0',
      ),
      TopicField(
        'u2',
        labelKey: I18nKeys.topic_geom_global_surface_field_u2_label,
        initial: 'pi',
      ),
      TopicField(
        'v1',
        labelKey: I18nKeys.topic_geom_global_surface_field_v1_label,
        initial: '0',
      ),
      TopicField(
        'v2',
        labelKey: I18nKeys.topic_geom_global_surface_field_v2_label,
        initial: '2*pi',
      ),
      TopicField(
        'chi',
        labelKey: I18nKeys.topic_geom_global_surface_field_chi_label,
        initial: '2',
        numeric: true,
      ),
      TopicField(
        'samples',
        labelKey: I18nKeys.topic_geom_global_surface_field_samples_label,
        initial: '64',
        numeric: true,
      ),
      TopicField(
        'curve_u',
        labelKey: I18nKeys.topic_geom_global_surface_field_curve_u_label,
        initial: 'pi/3',
      ),
      TopicField(
        'curve_v',
        labelKey: I18nKeys.topic_geom_global_surface_field_curve_v_label,
        initial: 't',
      ),
      TopicField(
        't0',
        labelKey: I18nKeys.topic_geom_global_surface_field_t0_label,
        initial: '0',
      ),
      TopicField(
        't1',
        labelKey: I18nKeys.topic_geom_global_surface_field_t1_label,
        initial: '2*pi',
      ),
      TopicField(
        'vector_u',
        labelKey: I18nKeys.topic_geom_global_surface_field_vector_u_label,
        initial: '0',
      ),
      TopicField(
        'vector_v',
        labelKey: I18nKeys.topic_geom_global_surface_field_vector_v_label,
        initial: '1',
      ),
      TopicField(
        'steps',
        labelKey: I18nKeys.topic_geom_global_surface_field_steps_label,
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
        labelKey: I18nKeys.topic_geom_projective_2d_field_case_label,
        initial: 'homography',
        choices: [
          TopicChoice('homography', I18nKeys.topic_geom_projective_2d_case_homography),
          TopicChoice('duality', I18nKeys.topic_geom_projective_2d_case_duality),
        ],
      ),
      TopicField(
        'givens',
        labelKey: I18nKeys.topic_geom_projective_2d_field_givens_label,
        initial: 'matrix',
        choices: [
          TopicChoice('matrix', I18nKeys.topic_geom_projective_2d_givens_matrix),
          TopicChoice(
            'correspondences',
            I18nKeys.topic_geom_projective_2d_givens_correspondences,
          ),
        ],
      ),
      TopicField(
        'conic',
        labelKey: I18nKeys.topic_geom_projective_2d_field_conic_label,
        initial: '1, 0, 0; 0, 1, 0; 0, 0, -1',
        matrix: true,
      ),
      TopicField(
        'h',
        labelKey: I18nKeys.topic_geom_projective_2d_field_h_label,
        initial: '1, 0, 0; 0, 1, 0; 1, 0, 1',
        matrix: true,
      ),
      TopicField(
        'src',
        labelKey: I18nKeys.topic_geom_projective_2d_field_src_label,
        initial: '0,0; 1,0; 1,1; 0,1',
      ),
      TopicField(
        'dst',
        labelKey: I18nKeys.topic_geom_projective_2d_field_dst_label,
        initial: '0,0; 2,0; 3,2; 0,1',
      ),
      TopicField(
        'p',
        labelKey: I18nKeys.topic_geom_projective_2d_field_p_label,
        initial: '0, 1',
      ),
      TopicField(
        'line',
        labelKey: I18nKeys.topic_geom_projective_2d_field_line_label,
        initial: '1, 0, 0',
      ),
      TopicField(
        'points',
        labelKey: I18nKeys.topic_geom_projective_2d_field_points_label,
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
        labelKey: I18nKeys.topic_geom_barycentric_field_case_label,
        initial: 'point',
        choices: [
          TopicChoice('point', I18nKeys.topic_geom_barycentric_case_point),
          TopicChoice('weights', I18nKeys.topic_geom_barycentric_case_weights),
          TopicChoice('trilinear', I18nKeys.topic_geom_barycentric_case_trilinear),
        ],
      ),
      TopicField(
        'a',
        labelKey: I18nKeys.topic_geom_barycentric_field_a_label,
        initial: '0, 0',
      ),
      TopicField(
        'b',
        labelKey: I18nKeys.topic_geom_barycentric_field_b_label,
        initial: '1, 0',
      ),
      TopicField(
        'c',
        labelKey: I18nKeys.topic_geom_barycentric_field_c_label,
        initial: '0, 1',
      ),
      TopicField(
        'p',
        labelKey: I18nKeys.topic_geom_barycentric_field_p_label,
        initial: '1/4, 1/4',
      ),
      TopicField(
        'weights',
        labelKey: I18nKeys.topic_geom_barycentric_field_weights_label,
        initial: '1/3, 1/3, 1/3',
      ),
      TopicField(
        'tri',
        labelKey: I18nKeys.topic_geom_barycentric_field_tri_label,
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
        labelKey: I18nKeys.topic_geom_resultant_elim_field_case_label,
        initial: 'resultant',
        choices: [
          TopicChoice('resultant', I18nKeys.topic_geom_resultant_elim_case_resultant),
          TopicChoice(
            'implicitize',
            I18nKeys.topic_geom_resultant_elim_case_implicitize,
          ),
        ],
      ),
      TopicField(
        'var',
        labelKey: I18nKeys.topic_geom_resultant_elim_field_var_label,
        initial: 'x',
      ),
      TopicField(
        'param',
        labelKey: I18nKeys.topic_geom_resultant_elim_field_param_label,
        initial: 't',
      ),
      TopicField(
        'x_expr',
        labelKey: I18nKeys.topic_geom_resultant_elim_field_x_expr_label,
        initial: 't',
      ),
      TopicField(
        'y_expr',
        labelKey: I18nKeys.topic_geom_resultant_elim_field_y_expr_label,
        initial: 't^2',
      ),
      TopicField(
        'p',
        labelKey: I18nKeys.topic_geom_resultant_elim_field_p_label,
        initial: 'x^2 - 1',
      ),
      TopicField(
        'q',
        labelKey: I18nKeys.topic_geom_resultant_elim_field_q_label,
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
        labelKey: I18nKeys.topic_geom_bezier_spline_field_points_label,
        initial: '0,0; 1,2; 2,2; 3,0',
      ),
      TopicField(
        't',
        labelKey: I18nKeys.topic_geom_bezier_spline_field_t_label,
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
        labelKey: I18nKeys.topic_geom_voronoi_delaunay_field_points_label,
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
        labelKey: I18nKeys.topic_geom_polygon_clip_field_subject_label,
        initial: '0,0; 4,0; 4,4; 0,4',
      ),
      TopicField(
        'window',
        labelKey: I18nKeys.topic_geom_polygon_clip_field_window_label,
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
        labelKey: I18nKeys.topic_geom_convex_hull_field_points_label,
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
        labelKey: I18nKeys.topic_geom_mesh_simplify_field_vertices_label,
        initial:
            '-1,-1,-1; 1,-1,-1; 1,1,-1; -1,1,-1; '
            '-1,-1,1; 1,-1,1; 1,1,1; -1,1,1',
      ),
      TopicField(
        'faces',
        labelKey: I18nKeys.topic_geom_mesh_simplify_field_faces_label,
        initial:
            '1,3,2; 1,4,3; 5,6,7; 5,7,8; 1,2,6; 1,6,5; '
            '4,7,3; 4,8,7; 1,5,8; 1,8,4; 2,3,7; 2,7,6',
      ),
      TopicField(
        'target',
        labelKey: I18nKeys.topic_geom_mesh_simplify_field_target_label,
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
