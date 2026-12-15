import 'dart:io';

import 'package:flutter_test/flutter_test.dart';

/// Guards the vertical-domain layout: a moved file must keep every relative
/// import, export and `part` resolvable, and the retired flat folders must not
/// come back.
void main() {
  final lib = Directory('lib');

  test('the domain roots exist', () {
    const roots = [
      'lib/app/shell',
      'lib/src/shared/catalog',
      'lib/src/shared/charts',
      'lib/src/shared/editor',
      'lib/src/shared/i18n',
      'lib/src/shared/models',
      'lib/src/shared/ui',
      'lib/src/shared/ux',
      'lib/src/shared/widgets',
      'lib/src/shared/workbenches',
      'lib/src/engine',
      'lib/src/domains/calculus/pages',
      'lib/src/domains/differential_equations/pages',
      'lib/src/domains/geometry/pages',
      'lib/src/domains/linear_algebra/pages',
      'lib/src/features/scanner/flow',
      'lib/src/features/study',
      'lib/src/features/settings/pages',
    ];
    for (final root in roots) {
      expect(Directory(root).existsSync(), isTrue, reason: '$root is missing');
    }
  });

  test('the flat source folders stay retired', () {
    const retired = [
      'lib/src/pages',
      'lib/src/scanner',
      'lib/src/widgets',
      'lib/src/charts',
      'lib/src/editor',
      'lib/src/i18n',
      'lib/src/ux',
      'lib/src/navigation',
      'lib/src/recognition',
      'lib/src/topic_catalog',
    ];
    for (final folder in retired) {
      expect(
        Directory(folder).existsSync(),
        isFalse,
        reason: '$folder was replaced by the domain tree',
      );
    }
  });

  test('every relative directive resolves', () {
    final directive = RegExp(
      r'''^\s*(import|export|part|part of)\s+['"]([^'"]+)['"]''',
    );
    final problems = <String>[];
    for (final entity in lib.listSync(recursive: true)) {
      if (entity is! File || !entity.path.endsWith('.dart')) continue;
      for (final line in entity.readAsLinesSync()) {
        final match = directive.firstMatch(line);
        if (match == null) continue;
        final target = match.group(2)!;
        if (target.startsWith('dart:') || target.startsWith('package:')) {
          continue;
        }
        final resolved = File(
          '${entity.parent.path}/$target',
        ).absolute.uri.normalizePath().toFilePath();
        if (!File(resolved).existsSync()) {
          problems.add('${entity.path}: ${match.group(1)} $target');
        }
      }
    }
    expect(problems, isEmpty, reason: problems.join('\n'));
  });

  test('the model barrel keeps one import for callers', () {
    final barrel = File('lib/src/shared/models/models.dart').readAsStringSync();
    expect(barrel, isNot(contains('class ')));
    for (final part in [
      'result.dart',
      'plot_models.dart',
      'geometry.dart',
      'values.dart',
    ]) {
      expect(
        barrel,
        contains("export '$part';"),
        reason: 'models.dart no longer exports $part',
      );
    }
  });
}
