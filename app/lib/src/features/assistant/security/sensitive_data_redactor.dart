import '../contracts/assistant_error.dart';
import '../contracts/verification_result.dart';

/// Centralized redaction for errors, logs, diagnostics and metadata.
///
/// The patterns cover bearer tokens, common provider key prefixes, key/value
/// secrets, URL credentials, private keys, e-mail addresses and local home
/// paths. Redaction is deterministic and never depends on a model.
abstract final class SensitiveDataRedactor {
  static const redacted = '[REDACTED]';

  static final _privateKey = RegExp(
    r'-----BEGIN [A-Z ]*PRIVATE KEY-----[\s\S]*?-----END [A-Z ]*PRIVATE KEY-----',
  );
  static final _bearer = RegExp(
    r'''\bBearer\s+[A-Za-z0-9._~+/=-]{4,}''',
    caseSensitive: false,
  );
  static final _sk = RegExp(r'\bsk-[A-Za-z0-9_-]{4,}\b');
  static final _knownPrefix = RegExp(
    r'\b(?:ghp_[A-Za-z0-9]{8,}|github_pat_[A-Za-z0-9_]{8,}|'
    r'xox[baprs]-[A-Za-z0-9-]{6,}|AKIA[0-9A-Z]{16}|'
    r'AIza[0-9A-Za-z_-]{16,})\b',
  );
  static final _jwt = RegExp(
    r'\beyJ[A-Za-z0-9_-]{8,}\.[A-Za-z0-9_-]{8,}\.[A-Za-z0-9_-]{4,}\b',
  );
  static final _keyValue = RegExp(
    r'''(["']?(?:api[_-]?key|apikey|access[_-]?token|refresh[_-]?token|auth[_-]?token|secret|password|passwd|authorization|x-api-key|token)["']?\s*[:=]\s*)(["']?)([^"'\s,;&}]+)\2''',
    caseSensitive: false,
  );
  static final _urlCredentials = RegExp(r'([A-Za-z][A-Za-z0-9+.-]*://)[^/\s:@]+:[^/\s@]+@');
  static final _email = RegExp(
    r'\b[A-Z0-9._%+-]+@[A-Z0-9.-]+\.[A-Z]{2,}\b',
    caseSensitive: false,
  );
  static final _homePath = RegExp(
    r'(/(?:home|Users)/)[^/\s]+',
  );
  static final _windowsPath = RegExp(
    r'([A-Za-z]:\\Users\\)[^\\\s]+',
    caseSensitive: false,
  );
  static final _sensitiveKey = RegExp(
    r'(?:api[_-]?key|apikey|access[_-]?token|refresh[_-]?token|auth[_-]?token|secret|password|passwd|authorization|x-api-key|token|credential)',
    caseSensitive: false,
  );

  static String redact(String input) {
    if (input.isEmpty) return input;
    var output = input;
    output = output.replaceAll(_privateKey, redacted);
    output = output.replaceAll(_bearer, 'Bearer $redacted');
    output = output.replaceAll(_sk, redacted);
    output = output.replaceAll(_knownPrefix, redacted);
    output = output.replaceAll(_jwt, redacted);
    output = output.replaceAllMapped(
      _keyValue,
      (match) => '${match.group(1)}$redacted',
    );
    output = output.replaceAllMapped(
      _urlCredentials,
      (match) => '${match.group(1)}$redacted@',
    );
    output = output.replaceAll(_email, redacted);
    output = output.replaceAllMapped(
      _homePath,
      (match) => '${match.group(1)}$redacted',
    );
    output = output.replaceAllMapped(
      _windowsPath,
      (match) => '${match.group(1)}$redacted',
    );
    return output;
  }

  /// True when a value looks like an embedded credential or secret. Used to
  /// reject secrets before they can enter SQLite metadata columns.
  static bool containsSecret(String value) {
    if (value.isEmpty) return false;
    return _privateKey.hasMatch(value) ||
        _bearer.hasMatch(value) ||
        _sk.hasMatch(value) ||
        _knownPrefix.hasMatch(value) ||
        _jwt.hasMatch(value) ||
        _keyValue.hasMatch(value) ||
        _urlCredentials.hasMatch(value);
  }

  static bool isSensitiveKey(String key) => _sensitiveKey.hasMatch(key);

  static Object? redactValue(Object? value) {
    if (value is String) return redact(value);
    if (value is Map) {
      final result = <String, dynamic>{};
      for (final entry in value.entries) {
        final key = '${entry.key}';
        if (isSensitiveKey(key)) {
          result[key] = redacted;
        } else {
          result[key] = redactValue(entry.value);
        }
      }
      return result;
    }
    if (value is Iterable) {
      return [for (final item in value) redactValue(item)];
    }
    return value;
  }

  static Map<String, dynamic> redactMap(Map<String, dynamic> input) {
    final result = <String, dynamic>{};
    for (final entry in input.entries) {
      if (isSensitiveKey(entry.key)) {
        result[entry.key] = redacted;
      } else {
        result[entry.key] = redactValue(entry.value);
      }
    }
    return result;
  }

  static AssistantError redactError(AssistantError error) => AssistantError(
    version: error.version,
    code: redact(error.code),
    message: redact(error.message),
    details: redactMap(error.details),
    recoverable: error.recoverable,
  );

  static VerificationResult redactVerification(VerificationResult result) =>
      VerificationResult(
        version: result.version,
        status: result.status,
        levels: {
          for (final entry in result.levels.entries)
            entry.key: VerificationLevel(
              ok: entry.value.ok,
              applicable: entry.value.applicable,
              detail: redact(entry.value.detail),
              samples: entry.value.samples,
            ),
        },
        diagnostics: [for (final line in result.diagnostics) redact(line)],
        errorCode: redact(result.errorCode),
        error: redact(result.error),
      );
}
