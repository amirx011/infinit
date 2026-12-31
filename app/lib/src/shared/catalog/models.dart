part of 'topic_catalog.dart';

/// One editable input on a topic workbench.
/// One option of a small method selector (for example Gauss vs Cramer).
class TopicChoice {
  const TopicChoice(this.value, this.labelKey);

  final String value;
  final String labelKey;
}

class TopicField {
  const TopicField(
    this.key, {
    required this.labelKey,
    this.hintKey = '',
    this.initial = '',
    this.numeric = false,
    this.choices = const [],
    this.matrix = false,
    this.sample = false,
  });

  final String key;
  final String labelKey;
  final String hintKey;
  final String initial;
  final bool numeric;

  /// When non-empty the field renders as a segmented selector instead of a
  /// free-text box.
  final List<TopicChoice> choices;

  /// True for fields the core parses with `parseMatrixText`; those render as a
  /// rows × columns grid instead of a text box.
  final bool matrix;

  /// True for a list of observations.  The workbench then shows the live
  /// sample size beside the box, so a pasted column announces itself before
  /// the engine runs.
  final bool sample;
}

/// A curriculum topic that the shared C++ workbench can solve.
class TopicSpec {
  const TopicSpec({
    required this.id,
    required this.icon,
    required this.fields,
    this.examples = const [],
    this.scene = false,
    this.sceneMode,
    this.profile = false,
    this.solid = false,
    this.chart,
    this.chartFamily,
    String? backendId,
    String? keyPrefix,
  }) : backendId = backendId ?? id,
       keyPrefix = keyPrefix ?? id;

  /// The topic id sent to the engine.  Usually the same as [id], but an alias
  /// spec can reuse a solver under a more specific heading.
  final String id;
  final String backendId;

  /// Prefix of the catalogue keys for this spec (`topic.<keyPrefix>.title`).
  final String keyPrefix;
  final IconData icon;
  final List<TopicField> fields;
  final List<String> examples;

  /// When true the workbench also asks the engine for a `geom_scene_2d`
  /// drawing built from the same inputs and shows it on the Graph tab.
  final bool scene;

  /// Which `geom_scene_2d` drawing to request (`curve`, `evolute`,
  /// `isoclines`, `phase`).  Null keeps the Phase 1 key-based dispatch.
  final String? sceneMode;

  /// When true the result also draws the curvature/torsion profile that the
  /// engine exposes as `kappa(t) = ...` and `tau(t) = ...`.
  final bool profile;

  /// When true the result also draws a schematic 3D preview of the solid.
  final bool solid;

  /// Optional result figure: `discrete`, `continuous`, `regression` or
  /// `graph`.  The catalogue chooses the drawing; the workbench only renders
  /// it, so a new topic needs no page code.
  final String? chart;

  /// Distribution/plot family for [chart] (binomial, normal, gamma, ...).
  final String? chartFamily;

  String get titleKey => 'topic.$keyPrefix.title';
  String get blurbKey => 'topic.$keyPrefix.blurb';
}

const _oscillatorFields = <TopicField>[
  TopicField(
    'm',
    labelKey: I18nKeys.topic_oscillator_field_m_label,
    initial: '1',
    numeric: true,
  ),
  TopicField(
    'c',
    labelKey: I18nKeys.topic_oscillator_field_c_label,
    initial: '0.5',
    numeric: true,
  ),
  TopicField(
    'k',
    labelKey: I18nKeys.topic_oscillator_field_k_label,
    initial: '4',
    numeric: true,
  ),
  TopicField(
    'f0',
    labelKey: I18nKeys.topic_oscillator_field_f0_label,
    initial: '0',
    numeric: true,
  ),
  TopicField(
    'w',
    labelKey: I18nKeys.topic_oscillator_field_w_label,
    initial: '1',
    numeric: true,
  ),
  TopicField(
    'y0',
    labelKey: I18nKeys.topic_oscillator_field_y0_label,
    initial: '1',
    numeric: true,
  ),
  TopicField(
    'v0',
    labelKey: I18nKeys.topic_oscillator_field_v0_label,
    initial: '0',
    numeric: true,
  ),
];

// Field builders for the discrete and probability catalogue.  The labels are
// shared across workbenches because the symbols (n, k, p, σ) are shared.
TopicField _numField(String key, String initial) => TopicField(
  key,
  labelKey: 'topic.field.$key',
  initial: initial,
  numeric: true,
);

TopicField _textField(String key, String initial, {bool sample = false}) =>
    TopicField(
      key,
      labelKey: 'topic.field.$key',
      initial: initial,
      sample: sample,
    );

