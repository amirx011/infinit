import 'dart:convert';
import 'dart:io';

import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/engine/native_engine.dart';

/// Every "Try in Infinit" button is a promise: the kernel call it carries must
/// be accepted by the universal solver without a detour through the UI.
void main() {
  final data = _loadSiteData();
  final skip = data == null
      ? 'study library not staged; run scripts/common/stage_study_site.sh'
      : false;

  test('every study tryExpr is accepted by the universal solver', () async {
    final engine = NativeEngine.instance;
    final failures = <String>[];
    var count = 0;

    for (final article in data!['articles'] as List<dynamic>) {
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
  }, skip: skip);
}

/// Prefers the site source during local development and falls back to the
/// article payload inlined in the staged library. Returns null when neither is
/// present, which is the normal state of a fresh public checkout.
Map<String, dynamic>? _loadSiteData() {
  final source = File('../site/articles.json');
  if (source.existsSync()) {
    return jsonDecode(source.readAsStringSync()) as Map<String, dynamic>;
  }

  final staged = File('assets/study/study_site.html');
  if (!staged.existsSync()) return null;
  final html = staged.readAsStringSync();
  if (html.contains('infinit-placeholder')) return null;

  const marker = 'window.STUDY_DATA=';
  final start = html.indexOf(marker);
  if (start < 0) return null;
  final end = html.indexOf(';</script>', start);
  if (end < 0) return null;
  return jsonDecode(html.substring(start + marker.length, end))
      as Map<String, dynamic>;
}
