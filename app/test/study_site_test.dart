import 'dart:io';

import 'package:flutter_test/flutter_test.dart';

/// The study library is a single generated file, so these checks guard the
/// migration boundary: the asset is present, carries every article and never
/// reaches the network at runtime.
void main() {
  const ids = <String>[
    'derivative',
    'integral',
    'ode_types',
    'ode_applications',
    'first_order',
    'second_order',
    'laplace',
    'series_power',
    'systems',
    'numerical',
    'limits',
    'calculus_series',
    'linear_algebra',
    'la_fields',
    'la_vector_spaces',
    'la_transformations',
    'la_determinants',
    'la_canonical',
    'la_inner_products',
    'geom_euclidean',
    'geom_conics',
    'geom_curves',
    'geom_surfaces',
    'geom_geodesics',
    'geom_projective',
  ];

  test('the bundled study site is one offline, complete document', () {
    final file = File('assets/study/study_site.html');
    expect(file.existsSync(), isTrue, reason: 'run site/build.mjs');
    final html = file.readAsStringSync();

    expect(html.length, greaterThan(600000));
    expect(html, contains('<html'));
    expect(html, contains('"id":"derivative"'));

    for (final id in ids) {
      expect(html, contains('"id":"$id"'), reason: 'missing article $id');
    }

    expect(html, isNot(contains('<script src=')));
    expect(html, isNot(contains('rel="stylesheet"')));
    expect(html, isNot(contains('@import')));
    expect(html, isNot(contains('url(http')));
    expect(html, isNot(contains('url("http')));
  });
}
