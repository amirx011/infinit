/// Error categories raised by the isolate-safe core bridge.
class CoreBridgeException implements Exception {
  const CoreBridgeException(this.code, this.message);

  final String code;
  final String message;

  @override
  String toString() => 'CoreBridgeException($code: $message)';
}

class CoreBridgeUnavailable extends CoreBridgeException {
  const CoreBridgeUnavailable(String message)
    : super('CORE_UNAVAILABLE', message);
}

class CoreTimeoutException extends CoreBridgeException {
  const CoreTimeoutException([String message = 'core request timed out'])
    : super('CORE_TIMEOUT', message);
}

class CoreCancelledException extends CoreBridgeException {
  const CoreCancelledException([String message = 'core request cancelled'])
    : super('CANCELLED', message);
}
