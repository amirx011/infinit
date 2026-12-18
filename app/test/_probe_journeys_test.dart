import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/engine/native_engine.dart';
import 'package:infinit/src/shared/models/models.dart';

void main() {
  test('probe', () async {
    final e = NativeEngine.instance;
    Future<void> show(String label, Future<SolveResult> future) async {
      try {
        final r = await future;
        // ignore: avoid_print
        print('=== $label ===\nok=${r.ok} mode=${r.mode} engine=${r.engine} method=${r.method} typeId=${r.typeId} var=${r.variable} closed=${r.closedForm} verified=${r.verified}');
        // ignore: avoid_print
        print('solution=${r.solution?.plain} latex=${r.solution?.latex}');
        // ignore: avoid_print
        print('steps=${r.steps.length} titles=${r.steps.map((s) => '${s.titleKey}|${s.title}').join(' ; ')}');
        // ignore: avoid_print
        print('checks=${r.checks.map((c) => '${c.name}:${c.ok}').join(',')} error=${r.error} errorCode=${r.errorCode}');
        // ignore: avoid_print
        print('roots=${r.roots.map((x) => x.plain).join(',')} warning=${r.warnings} assumptions=${r.assumptions} interpreted=${r.interpretedAs}');
      } catch (err) {
        // ignore: avoid_print
        print('=== $label ERROR $err');
      }
    }

    await show('limit', e.limitAsync('sin(x)/x', x: 'x', point: '0'));
    await show('log100', e.solveAnythingAsync('log(100, 10)'));
    await show('lne3', e.solveAnythingAsync('ln(e^3)'));
    await show('log100eq', e.solveAnythingAsync('log(100, 10) = x'));
    await show('lne3eq', e.solveAnythingAsync('ln(e^3) = x'));
    await show('det', e.solveAnythingAsync('det([[1,2,3],[4,5,6],[7,8,10]])'));
    await show('detTopic', e.topicAsync('linalg_det', params: {'matrix': '[[1,2,3],[4,5,6],[7,8,10]]'}));
    await show('ode', e.solveOdeAsync("y'' - 10y' + 25y = 2sin(x)+cos(x)"));
  });
}
