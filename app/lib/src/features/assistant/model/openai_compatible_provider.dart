// ignore_for_file: prefer_initializing_formals
import 'dart:async';
import 'dart:convert';

import 'http_transport.dart';
import 'model_provider.dart';

/// Provider for local Ollama and other OpenAI-compatible servers.
///
/// By default only loopback hosts (`localhost` and `127.0.0.1`) are allowed;
/// any remote host is rejected unless the caller explicitly passes
/// `allowRemote: true` (or uses [CloudModelProvider]).
class OpenAICompatibleProvider implements ModelProvider, RemoteModelProvider {
  OpenAICompatibleProvider({
    required String baseUrl,
    required this.modelId,
    HttpTransport? transport,
    String? apiKey,
    Future<String?> Function()? apiKeyProvider,
    this.allowRemote = false,
    this.timeout = const Duration(seconds: 30),
    this.defaultMaxTokens = 768,
    this.temperature = 0.2,
    this.providerId = 'openai_compatible',
    this.additionalHeaders = const {},
  }) : baseUrl = _normalizeBaseUrl(baseUrl),
       _transport = transport ?? IoHttpTransport(),
       _ownsTransport = transport == null,
       _apiKey = apiKey,
       _apiKeyProvider = apiKeyProvider {
    validateEndpoint(baseUrl, allowRemote: allowRemote);
  }

  final String baseUrl;
  final String modelId;
  final bool allowRemote;
  final Duration timeout;
  final int defaultMaxTokens;
  final double temperature;
  final String providerId;
  final Map<String, String> additionalHeaders;
  final HttpTransport _transport;
  final bool _ownsTransport;
  final String? _apiKey;
  final Future<String?> Function()? _apiKeyProvider;
  HttpAbortSignal? _activeSignal;
  bool _initialized = false;
  bool _disposed = false;
  int cancelCount = 0;

  static String _normalizeBaseUrl(String raw) {
    var value = raw.trim();
    while (value.endsWith('/')) {
      value = value.substring(0, value.length - 1);
    }
    return value;
  }

  /// Validates scheme/host before any request is made.
  static Uri validateEndpoint(String raw, {required bool allowRemote}) {
    final uri = Uri.tryParse(raw.trim());
    if (uri == null || !uri.hasScheme || uri.host.isEmpty) {
      throw const ModelProviderException(
        'MODEL_UNAVAILABLE',
        'invalid provider base URL',
      );
    }
    if (uri.scheme != 'http' && uri.scheme != 'https') {
      throw const ModelProviderException(
        'MODEL_UNAVAILABLE',
        'unsupported provider URL scheme',
      );
    }
    if (uri.userInfo.isNotEmpty) {
      throw const ModelProviderException(
        'MODEL_UNAVAILABLE',
        'credentials must not be embedded in the provider URL',
      );
    }
    if (!allowRemote) {
      final host = uri.host.toLowerCase();
      if (host != 'localhost' && host != '127.0.0.1') {
        throw ModelProviderException(
          'MODEL_UNAVAILABLE',
          'local provider host "$host" is not allowed; only localhost and '
              '127.0.0.1 are permitted unless remote access is explicitly '
              'enabled',
        );
      }
    }
    return uri;
  }

  @override
  String get id => providerId;

  @override
  bool get requiresCloud => allowRemote;

  Uri _endpoint(String suffix) {
    final base = validateEndpoint(baseUrl, allowRemote: allowRemote);
    final path = base.path.isEmpty ? '/v1' : base.path;
    return base.replace(path: '$path$suffix');
  }

  @override
  Future<void> initialize() async {
    if (_disposed) {
      throw const ModelProviderException(
        'MODEL_UNAVAILABLE',
        'provider has been disposed',
      );
    }
    validateEndpoint(baseUrl, allowRemote: allowRemote);
    _initialized = true;
  }

  @override
  Future<String> generate(
    String prompt, {
    String? systemPrompt,
    String? grammarGbnf,
    List<String> stopSequences = const [],
    int? maxTokens,
    double? temperature,
    bool? enableThinking,
    int? maxThinkTokens,
  }) async {
    final parts = await stream(
      prompt,
      systemPrompt: systemPrompt,
      grammarGbnf: grammarGbnf,
      stopSequences: stopSequences,
      maxTokens: maxTokens,
      temperature: temperature,
      enableThinking: enableThinking,
      maxThinkTokens: maxThinkTokens,
    ).toList();
    return parts.join();
  }

