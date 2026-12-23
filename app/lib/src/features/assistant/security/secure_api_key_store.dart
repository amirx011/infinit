import 'package:flutter/services.dart';

/// Error raised when secure key storage cannot be used.  There is no
/// plaintext-on-disk fallback: callers either get this explicit error or opt
/// into a RAM-only session store that dies with the process.
class SecureKeyStoreException implements Exception {
  const SecureKeyStoreException(this.code, this.message);

  static const unavailable = 'KEYRING_UNAVAILABLE';
  static const invalidArgs = 'INVALID_ARGS';
  static const storageError = 'SECURE_STORAGE_ERROR';

  final String code;
  final String message;

  @override
  String toString() => 'SecureKeyStoreException($code: $message)';
}

/// Platform-channel backed secret storage: Android Keystore on Android and
/// the freedesktop secret service (keyring) on Linux.
class SecureApiKeyStore {
  SecureApiKeyStore({
    MethodChannel? channel,
    this.allowSessionFallback = false,
  }) : _channel = channel ?? const MethodChannel(channelName);

  static const String channelName = 'ir.infinit/secure_keys';
  static const String _platformErrorCode = 'KEYRING_UNAVAILABLE';

  final MethodChannel _channel;

  /// When true, an unavailable keyring activates an in-memory map for this
  /// process only.  Nothing is ever written to disk.
  final bool allowSessionFallback;

  final Map<String, String> _session = {};
  bool _sessionMode = false;

  bool get isSessionOnly => _sessionMode;

  Future<T> _call<T>(String method, [Map<String, Object?>? args]) async {
    if (_sessionMode) {
      return _sessionCall<T>(method, args);
    }
    try {
      final result = await _channel.invokeMethod<T>(method, args);
      return result as T;
    } on MissingPluginException catch (error) {
      return _unavailableOrSession<T>(method, args, '$error');
    } on PlatformException catch (error) {
      if (error.code == _platformErrorCode) {
        return _unavailableOrSession<T>(
          method,
          args,
          error.message ?? 'secure keyring is unavailable',
        );
      }
      throw SecureKeyStoreException(
        error.code.isEmpty ? SecureKeyStoreException.storageError : error.code,
        error.message ?? 'secure storage operation failed',
      );
    }
  }

  Future<T> _unavailableOrSession<T>(
    String method,
    Map<String, Object?>? args,
    String detail,
  ) {
    if (!allowSessionFallback) {
      throw SecureKeyStoreException(
        SecureKeyStoreException.unavailable,
        'secure key storage is unavailable ($detail); plaintext files on disk '
        'are never used',
      );
    }
    _sessionMode = true;
    return Future<T>.value(_sessionCall<T>(method, args));
  }

  T _sessionCall<T>(String method, Map<String, Object?>? args) {
    final key = args?['key'];
    switch (method) {
      case 'read':
        _requireKey(key);
        return _session[key as String] as T;
      case 'write':
        _requireKey(key);
        final value = args?['value'];
        if (value is! String) {
          throw const SecureKeyStoreException(
            SecureKeyStoreException.invalidArgs,
            'value must be a string',
          );
        }
        _session[key as String] = value;
        return null as T;
      case 'delete':
        _requireKey(key);
        _session.remove(key as String);
        return null as T;
      case 'status':
        return false as T;
      default:
        throw SecureKeyStoreException(
          SecureKeyStoreException.storageError,
          'unknown secure storage method $method',
        );
    }
  }

  static void _requireKey(Object? key) {
    if (key is! String || key.trim().isEmpty) {
      throw const SecureKeyStoreException(
        SecureKeyStoreException.invalidArgs,
        'key name must not be empty',
      );
    }
  }

  /// True when the platform keyring/keystore reports itself usable.
  Future<bool> isAvailable() async {
    if (_sessionMode) return false;
    try {
      final result = await _channel.invokeMethod<bool>('status');
      return result == true;
    } on MissingPluginException {
      if (allowSessionFallback) {
        _sessionMode = true;
        return false;
      }
      return false;
    } on PlatformException catch (error) {
      if (error.code == _platformErrorCode && allowSessionFallback) {
        _sessionMode = true;
      }
      return false;
    }
  }

  Future<String?> read(String key) async {
    _requireKey(key);
    return _call<String?>('read', {'key': key});
  }

  Future<void> write(String key, String value) async {
    _requireKey(key);
    if (value.isEmpty) {
      throw const SecureKeyStoreException(
        SecureKeyStoreException.invalidArgs,
        'secret value must not be empty',
      );
    }
    await _call<void>('write', {'key': key, 'value': value});
  }

  Future<void> delete(String key) async {
    _requireKey(key);
    await _call<void>('delete', {'key': key});
  }

  /// Clears RAM-only secrets.  Platform keystore entries are untouched.
  void clearSession() => _session.clear();
}
