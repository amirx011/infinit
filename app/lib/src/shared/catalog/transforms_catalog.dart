part of 'topic_catalog.dart';

final Map<String, TopicSpec> _transformsFourierSeriesCatalog = {
  'fourier_series': TopicSpec(
    id: 'fourier_series',
    icon: Icons.multiline_chart_rounded,
    fields: [
      TopicField(
        'f',
        labelKey: I18nKeys.topic_fourier_series_field_f_label,
        initial: 'x',
      ),
      TopicField(
        'L',
        labelKey: I18nKeys.topic_fourier_series_field_L_label,
        initial: '3.141592653589793',
        numeric: true,
      ),
      TopicField(
        'n',
        labelKey: I18nKeys.topic_fourier_series_field_n_label,
        initial: '5',
        numeric: true,
      ),
    ],
    examples: ['f(x) = x on [−π, π]'],
  ),
};

final Map<String, TopicSpec> _transformsLaplaceCatalog = {
  'laplace': TopicSpec(
    id: 'laplace',
    icon: Icons.transform_rounded,
    fields: [
      TopicField(
        'f',
        labelKey: I18nKeys.topic_laplace_field_f_label,
        initial: 'e^(2*t)*sin(3*t)',
      ),
    ],
    examples: ['f(t) = e^{2t} sin(3t)', 'f(t) = t² e^{2t}'],
  ),
  'inverse_laplace': TopicSpec(
    id: 'inverse_laplace',
    icon: Icons.u_turn_left_rounded,
    fields: [
      TopicField(
        'F',
        labelKey: I18nKeys.topic_inverse_laplace_field_F_label,
        initial: '1/(s^2+4)',
      ),
    ],
    examples: ['F(s) = s/(s² + 4)', 'F(s) = 1/(s − 2)³'],
  ),
  'convolution': TopicSpec(
    id: 'convolution',
    icon: Icons.join_full_rounded,
    fields: [
      TopicField(
        'f',
        labelKey: I18nKeys.topic_convolution_field_f_label,
        initial: 't',
      ),
      TopicField(
        'g',
        labelKey: I18nKeys.topic_convolution_field_g_label,
        initial: 'sin(t)',
      ),
      TopicField(
        't',
        labelKey: I18nKeys.topic_convolution_field_t_label,
        initial: '1',
        numeric: true,
      ),
    ],
    examples: ['f(t) = t, g(t) = sin(t), t = 1', 'f(t) = e^t, g(t) = cos(t)'],
  ),
  'transform_derivatives': TopicSpec(
    id: 'transform_derivatives',
    icon: Icons.linear_scale_rounded,
    fields: [
      TopicField(
        'f',
        labelKey: I18nKeys.topic_transform_derivatives_field_f_label,
        initial: 't',
      ),
      TopicField(
        'y0',
        labelKey: I18nKeys.topic_transform_derivatives_field_y0_label,
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'v0',
        labelKey: I18nKeys.topic_transform_derivatives_field_v0_label,
        initial: '0',
        numeric: true,
      ),
    ],
    examples: [
      "f(t) = t, y(0) = 0, y'(0) = 0",
      "f(t) = sin(t), y(0) = 0, y'(0) = 1",
    ],
  ),
  'laplace_ivp': TopicSpec(
    id: 'laplace_ivp',
    icon: Icons.rule_rounded,
    fields: [
      TopicField(
        'a',
        labelKey: I18nKeys.topic_laplace_ivp_field_a_label,
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'b',
        labelKey: I18nKeys.topic_laplace_ivp_field_b_label,
        initial: '3',
        numeric: true,
      ),
      TopicField(
        'c',
        labelKey: I18nKeys.topic_laplace_ivp_field_c_label,
        initial: '2',
        numeric: true,
      ),
      TopicField(
        'g',
        labelKey: I18nKeys.topic_laplace_ivp_field_g_label,
        initial: 'e^t',
      ),
      TopicField(
        'y0',
        labelKey: I18nKeys.topic_laplace_ivp_field_y0_label,
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'v0',
        labelKey: I18nKeys.topic_laplace_ivp_field_v0_label,
        initial: '0',
        numeric: true,
      ),
    ],
    examples: [
      "y'' + 3y' + 2y = e^t, y(0) = 1, y'(0) = 0",
      "y'' + y = sin(t), y(0) = 0, y'(0) = 0",
    ],
  ),
  'step_functions': TopicSpec(
    id: 'step_functions',
    icon: Icons.stairs_rounded,
    fields: [
      TopicField(
        'f',
        labelKey: I18nKeys.topic_step_functions_field_f_label,
        initial: 't',
      ),
      TopicField(
        'shift',
        labelKey: I18nKeys.topic_step_functions_field_shift_label,
        initial: '1',
        numeric: true,
      ),
    ],
    examples: ['f(t) = t, a = 1', 'f(t) = e^{2t}, a = 2'],
  ),
  'discontinuous_forcing': TopicSpec(
    id: 'discontinuous_forcing',
    icon: Icons.bolt_rounded,
    fields: [
      TopicField(
        'a',
        labelKey: I18nKeys.topic_discontinuous_forcing_field_a_label,
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'b',
        labelKey: I18nKeys.topic_discontinuous_forcing_field_b_label,
        initial: '2',
        numeric: true,
      ),
      TopicField(
        'c',
        labelKey: I18nKeys.topic_discontinuous_forcing_field_c_label,
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'f',
        labelKey: I18nKeys.topic_discontinuous_forcing_field_f_label,
        initial: '1',
      ),
      TopicField(
        'shift',
        labelKey: I18nKeys.topic_discontinuous_forcing_field_shift_label,
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'y0',
        labelKey: I18nKeys.topic_discontinuous_forcing_field_y0_label,
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'v0',
        labelKey: I18nKeys.topic_discontinuous_forcing_field_v0_label,
        initial: '0',
        numeric: true,
      ),
    ],
    examples: [
      "y'' + 2y' + y = 1 − u(t − 1)",
      "y'' + 3y' + 2y = t − t u(t − 2)",
    ],
  ),
  'impulse': TopicSpec(
    id: 'impulse',
    icon: Icons.flash_on_rounded,
    fields: [
      TopicField(
        'a',
        labelKey: I18nKeys.topic_impulse_field_a_label,
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'b',
        labelKey: I18nKeys.topic_impulse_field_b_label,
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'c',
        labelKey: I18nKeys.topic_impulse_field_c_label,
        initial: '4',
        numeric: true,
      ),
      TopicField(
        'k',
        labelKey: I18nKeys.topic_impulse_field_k_label,
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'shift',
        labelKey: I18nKeys.topic_impulse_field_shift_label,
        initial: '1',
        numeric: true,
      ),
      TopicField(
        'y0',
        labelKey: I18nKeys.topic_impulse_field_y0_label,
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'v0',
        labelKey: I18nKeys.topic_impulse_field_v0_label,
        initial: '0',
        numeric: true,
      ),
    ],
    examples: ["y'' + 4y = δ(t − 1)", "y'' + 2y' + y = 2δ(t − 1)"],
  ),
  'fourier_transform': TopicSpec(
    id: 'fourier_transform',
    icon: Icons.ssid_chart_rounded,
    fields: [
      TopicField(
        'f',
        labelKey: I18nKeys.topic_fourier_transform_field_f_label,
        initial: 'e^(-abs(x))',
      ),
      TopicField(
        'w',
        labelKey: I18nKeys.topic_fourier_transform_field_w_label,
        initial: '1',
        numeric: true,
      ),
    ],
    examples: ['f(x) = e^{−|x|} at ω = 1', 'f(x) = e^{−x²} at ω = 0'],
  ),
};

