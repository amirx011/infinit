import 'package:flutter/material.dart';
import 'package:webview_flutter/webview_flutter.dart';

import '../../../shared/i18n/l10n.dart';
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
    this.articleId,
    this.onTryExpression,
    this.sessionFactory,
  });

  final L10n l10n;
  final bool darkMode;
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
  bool _canGoBack = false;
  bool _canGoForward = false;

  @override
  void initState() {
    super.initState();
    _initBrowser();
  }

  @override
  void didUpdateWidget(covariant StudyBrowserPage oldWidget) {
    super.didUpdateWidget(oldWidget);
    if (oldWidget.darkMode != widget.darkMode && _controller != null) {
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
    try {
      final factory = widget.sessionFactory ?? StudySiteLauncher.startSession;
      final session = await factory(
        articleId: widget.articleId,
        darkMode: widget.darkMode,
      );
      if (!mounted) {
        await session.dispose();
        return;
      }
      final controller = WebViewController()
        ..setJavaScriptMode(JavaScriptMode.unrestricted)
        ..setBackgroundColor(
          widget.darkMode ? const Color(0xFF111318) : const Color(0xFFF6F3EC),
        )
        ..setNavigationDelegate(
          NavigationDelegate(
            onProgress: (progress) {
              if (mounted) {
                setState(() => _progress = progress / 100.0);
              }
            },
            onPageFinished: (_) async {
              await _syncTheme(widget.darkMode);
              await _syncNavButtons();
            },
            onNavigationRequest: (request) {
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
    } catch (error) {
      if (!mounted) return;
      setState(() => _error = error.toString());
    }
  }

  Future<void> _syncTheme(bool dark) async {
    final controller = _controller;
    if (controller == null) return;
    final theme = dark ? 'dark' : 'light';
    try {
      await controller.runJavaScript(
        "if (window.__infinitSetTheme) { window.__infinitSetTheme('$theme'); } "
        "else { document.documentElement.setAttribute('data-theme', '$theme'); }",
      );
    } catch (_) {}
  }

  Future<void> _syncNavButtons() async {
    final controller = _controller;
    if (controller == null) return;
    final back = await controller.canGoBack();
    final forward = await controller.canGoForward();
    if (!mounted) return;
    setState(() {
      _canGoBack = back;
      _canGoForward = forward;
    });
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
      appBar: AppBar(
        titleSpacing: 0,
        title: Semantics(
          header: true,
          label: l.t('ui.study_browser'),
          child: ExcludeSemantics(
            child: Text(
              l.t('ui.study_library'),
              maxLines: 1,
              overflow: TextOverflow.ellipsis,
              style: const TextStyle(fontSize: 18, fontWeight: FontWeight.w600),
            ),
          ),
        ),
        actions: [
          IconButton(
            tooltip: l.t('ui.back'),
            onPressed: _canGoBack
                ? () async {
                    await _controller?.goBack();
                    await _syncNavButtons();
                  }
                : null,
            icon: const Icon(Icons.arrow_back_rounded),
          ),
          IconButton(
            tooltip: l.t('ui.study_forward'),
            onPressed: _canGoForward
                ? () async {
                    await _controller?.goForward();
                    await _syncNavButtons();
                  }
                : null,
            icon: const Icon(Icons.arrow_forward_rounded),
          ),
          IconButton(
            tooltip: l.t('ui.study_reload'),
            onPressed: _controller == null ? null : () => _controller!.reload(),
            icon: const Icon(Icons.refresh_rounded),
          ),
          IconButton(
            tooltip: l.t('ui.study_open_external'),
            onPressed: _openExternally,
            icon: const Icon(Icons.open_in_new_rounded),
          ),
        ],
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
