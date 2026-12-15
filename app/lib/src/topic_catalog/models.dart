part of '../topic_catalog.dart';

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
    labelKey: 'topic.oscillator.field.m.label',
    initial: '1',
    numeric: true,
  ),
  TopicField(
    'c',
    labelKey: 'topic.oscillator.field.c.label',
    initial: '0.5',
    numeric: true,
  ),
  TopicField(
    'k',
    labelKey: 'topic.oscillator.field.k.label',
    initial: '4',
    numeric: true,
  ),
  TopicField(
    'f0',
    labelKey: 'topic.oscillator.field.f0.label',
    initial: '0',
    numeric: true,
  ),
  TopicField(
    'w',
    labelKey: 'topic.oscillator.field.w.label',
    initial: '1',
    numeric: true,
  ),
  TopicField(
    'y0',
    labelKey: 'topic.oscillator.field.y0.label',
    initial: '1',
    numeric: true,
  ),
  TopicField(
    'v0',
    labelKey: 'topic.oscillator.field.v0.label',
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
  TopicChoice('pmf', 'topic.choice.pmf'),
  TopicChoice('cdf', 'topic.choice.cdf'),
  TopicChoice('survival', 'topic.choice.survival'),
  TopicChoice('mean', 'topic.choice.mean'),
  TopicChoice('variance', 'topic.choice.variance'),
];

const _binomialPoissonChoices = [
  ..._pmfCdfChoices,
  TopicChoice('normal_approx', 'topic.choice.normal_approx'),
];

const _correctionChoices = [
  TopicChoice('true', 'topic.choice.with_correction'),
  TopicChoice('false', 'topic.choice.without_correction'),
];

const _tailChoices = [
  TopicChoice('lower', 'topic.choice.lower_tail'),
  TopicChoice('upper', 'topic.choice.upper_tail'),
];

const _posthocChoices = [
  TopicChoice('none', 'topic.choice.no_posthoc'),
  TopicChoice('tukey', 'topic.choice.tukey'),
];

const _normalKindChoices = [
  TopicChoice('pdf', 'topic.choice.pdf'),
  TopicChoice('cdf', 'topic.choice.cdf'),
  TopicChoice('survival', 'topic.choice.survival'),
  TopicChoice('quantile', 'topic.choice.quantile'),
  TopicChoice('mean', 'topic.choice.mean'),
  TopicChoice('variance', 'topic.choice.variance'),
  TopicChoice('mgf', 'topic.choice.mgf'),
  TopicChoice('interval', 'topic.choice.interval'),
];

const _partitionRestrictionChoices = [
  TopicChoice('none', 'topic.choice.partition_none'),
  TopicChoice('distinct', 'topic.choice.partition_distinct'),
  TopicChoice('odd', 'topic.choice.partition_odd'),
  TopicChoice('atmost', 'topic.choice.partition_atmost'),
];

const _recurrenceTaskChoices = [
  TopicChoice('linear', 'topic.choice.linear'),
  TopicChoice('master', 'topic.choice.master'),
  TopicChoice('akra', 'topic.choice.akra'),
];

const _genfuncTaskChoices = [
  TopicChoice('recurrence', 'topic.choice.gf_recurrence'),
  TopicChoice('rational', 'topic.choice.gf_rational'),
  TopicChoice('convolution', 'topic.choice.gf_convolution'),
];

const _genfuncKindChoices = [
  TopicChoice('ogf', 'topic.choice.ogf'),
  TopicChoice('egf', 'topic.choice.egf'),
];

const _groupTaskChoices = [
  TopicChoice('cayley', 'topic.choice.cayley'),
  TopicChoice('permutation', 'topic.choice.permutation'),
  TopicChoice('subgroup', 'topic.choice.subgroup'),
  TopicChoice('verify', 'topic.choice.verify'),
];

const _groupFamilyChoices = [
  TopicChoice('zn', 'topic.choice.zn'),
  TopicChoice('znstar', 'topic.choice.znstar'),
  TopicChoice('sn', 'topic.choice.sn'),
  TopicChoice('dn', 'topic.choice.dn'),
];

