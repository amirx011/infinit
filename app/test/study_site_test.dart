import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/shared/i18n/l10n.dart';
import 'package:infinit/src/features/study/pages/study_browser_page.dart';
import 'package:infinit/src/features/study/study_site.dart';

/// The study library is hosted separately on GitHub Pages. These checks guard
/// the public URL, the reader query/fragment builders and the WebView navigation
/// allow-list.
void main() {
  TestWidgetsFlutterBinding.ensureInitialized();

  setUpAll(() async {
    I18n.instance = await I18n.load();
  });

  test('points at the public GitHub Pages site', () {
    expect(
      StudySiteLauncher.siteUrl,
      'https://amirx011.github.io/infinit-study/',
    );
    expect(StudySiteLauncher.baseUri.scheme, 'https');
    expect(StudySiteLauncher.baseUri.host, 'amirx011.github.io');
  });

  test('builds reader URLs with theme, embed and article deep link', () {
    final root = StudySiteLauncher.buildUri();
    expect(root.path, '/infinit-study/');
    expect(root.queryParameters['theme'], 'light');
    expect(root.queryParameters['embed'], '1');
    expect(root.queryParameters.containsKey('article'), isFalse);
    expect(root.fragment, isEmpty);

    final dark = StudySiteLauncher.buildUri(darkMode: true);
    expect(dark.queryParameters['theme'], 'dark');

    final article = StudySiteLauncher.buildUri(
      articleId: 'laplace',
      darkMode: true,
    );
    expect(article.path, '/infinit-study/');
    expect(article.queryParameters['theme'], 'dark');
    expect(article.queryParameters['embed'], '1');
    expect(article.queryParameters['article'], 'laplace');
    expect(article.fragment, '/article/laplace');
  });

  test('recognises only the hosted study library origin and path', () {
    expect(
      StudySiteLauncher.isSiteUri(
        Uri.parse('https://amirx011.github.io/infinit-study/'),
      ),
      isTrue,
    );
    expect(
      StudySiteLauncher.isSiteUri(
        Uri.parse('https://amirx011.github.io/infinit-study'),
      ),
      isTrue,
    );
    expect(
      StudySiteLauncher.isSiteUri(
        Uri.parse(
          'https://amirx011.github.io/infinit-study/?theme=dark#/article/laplace',
        ),
      ),
      isTrue,
    );
    expect(
      StudySiteLauncher.isSiteUri(
        Uri.parse('https://amirx011.github.io/infinit-study/other/index.html'),
      ),
      isTrue,
    );
    for (final rejected in <String>[
      'http://amirx011.github.io/infinit-study/',
      'https://example.com/infinit-study/',
      'https://amirx011.github.io/other/',
      'https://amirx011.github.io/infinit-study-evil/',
      'https://amirx011.github.io/',
    ]) {
      expect(
        StudySiteLauncher.isSiteUri(Uri.parse(rejected)),
        isFalse,
        reason: rejected,
      );
    }
  });

  test('treats only the hosted document as fatal for WebView errors', () {
    final root = Uri.parse('https://amirx011.github.io/infinit-study/');
    final slashless = Uri.parse('https://amirx011.github.io/infinit-study');
    final article = StudySiteLauncher.buildUri(
      articleId: 'laplace',
      darkMode: true,
    );
    final favicon = Uri.parse(
      'https://amirx011.github.io/infinit-study/favicon.svg',
    );
    final external = Uri.parse('https://cdn.example.com/lib.js');

    for (final uri in [root, slashless, article]) {
      expect(StudySiteLauncher.isSiteDocumentUri(uri), isTrue, reason: '$uri');
      expect(StudySiteLauncher.shouldFailOnHttpError(uri), isTrue);
    }
    for (final uri in [favicon, external]) {
      expect(StudySiteLauncher.isSiteDocumentUri(uri), isFalse, reason: '$uri');
      expect(StudySiteLauncher.shouldFailOnHttpError(uri), isFalse);
    }
    expect(StudySiteLauncher.shouldFailOnHttpError(null), isFalse);

    expect(
      StudySiteLauncher.isMainFrameError(
        isForMainFrame: false,
        url: root.toString(),
      ),
      isFalse,
    );
    expect(
      StudySiteLauncher.isMainFrameError(
        isForMainFrame: true,
        url: favicon.toString(),
      ),
      isTrue,
    );
    expect(
      StudySiteLauncher.isMainFrameError(
        isForMainFrame: null,
        url: root.toString(),
      ),
      isTrue,
    );
    expect(
      StudySiteLauncher.isMainFrameError(
        isForMainFrame: null,
        url: favicon.toString(),
      ),
      isFalse,
    );
    expect(
      StudySiteLauncher.isMainFrameError(isForMainFrame: null),
      isFalse,
    );
  });

  test('allows the library and infinit://solve inside the WebView', () {
    expect(
      StudySiteLauncher.isAllowedNavigation(
        Uri.parse('https://amirx011.github.io/infinit-study/#/article/limits'),
      ),
      isTrue,
    );
    expect(
      StudySiteLauncher.isAllowedNavigation(
        Uri.parse('infinit://solve?expr=x%5E2%2B1'),
      ),
      isTrue,
    );
    for (final rejected in <String>[
      'https://example.com/',
      'http://amirx011.github.io/infinit-study/',
      'infinit://other?expr=1',
      'javascript:alert(1)',
      'file:///etc/passwd',
    ]) {
      expect(
        StudySiteLauncher.isAllowedNavigation(Uri.parse(rejected)),
        isFalse,
        reason: rejected,
      );
    }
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
