import 'dart:convert';
import 'dart:io';

import 'package:flutter/material.dart';
import 'package:flutter/services.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:webview_flutter/webview_flutter.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/shared/i18n/l10n.dart';
import 'package:infinit/src/features/study/pages/study_browser_page.dart';
import 'package:infinit/src/features/study/study_site.dart';

/// The study library is a single generated file, so these checks guard the
/// migration boundary: the asset is present, carries every article, never
/// reaches the network at runtime, and can be staged and served offline.
void main() {
  TestWidgetsFlutterBinding.ensureInitialized();

  setUpAll(() async {
    I18n.instance = await I18n.load();
  });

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
    'discrete_counting',
    'discrete_genfunc',
    'discrete_number_theory',
    'discrete_logic',
    'discrete_graphs',
    'discrete_groups',
    'prob_foundations',
    'prob_discrete',
    'prob_continuous',
    'prob_descriptive',
    'prob_estimation',
    'prob_hypothesis',
    'prob_regression',
    'prob_markov',
    'geom_solid',
    'geom_transforms',
    'geom_computational',
    'geom_riemann',
    'la_systems',
    'la_basis',
    'la_orthogonality',
    'la_spectral',
    'la_numerical',
    'la_applications',
    'higher_order',
    'special_functions',
    'bvp',
    'fourier_pde',
    'nonlinear',
    'laplace_more',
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

  final siteFile = File('assets/study/study_site.html');
  final hasRealSite =
      siteFile.existsSync() &&
      siteFile.lengthSync() >= 900 * 1024 &&
      !siteFile.readAsStringSync().contains('infinit-placeholder');
  final siteSkip = hasRealSite
      ? false
      : 'study library not staged; run scripts/common/stage_study_site.sh';

  test('the bundled study site is one offline, complete document', () {
    final file = File('assets/study/study_site.html');
    expect(file.existsSync(), isTrue, reason: 'run site/build.mjs');
    final html = file.readAsStringSync();

    expect(html.length, greaterThan(600000));
    expect(html.length, lessThan(4 * 1024 * 1024));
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
    expect(html, contains('infinit://solve?expr='));
    expect(html, isNot(contains('lang-banner')));
    expect(html, isNot(contains('English edition')));
    expect(html, contains('<html lang="en" dir="ltr"'));
  }, skip: siteSkip);

  test('every study demo ships its scene and its offline poster', () {
    final file = File('assets/study/study_site.html');
    expect(file.existsSync(), isTrue, reason: 'run site/build.mjs');
    final html = file.readAsStringSync();

    final demos = RegExp(r'"demo":\{"scene":"([a-z0-9-]+)"')
        .allMatches(html)
        .map((match) => match.group(1)!)
        .toList();
    expect(demos, hasLength(12));
    expect(demos.toSet(), hasLength(12));
    expect(
      demos.toSet(),
      containsAll(<String>[
        'surface-tangent',
        'frenet-frame',
        'conic-slice',
        'det-volume',
        'matrix-grid',
        'span-plane',
        'projection',
        'phase-portrait',
        'damped-orbit',
        'solid-revolution',
        'slope-field-3d',
        'geodesic',
      ]),
    );

    expect(html, contains('window.__INFINIT_SCENES__'));
    expect(html, contains('webglcontextlost'));
    expect(html, contains('prefers-reduced-motion'));
    expect(html, contains('--demo-a:'));
    expect(html, contains('demo-poster'));
    expect(html, contains('three.js r187 | MIT'));
  }, skip: siteSkip);

  test(
    'stages the site once per version and reuses the stamped copy',
    () async {
      final root = await Directory.systemTemp.createTemp('infinit-study-');
      addTearDown(() => root.delete(recursive: true));
      final bundle = _MemoryBundle(_page);

      final file = await StudySiteLauncher.ensureStaged(
        bundle: bundle,
        rootDir: root,
      );
      expect(file.existsSync(), isTrue);
      expect(file.readAsStringSync(), contains('offline test page'));
      expect(bundle.loads, 1);

      final stamp = File(
        '${root.path}${Platform.pathSeparator}study'
        '${Platform.pathSeparator}.study_site.stamp',
      );
      expect(stamp.existsSync(), isTrue);
      expect(stamp.readAsStringSync().trim(), isNotEmpty);

      // A second call must not touch the asset bundle.
      final reused = await StudySiteLauncher.ensureStaged(
        bundle: _ThrowingBundle(),
        rootDir: root,
      );
      expect(reused.path, file.path);
      expect(reused.readAsStringSync(), contains('offline test page'));
    },
    skip: siteSkip,
  );

  test('serves the study file over loopback and shuts down cleanly', () async {
    final root = await Directory.systemTemp.createTemp('infinit-study-');
    addTearDown(() => root.delete(recursive: true));
    final session = await StudySiteLauncher.startSession(
      bundle: _MemoryBundle(_page),
      rootDir: root,
      articleId: 'laplace',
      darkMode: true,
    );
    addTearDown(session.dispose);

    expect(session.uri.host, '127.0.0.1');
    expect(session.uri.queryParameters.containsKey('lang'), isFalse);
    expect(session.uri.queryParameters['theme'], 'dark');
    expect(session.uri.queryParameters['embed'], '1');
    expect(session.uri.queryParameters['article'], 'laplace');
    expect(session.uri.fragment, '/article/laplace');

    final base = Uri(
      scheme: 'http',
      host: session.uri.host,
      port: session.uri.port,
      path: '/study_site.html',
    );
    final ok = await _rawRequest(
      session.uri.host,
      session.uri.port,
      '/study_site.html',
    );
    expect(ok, startsWith('HTTP/1.1 200'));
    expect(
      ok.toLowerCase(),
      contains('content-type: text/html; charset=utf-8'),
    );
    expect(ok, contains('offline test page'));

    final missing = await _rawRequest(
      session.uri.host,
      session.uri.port,
      '/missing',
    );
    expect(missing, startsWith('HTTP/1.1 404'));

    await session.dispose();
    await expectLater(
      _rawRequest(base.host, base.port, '/study_site.html'),
      throwsA(isA<SocketException>()),
    );
  }, skip: siteSkip);

  test('reuses the loopback origin across relaunches', () async {
    final root = await Directory.systemTemp.createTemp('infinit-study-');
    addTearDown(() => root.delete(recursive: true));

    final first = await StudySiteLauncher.startSession(
      bundle: _MemoryBundle(_page),
      rootDir: root,
    );
    final firstPort = first.uri.port;
    await first.dispose();

    final second = await StudySiteLauncher.startSession(
      bundle: _MemoryBundle(_page),
      rootDir: root,
    );
    addTearDown(second.dispose);

    // A stable origin is what keeps `localStorage` reading progress across
    // app launches; an ephemeral port would silently start from scratch.
    expect(second.uri.port, firstPort);
  }, skip: siteSkip);

  test('the placeholder loads without network and reports its state', () async {
    final root = await Directory.systemTemp.createTemp('infinit-study-');
    addTearDown(() => root.delete(recursive: true));

    final session = await StudySiteLauncher.startSession(
      bundle: _PlaceholderBundle(),
      rootDir: root,
      articleId: 'laplace',
    );
    addTearDown(session.dispose);

    expect(session.isPlaceholder, isTrue);
    final body = session.file.readAsStringSync();
    expect(body, contains('infinit-placeholder'));
    expect(body, contains('not bundled in this build'));
    expect(body, isNot(contains('http://')));
    expect(body, isNot(contains('https://')));

    final page = await _rawRequest(
      session.uri.host,
      session.uri.port,
      '/study_site.html',
    );
    expect(page, startsWith('HTTP/1.1 200'));
    expect(page, contains('not bundled in this build'));
  });

  testWidgets('falls back gracefully when the WebView is unavailable', (
    tester,
  ) async {
    await tester.pumpWidget(
      MaterialApp(
        home: StudyBrowserPage(l10n: const L10n(Locale('en')), darkMode: false),
      ),
    );
    await tester.pumpAndSettle();

    expect(
      find.text('The in-app browser is unavailable on this device.'),
      findsOneWidget,
    );
    expect(find.text('Open in the system browser'), findsOneWidget);
  });

  // Keep this test last: WebViewPlatform.instance cannot be reset to null.
  testWidgets('disposes the study session when controller setup fails', (
    tester,
  ) async {
    final previous = WebViewPlatform.instance;
    WebViewPlatform.instance = _ThrowingWebViewPlatform();
    addTearDown(() {
      if (previous != null) WebViewPlatform.instance = previous;
    });

    final session = _TrackingSession();
    await tester.pumpWidget(
      MaterialApp(
        home: StudyBrowserPage(
          l10n: const L10n(Locale('en')),
          darkMode: false,
          sessionFactory: ({String? articleId, bool darkMode = false}) async =>
              session,
        ),
      ),
    );
    await tester.pumpAndSettle();

    expect(session.disposed, isTrue);
    expect(
      find.text('The in-app browser is unavailable on this device.'),
      findsOneWidget,
    );
  });
}

