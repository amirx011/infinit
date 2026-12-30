import 'dart:io';
import 'dart:isolate';

import '../contracts/verification_result.dart';
import '../guards/confidence_policy.dart';
import '../security/privacy_policy.dart';
import '../storage/assistant_database.dart';
import '../storage/assistant_settings_store.dart';
import '../storage/message_store.dart';
import '../storage/session_store.dart';
import '../storage/verification_record_store.dart';
import 'model_downloader.dart';

/// Off-UI-isolate persistence for sessions, messages, settings and
/// verification records in `assistant_state.sqlite`.
///
/// Each operation runs in a short-lived worker isolate and opens/closes the
/// SQLite connection there, so the UI isolate never performs database I/O.
class AssistantStatePersistence {
  AssistantStatePersistence({Directory? directory, String? path})
    : _directoryPath = directory?.path,
      _explicitPath = path;

  final String? _directoryPath;
  final String? _explicitPath;
  String? _resolvedPath;
  Future<String>? _pathFuture;

  String? get explicitPath => _resolvedPath ?? _explicitPath;

  Future<String> _ensurePath() {
    final existing = _resolvedPath ?? _explicitPath;
    if (existing != null) {
      _resolvedPath = existing;
      return Future.value(existing);
    }
    final pending = _pathFuture;
    if (pending != null) return pending;
    final future = _resolveDefaultPath();
    _pathFuture = future;
    return future;
  }

  Future<String> _resolveDefaultPath() async {
    String base;
    final directory = _directoryPath;
    if (directory != null && directory.isNotEmpty) {
      base = directory;
    } else {
      final models = await ModelStorage.defaultDirectory();
      base = models.parent.path;
    }
    final path = '$base${Platform.pathSeparator}${AssistantDatabase.fileName}';
    _resolvedPath = path;
    return path;
  }

  /// Loads the latest session, its messages and stored privacy settings.
  Future<Map<String, dynamic>> loadState() async {
    final path = await _ensurePath();
    try {
      return await Isolate.run(() => _loadStateSync(path));
    } catch (error) {
      // A missing/unavailable sqlite runtime should not break the UI.
      return {
        'messages': const <Map<String, dynamic>>[],
        'privacy': PrivacySettings.privateDefaults.toJson(),
        'error': '$error',
      };
    }
  }

  Future<void> saveTurnStart({
    required String sessionId,
    required String title,
    required String messageId,
    required String content,
    required String createdAt,
    Map<String, dynamic> metadata = const {},
  }) async {
    final path = await _ensurePath();
    final payload = <String, dynamic>{
      'session_id': sessionId,
      'title': title,
      'message_id': messageId,
      'content': content,
      'created_at': createdAt,
      'metadata': metadata,
    };
    await Isolate.run(() => _saveTurnStartSync(path, payload));
  }

  Future<void> saveTurnEnd({
    required String sessionId,
    required String messageId,
    required String content,
    required String createdAt,
    required Map<String, dynamic> metadata,
    String? requestId,
    Map<String, dynamic>? verification,
    int? verificationStatusIndex,
    bool? evidenceComplete,
    int? confidenceLabelIndex,
  }) async {
    final path = await _ensurePath();
    final payload = <String, dynamic>{
      'session_id': sessionId,
      'message_id': messageId,
      'content': content,
      'created_at': createdAt,
      'metadata': metadata,
      'request_id': requestId,
      'verification': verification,
      'verification_status': verificationStatusIndex,
      'evidence_complete': evidenceComplete,
      'confidence_label': confidenceLabelIndex,
    };
    await Isolate.run(() => _saveTurnEndSync(path, payload));
  }

  Future<void> savePrivacy(PrivacySettings settings) async {
    final path = await _ensurePath();
    final payload = settings.toJson();
    await Isolate.run(() => _savePrivacySync(path, payload));
  }

  /// Marks the stored conversation as closed so the next launch starts with an
  /// empty thread while earlier sessions remain in the database.
  Future<void> startNewConversation() async {
    final path = await _ensurePath();
    await Isolate.run(() => _startNewConversationSync(path));
  }

  static void _ensureParent(String path) {
    final parent = File(path).parent;
    if (!parent.existsSync()) parent.createSync(recursive: true);
  }

  static Map<String, dynamic> _loadStateSync(String path) {
    _ensureParent(path);
    final db = AssistantDatabase.open(path: path);
    try {
      final settings = AssistantSettingsStore(db);
      final privacy = settings.readPrivacy();
      final sessions = SessionStore(db);
      final activeId = settings.getValue(
        AssistantSettingsStore.activeSessionIdKey,
      );
      SessionRecord? session;
      if (activeId == null) {
        final latest = sessions.list(limit: 1);
        if (latest.isNotEmpty) session = latest.first;
      } else if (activeId.isNotEmpty) {
        session = sessions.get(activeId);
        if (session == null) {
          final latest = sessions.list(limit: 1);
          if (latest.isNotEmpty) session = latest.first;
        }
      }
      final messages = <Map<String, dynamic>>[];
      String? sessionId;
      String sessionTitle = '';
      if (session != null) {
        sessionId = session.id;
        sessionTitle = session.title;
        for (final message in MessageStore(db).listBySession(session.id)) {
          messages.add({
            'id': message.id,
            'role': message.role,
            'content': message.content,
            'created_at': message.createdAt.toIso8601String(),
            'metadata': message.metadata,
          });
        }
      }
      return {
        'session_id': sessionId,
        'session_title': sessionTitle,
        'messages': messages,
        'privacy': privacy.toJson(),
      };
    } finally {
      db.close();
    }
  }

