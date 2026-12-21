import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/shared/catalog/topic_catalog.dart';
import 'package:infinit/src/shared/charts/charts.dart';
import 'package:infinit/src/shared/ui/theme.dart';

const _advancedIds = <String>[
  'linalg_complex_hermitian',
  'linalg_schur_polar',
  'linalg_generalized_eigen',
  'linalg_jordan',
  'linalg_preconditioning',
  'linalg_krylov',
  'linalg_low_rank',
  'linalg_regularization',
  'linalg_matrix_equations',
  'linalg_matrix_functions',
];

void main() {
  test(
    'the advanced linear algebra catalogue has a diagram for every topic',
    () {
      for (final id in _advancedIds) {
        final spec = kTopicCatalog[id];
        expect(spec, isNotNull, reason: 'missing $id');
        expect(spec!.chart, 'linalg', reason: '$id has no linalg chart');
        expect(spec.chartFamily, isNotNull, reason: '$id has no chart family');
        expect(spec.fields, isNotEmpty, reason: '$id has no fields');
      }
    },
  );

  for (final id in _advancedIds) {
    testWidgets('$id paints its geometric diagram', (tester) async {
      final spec = kTopicCatalog[id]!;
      await tester.pumpWidget(
        MaterialApp(
          theme: buildOdeTheme(dark: true),
          home: Scaffold(
            body: Center(
              child: SizedBox(
                width: 420,
                height: 320,
                child: LinalgTopicChart(
                  family: spec.chartFamily!,
                  params: {
                    for (final field in spec.fields) field.key: field.initial,
                  },
                ),
              ),
            ),
          ),
        ),
      );
      await tester.pump();
      expect(tester.takeException(), isNull);
      expect(find.byType(CustomPaint), findsWidgets);
    });
  }
}
