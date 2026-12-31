// Page indices and the curriculum-slot to workbench map.
//
// The shell, the drawer and the router all address pages by integer index, so
// the numbering lives in one file instead of inside the widget tree.

/// Highest index in the navigation tree. Indices 27–60 are the
/// differential-equations curriculum slots, 65 is the Heun workbench,
/// 66–115 are the curriculum placeholders, 126 is the Gauss/Cramer
/// linear-system workbench, 127–130 are the linear-algebra workbenches,
/// 131–136 are the vector-space workbenches, 171–205 are the geometry
/// workbenches, 213–218 are the 3D curve, parametric-surface and
/// computational-geometry pages, 219 and 220 are the discrete-mathematics and
/// probability section homes, 221–257 are the discrete/probability
/// workbenches, 258–262 are the number-theory, relation and independence
/// workbenches added by the second audit, 263 is the reactive notebook, and
/// 264+ are the gap-fill workbenches added by the discrete/statistics/geometry
/// plan, 275–292 are the matrix-arithmetic, dense-numerical and sparse
/// linear-algebra workbenches, 293–302 are the advanced linear-algebra
/// workbenches, and 303 is the local math reasoning assistant.
///
/// The former study-library indices are retired: 19 and 61–64, 116–125,
/// 157–162 and 207–212. They are never routed again, and persisted start or
/// resume values that point at them are reset on load.
const int kLastPageIndex = 303;

/// First and last of the matrix-arithmetic, dense-numerical and sparse
/// workbenches appended after the gap-fill plan.
const int kLinalgArithmeticPage = 275;
const int kLinalgSparsePowerPage = 292;

/// First and last of the advanced linear-algebra workbenches (complex,
/// spectral forms, Krylov, regularization, matrix equations and functions).
const int kLinalgAdvancedFirstPage = 293;
const int kLinalgAdvancedLastPage = 302;
const int kLinalgLastPage = 302;

/// Destinations that are not part of the module tree. They sit above the
/// catalog in the drawer, so they get fixed indices instead of slots in
/// `_navSections`.
const int kSavedPage = 163;
const int kAboutPage = 164;

/// Local math reasoning assistant; a top-level destination outside the module
/// tree, addressed by a fixed index like Saved and About.
const int kAssistantPage = 303;

/// The Tools hub: the seven-branch directory that replaces the old nested
/// drawer. It is a shell destination rather than a curriculum slot, so it sits
/// just above [kLastPageIndex] and is never persisted as a resume page.
const int kToolsPage = 304;

/// Overview page for the 3D visualisation branch, opened from the 3D area card
/// on Quick Solve. Like [kToolsPage] it is a shell destination above the
/// curriculum range and is never persisted as a resume page.
const int kVisual3dHomePage = 305;

/// Legacy “Solve anything” route. The page was merged into the notebook; 165
/// stays routable because persisted start-page and history values still carry
/// it, and it renders [kNotebookPage] instead of a page of its own.
const int kUniversalSolverPage = 165;
const int kNotebookPage = 263;
const int kDeHomePage = 166;
const int kCalculusHomePage = 167;
const int kApplicationsHomePage = 168;
const int kSeriesHomePage = 169;
const int kGeometryHomePage = 170;
const int kDiscreteHomePage = 219;
const int kProbabilityHomePage = 220;
const int kGeometryLinePage = 171;
const int kGeomTriangleSolverPage = 172;
const int kGeomTriangleCentersPage = 173;
const int kGeomCircleTheoremsPage = 174;
const int kGeomPolygonMetricsPage = 175;
const int kGeomSimilarityRatiosPage = 176;
const int kGeomSolids3dPage = 177;
const int kGeomVectors3dPage = 178;
const int kGeomLinePlane3dPage = 179;
const int kGeomSphere3dPage = 180;
const int kGeomCoordsConvertPage = 181;
const int kGeomCurve2dDiffPage = 182;
const int kGeomOsculatingEvolutePage = 183;
const int kGeomFrenet3dPage = 184;
const int kGeomArcReparamPage = 185;
const int kGeomIsoclinesPage = 186;
const int kGeomPhaseGeometryPage = 187;
const int kGeomTransform2dPage = 188;
const int kGeomTransform3dPage = 189;
const int kGeomConicClassifyPage = 190;
const int kGeomQuadricClassifyPage = 191;
const int kGeomQuadraticFormPage = 192;
const int kGeomLeastSquaresFitPage = 193;
const int kGeomSurfaceTangentPage = 194;
const int kGeomFirstFundamentalPage = 195;
const int kGeomSecondFundamentalPage = 196;
const int kGeomSurfaceCurvaturePage = 197;
const int kGeomSurfaceCurvesPage = 198;
const int kGeomChristoffelPage = 199;
const int kGeomGeodesicsPage = 200;
const int kGeomProjective2dPage = 201;
const int kGeomBarycentricPage = 202;
const int kGeomResultantElimPage = 203;
const int kGeomBezierSplinePage = 204;
const int kGeomVoronoiDelaunayPage = 205;
const int kImplicitSurfacePage = 206;
const int kCurve3DPage = 213;
const int kParamSurfacePage = 214;
const int kGeomGlobalSurfacePage = 215;
const int kGeomPolygonClipPage = 216;
const int kGeomConvexHullPage = 217;
const int kGeomMeshSimplifyPage = 218;