const _jointTaskChoices = [
  TopicChoice('summary', 'topic.choice.joint_summary'),
  TopicChoice('conditional', 'topic.choice.joint_conditional'),
  TopicChoice('independence', 'topic.choice.joint_independence'),
  TopicChoice('lotus', 'topic.choice.joint_lotus'),
];

const _moreFamilyChoices = [
  TopicChoice('uniform', 'topic.choice.more_uniform'),
  TopicChoice('uniform_disc', 'topic.choice.more_uniform_disc'),
  TopicChoice('exponential', 'topic.choice.more_exponential'),
  TopicChoice('weibull', 'topic.choice.more_weibull'),
  TopicChoice('lognormal', 'topic.choice.more_lognormal'),
  TopicChoice('cauchy', 'topic.choice.more_cauchy'),
  TopicChoice('laplace', 'topic.choice.more_laplace'),
  TopicChoice('pareto', 'topic.choice.more_pareto'),
  TopicChoice('multinomial', 'topic.choice.more_multinomial'),
  TopicChoice('bivariate_normal', 'topic.choice.more_bivariate'),
];

const _riemannTaskChoices = [
  TopicChoice('all', 'topic.geom_riemann_metric.task.all'),
  TopicChoice('christoffel', 'topic.geom_riemann_metric.task.christoffel'),
  TopicChoice('curvature', 'topic.geom_riemann_metric.task.curvature'),
  TopicChoice('geodesic', 'topic.geom_riemann_metric.task.geodesic'),
];

const _conicPropertyChoices = [
  TopicChoice('elements', 'topic.choice.conic_elements'),
  TopicChoice('polar', 'topic.choice.conic_polar'),
  TopicChoice('tangents', 'topic.choice.conic_tangents'),
  TopicChoice('reflection', 'topic.choice.conic_reflection'),
];

const _regressionTaskChoices = [
  TopicChoice('fit', 'topic.choice.reg_fit'),
  TopicChoice('tests', 'topic.choice.reg_tests'),
  TopicChoice('vif', 'topic.choice.reg_vif'),
  TopicChoice('poly', 'topic.choice.reg_poly'),
  TopicChoice('logistic', 'topic.choice.reg_logistic'),
];

const _proportionTestChoices = [
  TopicChoice('one_proportion', 'topic.choice.prop_one'),
  TopicChoice('two_proportion', 'topic.choice.prop_two'),
  TopicChoice('binomial_exact', 'topic.choice.prop_exact_binomial'),
  TopicChoice('fisher', 'topic.choice.prop_fisher'),
  TopicChoice('mcnemar', 'topic.choice.prop_mcnemar'),
];

const _estimationFamilyChoices = [
  TopicChoice('normal', 'topic.choice.est_family_normal'),
  TopicChoice('exponential', 'topic.choice.est_family_exponential'),
  TopicChoice('bernoulli', 'topic.choice.est_family_bernoulli'),
  TopicChoice('poisson', 'topic.choice.est_family_poisson'),
  TopicChoice('uniform', 'topic.choice.est_family_uniform'),
];

const _estimationParameterChoices = [
  TopicChoice('mean', 'topic.choice.est_parameter_mean'),
  TopicChoice('variance', 'topic.choice.est_parameter_variance'),
  TopicChoice('rate', 'topic.choice.est_parameter_rate'),
  TopicChoice('prob', 'topic.choice.est_parameter_prob'),
  TopicChoice('upper', 'topic.choice.est_parameter_upper'),
];

const _estimationTaskChoices = [
  TopicChoice('moments', 'topic.choice.est_task_moments'),
  TopicChoice('mle', 'topic.choice.est_task_mle'),
  TopicChoice('bias', 'topic.choice.est_task_bias'),
  TopicChoice('fisher', 'topic.choice.est_task_fisher'),
  TopicChoice('crlb', 'topic.choice.est_task_crlb'),
  TopicChoice('sufficiency', 'topic.choice.est_task_sufficiency'),
];

const _moreTaskChoices = [
  TopicChoice('density', 'topic.choice.more_density'),
  TopicChoice('cdf', 'topic.choice.more_cdf'),
  TopicChoice('moments', 'topic.choice.more_moments'),
  TopicChoice('quantile', 'topic.choice.more_quantile'),
  TopicChoice('memoryless', 'topic.choice.more_memoryless'),
  TopicChoice('relations', 'topic.choice.more_relations'),
];

