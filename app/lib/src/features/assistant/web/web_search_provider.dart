import 'dart:async';

import '../contracts/assistant_error.dart';
export 'web_query_minimizer.dart';

import 'web_query_minimizer.dart';

class WebSearchHit {
  const WebSearchHit({
    required this.title,
    required this.url,
    this.snippet = '',
  });

  final String title;
  final String url;
  final String snippet;

  Map<String, dynamic> toJson() => {
    'title': title,
    'url': url,
    'snippet': snippet,
  };
}

class WebSearchCancelToken {
  bool _cancelled = false;
  final List<void Function()> _listeners = [];

  bool get isCancelled => _cancelled;

  void cancel() {
    if (_cancelled) return;
    _cancelled = true;
    for (final listener in List<void Function()>.of(_listeners)) {
      try {
        listener();
      } catch (_) {}
    }
    _listeners.clear();
  }

  void addListener(void Function() listener) {
    if (_cancelled) {
      listener();
      return;
    }
    _listeners.add(listener);
  }

  void removeListener(void Function() listener) => _listeners.remove(listener);
}

class WebSearchResult {
  const WebSearchResult({
    required this.available,
    this.hits = const [],
    this.error,
    this.queryUsed = '',
    this.providerId = 'web',
  });

  final bool available;
  final List<WebSearchHit> hits;
  final AssistantError? error;
  final String queryUsed;
  final String providerId;

  static WebSearchResult unavailable({
    String providerId = 'web',
    String message = 'Web search is disabled by default; explicit opt-in is '
        'required.',
    String queryUsed = '',
  }) => WebSearchResult(
    available: false,
    providerId: providerId,
    queryUsed: queryUsed,
    error: AssistantError(
      code: AssistantErrorCode.webUnavailable,
      message: message,
      recoverable: true,
    ),
  );
}

typedef WebSearchBackend = Future<List<WebSearchHit>> Function(
  String minimizedQuery,
  WebSearchCancelToken cancelToken,
);

/// Optional web fallback boundary.  The deterministic orchestrator decides
/// whether it is called; the default provider is disabled and reports
/// WEB_UNAVAILABLE explicitly.
abstract interface class WebSearchProvider {
  String get id;
  bool get enabled;

  Future<WebSearchResult> search(
    String query, {
    WebSearchCancelToken? cancelToken,
  });

  Future<void> cancel();
}

/// Default provider: always disabled, never performs network I/O.
class DisabledWebSearchProvider implements WebSearchProvider {
  const DisabledWebSearchProvider();

  @override
  String get id => 'web_disabled';

  @override
  bool get enabled => false;

  @override
  Future<WebSearchResult> search(
    String query, {
    WebSearchCancelToken? cancelToken,
  }) async => WebSearchResult.unavailable(
    providerId: id,
    message: 'Web search is disabled by default; enable it explicitly to use '
        'the optional fallback.',
  );

  @override
  Future<void> cancel() async {}
}

/// Explicit opt-in provider that minimizes the query before delegating to a
/// caller-supplied backend (or an HTTP transport in the subclass).
class OptInWebSearchProvider implements WebSearchProvider {
  OptInWebSearchProvider({
    required this.backend,
    bool enabled = false,
    this.minimizer = const WebQueryMinimizer(),
    this.providerId = 'web_opt_in',
  }) : _enabled = enabled;

  final WebSearchBackend backend;
  final WebQueryMinimizer minimizer;
  final bool _enabled;
  final String providerId;
  WebSearchCancelToken? _activeToken;
  int cancelCount = 0;

  @override
  String get id => providerId;

  @override
  bool get enabled => _enabled;

  @override
  Future<WebSearchResult> search(
    String query, {
    WebSearchCancelToken? cancelToken,
  }) async {
    if (!enabled) {
      return WebSearchResult.unavailable(providerId: providerId);
    }
    final minimized = minimizer.minimize(query);
    if (minimized.isEmpty) {
      return WebSearchResult(
        available: true,
        providerId: providerId,
        queryUsed: '',
        hits: const [],
        error: const AssistantError(
          code: AssistantErrorCode.invalidInput,
          message: 'No searchable query remained after privacy minimization.',
          recoverable: true,
        ),
      );
    }
    final token = cancelToken ?? WebSearchCancelToken();
    _activeToken = token;
    try {
      final hits = await backend(minimized, token);
      if (token.isCancelled) {
        return WebSearchResult.unavailable(
          providerId: providerId,
          message: 'Web search was cancelled.',
          queryUsed: minimized,
        );
      }
      return WebSearchResult(
        available: true,
        providerId: providerId,
        queryUsed: minimized,
        hits: List.unmodifiable(hits),
      );
    } catch (error) {
      if (token.isCancelled) {
        return WebSearchResult.unavailable(
          providerId: providerId,
          message: 'Web search was cancelled.',
          queryUsed: minimized,
        );
      }
      return WebSearchResult.unavailable(
        providerId: providerId,
        message: 'Web search failed: $error',
        queryUsed: minimized,
      );
    } finally {
      if (identical(_activeToken, token)) _activeToken = null;
    }
  }

  @override
  Future<void> cancel() async {
    cancelCount++;
    final token = _activeToken;
    _activeToken = null;
    token?.cancel();
  }
}
