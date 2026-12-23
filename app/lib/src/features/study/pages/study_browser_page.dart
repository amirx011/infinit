import 'dart:convert';

import 'package:flutter/material.dart';
import 'package:webview_flutter/webview_flutter.dart';

import '../../../shared/i18n/l10n.dart';
import '../../../shared/ui/theme.dart';
import '../study_site.dart';

typedef StudySiteSessionFactory = Future<StudySiteSession> Function({
  String? articleId,
  bool darkMode,
});

/// The offline study library inside the app.
///
/// The page starts a loopback server for the bundled HTML and keeps every
/// navigation offline. Worked examples can hand an expression back to the
/// solver through an `infinit://solve?expr=...` link, which this page
/// intercepts before the WebView tries to leave the app.
class StudyBrowserPage extends StatefulWidget {
  const StudyBrowserPage({
    super.key,
    required this.l10n,
    required this.darkMode,
    this.colors,
    this.articleId,
    this.onTryExpression,
    this.sessionFactory,
  });

  final L10n l10n;
  final bool darkMode;

  /// Resolved palette colours for the current mode; defaults to the base
  /// light/dark tokens when omitted.
  final OdeColors? colors;
  final String? articleId;
  final ValueChanged<String>? onTryExpression;
  final StudySiteSessionFactory? sessionFactory;

  @override
  State<StudyBrowserPage> createState() => _StudyBrowserPageState();
}

class _StudyBrowserPageState extends State<StudyBrowserPage> {
  StudySiteSession? _session;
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

  @override
  void dispose() {
    final session = _session;
    _session = null;
    session?.dispose();
    super.dispose();
  }

  Future<void> _initBrowser() async {
    if (!StudySiteLauncher.supportsInAppWebView) {
      if (!mounted) return;
      setState(() => _error = 'webview-unavailable');
      return;
    }
    StudySiteSession? pending;
    try {
      final factory = widget.sessionFactory ?? StudySiteLauncher.startSession;
      final session = await factory(
        articleId: widget.articleId,
        darkMode: widget.darkMode,
      );
      pending = session;
      if (!mounted) {
        await session.dispose();
        pending = null;
        return;
      }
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

              // Strictly offline: only the loopback server is reachable.
              final loopback =
                  uri.scheme == 'http' &&
                  (uri.host == '127.0.0.1' || uri.host == 'localhost');
              return loopback
                  ? NavigationDecision.navigate
                  : NavigationDecision.prevent;
            },
          ),
        )
        ..loadRequest(session.uri);

      setState(() {
        _session = session;
        _controller = controller;
        _error = null;
      });
      pending = null;
    } catch (error) {
      final session = pending;
      pending = null;
      if (session != null) {
        try {
          await session.dispose();
        } catch (_) {}
      }
      if (!mounted) return;
      setState(() => _error = error.toString());
    }
  }

  /// Overrides the bundled reader's tokens with the active app palette. The
  /// site is generated from a separate repository, so the WebView applies the
  /// surface overrides at runtime instead of rewriting the staged asset.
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
          tooltip: l.t('ui.back'),
          onPressed: _goBack,
          icon: const Icon(Icons.arrow_back_rounded),
        ),
      ),
      body: _error != null
          ? _Unavailable(l10n: l, onOpenExternally: _openExternally)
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
  const _Unavailable({required this.l10n, required this.onOpenExternally});

  final L10n l10n;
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
            Text(l10n.t('ui.study_unavailable'), textAlign: TextAlign.center),
            const SizedBox(height: 16),
            FilledButton.icon(
              onPressed: onOpenExternally,
              icon: const Icon(Icons.open_in_new_rounded),
              label: Text(l10n.t('ui.study_open_external')),
            ),
          ],
        ),
      ),
    );
  }
}
