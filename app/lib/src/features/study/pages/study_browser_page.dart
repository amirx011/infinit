import 'dart:convert';

import 'package:flutter/material.dart';
import 'package:webview_flutter/webview_flutter.dart';

import '../../../shared/i18n/l10n.dart';
import '../../../shared/ui/theme.dart';
import '../study_site.dart';
import 'package:infinit/src/shared/i18n/i18n_keys.g.dart';

/// The hosted study library inside the app.
///
/// The WebView loads the public GitHub Pages site directly and keeps
/// navigation on that origin. Worked examples can hand an expression back to
/// the solver through an `infinit://solve?expr=...` link, which this page
/// intercepts before the WebView tries to leave the app.
class StudyBrowserPage extends StatefulWidget {
  const StudyBrowserPage({
    super.key,
    required this.l10n,
    required this.darkMode,
    this.colors,
    this.articleId,
    this.onTryExpression,
  });

  final L10n l10n;
  final bool darkMode;

  /// Resolved palette colours for the current mode; defaults to the base
  /// light/dark tokens when omitted.
  final OdeColors? colors;
  final String? articleId;
  final ValueChanged<String>? onTryExpression;

  @override
  State<StudyBrowserPage> createState() => _StudyBrowserPageState();
}

class _StudyBrowserPageState extends State<StudyBrowserPage> {
  WebViewController? _controller;
  String? _error;
  double _progress = 0;

  @override
  void initState() {
    super.initState();
    _initBrowser();
  }

  @override
  void didUpdateWidget(covariant StudyBrowserPage oldWidget) {
    super.didUpdateWidget(oldWidget);
    if ((oldWidget.darkMode != widget.darkMode ||
            oldWidget.colors != widget.colors) &&
        _controller != null) {
      _syncTheme(widget.darkMode);
    }
  }

  Future<void> _initBrowser() async {
    if (!StudySiteLauncher.supportsInAppWebView) {
      if (!mounted) return;
      setState(() => _error = 'webview-unavailable');
      return;
    }
    try {
      final controller = WebViewController()
        ..setJavaScriptMode(JavaScriptMode.unrestricted)
        ..setBackgroundColor(
          (widget.colors ??
                  (widget.darkMode ? OdeColors.dark : OdeColors.light))
              .background,
        )
        ..setNavigationDelegate(
          NavigationDelegate(
            onProgress: (progress) {
              if (mounted) {
                setState(() => _progress = progress / 100.0);
              }
            },
            onPageFinished: (_) async {
              if (!mounted) return;
              await _syncTheme(widget.darkMode);
            },
            onWebResourceError: (error) {
              if (!mounted) return;
              if (!(error.isForMainFrame ?? true)) return;
              _showLoadError();
            },
            onHttpError: (error) {
              if (!mounted) return;
              final uri = error.request?.uri;
              if (uri != null &&
                  StudySiteLauncher.isSiteUri(uri) &&
                  !_isSiteRootPath(uri)) {
                return;
              }
              _showLoadError();
            },
            onNavigationRequest: (request) {
              if (!mounted) return NavigationDecision.prevent;
              final uri = Uri.tryParse(request.url);
              if (uri == null) return NavigationDecision.prevent;

              if (uri.scheme == 'infinit') {
                if (uri.host == 'solve') {
                  final expression = (uri.queryParameters['expr'] ?? '').trim();
                  final onTry = widget.onTryExpression;
                  if (expression.isNotEmpty && onTry != null) {
                    Navigator.of(context).pop();
                    onTry(expression);
                  }
                }
                return NavigationDecision.prevent;
              }

              return StudySiteLauncher.isSiteUri(uri)
                  ? NavigationDecision.navigate
                  : NavigationDecision.prevent;
            },
          ),
        )
        ..loadRequest(
          StudySiteLauncher.buildUri(
            articleId: widget.articleId,
            darkMode: widget.darkMode,
          ),
        );

      setState(() {
        _controller = controller;
        _error = null;
      });
    } catch (error) {
      if (!mounted) return;
      setState(() => _error = error.toString());
    }
  }

  static bool _isSiteRootPath(Uri uri) {
    final base = StudySiteLauncher.baseUri.path;
    final trimmed = base.endsWith('/')
        ? base.substring(0, base.length - 1)
        : base;
    return uri.path == base || uri.path == trimmed;
  }

  void _showLoadError() {
    if (!mounted || _error != null) return;
    setState(() {
      _error = 'load-failed';
      _controller = null;
    });
  }