/// A field whose label already exists under another catalogue key.
TopicField _textFieldWithKey(
  String key,
  String initial,
  String labelKey, {
  bool sample = false,
}) => TopicField(key, labelKey: labelKey, initial: initial, sample: sample);

TopicField _choiceField(
  String key,
  String initial,
  List<TopicChoice> choices,
) => TopicField(
  key,
  labelKey: 'topic.field.$key',
  initial: initial,
  choices: choices,
);

/// A selector whose label already exists under another catalogue key.
TopicField _choiceFieldWithKey(
  String key,
  String initial,
  List<TopicChoice> choices,
  String labelKey,
) => TopicField(key, labelKey: labelKey, initial: initial, choices: choices);

const _pmfCdfChoices = [
  TopicChoice('pmf', I18nKeys.topic_choice_pmf),
  TopicChoice('cdf', I18nKeys.topic_choice_cdf),
  TopicChoice('survival', I18nKeys.topic_choice_survival),
  TopicChoice('mean', I18nKeys.topic_choice_mean),
  TopicChoice('variance', I18nKeys.topic_choice_variance),
];

const _binomialPoissonChoices = [
  ..._pmfCdfChoices,
  TopicChoice('normal_approx', I18nKeys.topic_choice_normal_approx),
];

const _correctionChoices = [
  TopicChoice('true', I18nKeys.topic_choice_with_correction),
  TopicChoice('false', I18nKeys.topic_choice_without_correction),
];

const _tailChoices = [
  TopicChoice('lower', I18nKeys.topic_choice_lower_tail),
  TopicChoice('upper', I18nKeys.topic_choice_upper_tail),
];

const _posthocChoices = [
  TopicChoice('none', I18nKeys.topic_choice_no_posthoc),
  TopicChoice('tukey', I18nKeys.topic_choice_tukey),
];

const _normalKindChoices = [
  TopicChoice('pdf', I18nKeys.topic_choice_pdf),
  TopicChoice('cdf', I18nKeys.topic_choice_cdf),
  TopicChoice('survival', I18nKeys.topic_choice_survival),
  TopicChoice('quantile', I18nKeys.topic_choice_quantile),
  TopicChoice('mean', I18nKeys.topic_choice_mean),
  TopicChoice('variance', I18nKeys.topic_choice_variance),
  TopicChoice('mgf', I18nKeys.topic_choice_mgf),
  TopicChoice('interval', I18nKeys.topic_choice_interval),
];

const _partitionRestrictionChoices = [
  TopicChoice('none', I18nKeys.topic_choice_partition_none),
  TopicChoice('distinct', I18nKeys.topic_choice_partition_distinct),
  TopicChoice('odd', I18nKeys.topic_choice_partition_odd),
  TopicChoice('atmost', I18nKeys.topic_choice_partition_atmost),
];

const _recurrenceTaskChoices = [
  TopicChoice('linear', I18nKeys.topic_choice_linear),
  TopicChoice('master', I18nKeys.topic_choice_master),
  TopicChoice('akra', I18nKeys.topic_choice_akra),
];

const _genfuncTaskChoices = [
  TopicChoice('recurrence', I18nKeys.topic_choice_gf_recurrence),
  TopicChoice('rational', I18nKeys.topic_choice_gf_rational),
  TopicChoice('convolution', I18nKeys.topic_choice_gf_convolution),
];

const _genfuncKindChoices = [
  TopicChoice('ogf', I18nKeys.topic_choice_ogf),
  TopicChoice('egf', I18nKeys.topic_choice_egf),
];

const _groupTaskChoices = [
  TopicChoice('cayley', I18nKeys.topic_choice_cayley),
  TopicChoice('permutation', I18nKeys.topic_choice_permutation),
  TopicChoice('subgroup', I18nKeys.topic_choice_subgroup),
  TopicChoice('verify', I18nKeys.topic_choice_verify),
];

const _groupFamilyChoices = [
  TopicChoice('zn', I18nKeys.topic_choice_zn),
  TopicChoice('znstar', I18nKeys.topic_choice_znstar),
  TopicChoice('sn', I18nKeys.topic_choice_sn),
  TopicChoice('dn', I18nKeys.topic_choice_dn),
];

const _jointTaskChoices = [
  TopicChoice('summary', I18nKeys.topic_choice_joint_summary),
  TopicChoice('conditional', I18nKeys.topic_choice_joint_conditional),
  TopicChoice('independence', I18nKeys.topic_choice_joint_independence),
  TopicChoice('lotus', I18nKeys.topic_choice_joint_lotus),
];

