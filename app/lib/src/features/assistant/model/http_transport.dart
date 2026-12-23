import 'dart:async';
import 'dart:convert';
import 'dart:io';
import 'dart:typed_data';

/// Cancellation signal shared by HTTP providers.  Aborting closes the active
/// socket and notifies listeners exactly once.
class HttpAbortSignal {
  bool _aborted = false;
  final List<void Function()> _listeners = [];
  final Completer<void> _abortedSignal = Completer<void>();

  bool get aborted => _aborted;
  Future<void> get onAbort => _abortedSignal.future;

  void abort() {
    if (_aborted) return;
    _aborted = true;
    if (!_abortedSignal.isCompleted) _abortedSignal.complete();
    for (final listener in List<void Function()>.of(_listeners)) {
      try {
        listener();
      } catch (_) {}
    }
    _listeners.clear();
  }

  void addListener(void Function() listener) {
    if (_aborted) {
      listener();
      return;
    }
    _listeners.add(listener);
  }

  void removeListener(void Function() listener) => _listeners.remove(listener);

  void throwIfAborted() {
    if (_aborted) throw const HttpTransportException('CANCELLED', 'aborted');
  }
}

class HttpTransportException implements Exception {
  const HttpTransportException(this.code, this.message, {this.statusCode});

  final String code;
  final String message;
  final int? statusCode;

  bool get isCancelled => code == 'CANCELLED';

  @override
  String toString() =>
      'HttpTransportException($code${statusCode == null ? '' : ' $statusCode'}: '
      '$message)';
}

class HttpTransportRequest {
  const HttpTransportRequest({
    required this.method,
    required this.uri,
    this.headers = const {},
    this.body,
    this.timeout = const Duration(seconds: 30),
  });

  final String method;
  final Uri uri;
  final Map<String, String> headers;
  final List<int>? body;
  final Duration timeout;
}

class HttpTransportResponse {
  const HttpTransportResponse({
    required this.statusCode,
    required this.headers,
    required this.body,
  });

  final int statusCode;
  final Map<String, String> headers;
  final Stream<List<int>> body;
}

/// Minimal HTTP boundary implemented by dart:io in production and by hand in
/// offline tests.  No package beyond the Flutter SDK is involved.
abstract interface class HttpTransport {
  Future<HttpTransportResponse> send(
    HttpTransportRequest request, {
    HttpAbortSignal? signal,
  });
}

/// Default [HttpTransport] backed by `dart:io` [HttpClient].
class IoHttpTransport implements HttpTransport {
  IoHttpTransport({HttpClient? client})
    : _client = client ?? HttpClient() {
    _client.connectionTimeout = const Duration(seconds: 15);
  }

  final HttpClient _client;

  @override
  Future<HttpTransportResponse> send(
    HttpTransportRequest request, {
    HttpAbortSignal? signal,
  }) async {
    signal?.throwIfAborted();
    HttpClientRequest? nativeRequest;
    try {
      nativeRequest = await _client
          .openUrl(request.method, request.uri)
          .timeout(request.timeout);
      if (signal?.aborted ?? false) {
        nativeRequest.abort();
        throw const HttpTransportException('CANCELLED', 'aborted');
      }
      for (final entry in request.headers.entries) {
        nativeRequest.headers.set(entry.key, entry.value);
      }
      final body = request.body;
      if (body != null) {
        nativeRequest.headers.contentLength = body.length;
        nativeRequest.add(body);
      }
      if (signal != null) {
        signal.addListener(() {
          try {
            nativeRequest?.abort();
          } catch (_) {}
        });
      }
      final responseFuture = nativeRequest.close();
      final response = await Future.any<HttpClientResponse>([
        responseFuture,
        if (signal != null)
          signal.onAbort.then<HttpClientResponse>((_) {
            throw const HttpTransportException('CANCELLED', 'aborted');
          }),
      ]).timeout(request.timeout);
      final headers = <String, String>{};
      response.headers.forEach((name, values) {
        headers[name.toLowerCase()] = values.join(',');
      });
      final controller = StreamController<List<int>>();
      late final StreamSubscription<List<int>> inner;
      inner = response.listen(
        (chunk) {
          if (!controller.isClosed) controller.add(chunk);
        },
        onError: (Object error, StackTrace stack) {
          if (!controller.isClosed) controller.addError(error, stack);
          if (!controller.isClosed) controller.close();
        },
        onDone: () {
          if (!controller.isClosed) controller.close();
        },
        cancelOnError: true,
      );
      signal?.addListener(() {
        if (!controller.isClosed) {
          controller.addError(
            const HttpTransportException('CANCELLED', 'aborted'),
          );
          controller.close();
        }
        inner.cancel();
      });
      controller.onCancel = inner.cancel;
      return HttpTransportResponse(
        statusCode: response.statusCode,
        headers: headers,
        body: controller.stream,
      );
    } on HttpTransportException {
      rethrow;
    } on TimeoutException {
      throw const HttpTransportException('TIMEOUT', 'request timed out');
    } catch (error) {
      if (signal?.aborted ?? false) {
        throw const HttpTransportException('CANCELLED', 'aborted');
      }
      throw HttpTransportException('NETWORK_ERROR', '$error');
    }
  }

  void close() => _client.close(force: true);
}

/// Reads an HTTP body stream as UTF-8 text with cancellation support.
Future<String> readTransportBody(
  Stream<List<int>> body, {
  HttpAbortSignal? signal,
  int maxBytes = 2 * 1024 * 1024,
}) async {
  final builder = BytesBuilder(copy: false);
  await for (final chunk in body) {
    signal?.throwIfAborted();
    builder.add(chunk);
    if (builder.length > maxBytes) {
      throw const HttpTransportException(
        'RESPONSE_TOO_LARGE',
        'response exceeded the size limit',
      );
    }
  }
  return utf8.decode(builder.takeBytes(), allowMalformed: true);
}