  @override
  Stream<String> stream(
    String prompt, {
    String? systemPrompt,
    String? grammarGbnf,
    List<String> stopSequences = const [],
    int? maxTokens,
    double? temperature,
    bool? enableThinking,
    int? maxThinkTokens,
  }) async* {
    if (_disposed) {
      throw const ModelProviderException(
        'MODEL_UNAVAILABLE',
        'provider has been disposed',
      );
    }
    if (!_initialized) await initialize();
    final signal = HttpAbortSignal();
    _activeSignal = signal;
    try {
      final messages = <Map<String, String>>[
        if (systemPrompt != null && systemPrompt.trim().isNotEmpty)
          {'role': 'system', 'content': systemPrompt.trim()},
        {'role': 'user', 'content': prompt},
      ];
      final payload = <String, dynamic>{
        'model': modelId,
        'messages': messages,
        'stream': true,
        'temperature': temperature ?? this.temperature,
        'max_tokens': maxTokens ?? defaultMaxTokens,
        if (stopSequences.isNotEmpty) 'stop': stopSequences,
      };
      final apiKey = await _resolveApiKey();
      final headers = <String, String>{
        'content-type': 'application/json',
        'accept': 'text/event-stream, application/json',
        ...additionalHeaders,
        if (apiKey != null && apiKey.isNotEmpty)
          'authorization': 'Bearer $apiKey',
      };
      final response = await _transport.send(
        HttpTransportRequest(
          method: 'POST',
          uri: _endpoint('/chat/completions'),
          headers: headers,
          body: utf8.encode(jsonEncode(payload)),
          timeout: timeout,
        ),
        signal: signal,
      );
      final body = _withAbort(response.body, signal);
      if (response.statusCode < 200 || response.statusCode >= 300) {
        final text = await _safeRead(body, signal);
        signal.throwIfAborted();
        throw ModelProviderException(
          'MODEL_UNAVAILABLE',
          'provider returned HTTP ${response.statusCode}: ${_clip(text)}',
        );
      }
      final contentType = response.headers['content-type'] ?? '';
      if (contentType.contains('application/json') &&
          !contentType.contains('event-stream')) {
        final raw = await readTransportBody(body, signal: signal);
        final decoded = jsonDecode(raw);
        if (decoded is Map) {
          final content = _extractMessageContent(Map<String, dynamic>.from(decoded));
          if (content.isNotEmpty) yield content;
        }
        return;
      }
      var buffer = '';
      var emittedContent = false;
      var done = false;
      final pending = <String>[];
      void consumeLine(String rawLine, {bool trailing = false}) {
        pending.clear();
        final line = rawLine.trim();
        if (line.isEmpty || line.startsWith(':')) return;
        final data = line.startsWith('data:')
            ? line.substring(5).trim()
            : line;
        if (data == '[DONE]') {
          done = true;
          return;
        }
        if (!data.startsWith('{')) return;
        final parsed = _decodeJson(data);
        if (parsed == null) return;
        final error = _extractError(parsed);
        if (error != null) {
          throw ModelProviderException('MODEL_UNAVAILABLE', error);
        }
        final delta = _extractDelta(parsed);
        if (delta.isNotEmpty) {
          emittedContent = true;
          pending.add(delta);
        }
        if ((trailing || _extractFinish(parsed) != null) &&
            !emittedContent) {
          final fallback = _extractMessageContent(parsed);
          if (fallback.isNotEmpty) pending.add(fallback);
        }
      }

      await for (final chunk in body.transform(utf8.decoder)) {
        signal.throwIfAborted();
        buffer += chunk;
        while (true) {
          final newline = buffer.indexOf('\n');
          if (newline < 0) break;
          final rawLine = buffer.substring(0, newline);
          buffer = buffer.substring(newline + 1);
          consumeLine(rawLine);
          for (final delta in pending) {
            yield delta;
          }
          if (done) return;
        }
      }
      signal.throwIfAborted();
      // Process a final SSE event or plain JSON body without a trailing LF.
      if (buffer.trim().isNotEmpty) {
        consumeLine(buffer, trailing: true);
        for (final delta in pending) {
          yield delta;
        }
      }
    } on ModelProviderException {
      rethrow;
    } on HttpTransportException catch (error) {
      if (error.isCancelled || signal.aborted) return;
      throw ModelProviderException('MODEL_UNAVAILABLE', error.message);
    } catch (error) {
      if (signal.aborted) return;
      throw ModelProviderException('MODEL_UNAVAILABLE', '$error');
    } finally {
      if (identical(_activeSignal, signal)) _activeSignal = null;
    }
  }


  Stream<List<int>> _withAbort(
    Stream<List<int>> body,
    HttpAbortSignal signal,
  ) {
    final controller = StreamController<List<int>>();
    StreamSubscription<List<int>>? subscription;
    void onAbort() {
      if (!controller.isClosed) {
        controller.addError(
          const HttpTransportException('CANCELLED', 'aborted'),
        );
        controller.close();
      }
      subscription?.cancel();
    }

    signal.addListener(onAbort);
    subscription = body.listen(
      (chunk) {
        if (!controller.isClosed) controller.add(chunk);
      },
      onError: (Object error, StackTrace stack) {
        if (!controller.isClosed) controller.addError(error, stack);
      },
      onDone: () {
        signal.removeListener(onAbort);
        if (!controller.isClosed) controller.close();
      },
      cancelOnError: false,
    );
    controller.onCancel = () {
      signal.removeListener(onAbort);
      return subscription?.cancel();
    };
    return controller.stream;
  }