final Uint8List _page = Uint8List.fromList(
  utf8.encode(
    '<!doctype html><html><head><title>offline test page</title></head>'
    '<body>offline test page</body></html>'
    '<!--${'x' * 930000}-->',
  ),
);

/// Sends one HTTP request over a raw socket. Flutter's test binding replaces
/// [HttpClient] with a stub that answers 400, so the loopback server has to be
/// exercised below that layer.
Future<String> _rawRequest(String host, int port, String path) async {
  final socket = await Socket.connect(host, port);
  try {
    socket.write(
      'GET $path HTTP/1.1\r\nHost: $host:$port\r\nConnection: close\r\n\r\n',
    );
    final bytes = await socket.fold<List<int>>(
      <int>[],
      (buffer, chunk) => buffer..addAll(chunk),
    );
    return utf8.decode(bytes);
  } finally {
    socket.destroy();
  }
}

class _MemoryBundle extends CachingAssetBundle {
  _MemoryBundle(this.bytes);

  final Uint8List bytes;
  int loads = 0;

  @override
  Future<ByteData> load(String key) async {
    loads += 1;
    return ByteData.view(bytes.buffer);
  }
}

class _ThrowingBundle extends CachingAssetBundle {
  @override
  Future<ByteData> load(String key) {
    throw StateError('the staged copy must be reused');
  }
}

/// Mimics a public build: the full site is absent, the placeholder is bundled.
class _PlaceholderBundle extends CachingAssetBundle {
  @override
  Future<ByteData> load(String key) async {
    if (!key.endsWith('placeholder.html')) {
      throw StateError('study_site.html is not bundled in a public build');
    }
    final bytes = await File('assets/study/placeholder.html').readAsBytes();
    return ByteData.view(bytes.buffer);
  }
}

class _TrackingSession extends StudySiteSession {
  _TrackingSession()
    : super(
        uri: Uri.parse('http://127.0.0.1:1/study_site.html'),
        file: File('unused.html'),
      );

  bool disposed = false;

  @override
  Future<void> dispose() async {
    disposed = true;
  }
}

class _ThrowingWebViewPlatform extends WebViewPlatform {}
