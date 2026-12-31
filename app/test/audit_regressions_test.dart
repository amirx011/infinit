// Regression tests for the twelve confirmed audit findings.
import 'dart:async';

import 'package:flutter/material.dart';
import 'package:flutter/services.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/domains/calculus/pages/behaviour_page.dart';
import 'package:infinit/src/domains/calculus/pages/domain_range_page.dart';
import 'package:infinit/src/domains/calculus/pages/envelope_page.dart';
import 'package:infinit/src/domains/calculus/pages/integral_apps_page.dart';
import 'package:infinit/src/domains/calculus/pages/limit_page.dart';
import 'package:infinit/src/domains/calculus/pages/optimize_page.dart';
import 'package:infinit/src/domains/calculus/pages/related_rates_page.dart';
import 'package:infinit/src/domains/calculus/pages/taylor_page.dart';
import 'package:infinit/src/domains/differential_equations/pages/ode_page.dart';
import 'package:infinit/src/domains/geometry/pages/curve3d_page.dart';
import 'package:infinit/src/engine/native_engine.dart';
import 'package:infinit/src/features/scanner/camera/camera_page.dart';
import 'package:infinit/src/features/scanner/matrix/matrix_input.dart';
import 'package:infinit/src/shared/catalog/topic_catalog.dart';
import 'package:infinit/src/shared/charts/charts.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/shared/i18n/l10n.dart';
import 'package:infinit/src/shared/models/models.dart';
import 'package:infinit/src/shared/ui/theme.dart';
import 'package:infinit/src/shared/widgets/widgets.dart';
import 'package:infinit/src/shared/workbenches/topic_workbench_page.dart';

const _en = L10n(Locale('en'));

String _symbolName(Symbol symbol) {
  final text = symbol.toString();
  const prefix = 'Symbol("';
  const suffix = '")';
  return text.startsWith(prefix) && text.endsWith(suffix)
      ? text.substring(prefix.length, text.length - suffix.length)
      : text;
}

/// Stands in for the native bridge. Missing methods still fail loudly.
class _FakeEngine implements NativeEngine {
  _FakeEngine(this.handler);

  final dynamic Function(
    String method,
    List<dynamic> positional,
    Map<String, dynamic> named,
  )
  handler;

  @override
  dynamic noSuchMethod(Invocation invocation) {
    final method = _symbolName(invocation.memberName);
    final named = <String, dynamic>{
      for (final entry in invocation.namedArguments.entries)
        _symbolName(entry.key): entry.value,
    };
    return handler(method, invocation.positionalArguments, named);
  }
}

SolveResult _okResult(String mode, {Map<String, dynamic> extra = const {}}) {
  final json = <String, dynamic>{
    'ok': true,
    'mode': mode,
    'solution': <String, dynamic>{
      'plain': 'x = 2',
      'pretty': 'x = 2',
      'latex': 'x = 2',
    },
  };
  json.addAll(extra);
  return SolveResult.fromJson(json);
}

void _size(WidgetTester tester, double width, [double height = 1400]) {
  tester.view.physicalSize = Size(width, height);
  tester.view.devicePixelRatio = 1;
  addTearDown(tester.view.resetPhysicalSize);
  addTearDown(tester.view.resetDevicePixelRatio);
}

Widget _host(Widget child) => MaterialApp(
  theme: buildOdeTheme(dark: false, palette: OdePalette.indigo),
  home: Scaffold(
    body: SingleChildScrollView(
      padding: const EdgeInsets.all(24),
      child: child,
    ),
  ),
);

Finder _mathText(String text) => find.byWidgetPredicate(
  (widget) => widget is MathText && widget.text == text,
);

Future<void> _pumpUntil(WidgetTester tester, Finder finder) async {
  for (var i = 0; i < 60; i++) {
    await tester.pump(const Duration(milliseconds: 20));
    if (finder.evaluate().isNotEmpty) return;
  }
  fail('Widget did not appear in time: $finder');
}

Future<void> _tapText(WidgetTester tester, String text) async {
  final finder = find.text(text);
  expect(finder, findsWidgets, reason: 'Expected text: $text');
  await tester.ensureVisible(finder.first);
  await tester.pump();
  await tester.tap(finder.first);
  await tester.pump();
}

