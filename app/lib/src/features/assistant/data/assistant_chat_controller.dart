import 'dart:async';
import 'dart:io';

import 'package:flutter/foundation.dart';

import '../catalog/model_catalog.dart';
import '../contracts/assistant_error.dart';
import '../contracts/assistant_request.dart';
import '../contracts/assistant_response.dart';
import '../core/core_bridge.dart';
import '../guards/confidence_policy.dart';
import '../knowledge/knowledge.dart';
import '../model/llama_model_provider.dart';
import '../model/model_provider.dart';
import '../orchestrator/chat_template.dart';
import '../orchestrator/orchestrator_events.dart';
import '../orchestrator/request_orchestrator.dart';
import '../reader/core_reader.dart';
import '../security/privacy_policy.dart';
import '../verification/verification_engine.dart';
import 'assistant_chat_message.dart';
import 'assistant_engine_controller.dart';
import 'assistant_persistence.dart';
import 'llm_engine.dart';
import 'package:infinit/src/shared/i18n/i18n_keys.g.dart';

/// Conversation state and deterministic orchestrator driver.
///
/// Widgets only render [messages] and call [send]/[cancel]; all core
/// computation, model inference and SQLite persistence stay outside the UI
/// isolate through the existing worker bridges and short-lived persistence
/// isolates.
class AssistantChatController extends ChangeNotifier {
  AssistantChatController({
    required this.engineController,
    Directory? stateDirectory,
    Directory? knowledgeDirectory,
    String? stateDatabasePath,
    this.persistenceEnabled = true,
    this.knowledgeRetrieverLoader,
    KnowledgeRetriever? knowledgeRetriever,
    CoreReader? coreReader,
    VerificationEngine? verificationEngine,
    ModelProvider Function()? modelProviderFactory,
    ModelProvider? modelProvider,
    PrivacySettings privacySettings = PrivacySettings.privateDefaults,
    PrivacyGate? privacyGate,
    this.locale = 'en',
  }) : _persistence = persistenceEnabled
           ? AssistantStatePersistence(
               directory: stateDirectory,
               path: stateDatabasePath,
             )
           : null,
       _knowledgeRetriever = knowledgeRetriever,
       _coreReader = coreReader,
       _verificationEngine = verificationEngine,
       _modelProviderFactory = modelProviderFactory,
       _modelProviderOverride = modelProvider,
       _knowledgeDirectory = knowledgeDirectory,
       _privacy = privacySettings,
       _privacyGateOverride = privacyGate {
    unawaited(initialize());
  }

  final AssistantEngineController engineController;
  final bool persistenceEnabled;
  final Future<KnowledgeRetriever?> Function()? knowledgeRetrieverLoader;
  final ModelProvider Function()? _modelProviderFactory;
  final ModelProvider? _modelProviderOverride;
  final PrivacyGate? _privacyGateOverride;
  final Directory? _knowledgeDirectory;
  final AssistantStatePersistence? _persistence;
  final String locale;

  final List<AssistantChatMessage> _messages = [];
  final Map<AssistantChatMessage, String> _messageIds = {};
  KnowledgeRetriever? _knowledgeRetriever;
  SqliteFtsStore? _ownedKnowledgeStore;
  Future<KnowledgeRetriever?>? _knowledgeFuture;
  CoreReader? _coreReader;
  VerificationEngine? _verificationEngine;
  CoreBridge? _ownedBridge;
  RequestOrchestrator? _activeOrchestrator;
  PrivacySettings _privacy;
  Future<void>? _initFuture;
  bool _initialized = false;
  bool _busy = false;
  bool _disposed = false;
  bool _cancelRequested = false;
  int _messageCounter = 0;
  String? _sessionId;
  String _sessionTitle = '';

  List<AssistantChatMessage> get messages => List.unmodifiable(_messages);
  bool get initialized => _initialized;
  bool get busy => _busy;
  bool get disposed => _disposed;
  String? get sessionId => _sessionId;
  String get sessionTitle => _sessionTitle;
  PrivacySettings get privacy => _privacy;
  KnowledgeRetriever? get knowledgeRetriever => _knowledgeRetriever;

  PrivacyGate get _gate => _privacyGateOverride ?? _privacy.asGate();

  Future<void> initialize() {
    if (_disposed) return Future.value();
    return _initFuture ??= _doInitialize();
  }