  static void _saveTurnStartSync(String path, Map<String, dynamic> payload) {
    _ensureParent(path);
    final db = AssistantDatabase.open(path: path);
    try {
      final settings = AssistantSettingsStore(db);
      final privacy = settings.readPrivacy();
      if (!privacy.storeHistoryEnabled) return;
      final sessionId = payload['session_id'] as String;
      settings.setValue(AssistantSettingsStore.activeSessionIdKey, sessionId);
      final sessions = SessionStore(db);
      final title = (payload['title'] as String?) ?? '';
      if (sessions.get(sessionId) == null) {
        sessions.create(
          id: sessionId,
          title: title,
          metadata: const {'source': 'assistant'},
        );
      }
      final messages = MessageStore(db);
      if (messages.get(payload['message_id'] as String) == null) {
        messages.add(
          id: payload['message_id'] as String,
          sessionId: sessionId,
          role: 'user',
          content: payload['content'] as String? ?? '',
          now: DateTime.tryParse(payload['created_at'] as String? ?? ''),
          metadata: Map<String, dynamic>.from(
            (payload['metadata'] as Map?) ?? const {},
          ),
        );
      }
      if (title.isNotEmpty) {
        sessions.update(id: sessionId, title: title);
      }
    } finally {
      db.close();
    }
  }

  static void _saveTurnEndSync(String path, Map<String, dynamic> payload) {
    _ensureParent(path);
    final db = AssistantDatabase.open(path: path);
    try {
      final settings = AssistantSettingsStore(db);
      final privacy = settings.readPrivacy();
      if (!privacy.storeHistoryEnabled) return;
      final sessionId = payload['session_id'] as String;
      settings.setValue(AssistantSettingsStore.activeSessionIdKey, sessionId);
      final sessions = SessionStore(db);
      if (sessions.get(sessionId) == null) {
        sessions.create(id: sessionId, metadata: const {'source': 'assistant'});
      }
      final messages = MessageStore(db);
      final messageId = payload['message_id'] as String;
      if (messages.get(messageId) == null) {
        messages.add(
          id: messageId,
          sessionId: sessionId,
          role: 'assistant',
          content: payload['content'] as String? ?? '',
          now: DateTime.tryParse(payload['created_at'] as String? ?? ''),
          metadata: Map<String, dynamic>.from(
            (payload['metadata'] as Map?) ?? const {},
          ),
        );
      }
      sessions.update(id: sessionId, now: DateTime.now().toUtc());

      final verificationRaw = payload['verification'];
      final statusIndex = payload['verification_status'];
      final labelIndex = payload['confidence_label'];
      if (verificationRaw is Map && statusIndex is int && labelIndex is int) {
        final status = VerificationStatus.values[statusIndex];
        final label = ConfidenceLabel.values[labelIndex];
        final requestId = (payload['request_id'] as String?) ?? '';
        final recordId = 'ver-${requestId.isEmpty ? messageId : requestId}';
        VerificationRecordStore(db).save(
          VerificationRecord(
            id: recordId,
            requestId: requestId.isEmpty ? messageId : requestId,
            sessionId: sessionId,
            messageId: messageId,
            status: status,
            evidenceComplete: payload['evidence_complete'] == true,
            confidenceLabel: label,
            payload: {
              'verification': Map<String, dynamic>.from(verificationRaw),
              'content': payload['content'] ?? '',
            },
            createdAt: DateTime.now().toUtc(),
          ),
        );
      }
    } finally {
      db.close();
    }
  }

  static void _startNewConversationSync(String path) {
    _ensureParent(path);
    final db = AssistantDatabase.open(path: path);
    try {
      AssistantSettingsStore(db)
          .setValue(AssistantSettingsStore.activeSessionIdKey, '');
    } finally {
      db.close();
    }
  }

  static void _savePrivacySync(String path, Map<String, dynamic> payload) {
    _ensureParent(path);
    final db = AssistantDatabase.open(path: path);
    try {
      AssistantSettingsStore(db).writePrivacy(
        PrivacySettings(
          cloudEnabled: payload['cloud_enabled'] == true,
          webSearchEnabled: payload['web_search_enabled'] == true,
          telemetryEnabled: payload['telemetry_enabled'] == true,
          storeHistoryEnabled: payload['store_history_enabled'] != false,
        ),
      );
    } finally {
      db.close();
    }
  }
}
