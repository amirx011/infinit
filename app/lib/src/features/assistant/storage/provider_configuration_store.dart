import 'package:sqlite3/sqlite3.dart';

import '../security/sensitive_data_redactor.dart';
import 'assistant_database.dart';
import 'storage_codec.dart';
import 'storage_exceptions.dart';

/// Non-secret provider metadata. There is deliberately no field capable of
/// holding an API key or token; secrets stay in SecureApiKeyStore only.
class ProviderConfiguration {
  const ProviderConfiguration({
    required this.providerId,
    required this.providerType,
    this.endpoint = '',
    this.modelName = '',
    this.optIn = false,
    this.enabled = false,
    this.timeoutMs = 30000,
    required this.updatedAt,
  });

  final String providerId;
  final String providerType;
  final String endpoint;
  final String modelName;
  final bool optIn;
  final bool enabled;
  final int timeoutMs;
  final DateTime updatedAt;

  factory ProviderConfiguration.fromRow(Row row) => ProviderConfiguration(
    providerId: row['provider_id'] as String,
    providerType: row['provider_type'] as String,
    endpoint: row['endpoint'] as String,
    modelName: row['model_name'] as String,
    optIn: (row['opt_in'] as num).toInt() == 1,
    enabled: (row['enabled'] as num).toInt() == 1,
    timeoutMs: (row['timeout_ms'] as num).toInt(),
    updatedAt: parseUtc(row['updated_at'] as String),
  );
}

class ProviderConfigurationStore {
  ProviderConfigurationStore(this._database);

  final AssistantDatabase _database;

  static const _credentialFields = {
    'api_key',
    'apikey',
    'token',
    'access_token',
    'refresh_token',
    'auth_token',
    'authorization',
    'secret',
    'password',
    'credential',
  };

  /// Rejects any value that looks like a credential. The SQLite schema also
  /// has no API-key/token column, so metadata is the only possible content.
  static void validateNonSecret(String field, String value) {
    final loweredField = field.trim().toLowerCase();
    if (_credentialFields.contains(loweredField) ||
        SensitiveDataRedactor.isSensitiveKey(loweredField)) {
      throw StorageValidationException(
        'SECRET_STORAGE_REJECTED',
        'refusing to persist secret field "$field" in provider metadata',
      );
    }
    if (SensitiveDataRedactor.containsSecret(value)) {
      throw const StorageValidationException(
        'SECRET_STORAGE_REJECTED',
        'refusing to persist a credential or token in provider metadata',
      );
    }
  }

  void save(ProviderConfiguration configuration) {
    final providerId = configuration.providerId.trim();
    final providerType = configuration.providerType.trim();
    if (providerId.isEmpty || providerType.isEmpty) {
      throw const StorageValidationException(
        'INVALID_ARGUMENT',
        'provider id and type are required',
      );
    }
    if (configuration.timeoutMs <= 0) {
      throw const StorageValidationException(
        'INVALID_ARGUMENT',
        'provider timeout must be positive',
      );
    }
    validateNonSecret('provider_id', providerId);
    validateNonSecret('provider_type', providerType);
    validateNonSecret('endpoint', configuration.endpoint);
    validateNonSecret('model_name', configuration.modelName);
    try {
      _database.connection.execute(
        'INSERT INTO provider_configuration(provider_id, provider_type, '
        'endpoint, model_name, opt_in, enabled, timeout_ms, updated_at) '
        'VALUES (?, ?, ?, ?, ?, ?, ?, ?) '
        'ON CONFLICT(provider_id) DO UPDATE SET '
        'provider_type = excluded.provider_type, '
        'endpoint = excluded.endpoint, model_name = excluded.model_name, '
        'opt_in = excluded.opt_in, enabled = excluded.enabled, '
        'timeout_ms = excluded.timeout_ms, updated_at = excluded.updated_at',
        [
          providerId,
          providerType,
          configuration.endpoint.trim(),
          configuration.modelName.trim(),
          configuration.optIn ? 1 : 0,
          configuration.enabled ? 1 : 0,
          configuration.timeoutMs,
          formatUtc(configuration.updatedAt),
        ],
      );
    } on SqliteException catch (error) {
      throw AssistantStorageException(
        AssistantStorageException.storageError,
        'cannot save provider configuration: $error',
      );
    }
  }

  ProviderConfiguration? get(String providerId) {
    final rows = _database.connection.select(
      'SELECT * FROM provider_configuration WHERE provider_id = ?',
      [providerId],
    );
    if (rows.isEmpty) return null;
    return ProviderConfiguration.fromRow(rows.first);
  }

  List<ProviderConfiguration> list() => [
    for (final row in _database.connection.select(
      'SELECT * FROM provider_configuration ORDER BY provider_id ASC',
    ))
      ProviderConfiguration.fromRow(row),
  ];

  bool delete(String providerId) {
    final existing = get(providerId);
    if (existing == null) return false;
    _database.connection.execute(
      'DELETE FROM provider_configuration WHERE provider_id = ?',
      [providerId],
    );
    return true;
  }
}