  Future<String?> _resolveApiKey() async {
    final stored = _apiKey;
    if (stored != null && stored.isNotEmpty) return stored;
    final loader = _apiKeyProvider;
    if (loader == null) return null;
    try {
      return await loader();
    } catch (_) {
      return null;
    }
  }

  Future<String> _safeRead(
    Stream<List<int>> body,
    HttpAbortSignal signal,
  ) async {
    try {
      return await readTransportBody(body, signal: signal, maxBytes: 8192);
    } on HttpTransportException catch (error) {
      if (error.isCancelled || signal.aborted) rethrow;
      return '';
    } catch (_) {
      signal.throwIfAborted();
      return '';
    }
  }

  Map<String, dynamic>? _decodeJson(String raw) {
    try {
      final value = jsonDecode(raw);
      if (value is Map) return Map<String, dynamic>.from(value);
    } catch (_) {}
    return null;
  }

  String? _extractError(Map<String, dynamic> json) {
    final error = json['error'];
    if (error is String && error.trim().isNotEmpty) return error;
    if (error is Map) {
      final message = error['message'];
      if (message is String && message.trim().isNotEmpty) return message;
      return error.toString();
    }
    return null;
  }

  String _extractDelta(Map<String, dynamic> json) {
    final choices = json['choices'];
    if (choices is! List || choices.isEmpty) return '';
    final first = choices.first;
    if (first is! Map) return '';
    final delta = first['delta'];
    if (delta is Map) {
      final content = delta['content'];
      if (content is String) return content;
      if (content is List) {
        return content
            .whereType<Map>()
            .map((part) => part['text'])
            .whereType<String>()
            .join();
      }
    }
    final text = first['text'];
    return text is String ? text : '';
  }

  String _extractMessageContent(Map<String, dynamic> json) {
    final choices = json['choices'];
    if (choices is! List || choices.isEmpty) return '';
    final first = choices.first;
    if (first is! Map) return '';
    final message = first['message'];
    if (message is Map) {
      final content = message['content'];
      if (content is String) return content;
      if (content is List) {
        return content
            .whereType<Map>()
            .map((part) => part['text'])
            .whereType<String>()
            .join();
      }
    }
    return _extractDelta(json);
  }

  Object? _extractFinish(Map<String, dynamic> json) {
    final choices = json['choices'];
    if (choices is! List || choices.isEmpty) return null;
    final first = choices.first;
    if (first is Map) return first['finish_reason'];
    return null;
  }

  String _clip(String value) =>
      value.length <= 200 ? value : '${value.substring(0, 200)}...';

  @override
  Future<void> cancel() async {
    cancelCount++;
    final signal = _activeSignal;
    _activeSignal = null;
    signal?.abort();
  }

  @override
  Future<ProviderHealth> healthCheck() async {
    if (_disposed) {
      return const ProviderHealth(healthy: false, message: 'disposed');
    }
    try {
      validateEndpoint(baseUrl, allowRemote: allowRemote);
      final apiKey = await _resolveApiKey();
      final response = await _transport.send(
        HttpTransportRequest(
          method: 'GET',
          uri: _endpoint('/models'),
          headers: {
            'accept': 'application/json',
            ...additionalHeaders,
            if (apiKey != null && apiKey.isNotEmpty)
              'authorization': 'Bearer $apiKey',
          },
          timeout: timeout,
        ),
      );
      try {
        await response.body.drain<void>();
      } catch (_) {}
      final healthy = response.statusCode >= 200 && response.statusCode < 300;
      return ProviderHealth(
        healthy: healthy,
        message: healthy ? 'provider ready' : 'HTTP ${response.statusCode}',
        checkedAt: DateTime.now().toUtc(),
      );
    } on ModelProviderException catch (error) {
      return ProviderHealth(
        healthy: false,
        message: error.message,
        checkedAt: DateTime.now().toUtc(),
      );
    } catch (error) {
      return ProviderHealth(
        healthy: false,
        message: '$error',
        checkedAt: DateTime.now().toUtc(),
      );
    }
  }

  @override
  Future<ModelCapabilities> getCapabilities() async => ModelCapabilities(
    providerId: providerId,
    modelId: modelId,
    streaming: true,
    local: !allowRemote,
    maxContextTokens: 8192,
    modalities: const ['text'],
    metadata: const {'protocol': 'openai_compatible'},
  );

  @override
  Future<void> dispose() async {
    if (_disposed) return;
    _disposed = true;
    await cancel();
    if (_ownsTransport && _transport is IoHttpTransport) {
      _transport.close();
    }
    _initialized = false;
  }
}
