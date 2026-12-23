import 'sensitive_data_redactor.dart';

typedef LogSink = void Function(String level, String message);

/// Minimal deterministic logger that redacts every line before it reaches the
/// sink. Production wiring may point [sink] at debugPrint or a platform log;
/// tests inject an in-memory sink to prove no token leaves the logger.
class RedactingLogger {
  RedactingLogger({LogSink? sink}) : _sink = sink ?? _noop;

  final LogSink _sink;
  final List<String> entries = [];

  static void _noop(String level, String message) {}

  void debug(String message) => _write('DEBUG', message);
  void info(String message) => _write('INFO', message);
  void warn(String message) => _write('WARN', message);
  void error(String message, {Object? error}) =>
      _write('ERROR', error == null ? message : '$message: $error');

  void _write(String level, String message) {
    final line = '[${level.toLowerCase()}] ${SensitiveDataRedactor.redact(message)}';
    entries.add(line);
    _sink(level, line);
  }

  void clear() => entries.clear();
}
