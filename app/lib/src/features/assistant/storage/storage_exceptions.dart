/// Errors raised by the writable assistant state database and its stores.
class AssistantStorageException implements Exception {
  const AssistantStorageException(this.code, this.message);

  static const storageError = 'STORAGE_ERROR';
  static const migrationFailed = 'MIGRATION_FAILED';
  static const schemaTooNew = 'SCHEMA_TOO_NEW';

  final String code;
  final String message;

  @override
  String toString() => 'AssistantStorageException($code: $message)';
}

class StorageValidationException extends AssistantStorageException {
  const StorageValidationException(super.code, super.message);
}