const _moreFamilyChoices = [
  TopicChoice('uniform', I18nKeys.topic_choice_more_uniform),
  TopicChoice('uniform_disc', I18nKeys.topic_choice_more_uniform_disc),
  TopicChoice('exponential', I18nKeys.topic_choice_more_exponential),
  TopicChoice('weibull', I18nKeys.topic_choice_more_weibull),
  TopicChoice('lognormal', I18nKeys.topic_choice_more_lognormal),
  TopicChoice('cauchy', I18nKeys.topic_choice_more_cauchy),
  TopicChoice('laplace', I18nKeys.topic_choice_more_laplace),
  TopicChoice('pareto', I18nKeys.topic_choice_more_pareto),
  TopicChoice('multinomial', I18nKeys.topic_choice_more_multinomial),
  TopicChoice('bivariate_normal', I18nKeys.topic_choice_more_bivariate),
];

const _riemannTaskChoices = [
  TopicChoice('all', I18nKeys.topic_geom_riemann_metric_task_all),
  TopicChoice('christoffel', I18nKeys.topic_geom_riemann_metric_task_christoffel),
  TopicChoice('curvature', I18nKeys.topic_geom_riemann_metric_task_curvature),
  TopicChoice('geodesic', I18nKeys.topic_geom_riemann_metric_task_geodesic),
];

const _conicPropertyChoices = [
  TopicChoice('elements', I18nKeys.topic_choice_conic_elements),
  TopicChoice('polar', I18nKeys.topic_choice_conic_polar),
  TopicChoice('tangents', I18nKeys.topic_choice_conic_tangents),
  TopicChoice('reflection', I18nKeys.topic_choice_conic_reflection),
];

const _regressionTaskChoices = [
  TopicChoice('fit', I18nKeys.topic_choice_reg_fit),
  TopicChoice('tests', I18nKeys.topic_choice_reg_tests),
  TopicChoice('vif', I18nKeys.topic_choice_reg_vif),
  TopicChoice('poly', I18nKeys.topic_choice_reg_poly),
  TopicChoice('logistic', I18nKeys.topic_choice_reg_logistic),
];

const _proportionTestChoices = [
  TopicChoice('one_proportion', I18nKeys.topic_choice_prop_one),
  TopicChoice('two_proportion', I18nKeys.topic_choice_prop_two),
  TopicChoice('binomial_exact', I18nKeys.topic_choice_prop_exact_binomial),
  TopicChoice('fisher', I18nKeys.topic_choice_prop_fisher),
  TopicChoice('mcnemar', I18nKeys.topic_choice_prop_mcnemar),
];

const _estimationFamilyChoices = [
  TopicChoice('normal', I18nKeys.topic_choice_est_family_normal),
  TopicChoice('exponential', I18nKeys.topic_choice_est_family_exponential),
  TopicChoice('bernoulli', I18nKeys.topic_choice_est_family_bernoulli),
  TopicChoice('poisson', I18nKeys.topic_choice_est_family_poisson),
  TopicChoice('uniform', I18nKeys.topic_choice_est_family_uniform),
];

const _estimationParameterChoices = [
  TopicChoice('mean', I18nKeys.topic_choice_est_parameter_mean),
  TopicChoice('variance', I18nKeys.topic_choice_est_parameter_variance),
  TopicChoice('rate', I18nKeys.topic_choice_est_parameter_rate),
  TopicChoice('prob', I18nKeys.topic_choice_est_parameter_prob),
  TopicChoice('upper', I18nKeys.topic_choice_est_parameter_upper),
];

const _estimationTaskChoices = [
  TopicChoice('moments', I18nKeys.topic_choice_est_task_moments),
  TopicChoice('mle', I18nKeys.topic_choice_est_task_mle),
  TopicChoice('bias', I18nKeys.topic_choice_est_task_bias),
  TopicChoice('fisher', I18nKeys.topic_choice_est_task_fisher),
  TopicChoice('crlb', I18nKeys.topic_choice_est_task_crlb),
  TopicChoice('sufficiency', I18nKeys.topic_choice_est_task_sufficiency),
];

const _moreTaskChoices = [
  TopicChoice('density', I18nKeys.topic_choice_more_density),
  TopicChoice('cdf', I18nKeys.topic_choice_more_cdf),
  TopicChoice('moments', I18nKeys.topic_choice_more_moments),
  TopicChoice('quantile', I18nKeys.topic_choice_more_quantile),
  TopicChoice('memoryless', I18nKeys.topic_choice_more_memoryless),
  TopicChoice('relations', I18nKeys.topic_choice_more_relations),
];

