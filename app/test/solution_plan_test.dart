// The solution-path card translates the engine's method into a short formula
// summary. Two mistakes are easy to make and were visible to readers: the
// Riccati coefficients were reordered, and every second-order variable
// coefficient equation showed the Cauchy–Euler form even when the closed form
// was a Bessel or Airy function.
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/shared/models/models.dart';
import 'package:infinit/src/shared/models/solution_plan.dart';

SolveResult _result({
  required String typeId,
  String mode = 'ode',
  String method = '',
  String solution = '',
}) => SolveResult.fromJson({
  'ok': true,
  'mode': mode,
  'type_id': typeId,
  'method': method,
  'solution': {
    'plain': solution,
    'pretty': solution,
    'latex': solution,
  },
});

void main() {
  group('solutionPlanFor', () {
    test('Riccati lists P y² + Q y + R, matching the solver', () {
      final plan = solutionPlanFor(_result(typeId: 'riccati'))!;
      expect(plan.form, contains(r'P(x)\,y^{2}'));
      expect(plan.form, contains(r'Q(x)\,y'));
      expect(plan.form, contains(r'R(x)'));
      // The reduction step must use the same coefficient names.
      expect(plan.steps.first, contains('2P'));
      expect(plan.steps.first, contains('+ P'));
    });

    test('a special function is not labelled Cauchy–Euler', () {
      final bessel = solutionPlanFor(
        _result(
          typeId: 'linear_higher',
          method: 'special_function',
          solution: 'C1*besselj(0,x) + C2*bessely(0,x)',
        ),
      )!;
      expect(bessel.form, contains('x^{2}y'));
      expect(bessel.form, isNot(contains('x = e^{t}')));

      final airy = solutionPlanFor(
        _result(
          typeId: 'linear_higher',
          method: 'special_function',
          solution: 'C1*airyai(x) + C2*airybi(x)',
        ),
      )!;
      expect(airy.form, contains("y'' - x"));

      final other = solutionPlanFor(
        _result(
          typeId: 'linear_higher',
          method: 'special_function',
          solution: 'C1*legendreP(2,x) + C2*legendreQ(2,x)',
        ),
      )!;
      expect(other.form, isNot(contains(r'x = e^{t}')));
    });

    test('Cauchy–Euler keeps its own plan', () {
      final cauchy = solutionPlanFor(
        _result(typeId: 'linear_higher', method: 'cauchy_euler'),
      )!;
      expect(cauchy.substitution, contains('x = e^{t}'));
    });

    test('an indefinite integral uses the plan for its reported method', () {
      final parts = solutionPlanFor(
        _result(
          typeId: 'integral',
          mode: 'integral',
          method: 'parts',
          solution: 'x*e^x - e^x',
        ),
      )!;
      expect(parts.form, r'\int u\,dv');
      expect(parts.steps.single, r'\int u\,dv = uv - \int v\,du');

      final substitution = solutionPlanFor(
        _result(
          typeId: 'integral',
          mode: 'integral',
          method: 'substitution',
          solution: 'sin(x^2)/2',
        ),
      )!;
      expect(substitution.form, contains(r'f(g(x))'));
      expect(substitution.substitution, contains('u = g(x)'));

      final definite = solutionPlanFor(
        _result(
          typeId: 'integral_definite',
          mode: 'integral',
          method: 'numeric',
        ),
      )!;
      expect(definite.form, r'\int_a^b f(x)\,dx = F(b) - F(a)');
    });
  });
}
