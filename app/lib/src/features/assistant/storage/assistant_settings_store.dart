import '../security/privacy_policy.dart';
import 'assistant_database.dart';
import 'storage_codec.dart';
import 'storage_exceptions.dart';

class AssistantSettingsStore {
  AssistantSettingsStore(this._database);

  static const cloudEnabledKey = 'cloud_enabled';
  static const webSearchEnabledKey = 'web_search_enabled';
  static const telemetryEnabledKey = 'telemetry_enabled';
  static const storeHistoryEnabledKey = 'store_history_enabled';
  static const activeSessionIdKey = 'active_session_id';

  final AssistantDatabase _database;

  static const Map<String, bool> _defaults = {
    cloudEnabledKey: false,
    webSearchEnabledKey: false,
    telemetryEnabledKey: false,
    storeHistoryEnabledKey: true,
  };

  String? getValue(String key) {
    final rows = _database.connection.select(
      'SELECT value FROM assistant_settings WHERE key = ?',
      [key],
    );
    if (rows.isEmpty) return null;
    return rows.first['value'] as String;
  }

  bool getBool(String key) {
    final raw = getValue(key);
    if (raw == null) return _defaults[key] ?? false;
    return raw.toLowerCase() == 'true' || raw == '1';
  }

  void setBool(String key, bool value, {DateTime? now}) {
    final timestamp = formatUtc(now ?? DateTime.now());
    _database.connection.execute(
      'INSERT INTO assistant_settings(key, value, updated_at) '
      'VALUES (?, ?, ?) ON CONFLICT(key) DO UPDATE SET '
      'value = excluded.value, updated_at = excluded.updated_at',
      [key, value ? 'true' : 'false', timestamp],
    );
  }

  void setValue(String key, String value, {DateTime? now}) {
    final trimmed = key.trim();
    if (trimmed.isEmpty) {
      throw const StorageValidationException(
        'INVALID_ARGUMENT',
        'setting key must not be empty',
      );
    }
    _database.connection.execute(
      'INSERT INTO assistant_settings(key, value, updated_at) '
      'VALUES (?, ?, ?) ON CONFLICT(key) DO UPDATE SET '
      'value = excluded.value, updated_at = excluded.updated_at',
      [trimmed, value, formatUtc(now ?? DateTime.now())],
    );
  }

  Map<String, String> all() => {
    for (final row in _database.connection.select(
      'SELECT key, value FROM assistant_settings ORDER BY key',
    ))
      row['key'] as String: row['value'] as String,
  };

  PrivacySettings readPrivacy() => PrivacySettings(
    cloudEnabled: getBool(cloudEnabledKey),
    webSearchEnabled: getBool(webSearchEnabledKey),
    telemetryEnabled: getBool(telemetryEnabledKey),
    storeHistoryEnabled: getBool(storeHistoryEnabledKey),
  );

  void writePrivacy(PrivacySettings settings, {DateTime? now}) {
    final timestamp = now ?? DateTime.now();
    _database.transaction(() {
      setBool(cloudEnabledKey, settings.cloudEnabled, now: timestamp);
      setBool(
        webSearchEnabledKey,
        settings.webSearchEnabled,
        now: timestamp,
      );
      setBool(telemetryEnabledKey, settings.telemetryEnabled, now: timestamp);
      setBool(
        storeHistoryEnabledKey,
        settings.storeHistoryEnabled,
        now: timestamp,
      );
    });
  }

  void resetPrivacyToDefaults({DateTime? now}) =>
      writePrivacy(PrivacySettings.privateDefaults, now: now);
}
