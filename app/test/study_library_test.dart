import 'dart:async';
import 'dart:convert';
import 'dart:io';

import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/features/assistant/harness/study_library.dart';
import 'package:infinit/src/features/study/study_site.dart';

Map<String, dynamic> _article(
  String id,
  String title,
  String section, {
  String subtitle = '',
  String search = '',
}) => <String, dynamic>{
  'id': id,
  'section': section,
  'group': 'fixture',
  'title': title,
  'subtitle': subtitle,
  'shortAnswer': <dynamic>[
    <String, dynamic>{'type': 'text', 'text': 'Explanation for $title.'},
  ],
  'shortMath': <String, dynamic>{'plain': 'x'},
  'keyIdeas': <dynamic>[
    <dynamic>[
      <String, dynamic>{'type': 'text', 'text': 'Key idea for $title.'},
    ],
  ],
  'theory': <dynamic>[
    <dynamic>[
      <String, dynamic>{'type': 'text', 'text': 'Theory for $title.'},
    ],
  ],
  'pitfalls': <dynamic>[],
  'examples': <dynamic>[],
  'search': '$title $subtitle $search',
};

class _FakeHttpHeaders implements HttpHeaders {
  @override
  void set(String name, Object value, {bool preserveHeaderCase = false}) {}

  @override
  dynamic noSuchMethod(Invocation invocation) => super.noSuchMethod(invocation);
}

class _FakeHttpResponse extends Stream<List<int>>
    implements HttpClientResponse {
  _FakeHttpResponse(this.body);

  final List<int> body;

  @override
  int get statusCode => HttpStatus.ok;

  @override
  StreamSubscription<List<int>> listen(
    void Function(List<int>)? onData, {
    Function? onError,
    void Function()? onDone,
    bool? cancelOnError,
  }) => Stream<List<int>>.value(body).listen(
    onData,
    onError: onError,
    onDone: onDone,
    cancelOnError: cancelOnError,
  );

  @override
  dynamic noSuchMethod(Invocation invocation) => super.noSuchMethod(invocation);
}

class _FakeHttpRequest implements HttpClientRequest {
  _FakeHttpRequest(this.response);

  final HttpClientResponse response;

  @override
  HttpHeaders get headers => _FakeHttpHeaders();

  @override
  Future<HttpClientResponse> close() async => response;

  @override
  dynamic noSuchMethod(Invocation invocation) => super.noSuchMethod(invocation);
}

class _FakeHttpClient implements HttpClient {
  _FakeHttpClient(this.handler);

  final Future<HttpClientResponse> Function(Uri uri) handler;
  int requests = 0;

  @override
  Duration? connectionTimeout;

  @override
  Future<HttpClientRequest> getUrl(Uri url) async {
    requests++;
    return _FakeHttpRequest(await handler(url));
  }

  @override
  void close({bool force = false}) {}

  @override
  dynamic noSuchMethod(Invocation invocation) => super.noSuchMethod(invocation);
}