/// Curriculum slots that still render the shared coming-soon page.
///
/// The set is explicit instead of a numeric range so that removing a menu
/// entry never changes routing for a persisted `start_page` value.
const Set<int> kComingSoonIndices = <int>{};

/// Curriculum slots that are backed by the shared topic workbench.
const Map<int, String> kTopicPages = <int, String>{
  27: 'linear_system',
  28: 'matrix_eigen',
  126: 'linear_solve',
  127: 'linalg_rank',
  128: 'linalg_det',
  129: 'linalg_inverse',
  130: 'linalg_lu',
  131: 'linalg_span',
  132: 'linalg_independence',
  133: 'linalg_basis',
  134: 'linalg_coordinates',
  135: 'linalg_change_basis',
  136: 'linalg_subspace',
  137: 'linalg_projection',
  138: 'linalg_gram_schmidt',
  139: 'linalg_qr',
  140: 'linalg_least_squares',
  141: 'linalg_diagonalize',
  142: 'linalg_power',
  143: 'linalg_orthogonal_complement',
  144: 'linalg_graph',
  145: 'linalg_fft',
  146: 'linalg_similarity',
  147: 'linalg_matrix_exp',
  148: 'linalg_positive_definite',
  149: 'linalg_svd',
  150: 'linalg_norm',
  151: 'linalg_power_iteration',
  152: 'linalg_qr_algorithm',
  153: 'linalg_iterative',
  154: 'linalg_lp',
  155: 'linalg_game',
  156: 'linalg_symmetric',
  29: 'phase_portrait',
  30: 'critical_points',
  31: 'predator_prey',
  37: 'laplace',
  38: 'inverse_laplace',
  39: 'convolution',
  72: 'step_functions',
  73: 'discontinuous_forcing',
  74: 'impulse',
  114: 'transform_derivatives',
  115: 'laplace_ivp',
  40: 'fourier_series',
  41: 'fourier_transform',
  42: 'euler',
  43: 'rk4',
  44: 'multistep',
  45: 'error_convergence',
  65: 'heun',
  46: 'growth_decay',
  47: 'cooling',
  48: 'logistic',
  49: 'mixing',
  50: 'spring_mass',
  51: 'damped_oscillation',
  52: 'circuit',
  53: 'falling_body',
  54: 'pde_first_order',
  55: 'pde_classify',
  56: 'pde_characteristics',
  57: 'pde_separation',
  58: 'heat',
  59: 'wave',
  60: 'laplace_pde',
  32: 'series_power',
  33: 'series_singular_points',
  34: 'series_frobenius',
  35: 'special_legendre',
  36: 'special_bessel',
  75: 'system_theory',
  76: 'system_complex_eigen',
  77: 'system_fundamental',
  78: 'system_repeated',
  79: 'system_nonhomogeneous',
  80: 'system_rk4',
  81: 'competing_species',
  82: 'liapunov',
  83: 'limit_cycle',
  84: 'chaos_attractor',
  85: 'bvp_two_point',
  86: 'fourier_convergence',
  87: 'fourier_even_odd',
  88: 'heat_derivation',
  89: 'wave_derivation',
  90: 'bvp_occurrence',
  91: 'sturm_liouville',
  92: 'bvp_nonhomogeneous',
  93: 'sturm_liouville_singular',
  94: 'bessel_series',
  95: 'orthogonal_series',
  96: 'transcendental',
  97: 'integration_techniques',
  111: 'euler_equations',
  112: 'local_linearization',
  113: 'heat_other_bc',
  171: 'geom_line_2d',
  172: 'geom_triangle_solver',
  173: 'geom_triangle_centers',
  174: 'geom_circle_theorems',
  175: 'geom_polygon_metrics',
  176: 'geom_similarity_ratios',
  177: 'geom_solids_3d',
  178: 'geom_vectors_3d',
  179: 'geom_line_plane_3d',
  180: 'geom_sphere_3d',
  181: 'geom_coords_convert',
  182: 'geom_curve_2d_diff',
  183: 'geom_osculating_evolute',
  184: 'geom_frenet_3d',
  185: 'geom_arc_reparam',
  186: 'geom_isoclines',
  187: 'geom_phase_geometry',
  188: 'geom_transform_2d',
  189: 'geom_transform_3d',
  190: 'geom_conic_classify',
  191: 'geom_quadric_classify',
  192: 'geom_quadratic_form',
  193: 'geom_least_squares_fit',
  194: 'geom_surface_tangent',
  195: 'geom_first_fundamental',
  196: 'geom_second_fundamental',
  197: 'geom_surface_curvature',
  198: 'geom_surface_curves',
  199: 'geom_christoffel',
  200: 'geom_geodesics',
  201: 'geom_projective_2d',
  202: 'geom_barycentric',
  203: 'geom_resultant_elim',
  204: 'geom_bezier_spline',
  205: 'geom_voronoi_delaunay',
  215: 'geom_global_surface',
  216: 'geom_polygon_clip',
  217: 'geom_convex_hull',
  218: 'geom_mesh_simplify',
  221: 'discrete_combinations',
  222: 'discrete_permutations',
  223: 'discrete_derangements',
  224: 'discrete_stirling',
  225: 'discrete_bell',
  226: 'discrete_catalan',
  227: 'discrete_partitions',
  228: 'discrete_recurrence',
  229: 'discrete_crt',
  230: 'discrete_modinv',
  231: 'discrete_boolean',
  232: 'discrete_graph_paths',
  233: 'discrete_graph_structure',
  234: 'prob_bayes',
  235: 'prob_total',
  236: 'prob_binomial',
  237: 'prob_geometric',
  238: 'prob_negbinom',
  239: 'prob_hypergeometric',
  240: 'prob_poisson',
  241: 'prob_normal',
  242: 'prob_gamma',
  243: 'prob_beta',
  244: 'prob_chi2',
  245: 'prob_t',
  246: 'prob_f',
  247: 'prob_describe',
  248: 'prob_correlation',
  249: 'prob_regression',
  250: 'prob_ztest',
  251: 'prob_ttest',
  252: 'prob_ttest2',
  253: 'prob_chisq_gof',
  254: 'prob_anova',
  255: 'prob_ci',
  256: 'prob_markov',
  257: 'prob_mgf',
  258: 'discrete_isprime',
  259: 'discrete_factorize',
  260: 'discrete_phi',
  261: 'discrete_relation',
  262: 'prob_chisq_indep',
  264: 'discrete_gcd',
  265: 'discrete_genfunc',
  266: 'discrete_group',
  267: 'prob_joint',
  268: 'prob_expectation',
  269: 'prob_more_distributions',
  270: 'prob_estimation',
  271: 'prob_tests_proportion',
  272: 'prob_regression_multiple',
  273: 'geom_conic_properties',
  274: 'geom_riemann_metric',
  275: 'linalg_matrix_add',
  276: 'linalg_matrix_scalar',
  277: 'linalg_matrix_multiply',
  278: 'linalg_transpose',
  279: 'linalg_trace',
  280: 'linalg_rref',
  281: 'linalg_gaussian',
  282: 'linalg_numeric_solve',
  283: 'linalg_numeric_inverse',
  284: 'linalg_numeric_lu',
  285: 'linalg_numeric_qr',
  286: 'linalg_numeric_cholesky',
  287: 'linalg_numeric_svd',
  288: 'linalg_numeric_eigen',
  289: 'linalg_numeric_least_squares',
  290: 'linalg_numeric_norm',
  291: 'linalg_sparse_solve',
  292: 'linalg_sparse_power',
  293: 'linalg_complex_hermitian',
  294: 'linalg_schur_polar',
  295: 'linalg_generalized_eigen',
  296: 'linalg_jordan',
  297: 'linalg_preconditioning',
  298: 'linalg_krylov',
  299: 'linalg_low_rank',
  300: 'linalg_regularization',
  301: 'linalg_matrix_equations',
  302: 'linalg_matrix_functions',
};
