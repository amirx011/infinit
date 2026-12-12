import 'dart:convert';
import 'dart:io';

import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/native_engine.dart';

/// Every "Try in Infinit" button is a promise: the kernel call it carries must
/// be accepted by the universal solver without a detour through the UI.
void main() {
  test('every study tryExpr is accepted by the universal solver', () async {
    final data = jsonDecode(
      File('../site/articles.json').readAsStringSync(),
    ) as Map<String, dynamic>;
    final engine = NativeEngine.instance;
    final failures = <String>[];
    var count = 0;

    for (final article in data['articles'] as List<dynamic>) {
      final examples =
          (article as Map<String, dynamic>)['examples'] as List<dynamic>;
      for (final example in examples) {
        final expression =
            (example as Map<String, dynamic>)['tryExpr'] as String?;
        if (expression == null || expression.isEmpty) continue;
        count += 1;
        final result = await engine.solveAnythingAsync(expression, lang: 'en');
        if (!result.ok) {
          failures.add('$expression -> ${result.error}');
        }
      }
    }

    expect(count, greaterThan(0), reason: 'no worked example has a tryExpr');
    expect(failures, isEmpty, reason: failures.join('\n'));
  });
}