  /// Overrides the hosted reader's tokens with the active app palette. The
  /// site is generated from a separate repository, so the WebView applies the
  /// surface overrides at runtime instead of rewriting the remote page.
  static String _paletteCss(OdeColors c) {
    String hex(Color color) =>
        '#${color.toARGB32().toRadixString(16).padLeft(8, '0').substring(2)}';

    final ink2 = Color.lerp(c.text, c.muted, 0.25)!;
    final lineStrong = Color.lerp(c.line, c.text, 0.10)!;
    final tokens =
        '''
  --paper: ${hex(c.background)};
  --paper-2: ${hex(c.backgroundAlt)};
  --surface: ${hex(c.card)};
  --surface-2: ${hex(c.cardAlt)};
  --ink: ${hex(c.text)};
  --ink-2: ${hex(ink2)};
  --muted: ${hex(c.muted)};
  --line: ${hex(c.line)};
  --line-strong: ${hex(lineStrong)};
  --accent-soft: ${hex(c.accentSoft)};
  --warm-soft: ${hex(c.warningSoft)};
  --demo-grid: ${hex(lineStrong)};
  --demo-muted: ${hex(c.muted)};
''';
    return 'html[data-theme="dark"] {$tokens}\n'
        'html[data-theme="light"] {$tokens}';
  }

  Future<void> _syncTheme(bool dark) async {
    final controller = _controller;
    if (controller == null) return;
    final theme = dark ? 'dark' : 'light';
    final colors = widget.colors ?? (dark ? OdeColors.dark : OdeColors.light);
    final css = jsonEncode(_paletteCss(colors));
    try {
      await controller.runJavaScript(
        "if (window.__infinitSetTheme) { window.__infinitSetTheme('$theme'); } "
        "else { document.documentElement.setAttribute('data-theme', '$theme'); } "
        "(function (css) {"
        "  var id = 'infinit-palette';"
        "  var el = document.getElementById(id);"
        "  if (!el) {"
        "    el = document.createElement('style');"
        "    el.id = id;"
        "    if (document.head) document.head.appendChild(el);"
        "  }"
        "  el.textContent = css;"
        "})($css);",
      );
    } catch (_) {}
  }

  Future<void> _goBack() async {
    final controller = _controller;
    if (controller != null && await controller.canGoBack()) {
      await controller.goBack();
      return;
    }
    if (mounted) Navigator.of(context).maybePop();
  }

  Future<void> _openExternally() async {
    await StudySiteLauncher.openExternal(
      articleId: widget.articleId,
      darkMode: widget.darkMode,
    );
  }

  @override
  Widget build(BuildContext context) {
    final l = widget.l10n;
    return Scaffold(
      // The site brings its own header, so the native bar only carries the way
      // back: the previous page inside the library, or the previous screen.
      appBar: AppBar(
        toolbarHeight: 48,
        leading: IconButton(
          tooltip: l.t(I18nKeys.ui_back),
          onPressed: _goBack,
          icon: const Icon(Icons.arrow_back_rounded),
        ),
      ),
      body: _error != null
          ? _Unavailable(
              l10n: l,
              messageKey: _error == 'webview-unavailable'
                  ? I18nKeys.ui_study_unavailable
                  : I18nKeys.ui_study_site_failed,
              onOpenExternally: _openExternally,
            )
          : _controller == null
          ? const Center(child: CircularProgressIndicator())
          : Column(
              children: [
                if (_progress > 0 && _progress < 1)
                  LinearProgressIndicator(value: _progress),
                Expanded(child: WebViewWidget(controller: _controller!)),
              ],
            ),
    );
  }
}

class _Unavailable extends StatelessWidget {
  const _Unavailable({
    required this.l10n,
    required this.messageKey,
    required this.onOpenExternally,
  });

  final L10n l10n;
  final String messageKey;
  final VoidCallback onOpenExternally;

  @override
  Widget build(BuildContext context) {
    return Center(
      child: Padding(
        padding: const EdgeInsets.all(24),
        child: Column(
          mainAxisSize: MainAxisSize.min,
          children: [
            const Icon(Icons.menu_book_outlined, size: 48),
            const SizedBox(height: 12),
            Text(l10n.t(messageKey), textAlign: TextAlign.center),
            const SizedBox(height: 16),
            FilledButton.icon(
              onPressed: onOpenExternally,
              icon: const Icon(Icons.open_in_new_rounded),
              label: Text(l10n.t(I18nKeys.ui_study_open_external)),
            ),
          ],
        ),
      ),
    );
  }
}
