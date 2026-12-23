/// Privacy defaults and the injectable gate used before any remote call.
///
/// Cloud, web search and telemetry are all off by default. A local model and
/// local documentation retrieval do not require any opt-in.
class PrivacySettings {
  const PrivacySettings({
    this.cloudEnabled = false,
    this.webSearchEnabled = false,
    this.telemetryEnabled = false,
    this.storeHistoryEnabled = true,
  });

  static const privateDefaults = PrivacySettings();

  final bool cloudEnabled;
  final bool webSearchEnabled;
  final bool telemetryEnabled;
  final bool storeHistoryEnabled;

  PrivacySettings copyWith({
    bool? cloudEnabled,
    bool? webSearchEnabled,
    bool? telemetryEnabled,
    bool? storeHistoryEnabled,
  }) => PrivacySettings(
    cloudEnabled: cloudEnabled ?? this.cloudEnabled,
    webSearchEnabled: webSearchEnabled ?? this.webSearchEnabled,
    telemetryEnabled: telemetryEnabled ?? this.telemetryEnabled,
    storeHistoryEnabled: storeHistoryEnabled ?? this.storeHistoryEnabled,
  );

  Map<String, dynamic> toJson() => {
    'cloud_enabled': cloudEnabled,
    'web_search_enabled': webSearchEnabled,
    'telemetry_enabled': telemetryEnabled,
    'store_history_enabled': storeHistoryEnabled,
  };

  @override
  bool operator ==(Object other) =>
      other is PrivacySettings &&
      other.cloudEnabled == cloudEnabled &&
      other.webSearchEnabled == webSearchEnabled &&
      other.telemetryEnabled == telemetryEnabled &&
      other.storeHistoryEnabled == storeHistoryEnabled;

  @override
  int get hashCode => Object.hash(
    cloudEnabled,
    webSearchEnabled,
    telemetryEnabled,
    storeHistoryEnabled,
  );
}

/// Narrow boundary consulted by the orchestrator. Returning false guarantees
/// no remote request is attempted for that capability.
abstract interface class PrivacyGate {
  bool get cloudAllowed;
  bool get webSearchAllowed;
  bool get telemetryAllowed;
}

class FixedPrivacyGate implements PrivacyGate {
  const FixedPrivacyGate(this.settings);

  final PrivacySettings settings;

  @override
  bool get cloudAllowed => settings.cloudEnabled;

  @override
  bool get webSearchAllowed => settings.webSearchEnabled;

  @override
  bool get telemetryAllowed => settings.telemetryEnabled;
}

extension PrivacySettingsGate on PrivacySettings {
  PrivacyGate asGate() => FixedPrivacyGate(this);
}