void _mockClipboard(WidgetTester tester, String text) {
  tester.binding.defaultBinaryMessenger.setMockMethodCallHandler(
    SystemChannels.platform,
    (call) async {
      if (call.method == 'Clipboard.getData') return {'text': text};
      return null;
    },
  );
}

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();
  setUpAll(() async => I18n.instance = await I18n.load());

  testWidgets('finding 1: matrix paste rejects oversized blocks and never shrinks', (
    tester,
  ) async {
    final controller = TextEditingController(text: '1, 2; 3, 4');
    addTearDown(controller.dispose);
    addTearDown(
      () => tester.binding.defaultBinaryMessenger.setMockMethodCallHandler(
        SystemChannels.platform,
        null,
      ),
    );
    await tester.pumpWidget(
      _host(MatrixInput(controller: controller, l10n: _en)),
    );
    await tester.pump();

    _mockClipboard(tester, '9');
    await tester.tap(find.byTooltip(_en.t('scan.matrix.paste')));
    await tester.pump();
    await tester.pump();
    expect(controller.text, '9, 2; 3, 4');
    expect(find.byType(TextField), findsNWidgets(4));

    _mockClipboard(tester, List.generate(9, (i) => '${i + 1}').join('\n'));
    await tester.tap(find.byTooltip(_en.t('scan.matrix.paste')));
    await tester.pump();
    await tester.pump(const Duration(milliseconds: 300));
    expect(controller.text, '9, 2; 3, 4');
    expect(find.byType(TextField), findsNWidgets(4));
    expect(find.text(_en.t('error.linalg_too_large')), findsOneWidget);
  });

  test('finding 2: non-finite engine requests fail cleanly before encoding', () async {
    final engine = NativeEngine.instance;
    expect(
      () => engine.solve({'mode': 'topic', 'x': double.nan}),
      throwsA(
        isA<EngineUnavailable>().having(
          (error) => error.toString(),
          'message',
          'the request contains a non-finite number',
        ),
      ),
    );
    await expectLater(
      engine.solveAsync({'mode': 'topic', 'x': double.infinity}),
      throwsA(
        isA<EngineUnavailable>().having(
          (error) => error.toString(),
          'message',
          'the request contains a non-finite number',
        ),
      ),
    );
  });

  testWidgets('finding 2: pages reject non-finite numeric inputs before the engine', (
    tester,
  ) async {
    _size(tester, 900, 1600);
    var calls = 0;
    var curveCalls = 0;
    final engine = _FakeEngine((method, args, named) {
      if (method == 'curve3DAsync') {
        curveCalls++;
        return Future<Curve3DResult>.value(
          Curve3DResult.fromJson(<String, dynamic>{'ok': true}),
        );
      }
      calls++;
      return Future<SolveResult>.error(StateError('unexpected $method'));
    });

    Future<void> checkPage({
      required Widget page,
      required int fieldIndex,
      required String buttonKey,
      required String errorText,
    }) async {
      await tester.pumpWidget(_host(page));
      await tester.pump();
      final fields = find.byType(TextField);
      expect(fields.evaluate().length, greaterThan(fieldIndex));
      await tester.enterText(fields.at(fieldIndex), '1e999');
      await tester.pump();
      await _tapText(tester, _en.t(buttonKey));
      await tester.pump();
      expect(calls, 0, reason: 'Engine must not be called for $buttonKey');
      expect(
        _mathText(errorText),
        findsOneWidget,
        reason: 'Expected $errorText for $buttonKey',
      );
    }

    await checkPage(
      page: BehaviourPage(engine: engine, l10n: _en),
      fieldIndex: 3,
      buttonKey: 'ui.analyse_the_function',
      errorText: _en.t('ui.the_interval_must_satisfy_a_b'),
    );
    await checkPage(
      page: OptimizePage(engine: engine, l10n: _en),
      fieldIndex: 3,
      buttonKey: 'ui.find_the_extreme_values',
      errorText: _en.t('ui.the_interval_must_satisfy_a_b'),
    );
    await checkPage(
      page: DomainRangePage(engine: engine, l10n: _en),
      fieldIndex: 3,
      buttonKey: 'ui.find_domain_and_range',
      errorText: _en.t(
        'ui.the_sampling_window_needs_two_numbers_with_the_l',
      ),
    );
    await checkPage(
      page: TaylorPage(engine: engine, l10n: _en),
      fieldIndex: 2,
      buttonKey: 'ui.build_the_polynomial',
      errorText: _en.t('ui.enter_a_function_and_a_numeric_centre_a'),
    );
    await checkPage(
      page: IntegralAppsPage(engine: engine, l10n: _en),
      fieldIndex: 3,
      buttonKey: 'ui.set_up_and_evaluate',
      errorText: _en.t('ui.enter_the_function_and_numeric_bounds_a_and_b'),
    );
    await checkPage(
      page: RelatedRatesPage(engine: engine, l10n: _en),
      fieldIndex: 4,
      buttonKey: 'ui.relate_the_rates',
      errorText: _en.t('error.invalid_number'),
    );

    // A 3D curve page validates its window before creating a drawing.
    await tester.pumpWidget(
      _host(Curve3DPage(engine: engine, l10n: _en)),
    );
    await tester.pump();
    await tester.pump(const Duration(milliseconds: 20));
    final curveFields = find.byType(TextField);
    expect(curveFields, findsNWidgets(6));
    final curveCallsBefore = curveCalls;
    await tester.enterText(curveFields.at(4), '1e999');
    await tester.pump();
    await _tapText(tester, _en.t('ui.draw_curve'));
    await tester.pump();
    expect(_mathText(_en.t('plot.empty_window')), findsOneWidget);
    expect(calls, 0);
    expect(curveCalls, curveCallsBefore);
  });

  testWidgets('finding 3: example taps are ignored while a solve is busy', (
    tester,
  ) async {
    _size(tester, 900, 1400);
    final behaviourPending = Completer<SolveResult>();
    var behaviourCalls = 0;
    final behaviourEngine = _FakeEngine((method, args, named) {
      if (method == 'behaviourAsync') {
        behaviourCalls++;
        return behaviourPending.future;
      }
      if (method == 'sampleAsync') {
        return Future<SampleResult>.value(
          const SampleResult(ok: true, error: '', xs: [-1, 1], ys: [0, 0]),
        );
      }
      return Future<SolveResult>.error(StateError('unexpected $method'));
    });
    await tester.pumpWidget(
      _host(BehaviourPage(engine: behaviourEngine, l10n: _en)),
    );
    await tester.pump();
    await _tapText(tester, _en.t('ui.analyse_the_function'));
    await tester.pump();
    expect(behaviourCalls, 1);

    final behaviourToggle = find.byKey(const ValueKey('examples-toggle'));
    await tester.ensureVisible(behaviourToggle);
    await tester.pump();
    await tester.tap(behaviourToggle);
    await tester.pump();
    await tester.pump(const Duration(milliseconds: 300));
    await _tapText(tester, 'x^4 - 2*x^2');
    await tester.pump();
    expect(behaviourCalls, 1);
    expect(
      tester.widget<TextField>(find.byType(TextField).first).controller!.text,
      'x^3 - 3*x',
    );

    final limitPending = Completer<SolveResult>();
    var limitCalls = 0;
    final limitEngine = _FakeEngine((method, args, named) {
      if (method == 'limitAsync') {
        limitCalls++;
        return limitPending.future;
      }
      if (method == 'sampleAsync') {
        return Future<SampleResult>.value(
          const SampleResult(ok: true, error: '', xs: [-1, 1], ys: [0, 0]),
        );
      }
      return Future<SolveResult>.error(StateError('unexpected $method'));
    });
    await tester.pumpWidget(_host(LimitPage(engine: limitEngine, l10n: _en)));
    await tester.pump();
    await _tapText(tester, _en.t('ui.compute_the_limit'));
    await tester.pump();
    expect(limitCalls, 1);

    final limitToggle = find.byKey(const ValueKey('examples-toggle'));
    await tester.ensureVisible(limitToggle);
    await tester.pump();
    await tester.tap(limitToggle);
    await tester.pump();
    await tester.pump(const Duration(milliseconds: 300));
    await _tapText(tester, 'x*ln(x)');
    await tester.pump();
    expect(limitCalls, 1);
    expect(
      tester.widget<TextField>(find.byType(TextField).first).controller!.text,
      'sin(x)/x',
    );

    behaviourPending.complete(_okResult('behaviour'));
    limitPending.complete(_okResult('limit'));
    await tester.pump();
    await tester.pump(const Duration(milliseconds: 300));
  });

  testWidgets('finding 4: related rates freezes plot inputs for the run', (
    tester,
  ) async {
    _size(tester, 900, 1400);
    final pending = Completer<SolveResult>();
    final captured = <Map<String, dynamic>>[];
    final engine = _FakeEngine((method, args, named) {
      if (method == 'relatedRatesAsync') {
        captured.add(<String, dynamic>{'input': args.first, ...named});
        return pending.future;
      }
      return Future<SolveResult>.error(StateError('unexpected $method'));
    });
    await tester.pumpWidget(
      _host(RelatedRatesPage(engine: engine, l10n: _en)),
    );
    await tester.pump();

    final fields = find.byType(TextField);
    expect(fields, findsNWidgets(7));
    await tester.enterText(fields.at(4), '3');
    await tester.enterText(fields.at(5), '4');
    await tester.enterText(fields.at(6), '2');
    await tester.pump();

    await _tapText(tester, _en.t('ui.relate_the_rates'));
    await tester.pump();
    expect(captured, hasLength(1));
    expect(captured.first['qValue'], 3.0);
    expect(captured.first['wValue'], 4.0);
    expect(captured.first['givenRate'], 2.0);

    // Editing the live controllers while the request is in flight must not
    // move the marker or the axis labels once the answer arrives.
    await tester.enterText(fields.at(1), 'u');
    await tester.enterText(fields.at(2), 'v');
    await tester.enterText(fields.at(4), '99');
    await tester.enterText(fields.at(5), '100');
    await tester.pump();

    pending.complete(
      _okResult(
        'related_rates',
        extra: <String, dynamic>{
          'slope': <String, dynamic>{
            'plain': '1',
            'pretty': '1',
            'latex': '1',
          },
        },
      ),
    );
    await _pumpUntil(tester, find.byType(MathPlot));

    final plot = tester.widget<MathPlot>(find.byType(MathPlot).first);
    expect(plot.spec.xLabel, 'x');
    expect(plot.spec.yLabel, 'y');
    expect(plot.spec.markers, isNotEmpty);
    expect(plot.spec.markers.first.x, 3);
    expect(plot.spec.markers.first.y, 4);
    expect(tester.takeException(), isNull);
  });

  testWidgets('finding 5: camera rejects invalid textures and unexpected errors', (
    tester,
  ) async {
    const channel = MethodChannel('ir.infinit/camera');
    final messenger =
        TestDefaultBinaryMessengerBinding.instance.defaultBinaryMessenger;
    var starts = 0;
    var stops = 0;
    messenger.setMockMethodCallHandler(channel, (call) async {
      switch (call.method) {
        case 'previewStart':
          starts++;
          return <String, dynamic>{
            'textureId': 'bad',
            'rotation': 0,
            'width': 1080,
            'height': 1920,
            'zoom': 1.0,
            'maxZoom': 4.0,
          };
        case 'previewStop':
          stops++;
          return null;
      }
      return null;
    });
    addTearDown(() => messenger.setMockMethodCallHandler(channel, null));

    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false),
        home: CameraScanPage(l10n: _en),
      ),
    );
    await tester.pump();
    await tester.pump(const Duration(milliseconds: 50));
    expect(starts, 1);
    expect(find.text(_en.t('scan.camera.unavailable')), findsOneWidget);
    expect(find.text(_en.t('scan.camera.retry')), findsOneWidget);
    expect(stops, 1);
    expect(tester.takeException(), isNull);

    // A malformed other field triggers the general catch path on retry.
    messenger.setMockMethodCallHandler(channel, (call) async {
      switch (call.method) {
        case 'previewStart':
          starts++;
          return <String, dynamic>{
            'textureId': 7,
            'rotation': 'not-a-number',
            'width': 1080,
            'height': 1920,
            'zoom': 1.0,
            'maxZoom': 4.0,
          };
        case 'previewStop':
          stops++;
          return null;
      }
      return null;
    });
    await tester.tap(find.text(_en.t('scan.camera.retry')));
    await tester.pump();
    await tester.pump(const Duration(milliseconds: 50));
    expect(starts, 2);
    expect(stops, 2);
    expect(find.text(_en.t('scan.camera.unavailable')), findsOneWidget);
    expect(tester.takeException(), isNull);
  });

  testWidgets('finding 6: failed topic results never render a chart', (
    tester,
  ) async {
    _size(tester, 1200, 1400);
    final engine = _FakeEngine((method, args, named) {
      if (method == 'topicAsync') {
        return Future<SolveResult>.value(
          SolveResult.fromJson(<String, dynamic>{
            'ok': false,
            'mode': 'topic',
            'error_code': 'bad_input',
            'error': 'invalid input',
          }),
        );
      }
      return Future<SolveResult>.error(StateError('unexpected $method'));
    });
    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false, palette: OdePalette.indigo),
        home: Scaffold(
          body: TopicWorkbenchPage(
            spec: kTopicCatalog['prob_binomial']!,
            engine: engine,
            l10n: _en,
          ),
        ),
      ),
    );
    await tester.pump();
    await _tapText(tester, _en.t('ui.show_the_answer_and_steps'));
    await _pumpUntil(tester, find.byType(ResultView));

    expect(find.byType(ResultView), findsOneWidget);
    expect(find.byType(DiscreteDistributionChart), findsNothing);
    expect(find.byType(MathPlot), findsNothing);
    expect(
      find.byKey(const ValueKey('two-pane-plot-placeholder')),
      findsOneWidget,
    );
    expect(tester.takeException(), isNull);
  });

  testWidgets('finding 7: invalid geometric probabilities draw safely', (
    tester,
  ) async {
    for (final p in <double>[
      -1,
      0,
      2,
      double.nan,
      double.infinity,
    ]) {
      await tester.pumpWidget(
        MaterialApp(
          theme: buildOdeTheme(dark: false),
          home: Scaffold(
            body: SingleChildScrollView(
              child: DiscreteDistributionChart(
                family: 'geometric',
                params: <String, dynamic>{'p': p},
                l10n: _en,
              ),
            ),
          ),
        ),
      );
      await tester.pump();
      expect(tester.takeException(), isNull, reason: 'p = $p');
      final plot = tester.widget<MathPlot>(find.byType(MathPlot));
      final pmf = plot.spec.series.first.ys;
      expect(pmf, isNotEmpty, reason: 'p = $p');
      expect(
        pmf.every((value) => value.isFinite && value >= 0),
        isTrue,
        reason: 'p = $p produced invalid bar heights: $pmf',
      );
    }
  });

  testWidgets('finding 8: envelope mode switch discards stale results and errors', (
    tester,
  ) async {
    _size(tester, 900, 1400);
    var pending = Completer<SolveResult>();
    var calls = 0;
    final engine = _FakeEngine((method, args, named) {
      if (method == 'envelopeAsync') {
        calls++;
        return pending.future;
      }
      return Future<SolveResult>.error(StateError('unexpected $method'));
    });
    await tester.pumpWidget(_host(EnvelopePage(engine: engine, l10n: _en)));
    await tester.pump();

    await _tapText(tester, _en.t('ui.analyse_family'));
    await tester.pump();
    expect(calls, 1);
    expect(tester.widget<FilledButton>(find.byType(FilledButton).first).onPressed, isNull);

    final toggle = find.byType(SwitchListTile);
    await tester.ensureVisible(toggle);
    await tester.pump();
    await tester.tap(toggle);
    await tester.pump();
    expect(tester.widget<FilledButton>(find.byType(FilledButton).first).onPressed, isNotNull);
    expect(find.text(_en.t('ui.find_orthogonal_trajectories')), findsWidgets);

    pending.complete(_okResult('envelope'));
    await tester.pump();
    await tester.pump();
    expect(find.byType(ResultView), findsNothing);

    // A second run that fails after switching back must not leak its error.
    pending = Completer<SolveResult>();
    await _tapText(tester, _en.t('ui.find_orthogonal_trajectories'));
    await tester.pump();
    expect(calls, 2);
    await tester.tap(toggle);
    await tester.pump();
    pending.completeError(EngineUnavailable('boom'));
    await tester.pump();
    await tester.pump();
    expect(find.byType(ResultView), findsNothing);
    expect(_mathText(_en.t('ui.engine_error')), findsNothing);
    expect(tester.widget<FilledButton>(find.byType(FilledButton).first).onPressed, isNotNull);
  });

  testWidgets('finding 9a: integral applications selectors clear results', (
    tester,
  ) async {
    _size(tester, 900, 1400);
    final engine = _FakeEngine((method, args, named) {
      if (method == 'integralApplicationAsync') {
        return Future<SolveResult>.value(_okResult('integral'));
      }
      if (method == 'sampleAsync') {
        return Future<SampleResult>.value(
          const SampleResult(ok: true, error: '', xs: [-1, 1], ys: [0, 0]),
        );
      }
      return Future<SolveResult>.error(StateError('unexpected $method'));
    });
    await tester.pumpWidget(
      _host(IntegralAppsPage(engine: engine, l10n: _en)),
    );
    await tester.pump();
    await _tapText(tester, _en.t('ui.set_up_and_evaluate'));
    await _pumpUntil(tester, find.byType(ResultView));
    expect(find.byType(ResultView), findsOneWidget);

    await _tapText(tester, _en.t('ui.area_between_curves'));
    await tester.pumpAndSettle();
    await _tapText(tester, _en.t('ui.volume_of_revolution'));
    await tester.pumpAndSettle();
    expect(find.byType(ResultView), findsNothing);

    await _tapText(tester, _en.t('ui.set_up_and_evaluate'));
    await _pumpUntil(tester, find.byType(ResultView));
    expect(find.byType(ResultView), findsOneWidget);

    await _tapText(tester, _en.t('ui.x_axis_disk_washer'));
    await tester.pumpAndSettle();
    await _tapText(tester, _en.t('ui.y_axis_shells'));
    await tester.pumpAndSettle();
    expect(find.byType(ResultView), findsNothing);
  });

  testWidgets('finding 9b: Taylor order selector clears the result', (
    tester,
  ) async {
    _size(tester, 900, 1400);
    final engine = _FakeEngine((method, args, named) {
      if (method == 'taylorAsync') {
        return Future<SolveResult>.value(_okResult('taylor'));
      }
      return Future<SolveResult>.error(StateError('unexpected $method'));
    });
    await tester.pumpWidget(_host(TaylorPage(engine: engine, l10n: _en)));
    await tester.pump();
    await _tapText(tester, _en.t('ui.build_the_polynomial'));
    await _pumpUntil(tester, find.byType(ResultView));
    expect(find.byType(ResultView), findsOneWidget);

    final dropdown = find.byType(DropdownButton<int>);
    await tester.ensureVisible(dropdown);
    await tester.pump();
    await tester.tap(dropdown);
    await tester.pumpAndSettle();
    await tester.tap(find.text('5').last);
    await tester.pumpAndSettle();
    expect(find.byType(ResultView), findsNothing);
  });

  testWidgets('finding 9c: limit side selector clears the result', (
    tester,
  ) async {
    _size(tester, 900, 1400);
    final engine = _FakeEngine((method, args, named) {
      if (method == 'limitAsync') {
        return Future<SolveResult>.value(_okResult('limit'));
      }
      if (method == 'sampleAsync') {
        return Future<SampleResult>.value(
          const SampleResult(ok: true, error: '', xs: [-1, 1], ys: [0, 0]),
        );
      }
      return Future<SolveResult>.error(StateError('unexpected $method'));
    });
    await tester.pumpWidget(_host(LimitPage(engine: engine, l10n: _en)));
    await tester.pump();
    await _tapText(tester, _en.t('ui.compute_the_limit'));
    await _pumpUntil(tester, find.byType(ResultView));
    expect(find.byType(ResultView), findsOneWidget);

    await _tapText(tester, _en.t('ui.left'));
    await tester.pump();
    expect(find.byType(ResultView), findsNothing);
  });

  testWidgets('finding 10: matrix cell edits accept comma and Arabic comma', (
    tester,
  ) async {
    final controller = TextEditingController(text: '1, 2; 3, 4');
    addTearDown(controller.dispose);
    await tester.pumpWidget(
      _host(MatrixInput(controller: controller, l10n: _en)),
    );
    await tester.pump();

    await tester.enterText(find.byType(TextField).first, '5, 6');
    await tester.pump();
    expect(controller.text, '5, 6; 3, 4');
    expect(find.byType(TextField), findsNWidgets(4));

    await tester.enterText(find.byType(TextField).first, '7\u060C 8');
    await tester.pump();
    expect(controller.text, '7, 8; 3, 4');
    expect(find.byType(TextField), findsNWidgets(4));
  });

  testWidgets('finding 11: multi-curve plot handles cancel and timeout', (
    tester,
  ) async {
    Future<void> pumpPlot(_FakeEngine engine) async {
      await tester.pumpWidget(
        MaterialApp(
          theme: buildOdeTheme(dark: false),
          home: Scaffold(
            body: SingleChildScrollView(
              child: MultiCurvePlot(
                engine: engine,
                l10n: _en,
                curves: [
                  PlotCurveSpec(
                    expression: 'x',
                    color: Colors.blue,
                    label: 'f',
                  ),
                ],
                xmin: -1,
                xmax: 1,
                height: 240,
              ),
            ),
          ),
        ),
      );
      await tester.pump();
      await _pumpUntil(tester, find.byType(ErrorBanner));
    }

    final cancelled = _FakeEngine((method, args, named) {
      if (method == 'sampleAsync') {
        return Future<SampleResult>.error(EngineCancelled());
      }
      return Future<SampleResult>.error(StateError('unexpected $method'));
    });
    await pumpPlot(cancelled);
    expect(
      find.byKey(const ValueKey('multi-curve-ready')),
      findsNothing,
    );
    expect(find.text(_en.t('ui.could_not_draw_the_plot')), findsOneWidget);
    expect(_mathText(_en.t('ui.plot_error')), findsOneWidget);
    expect(find.text(_en.t('ui.try_again')), findsOneWidget);
    expect(tester.takeException(), isNull);

    final timedOut = _FakeEngine((method, args, named) {
      if (method == 'sampleAsync') {
        return Future<SampleResult>.error(EngineTimeout('slow'));
      }
      return Future<SampleResult>.error(StateError('unexpected $method'));
    });
    await pumpPlot(timedOut);
    final timeoutMessage = _en.t('ui.plot_timed_out', {
      'seconds': '${NativeEngine.timeout.inSeconds}',
    });
    expect(_mathText(timeoutMessage), findsOneWidget);
    expect(_mathText(_en.t('ui.plot_error')), findsNothing);
    expect(tester.takeException(), isNull);
  });

  testWidgets('finding 12: ODE early returns clear a stale ambiguity hint', (
    tester,
  ) async {
    _size(tester, 900, 1400);
    const ambiguous = "y' = 4xy/ x^2 +1";
    var calls = 0;
    final engine = _FakeEngine((method, args, named) {
      if (method == 'solveOdeAsync') {
        calls++;
        return Future<SolveResult>.value(
          SolveResult.fromJson(<String, dynamic>{
            'ok': false,
            'mode': 'ode',
            'error_code': 'ode.f16',
            'error': '',
          }),
        );
      }
      return Future<SolveResult>.error(StateError('unexpected $method'));
    });

    await tester.pumpWidget(
      _host(
        OdePage(
          engine: engine,
          l10n: _en,
          initialEquation: ambiguous,
        ),
      ),
    );
    await tester.pump();
    await _tapText(tester, _en.t('ui.solve_equation'));
    await _pumpUntil(tester, find.text(_en.t('ui.check_the_grouping')));
    expect(calls, 1);
    expect(find.text(_en.t('ui.use_the_suggested_form')), findsOneWidget);

    // Engine-unavailable early return must clear the hint.
    await tester.pumpWidget(
      _host(
        OdePage(
          engine: null,
          l10n: _en,
          initialEquation: ambiguous,
        ),
      ),
    );
    await tester.pump();
    await _tapText(tester, _en.t('ui.solve_equation'));
    await tester.pump();
    expect(find.text(_en.t('ui.check_the_grouping')), findsNothing);
    expect(
      _mathText(_en.t('ui.the_computation_engine_is_unavailable')),
      findsOneWidget,
    );

    // Empty-text early return must also clear the hint.
    await tester.pumpWidget(
      _host(
        OdePage(
          engine: engine,
          l10n: _en,
          initialEquation: ambiguous,
        ),
      ),
    );
    await tester.pump();
    await _tapText(tester, _en.t('ui.solve_equation'));
    await _pumpUntil(tester, find.text(_en.t('ui.check_the_grouping')));
    expect(calls, 2);
    await tester.enterText(find.byType(TextField).first, '');
    await tester.pump();
    await _tapText(tester, _en.t('ui.solve_equation'));
    await tester.pump();
    expect(find.text(_en.t('ui.check_the_grouping')), findsNothing);
    expect(
      _mathText(_en.t('ui.enter_an_equation_example_y_y')),
      findsOneWidget,
    );
    expect(calls, 2);
  });
}