  Future<void> _doInitialize() async {
    if (_persistence != null) {
      final state = await _persistence.loadState();
      if (_disposed) return;
      final privacyMap = state['privacy'];
      if (_privacyGateOverride == null && privacyMap is Map) {
        _privacy = PrivacySettings(
          cloudEnabled: privacyMap['cloud_enabled'] == true,
          webSearchEnabled: privacyMap['web_search_enabled'] == true,
          telemetryEnabled: privacyMap['telemetry_enabled'] == true,
          storeHistoryEnabled: privacyMap['store_history_enabled'] != false,
        );
      }
      final loadedSession = state['session_id'];
      if (loadedSession is String &&
          loadedSession.isNotEmpty &&
          _sessionId == null) {
        _sessionId = loadedSession;
        _sessionTitle = '${state['session_title'] ?? ''}';
        final records = state['messages'];
        if (records is List) {
          for (final item in records) {
            if (item is! Map) continue;
            final map = Map<String, dynamic>.from(item);
            final role = '${map['role'] ?? 'assistant'}';
            final content = '${map['content'] ?? ''}';
            final metadata = map['metadata'] is Map
                ? Map<String, dynamic>.from(map['metadata'] as Map)
                : const <String, dynamic>{};
            final createdAt =
                DateTime.tryParse('${map['created_at'] ?? ''}')?.toUtc() ??
                DateTime.now().toUtc();
            _messages.add(
              AssistantChatMessage.fromStored(
                id: map['id'] as String?,
                role: role,
                content: content,
                metadata: metadata,
                createdAt: createdAt,
              ),
            );
          }
        }
      }
    }
    _initialized = true;
    if (!_disposed) notifyListeners();
  }

  /// Clears the active thread and starts a new session on the next turn.
  ///
  /// The previous conversation stays in local history; only the active pointer
  /// moves so a restart also opens the fresh thread.
  Future<void> startNewConversation() async {
    if (_disposed) return;
    // Let the persisted session finish loading first; otherwise initialize
    // could restore the old session after this method has already cleared it.
    await initialize();
    if (_disposed || _busy) return;
    _messages.clear();
    _messageIds.clear();
    _sessionId = null;
    _sessionTitle = '';
    if (!_disposed) notifyListeners();
    if (_persistence != null) {
      try {
        await _persistence.startNewConversation();
      } catch (error) {
        debugPrint('Infinit assistant: new conversation save failed: $error');
      }
    }
  }

  Future<void> setPrivacy(PrivacySettings settings) async {
    _privacy = settings;
    if (!_disposed) notifyListeners();
    if (_persistence != null) {
      try {
        await _persistence.savePrivacy(settings);
      } catch (error) {
        debugPrint('Infinit assistant: privacy save failed: $error');
      }
    }
  }

  String _newSessionId() =>
      'session-${DateTime.now().toUtc().microsecondsSinceEpoch}';

  String _newMessageId(String prefix) {
    _messageCounter++;
    return '$prefix-${DateTime.now().toUtc().microsecondsSinceEpoch}-'
        '$_messageCounter';
  }

  String _titleFor(String text) {
    final oneLine = text.replaceAll(RegExp(r'\s+'), ' ').trim();
    return oneLine.length <= 60 ? oneLine : '${oneLine.substring(0, 57)}...';
  }

  Future<KnowledgeRetriever?> _ensureKnowledgeRetriever() {
    if (_knowledgeRetriever != null) {
      return Future.value(_knowledgeRetriever);
    }
    return _knowledgeFuture ??= () async {
      try {
        final loader = knowledgeRetrieverLoader;
        if (loader != null) {
          return _knowledgeRetriever = await loader();
        }
        final store = await SqliteFtsStore.open(directory: _knowledgeDirectory);
        _ownedKnowledgeStore = store;
        return _knowledgeRetriever = KnowledgeRetriever(store: store);
      } catch (error) {
        debugPrint('Infinit assistant: knowledge index unavailable: $error');
        return null;
      }
    }();
  }

  CoreReader? _ensureCoreReader() {
    if (_coreReader != null) return _coreReader;
    try {
      _ownedBridge ??= CoreBridge();
      _coreReader = CoreReader(bridge: _ownedBridge);
      return _coreReader;
    } catch (error) {
      debugPrint('Infinit assistant: exact core unavailable: $error');
      return null;
    }
  }

  VerificationEngine? _ensureVerificationEngine() {
    if (_verificationEngine != null) return _verificationEngine;
    try {
      final reader = _ensureCoreReader();
      if (reader == null) return null;
      final bridge = _ownedBridge ?? reader.bridge;
      _ownedBridge ??= bridge;
      _verificationEngine = VerificationEngine(bridge: bridge);
      return _verificationEngine;
    } catch (error) {
      debugPrint('Infinit assistant: verification engine unavailable: $error');
      return null;
    }
  }

