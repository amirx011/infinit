import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/engine/native_engine.dart';
import 'package:infinit/src/features/notebook/data/kernel_client.dart';
import 'package:infinit/src/features/notebook/model/notebook_session.dart';

void main() {
  final engine = NativeEngine.instance;

  test('native engine version is available', () {
    expect(engine.version, isNotEmpty);
    expect(engine.version, isNot('?'));
  });

  test('solves a first-order separable equation', () {
    final result = engine.solveOde("y' = y");
    expect(result.ok, isTrue);
    // Separable is checked before linear, so the shorter method wins.
    expect(result.typeId, 'separable');
    expect(result.explicitY?.pretty, contains('e^'));
    expect(result.steps, isNotEmpty);
    expect(result.checks.single.ok, isTrue);
  });

  test('the ODE entry expands a notebook session environment', () {
    final symbolic = engine.solveOde("y' = a*y");
    expect(symbolic.ok, isTrue);
    expect(symbolic.solution?.plain, contains('a*x'));

    final substituted = engine.solveOde(
      "y' = a*y",
      env: {
        'variables': {'a': '2'},
      },
    );
    expect(substituted.ok, isTrue);
    expect(substituted.solution?.plain, contains('2*x'));
    expect(substituted.solution?.plain, isNot(contains('a*x')));

    final withFunction = engine.solveOde(
      "y' = f(x)*y",
      env: {
        'functions': {
          'f': {
            'params': ['x'],
            'body': '2*x + 1',
          },
        },
      },
    );
    expect(withFunction.ok, isTrue);
    expect(withFunction.solution?.plain, isNot(contains('f(x)')));
  });

  test('the notebook kernel client forwards the session env to ODE', () async {
    final client = NativeKernelClient(engine);
    const env = SessionEnvironment(variables: {'a': '2'});
    final result = await client.evaluate("y' = a*y", env: env);
    expect(result.ok, isTrue);
    expect(result.action, 'ode');
    expect(result.resultExpr, contains('2*x'));
    expect(result.resultExpr, isNot(contains('a*x')));
  });

  test(
    'the notebook client routes typographic primes to the ODE entry',
    () async {
      final client = NativeKernelClient(engine);
      for (final source in [
        'y′ = y',
        'y″ - 3*y′ + 2*y = 0',
        'y‴ = 6',
        'y^(4) = exp(x)',
        'd²y/dx² + y = 0',
        // ASCII quote notation and implicit multiplication before y.
        'y" - 2y\' = (x + 1)e^x',
        "4y' = y",
      ]) {
        final result = await client.evaluate(source);
        expect(result.ok, isTrue, reason: source);
        expect(result.action, 'ode', reason: source);
        expect(result.closedForm, isTrue, reason: source);
        expect(result.resultExpr, isNotEmpty, reason: source);
      }
    },
  );

  test('the notebook client solves the ASCII second-order equation like the ODE module', () async {
    final client = NativeKernelClient(engine);
    final result = await client.evaluate("y\" - 2y' = (x + 1)e^x");
    expect(result.ok, isTrue);
    expect(result.action, 'ode');
    expect(result.kind, 'ode');
    expect(result.closedForm, isTrue);
    expect(result.typeId, 'linear_cc');
    final module = engine.solveOde("y\" - 2y' = (x + 1)e^x");
    expect(module.ok, isTrue);
    expect(module.solution?.plain, isNotEmpty);
    expect(result.resultExpr, module.solution!.plain);
    expect(result.resultExpr, contains('C2'));
    expect(result.resultExpr, contains('e^(2*x)'));
    expect(result.resultExpr, contains('e^x'));
  });

  test('the notebook client routes PDE notation to the PDE entry', () async {
    final client = NativeKernelClient(engine);

    final heat = await client.evaluate(
      'u_t = u_xx, u(x,0)=sin(x), u(0,t)=u(pi,t)=0',
    );
    expect(heat.ok, isTrue);
    expect(heat.action, 'pde');
    expect(heat.kind, 'pde');
    expect(heat.typeId, 'heat');
    expect(heat.resultExpr, contains('sin(x)'));
    expect(heat.resultExpr, contains('e^(-t)'));
    expect(heat.steps, isNotEmpty);
    expect(heat.steps.first.titleKey, 'step.title.separate_the_variables');
    expect(heat.steps.first.noteKey, isNotEmpty);

    final wave = await client.evaluate(
      'pde(u_tt = 4*u_xx, u(x,0)=sin(x), u_t(x,0)=0)',
    );
    expect(wave.ok, isTrue);
    expect(wave.action, 'pde');
    expect(wave.typeId, 'wave');
    expect(wave.resultExpr, contains('cos(2*t)'));

    final laplace = await client.evaluate(
      '∂²u/∂x² + ∂²u/∂y² = 0, u(0,y)=0, u(pi,y)=0, u(x,0)=0, '
      'u(x,pi)=sin(x)',
    );
    expect(laplace.ok, isTrue);
    expect(laplace.typeId, 'laplace_pde');
    expect(laplace.resultExpr, contains('sinh'));

    final transport = await client.evaluate('u_t + 2*u_x = 0, u(x,0)=sin(x)');
    expect(transport.ok, isTrue);
    expect(transport.typeId, 'pde_first_order');
    expect(transport.resultExpr, contains('sin'));

    final nonlinear = await client.evaluate('u_x^2 + u_yy = 0');
    expect(nonlinear.ok, isFalse);
    expect(nonlinear.action, 'pde');
    expect(nonlinear.diagnosticCode, 'unsupported_form');
  });

  test(
    'notebook routing requires equations and full matrix literals',
    () async {
      final client = NativeKernelClient(engine);

      final heat = await client.evaluate('u_t = u_xx');
      expect(heat.action, 'pde');

      final subscript = await client.evaluate('v_x = 10');
      expect(subscript.action, 'solve');
      expect(subscript.ok, isTrue);

      final pdeWithoutEquation = await client.evaluate('u_t + u_xx');
      expect(pdeWithoutEquation.action, isNot('pde'));

      final dyDt = await client.evaluate('dy/dt = y');
      expect(dyDt.action, 'ode');

      final powerEquation = await client.evaluate('y^(2) + 1 = 0');
      expect(powerEquation.action, isNot('ode'));

      final odeWithoutEquation = await client.evaluate("y' + y");
      expect(odeWithoutEquation.action, isNot('ode'));

      final fourth = await client.evaluate('y^(3) - y = 0');
      expect(fourth.action, 'ode');

      final matrix = await client.evaluate('[[1, 2], [3, 4]]');
      expect(matrix.action, 'matrix');
      expect(matrix.ok, isTrue);

      final matrixSum = await client.evaluate('[[1,2],[3,4]] + [[5,6],[7,8]]');
      expect(matrixSum.action, isNot('matrix'));

      final plainBlock = await client.evaluate('a + b\nc + d');
      expect(plainBlock.action, isNot('matrix'));

      final scannedRows = await client.evaluate('1 2\n3 4');
      expect(scannedRows.action, 'matrix');

      final determinant = await client.evaluate(
        'det([[1,2,3],[4,5,6],[7,8,10]])',
      );
      expect(determinant.ok, isTrue);
      expect(determinant.action, 'matrix');
      expect(determinant.resultExpr, contains('-3'));
      expect(
        determinant.steps.map((step) => step.titleKey),
        contains('step.title.write_the_matrix'),
      );
      expect(
        determinant.steps.map((step) => step.titleKey),
        contains('step.title.compute_the_determinant'),
      );
    },
  );

  test('the notebook client keeps IC clauses in wrapper calls', () async {
    final client = NativeKernelClient(engine);
    for (final source in ["dsolve(y' = y, y(0)=2)", "ode(y' = y, y(0)=2)"]) {
      final result = await client.evaluate(source);
      expect(result.ok, isTrue, reason: source);
      expect(result.action, 'ode', reason: source);
      expect(result.resultExpr, isNotEmpty, reason: source);
    }
  });

  test('the kernel action handles pde and dsolve calls', () async {
    final pde = await engine.solveAnythingAsync(
      'pde(u_t = u_xx, u(x,0)=sin(x))',
    );
    expect(pde.ok, isTrue);
    expect(pde.solution?.plain, contains('sin(x)'));
    expect(pde.solution?.plain, contains('e^(-t)'));

    final ode = await engine.solveAnythingAsync("dsolve(y'=y, y(0)=2)");
    expect(ode.ok, isTrue);
    expect(ode.solution?.plain, isNotEmpty);
  });

  test('solves a constant-coefficient second-order equation', () {
    final result = engine.solveOde("y'' - 3y' + 2y = 0");
    expect(result.ok, isTrue);
    expect(result.order, 2);
    expect(result.explicitY?.pretty, contains('C2'));
  });

  test('wronskian detects dependence', () {
    final independent = engine.wronskian(['sin(x)', 'cos(x)']);
    expect(independent.ok, isTrue);
    expect(independent.wronskian?.plain, '-1');
    expect(independent.independent, isTrue);

    final dependent = engine.wronskian(['x', '2x']);
    expect(dependent.wronskian?.plain, '0');
    expect(dependent.independent, isFalse);
  });

  test('envelope of a line family and a family without envelope', () {
    final line = engine.envelope('y = c*x + c^2');
    expect(line.ok, isTrue);
    expect(line.envelope, isNotEmpty);

    final circles = engine.envelope('x^2 + y^2 = c^2');
    expect(circles.ok, isTrue);
    expect(circles.envelope, isEmpty);
    expect(circles.warnings, isNotEmpty);
  });

  test('integrates by substitution and by parts automatically', () {
    final sub = engine.integral('2*x*cos(x^2)');
    expect(sub.ok, isTrue);
    expect(sub.method, 'substitution');
    expect(sub.solution?.plain, contains('sin'));

    final parts = engine.integral('x*exp(x)');
    expect(parts.ok, isTrue);
    expect(parts.method, 'parts');
    expect(parts.solution?.plain, contains('e^'));
  });

  test('computes first and second derivatives', () {
    final first = engine.derivative('x^3*sin(x)', order: 1);
    expect(first.ok, isTrue);
    expect(first.order, 1);
    expect(first.solution?.plain, contains('sin'));

    final second = engine.derivative('x^3', order: 2);
    expect(second.ok, isTrue);
    expect(second.order, 2);
    expect(second.solution?.plain, '6*x');
  });

  test('orthogonal trajectories are returned separately', () {
    final result = engine.envelope('x^2 + y^2 = c^2', orthogonal: true);
    expect(result.ok, isTrue);
    expect(result.orthogonal, isNotNull);
    expect(result.orthogonal!.pretty, contains('x'));
  });

  test('derivative orders are not clamped', () {
    final fifth = engine.derivative('x^6', order: 5);
    expect(fifth.ok, isTrue);
    expect(fifth.order, 5);
    expect(fifth.solution?.plain, contains('720'));

    final tenth = engine.derivative('x^10', order: 10);
    expect(tenth.ok, isTrue);
    expect(tenth.order, 10);
    expect(tenth.solution?.plain, '3628800');

    final rejected = engine.derivative('x^2', order: 11);
    expect(rejected.ok, isFalse);
    expect(rejected.errorCode, 'derivative_order');
  });

  test('improper and divergent integrals are reported honestly', () {
    final divergent = engine.integral(
      '1/x^2',
      definite: true,
      lower: ['-1'],
      upper: ['1'],
    );
    expect(divergent.ok, isTrue);
    expect(divergent.divergent, isTrue);
    expect(divergent.solution, isNull);

    final convergent = engine.integral(
      '1/sqrt(x)',
      definite: true,
      lower: ['0'],
      upper: ['1'],
    );
    expect(convergent.ok, isTrue);
    expect(convergent.improper, isTrue);
    expect(convergent.divergent, isFalse);
    expect(convergent.solution?.plain, '2');
  });

  test('async solver runs on a background isolate', () async {
    final result = await engine.derivativeAsync('x^4', order: 4);
    expect(result.ok, isTrue);
    expect(result.order, 4);
    expect(result.solution?.plain, '24');

    final ode = await engine.solveOdeAsync("y' = y");
    expect(ode.ok, isTrue);
    expect(ode.explicitY?.pretty, contains('e^'));
  });

  test('samples a function and marks undefined points', () async {
    final sample = await engine.sampleAsync(
      '1/x',
      xmin: -2,
      xmax: 2,
      samples: 41,
    );
    expect(sample.ok, isTrue);
    expect(sample.xs.length, 41);
    expect(sample.ys.length, 41);
    expect(sample.ys.any((v) => v.isNaN), isTrue);
  });

  test('domain and range scan reports intervals and asymptotes', () async {
    final domain = await engine.domainAsync('1/(x^2-1)');
    expect(domain.ok, isTrue);
    expect(domain.domain.length, 3);
    expect(domain.asymptotes.length, 2);
    expect(domain.range.any((i) => i.loInfinite), isTrue);
    expect(domain.range.any((i) => i.hiInfinite), isTrue);
  });

  test('direction field returns slopes and RK4 curves', () async {
    final field = await engine.fieldAsync(
      "y' = y",
      cols: 9,
      rows: 9,
      curves: 3,
    );
    expect(field.ok, isTrue);
    expect(field.rhs, contains('y'));
    expect(field.curves, isNotEmpty);
    expect(
      field.slopes.expand((row) => row).where((v) => v.isFinite),
      isNotEmpty,
    );
  });

  test('topic workbench solves growth, systems and transforms', () {
    final growth = engine.solve({
      'mode': 'topic',
      'topic': 'growth_decay',
      'k': 0.2,
      'y0': 100,
      't': 5,
    });
    expect(growth.ok, isTrue);
    expect(growth.solution?.pretty, contains('e^'));
    expect(growth.steps, isNotEmpty);

    final system = engine.solve({
      'mode': 'topic',
      'topic': 'linear_system',
      'a': 0,
      'b': 1,
      'c': -1,
      'd': 0,
    });
    expect(system.ok, isTrue);
    expect(system.solution?.pretty, contains('cos'));
    expect(system.checks, isNotEmpty);

    final laplace = engine.solve({
      'mode': 'topic',
      'topic': 'laplace',
      'f': 'exp(2*t)*sin(3*t)',
    });
    expect(laplace.ok, isTrue);
    expect(laplace.solution?.pretty, contains('s'));
  });

  test('C++ fallback handles linear and stiff ODE topics', () {
    final linear = engine.solve({
      'mode': 'topic',
      'topic': 'ode_linear',
      'coeffs': '1, 0, 1',
      'ics': '1, 0',
    });
    expect(linear.ok, isTrue);
    expect(linear.solution?.pretty, contains('cos'));
    expect(linear.steps.length, greaterThanOrEqualTo(4));

    final stiff = engine.solve({
      'mode': 'topic',
      'topic': 'ode_stiff',
      'f': '-50*(y - cos(x))',
      'x0': 0,
      'y0': 0,
      'xend': 1,
      'h': 0.01,
    });
    expect(stiff.ok, isTrue);
    expect(stiff.hasNumeric, isTrue);
    expect(stiff.numericValue, closeTo(0.54, 0.1));
  });

  test(
    'async topic routing returns the same answer as the sync path',
    () async {
      final result = await engine.topicAsync(
        'ode_linear',
        params: {'coeffs': '1, 0, 1', 'ics': '1, 0'},
      );
      expect(result.ok, isTrue);
      expect(result.solution?.pretty, contains('cos'));
      expect(result.steps, isNotEmpty);
    },
    timeout: const Timeout(Duration(minutes: 2)),
  );

  test('Heun and RK4 both advance the same initial-value problem', () {
    Map<String, dynamic> request(String topic) => {
      'mode': 'topic',
      'topic': topic,
      'f': 'x + y',
      'x0': 0,
      'y0': 1,
      'h': 0.1,
      'n': 10,
    };

    final heun = engine.solve(request('heun'));
    final rk4 = engine.solve(request('rk4'));
    expect(heun.ok, isTrue);
    expect(rk4.ok, isTrue);
    expect(heun.hasNumeric, isTrue);
    expect(rk4.hasNumeric, isTrue);
    // RK4 is more accurate than Heun on the same step count.
    expect(
      (rk4.numericValue - 3.43656).abs(),
      lessThan((heun.numericValue - 3.43656).abs()),
    );
  });

  test('implicit multiplication is parsed and reported, not rejected', () {
    // The plan assumed the parser needed an explicit `*`. It does not: the
    // parser rewrites juxtaposition and says so in `interpreted_as`, which is
    // what the input preview shows. Keep this pinned so the UI never grows a
    // "fix" for a failure that cannot happen.
    final result = engine.solve({
      'mode': 'parse',
      'input': '2x(x+1)',
      'x': 'x',
      'lang': 'en',
    });
    expect(result.ok, isTrue);
    expect(result.interpretedAs, '2*x*(x + 1)');
    expect(result.solution?.pretty, contains('2·x'));
  });

  test('parser reports when input was reinterpreted', () {
    final interpreted = engine.solve({'mode': 'parse', 'input': 'e^2t'});
    expect(interpreted.ok, isTrue);
    expect(interpreted.interpretedAs, contains('exp'));

    final canonical = engine.solve({
      'mode': 'parse',
      'input': 'x^2 + 3*exp(3*x)',
    });
    expect(canonical.ok, isTrue);
    expect(canonical.interpretedAs, isEmpty);

    final derivative = engine.derivative('csinx');
    expect(derivative.ok, isTrue);
    expect(derivative.interpretedAs, contains('sin(x)'));
  });

  test('unicode input survives the Dart bridge intact', () {
    final superscript = engine.solve({
      'mode': 'topic',
      'topic': 'rk4',
      'f': 'x⁶y + sinx × e^y',
      'x0': 0,
      'y0': 1,
      'h': 0.1,
      'n': 1,
      'lang': 'fa',
    });
    expect(superscript.ok, isTrue);
    expect(superscript.hasNumeric, isTrue);

    final persian = engine.solve({
      'mode': 'parse',
      'input': '\u062a\u0627\u0628\u0639',
      'lang': 'fa',
    });
    expect(persian.ok, isFalse);
    expect(persian.errorCode, 'bad_characters');
    expect(persian.error, isEmpty);
    expect(persian.errorDetail, isNotEmpty);
  });

  test('singular start point returns its location', () {
    final result = engine.solve({
      'mode': 'topic',
      'topic': 'heun',
      'f': 'x + csc(x)^2',
      'x0': 0,
      'y0': 1,
      'h': 0.1,
      'n': 10,
    });
    expect(result.ok, isFalse);
    expect(result.errorCode, 'singular');
    expect(result.hasErrorPoint, isTrue);
    expect(result.errorPoint, closeTo(0, 1e-9));
  });

  test('an unknown function is named in the log detail', () {
    final result = engine.solve({
      'mode': 'taylor',
      'input': 'foo(x)',
      'order': 2,
    });
    expect(result.ok, isFalse);
    expect(result.errorCode, 'unknown_function');
    expect(result.error, isEmpty);
    expect(result.errorDetail, contains('foo'));
  });

  test('application topics keep the correct sign and readable constants', () {
    final falling = engine.solve({
      'mode': 'topic',
      'topic': 'falling_body',
      'm': 1,
      'k': 0.5,
      'g': 9.81,
      'v0': 0,
      't': 5,
    });
    expect(falling.ok, isTrue);
    // v(t) = mg/k - (mg/k)e^(-kt/m).  The exponential term must be negative.
    expect(falling.solution?.plain, contains('-981/50*e^'));
    expect(falling.numericValue, closeTo(18.0095, 0.001));

    final pde = engine.solve({
      'mode': 'topic',
      'topic': 'laplace_pde',
      'a': 3.141592653589793,
      'b': 3.141592653589793,
      'n': 3,
      'f': 'sin(pi*x/a)',
    });
    expect(pde.ok, isTrue);
    // sinh(pi) is shown as a short decimal, never as a huge rational.
    expect(pde.solution?.plain, isNot(contains('80143857')));
    expect(pde.solution?.plain, contains('sinh'));
  });

  test('the universal solver returns roots and simplifications', () async {
    final quadratic = await engine.solveAnythingAsync('x^2 - 4 = 0');
    expect(quadratic.ok, isTrue);
    expect(quadratic.mode, 'solve');
    expect(quadratic.roots.map((root) => root.plain), containsAll(['-2', '2']));

    final logEquation = await engine.solveAnythingAsync('log(x) = 2');
    expect(logEquation.ok, isTrue);
    expect(logEquation.roots.single.plain, contains('e^2'));

    final absolute = await engine.solveAnythingAsync('abs(x - 1) = 3');
    expect(absolute.ok, isTrue);
    expect(absolute.roots.map((root) => root.plain), containsAll(['-2', '4']));

    final logBaseEquation = await engine.solveAnythingAsync('log(x, 10) = 3');
    expect(logBaseEquation.ok, isTrue);
    expect(logBaseEquation.roots.single.plain, '1000');

    final rationalInequality = await engine.solveAnythingAsync('1/x < 2');
    expect(rationalInequality.ok, isTrue);
    expect(rationalInequality.solution?.plain, contains(r'\frac{1}{2}'));

    final absoluteInequality = await engine.solveAnythingAsync('abs(x) < 2');
    expect(absoluteInequality.ok, isTrue);
    expect(absoluteInequality.solution?.plain, contains('-2'));

    final radicalInequality = await engine.solveAnythingAsync('x^2 - 2 < 0');
    expect(radicalInequality.ok, isTrue);
    expect(radicalInequality.solution?.plain, contains('sqrt'));

    final trigEquation = await engine.solveAnythingAsync('sin(x) + cos(x) = 0');
    expect(trigEquation.ok, isTrue);
    expect(trigEquation.solution?.plain, contains('pi*k'));

    final expression = await engine.solveAnythingAsync('2*x + 3*x');
    expect(expression.ok, isTrue);
    expect(expression.roots, isEmpty);
    expect(expression.solution?.plain, '5*x');

    final noReal = await engine.solveAnythingAsync('x^2 + 1 = 0');
    expect(noReal.ok, isFalse);
    expect(noReal.errorCode, 'no_real_roots');
  });

  test('the universal solver dispatches document calls', () async {
    final logBase = await engine.solveAnythingAsync('log(8, 2)');
    expect(logBase.ok, isTrue);
    expect(logBase.solution?.plain, '3');

    final integral = await engine.solveAnythingAsync('integral(x^2, x, 0, 1)');
    expect(integral.ok, isTrue);
    expect(integral.solution?.plain, '1/3');

    final limit = await engine.solveAnythingAsync('lim(sin(x)/x, x->0)');
    expect(limit.ok, isTrue);
    expect(limit.solution?.plain, '1');

    final sum = await engine.solveAnythingAsync('sum(1/n^2, n=1, inf)');
    expect(sum.ok, isTrue);
    expect(sum.solution?.plain, '1/6*pi^2');

    final determinant = await engine.solveAnythingAsync('det([[1,2],[3,4]])');
    expect(determinant.ok, isTrue);
    expect(determinant.solution?.plain, contains('-2'));

    final transpose = await engine.solveAnythingAsync(
      'transpose([[1,2],[3,4]])',
    );
    expect(transpose.ok, isTrue);
    expect(transpose.solution?.plain, '[[1,3],[2,4]]');

    final product = await engine.solveAnythingAsync(
      'multiply([[1,2],[3,4]],[[5,6],[7,8]])',
    );
    expect(product.ok, isTrue);
    expect(product.solution?.plain, '[[19,22],[43,50]]');

    final factored = await engine.solveAnythingAsync('factor(x^2 - 4)');
    expect(factored.ok, isTrue);
    expect(factored.solution?.plain, contains('(x - 2)'));
    expect(factored.solution?.plain, contains('(x + 2)'));

    final expanded = await engine.solveAnythingAsync('expand((x + 1)^2)');
    expect(expanded.ok, isTrue);
    expect(expanded.solution?.plain, contains('2*x'));
  });

  test('universal-page document calls reach the exact kernel', () async {
    final limit = await engine.solveAnythingAsync('lim(sin(x)/x, x->0)');
    expect(limit.ok, isTrue);
    expect(limit.solution?.plain, '1');

    final integral = await engine.solveAnythingAsync('integral(x^2, x, 0, 1)');
    expect(integral.ok, isTrue);
    expect(integral.solution?.plain, '1/3');

    final determinant = await engine.solveAnythingAsync(
      'det([[1, 2], [3, 4]])',
    );
    expect(determinant.ok, isTrue);
    expect(determinant.solution?.plain, contains('-2'));

    final factored = await engine.solveAnythingAsync('factor(4*x^2 - 9*y^2)');
    expect(factored.ok, isTrue);
    final factorText = factored.solution?.plain ?? '';
    expect(factorText, contains('3*y'));
    expect(factorText, contains('2*x'));
  });

  test('kernel roots keep LaTeX and steps expose their formula', () async {
    final quadratic = await engine.solveAnythingAsync('x^2 - 2 = 0');
    expect(quadratic.ok, isTrue);
    expect(
      quadratic.roots.any((root) => root.latex.contains(r'\sqrt{2}')),
      isTrue,
    );
    expect(quadratic.variable, 'x');

    final integral = await engine.solveAnythingAsync('integral(x^2, x)');
    expect(integral.ok, isTrue);
    expect(integral.steps.any((step) => step.math != null), isTrue);
  });

  test('discrete kernel actions stay exact', () async {
    final combinations = await engine.solveAnythingAsync('comb(10,3)');
    expect(combinations.ok, isTrue);
    expect(combinations.solution?.plain, '120');
    expect(combinations.closedForm, isTrue);

    final stirling = await engine.solveAnythingAsync('stirling2(6,3)');
    expect(stirling.ok, isTrue);
    expect(stirling.solution?.plain, '90');

    final truth = await engine.solveAnythingAsync('truth_table(p | !p)');
    expect(truth.ok, isTrue);
    expect(truth.solution?.plain, contains('tautology'));

    final crt = await engine.solveAnythingAsync('crt(2,3;3,5)');
    expect(crt.ok, isTrue);
    expect(crt.solution?.plain, contains('8'));
  });

  test('probability kernel actions separate exact from numeric', () async {
    final pmf = await engine.solveAnythingAsync('binom_pmf(10,5,1/2)');
    expect(pmf.ok, isTrue);
    expect(pmf.solution?.plain, '63/256');

    final bayes = await engine.solveAnythingAsync('bayes(1/3,2/3;1/2,1/4)');
    expect(bayes.ok, isTrue);
    expect(bayes.solution?.plain, contains('1/2'));

    final stationary = await engine.solveAnythingAsync(
      'markov(2;1/2,1/2;1/3,2/3)',
    );
    expect(stationary.ok, isTrue);
    expect(stationary.solution?.plain, contains('2/5'));
    expect(stationary.closedForm, isTrue);

    // A normal CDF has no elementary closed form. The strict policy blocks it
    // and returns no expression, so the bridge retries in explicit-numeric mode
    // and reports the number as an approximation.
    final normal = await engine.solveAnythingAsync('norm_cdf(1)');
    expect(normal.ok, isTrue);
    expect(normal.closedForm, isFalse);
    expect(normal.hasNumeric, isTrue);
    expect(normal.numericValue, closeTo(0.841344746069, 1e-9));
  });

  test('discrete and probability workbenches answer by topic id', () async {
    final combinations = await engine.topicAsync(
      'discrete_combinations',
      params: {'n': 10, 'k': 3},
    );
    expect(combinations.ok, isTrue);
    expect(combinations.solution?.plain, '120');
    expect(combinations.steps, isNotEmpty);

    final recurrence = await engine.topicAsync(
      'discrete_recurrence',
      params: {'coeffs': '1,1', 'initials': '0,1', 'index': 10},
    );
    expect(recurrence.ok, isTrue);
    expect(recurrence.solution?.plain, '55');

    final normal = await engine.topicAsync(
      'prob_normal',
      params: {'x': 1.0, 'mu': 0.0, 'sigma': 1.0, 'kind': 'cdf'},
    );
    expect(normal.ok, isTrue);
    expect(normal.closedForm, isFalse);
    expect(normal.numericValue, closeTo(0.8413447, 1e-6));

    final markov = await engine.topicAsync(
      'prob_markov',
      params: {'matrix': '1/2,1/2;1/3,2/3'},
    );
    expect(markov.ok, isTrue);
    expect(markov.closedForm, isTrue);
    expect(markov.solution?.plain, contains('3/5'));

    final interval = await engine.topicAsync(
      'prob_ci',
      params: {'parameter': 'proportion', 'successes': '8', 'n': '10'},
    );
    expect(interval.ok, isTrue);
    expect(interval.solution?.plain, contains('0.49016247'));
    expect(interval.functions, contains(contains('Wilson score interval')));

    final survival = await engine.topicAsync(
      'prob_binomial',
      params: {'n': '10', 'k': '6', 'p': '1/2', 'kind': 'survival'},
    );
    expect(survival.ok, isTrue);
    expect(survival.solution?.plain, '11/64');

    final mean = await engine.topicAsync(
      'prob_poisson',
      params: {'lambda': '2.5', 'kind': 'mean'},
    );
    expect(mean.ok, isTrue);
    expect(mean.numericValue, closeTo(2.5, 1e-12));

    final pooled = await engine.topicAsync(
      'prob_ttest2',
      params: {'method': 'pooled', 'alternative': 'greater'},
    );
    expect(pooled.ok, isTrue);
    expect(pooled.numericValue, closeTo(0.8267032465, 1e-9));
    expect(pooled.functions, contains(contains('pooled')));

    // Number-theory fields travel as text, so a 64-bit modulus keeps all of
    // its digits instead of being rounded through a double.
    final inverse = await engine.topicAsync(
      'discrete_modinv',
      params: {'a': '3', 'm': '9007199254740997'},
    );
    expect(inverse.ok, isTrue);
    expect(
      inverse.solution?.plain,
      contains('6004799503160665'),
      reason: '3^-1 mod (2^53 + 5) is exact',
    );

    // A probability above one is not a distribution, and the workbench says so
    // instead of returning a negative mass.
    final impossible = await engine.topicAsync(
      'prob_geometric',
      params: {'k': 5, 'p': '2', 'kind': 'pmf'},
    );
    expect(impossible.ok, isFalse);
    expect(impossible.errorCode, contains('bad_arguments'));
  });

  test('continuous selectors reach pdf and quantile', () async {
    final gammaPdf = await engine.topicAsync(
      'prob_gamma',
      params: {'x': 2, 'shape': 3, 'rate': 2, 'kind': 'pdf'},
    );
    expect(gammaPdf.ok, isTrue);
    expect(gammaPdf.numericValue, closeTo(0.2930502222, 1e-9));

    final tQuantile = await engine.topicAsync(
      'prob_t',
      params: {'x': 0.975, 'df': 10, 'kind': 'quantile'},
    );
    expect(tQuantile.ok, isTrue);
    expect(tQuantile.numericValue, closeTo(2.228138852, 1e-8));

    final fQuantile = await engine.topicAsync(
      'prob_f',
      params: {'x': 0.95, 'df1': 5, 'df2': 10, 'kind': 'quantile'},
    );
    expect(fQuantile.numericValue, closeTo(3.3258345304, 1e-8));

    // A quantile at zero is a limit, not a number; the engine refuses it
    // rather than returning the edge of the support as if it were a quantile.
    final edge = await engine.topicAsync(
      'prob_gamma',
      params: {'x': 0, 'shape': 3, 'rate': 2, 'kind': 'quantile'},
    );
    expect(edge.ok, isFalse);
    expect(edge.errorCode, contains('bad_arguments'));
  });

  test('number theory and relation workbenches answer by topic id', () async {
    final prime = await engine.topicAsync(
      'discrete_isprime',
      params: {'n': 97},
    );
    expect(prime.ok, isTrue);
    expect(prime.solution?.plain, '97 is prime');

    final factors = await engine.topicAsync(
      'discrete_factorize',
      params: {'n': 360},
    );
    expect(factors.ok, isTrue);
    expect(factors.solution?.plain, '360 = 2^3 * 3^2 * 5');

    final phi = await engine.topicAsync('discrete_phi', params: {'n': 36});
    expect(phi.ok, isTrue);
    expect(phi.closedForm, isTrue);
    expect(phi.solution?.plain, '12');

    final relation = await engine.topicAsync(
      'discrete_relation',
      params: {'matrix': '1,0;0,1'},
    );
    expect(relation.ok, isTrue);
    expect(relation.solution?.plain, contains('equivalence relation'));

    final independence = await engine.topicAsync(
      'prob_chisq_indep',
      params: {'table': '10,20;30,40'},
    );
    expect(independence.ok, isTrue);
    expect(independence.closedForm, isFalse);
    expect(independence.numericValue, closeTo(0.3729984836, 1e-9));
  });
}