final Map<String, TopicSpec> _transformsFourierConvergenceCatalog = {
  'fourier_convergence': TopicSpec(
    id: 'fourier_convergence',
    icon: Icons.rule_rounded,
    fields: [
      TopicField(
        'f',
        labelKey: I18nKeys.topic_fourier_convergence_field_f_label,
        initial: 'x',
      ),
      TopicField(
        'L',
        labelKey: I18nKeys.topic_fourier_convergence_field_L_label,
        initial: '3.141592653589793',
        numeric: true,
      ),
      TopicField(
        'x0',
        labelKey: I18nKeys.topic_fourier_convergence_field_x0_label,
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'N',
        labelKey: I18nKeys.topic_fourier_convergence_field_N_label,
        initial: '20',
        numeric: true,
      ),
    ],
    examples: [
      'f(x) = x on [−π, π]',
      'the jump at the endpoints produces a Gibbs overshoot',
    ],
  ),
  'fourier_even_odd': TopicSpec(
    id: 'fourier_even_odd',
    icon: Icons.balance_rounded,
    fields: [
      TopicField(
        'f',
        labelKey: I18nKeys.topic_fourier_even_odd_field_f_label,
        initial: 'x^2',
      ),
      TopicField(
        'L',
        labelKey: I18nKeys.topic_fourier_even_odd_field_L_label,
        initial: '3.141592653589793',
        numeric: true,
      ),
      TopicField(
        'x0',
        labelKey: I18nKeys.topic_fourier_even_odd_field_x0_label,
        initial: '0',
        numeric: true,
      ),
      TopicField(
        'N',
        labelKey: I18nKeys.topic_fourier_even_odd_field_N_label,
        initial: '10',
        numeric: true,
      ),
    ],
    examples: [
      'f(x) = x²  →  cosine series only',
      'f(x) = x  →  sine series only',
    ],
  ),
};