  ModelProvider? _buildLocalProvider() {
    final factory = _modelProviderFactory;
    if (factory != null) return factory();
    final override = _modelProviderOverride;
    if (override != null) return override;
    if (!engineController.isLoaded) return null;
    final loaded = engineController.loaded;
    final engine = engineController.engineOrNull;
    if (loaded == null || engine == null) return null;
    final spec = loaded.spec ?? engineController.selectedSpec;
    final overrides = loaded.overrides;
    final info = loaded.info;
    final template = resolveChatTemplateMode(
      overrides.chatTemplateMode,
      ggufChatTemplate: info?.hasChatTemplate == true ? info!.chatTemplate : '',
      architecture: info?.architecture ?? '',
    );
    final thinkingMode = spec?.thinkingMode ?? kThinkingModeNone;
    final thinkingEnabled =
        overrides.enableThinking && thinkingMode != kThinkingModeNone;
    final implicitThinking =
        thinkingMode == kThinkingModeAlwaysThink ||
        thinkingMode == kThinkingModeGemmaThought;
    return LlamaModelProvider(
      modelPath: loaded.path,
      engine: engine,
      params: LlmParams(
        nCtx: engineController.effectiveContextWindow,
        nThreads: engineController.effectiveThreads,
      ),
      templateMode: template,
      wrapChatTemplate: true,
      implicitThinking: implicitThinking,
      enableThinking: thinkingEnabled,
      thinkingMode: thinkingMode,
      reuseLoadedEngine: true,
    );
  }

  Future<void> send(
    String rawText, {
    Map<String, dynamic> context = const {},
    Map<String, dynamic> options = const {},
  }) async {
    final text = rawText.trim();
    if (text.isEmpty || _busy || _disposed) return;
    // Claim the turn before the first await so a second send during
    // initialization cannot start a concurrent turn.
    _busy = true;
    _cancelRequested = false;
    if (!_disposed) notifyListeners();

    AssistantChatMessage? assistant;
    String? assistantId;
    String? sessionId;
    String? requestId;
    try {
      await initialize();
      if (_disposed) return;
      sessionId = _sessionId ??= _newSessionId();
      requestId = _newMessageId('req');
      if (_sessionTitle.isEmpty) _sessionTitle = _titleFor(text);
      final user = AssistantChatMessage(
        role: AssistantRole.user,
        text: text,
        sessionId: sessionId,
        requestId: requestId,
      );
      final assistantMessage = AssistantChatMessage(
        role: AssistantRole.assistant,
        text: '',
        sessionId: sessionId,
        requestId: requestId,
        streaming: true,
      );
      assistant = assistantMessage;
      final userId = _newMessageId('msg');
      assistantId = _newMessageId('msg');
      _messageIds[user] = userId;
      _messageIds[assistantMessage] = assistantId;
      _messages
        ..add(user)
        ..add(assistantMessage);
      if (!_disposed) notifyListeners();

      if (_persistence != null && _privacy.storeHistoryEnabled) {
        try {
          await _persistence.saveTurnStart(
            sessionId: sessionId,
            title: _sessionTitle,
            messageId: userId,
            content: user.text,
            createdAt: user.createdAt.toIso8601String(),
            metadata: user.toMetadata(),
          );
        } catch (error) {
          debugPrint('Infinit assistant: user message save failed: $error');
        }
      }
      if (_disposed) return;
      if (_cancelRequested) {
        _markCancelled(assistantMessage);
        return;
      }

      final retriever = await _ensureKnowledgeRetriever();
      if (_disposed) return;
      if (_cancelRequested) {
        _markCancelled(assistantMessage);
        return;
      }
      final reader = _ensureCoreReader();
      final verifier = reader == null ? null : _ensureVerificationEngine();
      final provider = _buildLocalProvider();
      if (_cancelRequested) {
        _markCancelled(assistantMessage);
        return;
      }
      final orchestrator = RequestOrchestrator(
        coreReader: reader,
        verificationEngine: verifier,
        knowledgeRetriever: retriever,
        modelProvider: provider,
        privacyGate: _gate,
      );
      _activeOrchestrator = orchestrator;
      ConfidenceLabel? confidence;
      try {
        await for (final event in orchestrator.run(
          AssistantRequest(
            text: text,
            requestId: requestId,
            sessionId: sessionId,
            locale: locale,
            context: context,
            options: {'offline': true, ...options},
          ),
        )) {
          if (_disposed) break;
          switch (event) {
            case CoreCardEvent():
              assistantMessage.coreCard = event.card;
              assistantMessage.coreResult = event.read.rawResult;
              notifyListeners();
            case SourcesEvent():
              assistantMessage.citations = event.citations;
              notifyListeners();
            case ModelTextDeltaEvent():
              assistantMessage.text += event.delta;
              notifyListeners();
            case VerificationEvent():
              assistantMessage.verification = event.verification;
              assistantMessage.verificationMismatch = event.mismatch;
              assistantMessage.correctionText = event.correctedText;
              if (event.mismatch &&
                  event.correctedText != null &&
                  event.correctedText!.trim().isNotEmpty) {
                assistantMessage.text = event.correctedText!;
              }
              notifyListeners();
            case ConfidenceEvent():
              confidence = event.decision.label;
              assistantMessage.confidence = confidence;
              notifyListeners();
            case OrchestratorResponseEvent():
              final response = event.response;
              assistantMessage.status = response.status;
              assistantMessage.text = response.text;
              assistantMessage.coreCard ??= response.core;
              assistantMessage.verification = response.verification;
              assistantMessage.verificationMismatch =
                  response.verification?.status ==
                      VerificationStatus.mismatch ||
                  assistantMessage.verificationMismatch;
              assistantMessage.confidence = confidence ?? assistantMessage.confidence;
              assistantMessage.citations = response.citations;
              assistantMessage.warnings = response.warnings;
              assistantMessage.errorCode = _errorKeyFor(response);
              assistantMessage.requestId = response.requestId;
              notifyListeners();
            default:
              break;
          }
        }
      } catch (error) {
        assistantMessage.status = AssistantStatus.error;
        assistantMessage.errorCode = error is LlmException
            ? error.code
            : error is ModelProviderException
            ? _errorKeyForCode(error.code)
            : I18nKeys.assistant_err_internal;
        debugPrint('Infinit assistant: turn failed: $error');
      } finally {
        if (identical(_activeOrchestrator, orchestrator)) {
          _activeOrchestrator = null;
        }
      }
    } finally {
      _activeOrchestrator = null;
      final message = assistant;
      if (message != null) {
        message.status ??= AssistantStatus.error;
        message.streaming = false;
        if (!_disposed) notifyListeners();
        if (_persistence != null &&
            _privacy.storeHistoryEnabled &&
            sessionId != null &&
            assistantId != null) {
          final verification = message.verification;
          try {
            await _persistence.saveTurnEnd(
              sessionId: sessionId,
              messageId: assistantId,
              content: message.text,
              createdAt: message.createdAt.toIso8601String(),
              metadata: message.toMetadata(),
              requestId: requestId,
              verification: verification?.toJson(),
              verificationStatusIndex: verification?.status.index,
              evidenceComplete: verification?.isVerified,
              confidenceLabelIndex: message.confidence?.index,
            );
          } catch (error) {
            debugPrint(
              'Infinit assistant: assistant message save failed: $error',
            );
          }
        }
      }
      _busy = false;
      _cancelRequested = false;
      if (!_disposed) notifyListeners();
    }
  }

