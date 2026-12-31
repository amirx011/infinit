// Opens the hosted study library (GitHub Pages) in the in-app browser and, on
// platforms without a WebView, in the system browser.
//
// The library is published from the separate `amirx011/infinit-study`
// repository at a stable HTTPS origin. Nothing is bundled into the app; the
// WebView loads the remote page directly.
import 'package:flutter/foundation.dart';
import 'package:webview_flutter/webview_flutter.dart';

import '../../shared/platform/external_url.dart';

class StudySiteLauncher {
  const StudySiteLauncher._();

  static final Uri baseUri = Uri.parse(
    'https://amirx011.github.io/infinit-study/',
  );

  /// Stable public URL of the hosted study library.
  static String get siteUrl => baseUri.toString();

  /// True when a WebView implementation is registered for this platform.
  ///
  /// The app ships the Android WebView package only, so Linux and Windows keep
  /// using the system browser fallback.
  static bool get supportsInAppWebView {
    if (kIsWeb) return false;
    return WebViewPlatform.instance != null;
  }

  /// Builds the reader URL for [articleId] and the current theme.
  static Uri buildUri({String? articleId, bool darkMode = false}) {
    final id = articleId?.trim() ?? '';
    return baseUri.replace(
      queryParameters: {
        'theme': darkMode ? 'dark' : 'light',
        'embed': '1',
        if (id.isNotEmpty) 'article': id,
      },
      fragment: id.isNotEmpty ? '/article/$id' : null,
    );
  }

  /// True for URLs that belong to the hosted study library.
  static bool isSiteUri(Uri uri) {
    if (uri.scheme != 'https' || uri.host != baseUri.host) return false;
    final basePath = baseUri.path; // "/infinit-study/"
    final path = uri.path;
    if (path == basePath || path.startsWith(basePath)) return true;
    // Accept the slash-less origin spelling GitHub Pages redirects to.
    final trimmed = basePath.endsWith('/')
        ? basePath.substring(0, basePath.length - 1)
        : basePath;
    return path == trimmed;
  }

  /// True for the hosted library's main document path (with or without a
  /// trailing slash), regardless of query or fragment.
  static bool isSiteDocumentUri(Uri uri) {
    if (!isSiteUri(uri)) return false;
    final basePath = baseUri.path;
    final trimmed = basePath.endsWith('/')
        ? basePath.substring(0, basePath.length - 1)
        : basePath;
    return uri.path == basePath || uri.path == trimmed;
  }

  /// Whether a WebView resource error belongs to the page itself.
  ///
  /// Android does not always fill `isForMainFrame` for subresource failures, so
  /// a missing flag only counts when the failing URL is the library document.
  static bool isMainFrameError({required bool? isForMainFrame, String? url}) {
    if (isForMainFrame == false) return false;
    if (isForMainFrame == true) return true;
    final uri = url == null ? null : Uri.tryParse(url);
    return uri != null && isSiteDocumentUri(uri);
  }

  /// Only HTTP failures on the hosted document itself are fatal; a missing
  /// favicon or other subresource must not replace a working library page.
  static bool shouldFailOnHttpError(Uri? uri) =>
      uri != null && isSiteDocumentUri(uri);

  /// Navigation allowed inside the study WebView: the hosted library plus the
  /// `infinit://solve` deep link handled by the app.
  static bool isAllowedNavigation(Uri uri) {
    if (isSiteUri(uri)) return true;
    return uri.scheme == 'infinit' && uri.host == 'solve';
  }

  /// External browser fallback when the in-app WebView is unavailable.
  static Future<bool> openExternal({
    String? articleId,
    bool darkMode = false,
  }) {
    return ExternalUrl.open(
      buildUri(articleId: articleId, darkMode: darkMode).toString(),
    );
  }
}