const _expectationTaskChoices = [
  TopicChoice('moments', I18nKeys.topic_choice_expect_moments),
  TopicChoice('lotus', I18nKeys.topic_choice_expect_lotus),
  TopicChoice('mgf', I18nKeys.topic_choice_expect_mgf),
  TopicChoice('cgf', I18nKeys.topic_choice_expect_cgf),
];

const _expectationSourceChoices = [
  TopicChoice('pmf', I18nKeys.topic_choice_expect_source_pmf),
  TopicChoice('pdf', I18nKeys.topic_choice_expect_source_pdf),
];

const _stirlingKindChoices = [
  TopicChoice('second', I18nKeys.topic_choice_second_kind),
  TopicChoice('first', I18nKeys.topic_choice_first_kind),
  TopicChoice('first_unsigned', I18nKeys.topic_choice_first_kind_unsigned),
];

const _graphTaskChoices = [
  TopicChoice('shortest', I18nKeys.topic_choice_shortest),
  TopicChoice('mst', I18nKeys.topic_choice_mst),
  TopicChoice('maxflow', I18nKeys.topic_choice_maxflow),
  TopicChoice('bfs', I18nKeys.topic_choice_bfs),
  TopicChoice('dfs', I18nKeys.topic_choice_dfs),
  TopicChoice('bellman_ford', I18nKeys.topic_choice_bellman_ford),
  TopicChoice('floyd', I18nKeys.topic_choice_floyd),
  TopicChoice('order', I18nKeys.topic_choice_order),
];

const _structTaskChoices = [
  TopicChoice('connectivity', I18nKeys.topic_choice_connectivity),
  TopicChoice('bipartite', I18nKeys.topic_choice_bipartite),
  TopicChoice('eulerian', I18nKeys.topic_choice_eulerian),
  TopicChoice('chromatic', I18nKeys.topic_choice_chromatic),
  TopicChoice('trees', I18nKeys.topic_choice_trees),
];

const _corrMethodChoices = [
  TopicChoice('pearson', I18nKeys.topic_choice_pearson),
  TopicChoice('spearman', I18nKeys.topic_choice_spearman),
];

const _quantileMethodChoices = [
  TopicChoice('linear', I18nKeys.topic_choice_quantile_linear),
  TopicChoice('inverted_cdf', I18nKeys.topic_choice_quantile_inverted_cdf),
  TopicChoice(
    'averaged_inverted_cdf',
    I18nKeys.topic_choice_quantile_averaged_inverted_cdf,
  ),
  TopicChoice(
    'closest_observation',
    I18nKeys.topic_choice_quantile_closest_observation,
  ),
  TopicChoice(
    'interpolated_inverted_cdf',
    I18nKeys.topic_choice_quantile_interpolated_inverted_cdf,
  ),
  TopicChoice('hazen', I18nKeys.topic_choice_quantile_hazen),
  TopicChoice('weibull', I18nKeys.topic_choice_quantile_weibull),
  TopicChoice('median_unbiased', I18nKeys.topic_choice_quantile_median_unbiased),
  TopicChoice('normal_unbiased', I18nKeys.topic_choice_quantile_normal_unbiased),
];

const _binRuleChoices = [
  TopicChoice('fd', I18nKeys.topic_choice_bin_fd),
  TopicChoice('sturges', I18nKeys.topic_choice_bin_sturges),
  TopicChoice('scott', I18nKeys.topic_choice_bin_scott),
];

const _ciParameterChoices = [
  TopicChoice('mean', I18nKeys.topic_choice_parameter_mean),
  TopicChoice('proportion', I18nKeys.topic_choice_parameter_proportion),
  TopicChoice('variance', I18nKeys.topic_choice_parameter_variance),
  TopicChoice('difference', I18nKeys.topic_choice_parameter_difference),
];

const _proportionMethodChoices = [
  TopicChoice('wilson', I18nKeys.topic_choice_method_wilson),
  TopicChoice('wald', I18nKeys.topic_choice_method_wald),
  TopicChoice('clopper_pearson', I18nKeys.topic_choice_method_clopper_pearson),
];

const _testSideChoices = [
  TopicChoice('two_sided', I18nKeys.topic_choice_side_two_sided),
  TopicChoice('less', I18nKeys.topic_choice_side_less),
  TopicChoice('greater', I18nKeys.topic_choice_side_greater),
];

const _twoSampleMethodChoices = [
  TopicChoice('welch', I18nKeys.topic_choice_method_welch),
  TopicChoice('pooled', I18nKeys.topic_choice_method_pooled),
  TopicChoice('paired', I18nKeys.topic_choice_method_paired),
];