  void _markCancelled(AssistantChatMessage assistant) {
    assistant.status = AssistantStatus.error;
    assistant.errorCode = LlmException.cancelled;
    assistant.warnings = const ['CANCELLED'];
    if (!_disposed) notifyListeners();
  }

  Future<void> cancel() async {
    _cancelRequested = true;
    try {
      await _activeOrchestrator?.cancel();
    } catch (_) {}
  }

  static String? _errorKeyFor(AssistantResponse response) {
    final error = response.error;
    if (error == null) {
      if (response.warnings.contains('CANCELLED')) {
        return LlmException.cancelled;
      }
      return null;
    }
    if (error.code.toUpperCase() == AssistantErrorCode.modelUnavailable &&
        response.status != AssistantStatus.error) {
      return null;
    }
    return _errorKeyForCode(error.code);
  }

  static String? _errorKeyForCode(String code) {
    switch (code.toUpperCase()) {
      case AssistantErrorCode.cancelled:
        return LlmException.cancelled;
      case AssistantErrorCode.timeout:
      case AssistantErrorCode.coreTimeout:
        return LlmException.timeout;
      case AssistantErrorCode.coreError:
        return I18nKeys.assistant_err_core_unavailable;
      case AssistantErrorCode.modelUnavailable:
        return I18nKeys.assistant_warning_model_unavailable;
      case AssistantErrorCode.contextFull:
      case 'CONTEXT_OVERFLOW':
      case 'ASSISTANT.ERR.CONTEXT_FULL':
        return LlmException.contextFull;
      case AssistantErrorCode.internal:
        return LlmException.internal;
      case 'OUT_OF_MEMORY':
        return LlmException.outOfMemory;
      default:
        return null;
    }
  }

  @override
  void dispose() {
    _disposed = true;
    unawaited(_activeOrchestrator?.cancel());
    final bridge = _ownedBridge;
    _ownedBridge = null;
    if (bridge != null) unawaited(bridge.dispose().catchError((_) {}));
    final store = _ownedKnowledgeStore;
    _ownedKnowledgeStore = null;
    if (store != null) {
      try {
        store.close();
      } catch (_) {}
    }
    super.dispose();
  }
}