String _fixtureHtml() {
  final data = <String, dynamic>{
    'sections': <dynamic>[
      <String, dynamic>{'id': 'linearAlgebra', 'title': 'Linear algebra'},
    ],
    'articles': <dynamic>[
      _article(
        'la_determinants',
        'Determinants and the characteristic polynomial',
        'linearAlgebra',
        subtitle: 'One alternating multilinear function.',
        search: 'determinant matrix multilinear volume',
      ),
      _article(
        'la_vector_spaces',
        'Vector spaces',
        'linearAlgebra',
        subtitle: 'Linear algebra foundations',
        search: 'vector space linear basis span',
      ),
      _article(
        'derivative',
        'Derivative and tangent line',
        'calculus',
        search: 'derivative tangent difference quotient',
      ),
      _article('limits', 'Limits and continuity', 'calculus', search: 'limit'),
      _article('integral', 'Integral', 'calculus', search: 'integral area'),
      _article(
        'prob_regression',
        'Linear regression',
        'probability',
        search: 'regression estimating least squares',
      ),
      _article(
        'prob_markov',
        'Markov chains',
        'probability',
        search: 'markov chain transition matrix',
      ),
      _article(
        'laplace_transform',
        'Laplace transform',
        'differentialEquations',
        search: 'laplace transform inverse',
      ),
    ],
  };
  return '<!doctype html><html><body><script>'
      'window.STUDY_DATA=${jsonEncode(data)};'
      '</script></body></html>';
}

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();

  group('StudyLibrary', () {
    late StudyLibrary library;

    setUpAll(() async {
      library = await StudyLibrary.load(
        fetch: (uri) async {
          expect(uri, StudySiteLauncher.baseUri);
          return _fixtureHtml();
        },
      );
    });

    test('parses the hosted payload into searchable articles', () {
      expect(library.articles, hasLength(8));
      final derivative = library.articles.firstWhere(
        (article) => article.id == 'derivative',
      );
      expect(derivative.title, contains('Derivative'));
      expect(derivative.shortAnswer, isNotEmpty);
      expect(derivative.shortMath, isNotEmpty);
      expect(derivative.keyIdeas, isNotEmpty);
      expect(derivative.theory, isNotEmpty);
      expect(derivative.pitfalls, isEmpty);
    });

    test('loads remote HTML and fails open to an empty index', () async {
      final html = _fixtureHtml();
      final loaded = await StudyLibrary.load(fetch: (_) async => html);
      expect(loaded.articles, hasLength(8));

      final malformed = await StudyLibrary.load(
        fetch: (_) async => '<html>window.STUDY_DATA={bad</html>',
      );
      expect(malformed.articles, isEmpty);

      final unavailable = await StudyLibrary.load(
        fetch: (_) async => throw const SocketException('offline'),
      );
      expect(unavailable.articles, isEmpty);
    });

    test('retries after an offline load and caches only a non-empty index',
        () async {
      StudyLibrary.clearCacheForTesting();
      addTearDown(StudyLibrary.clearCacheForTesting);
      var offline = true;
      final client = _FakeHttpClient((uri) async {
        if (offline) throw const SocketException('offline');
        return _FakeHttpResponse(utf8.encode(_fixtureHtml()));
      });
      await HttpOverrides.runZoned(() async {
        final failed = await StudyLibrary.load();
        expect(failed.articles, isEmpty);
        expect(client.requests, 1);

        offline = false;
        final recovered = await StudyLibrary.load();
        expect(recovered.articles, hasLength(8));
        expect(client.requests, 2);

        final cached = await StudyLibrary.load();
        expect(identical(cached, recovered), isTrue);
        expect(client.requests, 2);
      }, createHttpClient: (_) => client);
    });

    test('extracts math annotations as TeX instead of MathML', () {
      final html =
          '<math><semantics><mrow><mi>x</mi></mrow>'
          '<annotation encoding="application/x-tex">x^2+1</annotation>'
          '</semantics></math>';
      final data = <String, dynamic>{
        'articles': <dynamic>[
          <String, dynamic>{
            'id': 'fixture',
            'section': 'linearAlgebra',
            'group': 'foundations',
            'title': 'Fixture determinant',
            'subtitle': 'A test article',
            'shortAnswer': <dynamic>[
              <String, dynamic>{'type': 'text', 'text': 'A determinant.'},
            ],
            'shortMath': <String, dynamic>{'plain': 'det(A)'},
            'keyIdeas': <dynamic>[
              <dynamic>[
                <String, dynamic>{'type': 'html-safe-text', 'text': 'kept'},
              ],
            ],
            'theory': <dynamic>[
              <dynamic>[
                <String, dynamic>{'type': 'text', 'text': 'Consider '},
                <String, dynamic>{'type': 'math', 'html': html},
              ],
            ],
            'pitfalls': <dynamic>[],
            'examples': <dynamic>[],
            'search': 'fixture determinant matrix',
          },
        ],
      };
      final fixture = StudyLibrary.fromStudyData(data);
      expect(fixture.articles, hasLength(1));
      final article = fixture.articles.single;
      expect(article.theory.single, contains(r'$x^2+1$'));
      expect(article.theory.single, isNot(contains('MathML')));
      expect(article.keyIdeas, isEmpty);
      final match = fixture.search('what is a determinant?');
      expect(match, isNotNull);
      expect(match!.article.id, 'fixture');
      expect(match.excerpt, contains(r'$x^2+1$'));
    });

    test('routes Persian and English concepts to the right article', () {
      const queries = <String, String>{
        'دترمینان چیه': 'la_determinants',
        'what is a determinant?': 'la_determinants',
        'فضای برداری چیه': 'la_vector_spaces',
        'what is a vector space?': 'la_vector_spaces',
        'مشتق چیه': 'derivative',
        'حد چیه': 'limits',
        'انتگرال چیه': 'integral',
        'رگرسیون چیه': 'prob_regression',
        'مارکوف چیه': 'prob_markov',
      };
      for (final entry in queries.entries) {
        final match = library.search(entry.key);
        expect(match, isNotNull, reason: entry.key);
        expect(
          match!.article.id,
          entry.value,
          reason: '${entry.key} matched ${match.article.title}',
        );
        expect(match.excerpt, contains('Title:'));
        expect(match.excerpt, startsWith('Title:'));
        expect(match.excerpt.length, lessThan(2000));
        expect(match.excerpt, isNot(contains('<math')));
        expect(match.score, greaterThanOrEqualTo(4));
      }
    });

    test('Laplace transform questions hit a Laplace article', () {
      final match = library.search('تبدیل لاپلاس رو توضیح بده');
      expect(match, isNotNull);
      expect(match!.article.id, startsWith('laplace'));
      expect(match.excerpt, contains('Laplace'));
      expect(match.matchedTerms, contains('laplace'));
      expect(match.matchedTerms, contains('transform'));
    });

    test('returns null when the library does not cover the question', () {
      expect(library.search('bake sourdough bread'), isNull);
      expect(StudyLibrary.empty().search('دترمینان چیه'), isNull);
      expect(StudyLibrary.empty().articles, isEmpty);
    });

    test('placeholder or malformed HTML yields no data', () {
      expect(StudyLibrary.extractStudyData('<html>not bundled</html>'), isNull);
      expect(StudyLibrary.extractStudyData('window.STUDY_DATA={bad'), isNull);
    });
  });

  group('StudyConcepts', () {
    test('recognises Persian and English concepts', () {
      for (final text in [
        'دترمینان چیه',
        'فضای برداری چیست',
        'تبدیل لاپلاس',
        'what is a determinant?',
        'laplace transform',
      ]) {
        expect(StudyConcepts.mentionsConcept(text), isTrue, reason: text);
      }
      expect(StudyConcepts.mentionsConcept('bake bread'), isFalse);
    });

    test('expands Persian concepts into English query terms', () {
      expect(
        StudyConcepts.expandQuery('دترمینان چیه'),
        contains('determinant'),
      );
      expect(
        StudyConcepts.expandQuery('تبدیل لاپلاس رو توضیح بده'),
        containsAll(<String>['laplace', 'transform']),
      );
    });
  });
}
