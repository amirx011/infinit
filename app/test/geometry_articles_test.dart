// The geometry study shelf: four groups, six articles and every sentence the
// pages render.  The ten fallback catalogues are allowed to lag, so this test
// pins the two authored catalogues only.
import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/i18n/catalog.dart';
import 'package:infinit/src/l10n.dart';
import 'package:infinit/src/study_articles.dart';

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();

  setUpAll(() async {
    I18n.instance = await I18n.load();
  });

  test('the geometry shelf has four groups and six articles', () {
    final section = kStudySections.firstWhere(
      (s) => s.id == StudySection.geometry,
    );
    expect(section.groups, [
      StudyGroup.geomEuclidean,
      StudyGroup.geomConics,
      StudyGroup.geomCurvesSurfaces,
      StudyGroup.geomProjective,
    ]);
    final articles = studyArticlesInSection(StudySection.geometry);
    expect(articles.map((a) => a.id).toList(), [
      'geom_euclidean',
      'geom_conics',
      'geom_curves',
      'geom_surfaces',
      'geom_geodesics',
      'geom_projective',
    ]);
    expect(articles.map((a) => kStudyArticlePages[a.id]).toList(), [
      207,
      208,
      209,
      210,
      211,
      212,
    ]);
    for (final article in articles) {
      expect(
        kStudyGroups[article.group],
        isNotNull,
        reason: '${article.id} uses an undefined group',
      );
    }
  });

  for (final code in ['en', 'fa']) {
    test('every geometry article sentence resolves ($code)', () {
      final l = L10n(Locale(code));
      for (final article in studyArticlesInSection(StudySection.geometry)) {
        final headline = [
          article.title(l),
          article.subtitle(l),
          article.shortAnswer(l),
          article.pitfalls(l),
        ];
        for (final text in headline) {
          expect(text, isNotEmpty, reason: '${article.id} has an empty sentence');
          expect(
            text.startsWith('study.'),
            isFalse,
            reason: '${article.id} fell back to a raw key: $text',
          );
        }
        expect(article.keyIdeas(l), isNotEmpty);
        expect(article.theory(l), isNotEmpty);
        expect(article.examples, isNotEmpty);
        for (final example in article.examples) {
          expect(example.problem(l), isNotEmpty);
          expect(example.answer(l), isNotEmpty);
          expect(example.steps, isNotEmpty);
          for (final step in example.steps) {
            expect(step.title(l), isNotEmpty);
            expect(step.detail(l), isNotEmpty);
          }
        }
      }
    });
  }
}
