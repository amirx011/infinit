import 'dart:convert';
import 'dart:io';

import 'package:flutter/material.dart';
import 'package:flutter/services.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/i18n/catalog.dart';
import 'package:infinit/src/l10n.dart';
import 'package:infinit/src/pages/study_browser_page.dart';
import 'package:infinit/src/study_site.dart';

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
    expect(html, contains('infinit://solve?expr='));
    expect(html, isNot(contains('lang-banner')));
    expect(html, isNot(contains('English edition')));
    expect(html, contains('<html lang="en" dir="ltr"'));
  });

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
  });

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
}

final Uint8List _page = Uint8List.fromList(
  utf8.encode(
    '<!doctype html><html><head><title>offline test page</title></head>'
    '<body>offline test page</body></html>',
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