const _expectationTaskChoices = [
  TopicChoice('moments', 'topic.choice.expect_moments'),
  TopicChoice('lotus', 'topic.choice.expect_lotus'),
  TopicChoice('mgf', 'topic.choice.expect_mgf'),
  TopicChoice('cgf', 'topic.choice.expect_cgf'),
];

const _expectationSourceChoices = [
  TopicChoice('pmf', 'topic.choice.expect_source_pmf'),
  TopicChoice('pdf', 'topic.choice.expect_source_pdf'),
];

const _stirlingKindChoices = [
  TopicChoice('second', 'topic.choice.second_kind'),
  TopicChoice('first', 'topic.choice.first_kind'),
  TopicChoice('first_unsigned', 'topic.choice.first_kind_unsigned'),
];

const _graphTaskChoices = [
  TopicChoice('shortest', 'topic.choice.shortest'),
  TopicChoice('mst', 'topic.choice.mst'),
  TopicChoice('maxflow', 'topic.choice.maxflow'),
  TopicChoice('bfs', 'topic.choice.bfs'),
  TopicChoice('dfs', 'topic.choice.dfs'),
  TopicChoice('bellman_ford', 'topic.choice.bellman_ford'),
  TopicChoice('floyd', 'topic.choice.floyd'),
  TopicChoice('order', 'topic.choice.order'),
];

const _structTaskChoices = [
  TopicChoice('connectivity', 'topic.choice.connectivity'),
  TopicChoice('bipartite', 'topic.choice.bipartite'),
  TopicChoice('eulerian', 'topic.choice.eulerian'),
  TopicChoice('chromatic', 'topic.choice.chromatic'),
  TopicChoice('trees', 'topic.choice.trees'),
];

const _corrMethodChoices = [
  TopicChoice('pearson', 'topic.choice.pearson'),
  TopicChoice('spearman', 'topic.choice.spearman'),
];

const _quantileMethodChoices = [
  TopicChoice('linear', 'topic.choice.quantile_linear'),
  TopicChoice('inverted_cdf', 'topic.choice.quantile_inverted_cdf'),
  TopicChoice(
    'averaged_inverted_cdf',
    'topic.choice.quantile_averaged_inverted_cdf',
  ),
  TopicChoice(
    'closest_observation',
    'topic.choice.quantile_closest_observation',
  ),
  TopicChoice(
    'interpolated_inverted_cdf',
    'topic.choice.quantile_interpolated_inverted_cdf',
  ),
  TopicChoice('hazen', 'topic.choice.quantile_hazen'),
  TopicChoice('weibull', 'topic.choice.quantile_weibull'),
  TopicChoice('median_unbiased', 'topic.choice.quantile_median_unbiased'),
  TopicChoice('normal_unbiased', 'topic.choice.quantile_normal_unbiased'),
];

const _binRuleChoices = [
  TopicChoice('fd', 'topic.choice.bin_fd'),
  TopicChoice('sturges', 'topic.choice.bin_sturges'),
  TopicChoice('scott', 'topic.choice.bin_scott'),
];

const _ciParameterChoices = [
  TopicChoice('mean', 'topic.choice.parameter_mean'),
  TopicChoice('proportion', 'topic.choice.parameter_proportion'),
  TopicChoice('variance', 'topic.choice.parameter_variance'),
  TopicChoice('difference', 'topic.choice.parameter_difference'),
];

const _proportionMethodChoices = [
  TopicChoice('wilson', 'topic.choice.method_wilson'),
  TopicChoice('wald', 'topic.choice.method_wald'),
  TopicChoice('clopper_pearson', 'topic.choice.method_clopper_pearson'),
];

const _testSideChoices = [
  TopicChoice('two_sided', 'topic.choice.side_two_sided'),
  TopicChoice('less', 'topic.choice.side_less'),
  TopicChoice('greater', 'topic.choice.side_greater'),
];

const _twoSampleMethodChoices = [
  TopicChoice('welch', 'topic.choice.method_welch'),
  TopicChoice('pooled', 'topic.choice.method_pooled'),
  TopicChoice('paired', 'topic.choice.method_paired'),
];
