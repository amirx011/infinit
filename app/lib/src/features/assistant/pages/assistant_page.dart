import 'dart:async';
import 'dart:io';

import 'package:flutter/material.dart';

import '../../../../app/shell/app_state.dart';
import '../../../shared/i18n/l10n.dart';
import '../../../shared/ui/design.dart';
import '../../../shared/ui/theme.dart';
import '../../../shared/widgets/widgets.dart';
import '../catalog/model_catalog.dart';
import '../data/assistant_chat_controller.dart';
import '../data/assistant_engine_controller.dart';
import '../data/gguf_inspector.dart';
import '../data/llm_engine.dart';
import '../data/model_downloader.dart';
import '../data/model_memory_lifecycle.dart';
import '../knowledge/knowledge_retriever.dart';
import '../model/model_provider.dart';
import '../widgets/assistant_message_tile.dart';
import '../widgets/assistant_model_settings_sheet.dart';
import 'model_manager_page.dart';

/// Context carried when a solved result asks the assistant for an explanation.
class AssistantSeed {
  const AssistantSeed({
    required this.problem,
    this.steps = const [],
    this.result = '',
    this.fields = const {},
    this.workbench = '',
    this.typeLabel = '',
  });

  final String problem;
  final List<String> steps;
  final String result;
  final Map<String, String> fields;
  final String workbench;
  final String typeLabel;

  Map<String, dynamic> toContext() => <String, dynamic>{
    'problem': problem,
    if (steps.isNotEmpty) 'steps': steps,
    if (result.isNotEmpty) 'exact_result': result,
    if (fields.isNotEmpty) 'fields': fields,
    if (workbench.isNotEmpty) 'workbench': workbench,
    if (typeLabel.isNotEmpty) 'result_type': typeLabel,
  };
}

/// Local reasoning assistant: the deterministic C++ core computes, verifies
/// and cites first; a loaded local model only streams the explanation.
class AssistantPage extends StatefulWidget {
  const AssistantPage({
    super.key,
    required this.l10n,
    this.controller,
    this.engine,
    this.coreBridge,
    this.storage,
    this.catalog = kModelCatalog,
    this.activeModelId,
    this.ggufInspector,
    this.llmThreads = 0,
    this.llmMaxCtx = 4096,
    this.hfHost,
    this.hfToken,
    this.notebookEnv = const {},
    this.notebookEnvProvider,
    this.contextProvider,
    this.seed,
    this.maxSteps = 6,
    this.embedded = false,
    this.onActiveModelChanged,
    this.onHfHostChanged,
    this.onHfTokenChanged,
    this.autoIdleUnload = false,
    this.chatController,
    this.stateDirectory,
    this.knowledgeRetrieverLoader,
    this.modelProvider,
  });

  final L10n l10n;

  /// Shared app-level engine controller. When omitted (widget tests), the page
  /// creates and owns its own controller around [engine].
  final AssistantEngineController? controller;

  /// Injected runtime for tests; production creates an [FfiLlmEngine].
  final LlmEngine? engine;

  /// Retained for constructor compatibility; the deterministic orchestrator
  /// talks to the C++ core through [CoreBridge], not a legacy tool dispatcher.
  final Object? coreBridge;
  final ModelStorage? storage;
  final List<ModelSpec> catalog;
  final String? activeModelId;
  final GgufInspector? ggufInspector;
  final int llmThreads;
  final int llmMaxCtx;
  final String? hfHost;
  final String? hfToken;
  final Map<String, dynamic> notebookEnv;
  final Map<String, dynamic> Function()? notebookEnvProvider;

  /// Lightweight description of the page the reader is currently on.
  final Map<String, dynamic> Function()? contextProvider;
  final AssistantSeed? seed;
  final int maxSteps;

  /// When true the page is hosted inside the global assistant panel and omits
  /// the standalone page title.
  final bool embedded;
  final Future<void> Function(String? id)? onActiveModelChanged;
  final Future<void> Function(String host)? onHfHostChanged;
  final Future<void> Function(String token)? onHfTokenChanged;

  /// When true a finished turn arms the controller's idle unload timer.
  final bool autoIdleUnload;

  /// Optional injected conversation controller (tests / embedding).
  final AssistantChatController? chatController;
  final Directory? stateDirectory;
  final Future<KnowledgeRetriever?> Function()? knowledgeRetrieverLoader;
  final ModelProvider? modelProvider;

  @override
  State<AssistantPage> createState() => _AssistantPageState();
}

class _AssistantPageState extends State<AssistantPage> {
  final _input = TextEditingController();
  AssistantEngineController? _controller;
  AssistantChatController? _chat;
  ModelMemoryLifecycle? _lifecycle;
  bool _ownsController = false;
  bool _ownsChat = false;
  bool _seedDispatched = false;
  String? _activeModelId;

  L10n get _l => widget.l10n;

  @override
  void initState() {
    super.initState();
    _activeModelId = widget.activeModelId;
    _bindController();
    unawaited(_detectProfile());
    unawaited(_initializeSelection());
  }

  void _bindController() {
    final controller =
        widget.controller ??
        AssistantEngineController(
          engine: widget.engine,
          storage: widget.storage,
          catalog: widget.catalog,
          ggufInspector: widget.ggufInspector,
        );
    _ownsController = widget.controller == null;
    _controller = controller;
    controller.addListener(_onControllerChanged);
    _configureController();
    if (_ownsController) {
      _lifecycle = ModelMemoryLifecycle(controller: controller);
    }
    _bindChat();
  }

  void _bindChat() {
    final controller = _controller!;
    final provided = widget.chatController;
    if (provided != null) {
      _chat = provided;
      _ownsChat = false;
    } else {
      final stateDir = widget.stateDirectory ?? widget.storage?.root.parent;
      _chat = AssistantChatController(
        engineController: controller,
        stateDirectory: stateDir,
        knowledgeDirectory: stateDir == null
            ? null
            : Directory('${stateDir.path}${Platform.pathSeparator}knowledge'),
        knowledgeRetrieverLoader: widget.knowledgeRetrieverLoader,
        modelProvider: widget.modelProvider,
        locale: _l.code,
      );
      _ownsChat = true;
    }
    _chat!.addListener(_onChatChanged);
  }

  void _stopChat() {
    _chat?.removeListener(_onChatChanged);
    if (_ownsChat) _chat?.dispose();
    _chat = null;
  }

  void _configureController() {
    _controller!.configure(
      activeModelId: _activeModelId,
      storage: widget.storage,
      catalog: widget.catalog,
      ggufInspector: widget.ggufInspector,
      llmThreads: widget.llmThreads,
      llmMaxCtx: widget.llmMaxCtx,
    );
  }

  Future<void> _detectProfile() async {
    final controller = _controller;
    if (controller == null) return;
    final profile = await controller.detectResourceProfile();
    if (!mounted || controller != _controller) return;
    _lifecycle?.setProfile(profile);
  }

  Future<void> _initializeSelection() async {
    final controller = _controller;
    if (controller == null) return;
    await controller.resolveSelection();
    if (!mounted || controller != _controller) return;
    _scheduleSeedIfReady();
  }

  @override
  void didUpdateWidget(covariant AssistantPage oldWidget) {
    super.didUpdateWidget(oldWidget);
    if (oldWidget.controller != widget.controller ||
        oldWidget.chatController != widget.chatController) {
      _stopChat();
      _lifecycle?.dispose();
      _lifecycle = null;
      _controller?.removeListener(_onControllerChanged);
      if (_ownsController) _controller?.dispose();
      _activeModelId = widget.activeModelId;
      _bindController();
      unawaited(_detectProfile());
      unawaited(_initializeSelection());
      return;
    }
    _configureController();
    if (oldWidget.activeModelId != widget.activeModelId) {
      _activeModelId = widget.activeModelId;
      final wasLoaded = _controller!.isLoaded;
      unawaited(_refreshSelection(reloadIfLoaded: wasLoaded));
    }
    if (oldWidget.seed != widget.seed) {
      _seedDispatched = false;
      _scheduleSeedIfReady();
    }
  }

  void _onControllerChanged() {
    if (!mounted) return;
    setState(() {});
    _scheduleSeedIfReady();
  }

  void _onChatChanged() {
    if (!mounted) return;
    setState(() {});
  }

  void _scheduleSeedIfReady() {
    final seed = widget.seed;
    final controller = _controller;
    final chat = _chat;
    if (seed == null ||
        _seedDispatched ||
        chat == null ||
        chat.busy ||
        controller == null ||
        !controller.isLoaded) {
      return;
    }
    _seedDispatched = true;
    WidgetsBinding.instance.addPostFrameCallback((_) {
      if (!mounted || chat.busy) return;
      if (!_controller!.isLoaded) return;
      unawaited(
        _sendText(_seedPrompt(seed), explicitContext: _seedContext(seed)),
      );
    });
  }

  Future<void> _refreshSelection({required bool reloadIfLoaded}) async {
    final controller = _controller;
    if (controller == null) return;
    _configureController();
    await controller.resolveSelection();
    if (!mounted || controller != _controller) return;
    if (reloadIfLoaded && controller.isLoaded) {
      await _loadModel();
    } else if (mounted) {
      setState(() {});
    }
  }

  String _seedPrompt(AssistantSeed seed) {
    final buffer = StringBuffer()..writeln(_l.t('assistant.seed.intro'));
    buffer.writeln(_l.t('assistant.seed.problem', {'problem': seed.problem}));
    if (seed.result.trim().isNotEmpty) {
      buffer.writeln(_l.t('assistant.seed.result', {'result': seed.result}));
    }
    if (seed.steps.isNotEmpty) {
      buffer.writeln(_l.t('assistant.seed.steps_title'));
      for (var i = 0; i < seed.steps.length; i++) {
        buffer.writeln('${i + 1}. ${seed.steps[i]}');
      }
    }
    return buffer.toString().trim();
  }

  Map<String, dynamic>? _seedContext(AssistantSeed seed) {
    final out = seed.toContext();
    return out.isEmpty ? null : out;
  }

  Map<String, dynamic> _activeEnv() {
    final provided = widget.notebookEnvProvider?.call();
    if (provided == null) return Map<String, dynamic>.from(widget.notebookEnv);
    if (widget.notebookEnv.isEmpty) return provided;
    final out = <String, dynamic>{...widget.notebookEnv, ...provided};
    final baseVars = widget.notebookEnv['variables'];
    final extraVars = provided['variables'];
    if (baseVars is Map || extraVars is Map) {
      out['variables'] = <String, dynamic>{
        if (baseVars is Map)
          for (final entry in baseVars.entries) '${entry.key}': entry.value,
        if (extraVars is Map)
          for (final entry in extraVars.entries) '${entry.key}': entry.value,
      };
    }
    final baseFns = widget.notebookEnv['functions'];
    final extraFns = provided['functions'];
    if (baseFns is Map || extraFns is Map) {
      out['functions'] = <String, dynamic>{
        if (baseFns is Map)
          for (final entry in baseFns.entries) '${entry.key}': entry.value,
        if (extraFns is Map)
          for (final entry in extraFns.entries) '${entry.key}': entry.value,
      };
    }
    return out;
  }

  Map<String, dynamic> _turnContext({Map<String, dynamic>? explicitContext}) {
    final context = <String, dynamic>{};
    final explicit = explicitContext ?? _explicitSeedContext();
    if (explicit != null) context.addAll(explicit);
    final page = widget.contextProvider?.call();
    if (page != null && page.isNotEmpty) context.addAll(page);
    final env = _activeEnv();
    if (env.isNotEmpty) context['notebook_env'] = env;
    return context;
  }

  Map<String, dynamic>? _explicitSeedContext() {
    final seed = widget.seed;
    if (seed == null) return null;
    final out = seed.toContext();
    return out.isEmpty ? null : out;
  }

  Future<void> _send() async {
    final text = _input.text.trim();
    if (text.isEmpty) return;
    _input.clear();
    await _sendText(text);
  }

  Future<void> _sendText(
    String text, {
    Map<String, dynamic>? explicitContext,
  }) async {
    final chat = _chat;
    if (chat == null || chat.busy || text.trim().isEmpty) return;
    try {
      await chat.send(
        text,
        context: _turnContext(explicitContext: explicitContext),
      );
    } finally {
      if (widget.autoIdleUnload) _controller?.scheduleIdleUnload();
    }
  }

  Future<void> _cancel() async {
    await _chat?.cancel();
  }

  Future<void> _loadModel() async {
    final controller = _controller;
    if (controller == null) return;
    await controller.loadActiveModel();
    if (!mounted || controller != _controller) return;
    if (!controller.loadConfirmationRequired) return;
    final profile = controller.resourceProfile;
    final confirmed = await showDialog<bool>(
      context: context,
      builder: (context) => AlertDialog(
        title: Text(_l.t('assistant.models.ram_warning_title')),
        content: Text(
          _l.t('assistant.models.ram_warning_message', {
            'required': '${controller.selectedMinRamMb}',
            'available': '${profile.availableRamMb}',
          }),
        ),
        actions: [
          TextButton(
            onPressed: () => Navigator.of(context).pop(false),
            child: Text(_l.t('assistant.models.cancel')),
          ),
          FilledButton(
            key: const ValueKey('assistant-confirm-load'),
            onPressed: () => Navigator.of(context).pop(true),
            child: Text(_l.t('assistant.models.continue_anyway')),
          ),
        ],
      ),
    );
    if (!mounted || controller != _controller) return;
    if (confirmed == true) {
      await controller.loadActiveModel(confirm: true);
    } else {
      controller.clearLoadConfirmation();
    }
  }

  Future<void> _unload() async {
    if (_chat?.busy ?? false) await _cancel();
    await _controller?.unloadModel();
  }

  Future<void> _openManager() async {
    final controller = _controller;
    if (controller == null) return;
    await showModelManagerPage(
      context,
      l10n: _l,
      catalog: widget.catalog,
      storage: widget.storage ?? controller.resolvedStorage,
      activeModelId: controller.selectedModelId ?? _activeModelId,
      onActiveModelChanged: (id) async {
        final wasLoaded = controller.isLoaded;
        await widget.onActiveModelChanged?.call(id);
        if (!mounted || controller != _controller) return;
        _activeModelId = id;
        await _refreshSelection(reloadIfLoaded: wasLoaded);
      },
      hfHost: widget.hfHost,
      hfToken: widget.hfToken,
      onHfHostChanged: widget.onHfHostChanged,
      onHfTokenChanged: widget.onHfTokenChanged,
    );
    if (!mounted || controller != _controller) return;
    await controller.resolveSelection();
  }

  @override
  void dispose() {
    _stopChat();
    _lifecycle?.dispose();
    _controller?.removeListener(_onControllerChanged);
    if (_ownsController) _controller?.dispose();
    _controller = null;
    _input.dispose();
    super.dispose();
  }

  @override
  Widget build(BuildContext context) {
    final settings = SettingsScope.maybeOf(context);
    return LayoutBuilder(
      builder: (context, constraints) {
        final bounded =
            constraints.hasBoundedHeight && constraints.maxHeight.isFinite;
        if (widget.embedded) {
          return _layout(context, settings: settings, bounded: bounded);
        }
        final shellTitle = ShellPageTitleScope.maybeOf(context);
        final title = PageTitle(
          icon: Icons.psychology_alt_rounded,
          title: shellTitle?.headerTitle ?? _l.t('assistant.title'),
          subtitle: _l.t('assistant.subtitle'),
        );
        if (!bounded) {
          return SingleChildScrollView(
            padding: const EdgeInsets.fromLTRB(16, 12, 16, 24),
            child: Column(
              crossAxisAlignment: CrossAxisAlignment.stretch,
              children: [
                title,
                const SizedBox(height: OdeSpace.lg),
                _layout(context, settings: settings, bounded: false),
              ],
            ),
          );
        }
        return Padding(
          padding: const EdgeInsetsDirectional.fromSTEB(16, 12, 16, 0),
          child: Column(
            crossAxisAlignment: CrossAxisAlignment.stretch,
            children: [
              title,
              const SizedBox(height: OdeSpace.lg),
              Expanded(
                child: _layout(context, settings: settings, bounded: true),
              ),
            ],
          ),
        );
      },
    );
  }

  /// Bounded layout pins the composer below a scrollable message stream; an
  /// unbounded host (a scroll view in tests or an embedded document) keeps the
  /// same children stacked without an [Expanded].
  Widget _layout(
    BuildContext context, {
    required AppSettings? settings,
    required bool bounded,
  }) {
    final controller = _controller;
    if (controller == null) {
      return const Padding(
        padding: EdgeInsets.all(16),
        child: LoadingSkeleton(lines: 4),
      );
    }
    if (!controller.selectionResolved &&
        controller.state == AssistantEngineState.unloaded) {
      return const Padding(
        padding: EdgeInsets.all(16),
        child: LoadingSkeleton(lines: 4),
      );
    }
    final c = context.colors;
    final theme = Theme.of(context).textTheme;
    final busy = _chat?.busy ?? false;
    final header = _headerWidgets(context);
    final messages = _chat?.messages ?? const <AssistantChatMessage>[];
    final messageBody = messages.isEmpty
        ? EmptyState(
            icon: Icons.psychology_alt_rounded,
            title: _l.t('assistant.empty_title'),
            message: _l.t('assistant.empty_message'),
          )
        : Column(
            crossAxisAlignment: CrossAxisAlignment.stretch,
            children: [
              for (var i = 0; i < messages.length; i++) ...[
                AssistantMessageTile(
                  message: messages[i],
                  l10n: _l,
                  streaming: busy && i == messages.length - 1,
                ),
                const SizedBox(height: OdeSpace.md),
              ],
            ],
          );
    final disabledSettings = settings != null && !settings.assistantEnabled
        ? settings
        : null;
    final settingsButton = settings == null || disabledSettings != null
        ? null
        : Align(
            alignment: AlignmentDirectional.centerEnd,
            child: OutlinedButton.icon(
              key: const ValueKey('assistant-model-settings'),
              onPressed: () => showAssistantModelSettingsSheet(
                context,
                settings: settings,
                l10n: _l,
                onManageModels: _openManager,
              ),
              icon: const Icon(Icons.tune_rounded, size: 17),
              label: Text(_l.t('ui.model_settings')),
            ),
          );
    final scrollChildren = <Widget>[
      if (disabledSettings != null) ...[
        _disabledBanner(context, disabledSettings),
        const SizedBox(height: OdeSpace.md),
      ],
      if (settingsButton != null) ...[
        settingsButton,
        const SizedBox(height: OdeSpace.md),
      ],
      ...header,
      if (header.isNotEmpty) const SizedBox(height: OdeSpace.lg),
      messageBody,
    ];
    final composer = _composer(context, busy: busy, c: c, theme: theme);
    if (!bounded) {
      return Column(
        crossAxisAlignment: CrossAxisAlignment.stretch,
        children: [
          ...scrollChildren,
          const SizedBox(height: OdeSpace.sm),
          composer,
        ],
      );
    }
    final viewInsets = MediaQuery.viewInsetsOf(context).bottom;
    return Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        Expanded(
          child: ListView(
            key: const ValueKey('assistant-message-list'),
            padding: const EdgeInsets.fromLTRB(16, 12, 16, 16),
            keyboardDismissBehavior: ScrollViewKeyboardDismissBehavior.onDrag,
            children: scrollChildren,
          ),
        ),
        SafeArea(
          top: false,
          child: Padding(
            padding: EdgeInsetsDirectional.fromSTEB(16, 8, 16, 12 + viewInsets),
            child: composer,
          ),
        ),
      ],
    );
  }

  Widget _composer(
    BuildContext context, {
    required bool busy,
    required OdeColors c,
    required TextTheme theme,
  }) {
    return SoftCard(
      padding: const EdgeInsets.fromLTRB(14, 12, 14, 12),
      color: c.cardAlt,
      elevated: false,
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.stretch,
        children: [
          TextField(
            key: const ValueKey('assistant-input'),
            controller: _input,
            enabled: !busy,
            minLines: 1,
            maxLines: 4,
            textInputAction: TextInputAction.send,
            onSubmitted: (_) => busy ? null : unawaited(_send()),
            decoration: InputDecoration(
              hintText: _l.t('assistant.input_hint'),
              border: InputBorder.none,
              isDense: true,
            ),
          ),
          const SizedBox(height: OdeSpace.sm),
          Row(
            children: [
              Expanded(
                child: Text(
                  busy
                      ? _l.t('assistant.thinking')
                      : _l.t('assistant.exact_core_note'),
                  style: theme.bodySmall,
                ),
              ),
              const SizedBox(width: OdeSpace.sm),
              if (busy)
                FilledButton.tonalIcon(
                  key: const ValueKey('assistant-cancel'),
                  onPressed: _cancel,
                  icon: const Icon(Icons.stop_rounded, size: 18),
                  label: Text(_l.t('assistant.cancel')),
                )
              else
                FilledButton.icon(
                  key: const ValueKey('assistant-send'),
                  onPressed: _send,
                  icon: const Icon(Icons.send_rounded, size: 18),
                  label: Text(_l.t('assistant.send')),
                ),
            ],
          ),
        ],
      ),
    );
  }

  List<Widget> _headerWidgets(BuildContext context) {
    final c = context.colors;
    final theme = Theme.of(context).textTheme;
    final controller = _controller!;
    final managerButton = OutlinedButton.icon(
      key: const ValueKey('assistant-manage-models'),
      onPressed: _openManager,
      icon: const Icon(Icons.memory_rounded, size: 18),
      label: Text(_l.t('assistant.models.manage')),
    );

    final header = <Widget>[];
    if (controller.state == AssistantEngineState.error) {
      header.add(
        EmptyState(
          icon: Icons.error_outline_rounded,
          title: _l.t('assistant.load_error_title'),
          message: _l.t(controller.errorCode ?? LlmException.modelLoad),
          action: Wrap(
            spacing: OdeSpace.sm,
            runSpacing: OdeSpace.sm,
            alignment: WrapAlignment.center,
            children: [
              FilledButton.icon(
                key: const ValueKey('assistant-retry-load'),
                onPressed: _loadModel,
                icon: const Icon(Icons.refresh_rounded, size: 18),
                label: Text(_l.t('assistant.retry')),
              ),
              managerButton,
            ],
          ),
        ),
      );
    } else if (controller.state == AssistantEngineState.loading) {
      header.add(
        _loadStatusCard(
          context,
          title: controller.selectedName,
          message: _l.t('assistant.loading_model'),
          trailing: const SizedBox(
            width: 18,
            height: 18,
            child: CircularProgressIndicator(strokeWidth: 2),
          ),
        ),
      );
    } else if (controller.state == AssistantEngineState.unloaded) {
      final selectedId = controller.selectedModelId;
      if (selectedId == null ||
          selectedId.isEmpty ||
          !controller.selectedAvailable) {
        header.add(
          _offlineBanner(
            context,
            key: const ValueKey('assistant-unloaded-banner'),
            title: _l.t('assistant.no_model_title'),
            message: _l.t('assistant.no_model_message'),
            note: _l.t('assistant.offline_core_docs_note'),
            actions: [
              FilledButton.icon(
                key: const ValueKey('assistant-open-model-manager'),
                onPressed: _openManager,
                icon: const Icon(Icons.download_rounded, size: 18),
                label: Text(_l.t('assistant.open_model_manager')),
              ),
            ],
          ),
        );
      } else {
        final ramMb = controller.selectedMinRamMb;
        header.add(
          _offlineBanner(
            context,
            key: const ValueKey('assistant-load-card'),
            icon: Icons.memory_rounded,
            title: controller.selectedName,
            message: ramMb > 0
                ? _l.t('assistant.model_ram_requirement', {'mb': '$ramMb'})
                : _l.t('assistant.model_load_hint'),
            note: _l.t('assistant.offline_core_docs_note'),
            actions: [
              FilledButton.icon(
                key: const ValueKey('assistant-load-model'),
                onPressed: _loadModel,
                icon: const Icon(Icons.play_arrow_rounded, size: 18),
                label: Text(_l.t('assistant.load_model')),
              ),
              managerButton,
            ],
          ),
        );
      }
    } else {
      final loaded = controller.loaded;
      final modelLabel =
          controller.loadedSpec?.name ??
          loaded?.modelId ??
          controller.selectedName;
      header.add(
        Wrap(
          spacing: OdeSpace.sm,
          runSpacing: OdeSpace.sm,
          crossAxisAlignment: WrapCrossAlignment.center,
          children: [
            if (modelLabel.isNotEmpty)
              TypeBadge(modelLabel, icon: Icons.check_circle_outline_rounded),
            OutlinedButton.icon(
              key: const ValueKey('assistant-unload'),
              onPressed: () => unawaited(_unload()),
              icon: const Icon(Icons.eject_rounded, size: 18),
              label: Text(_l.t('assistant.unload_free_ram')),
            ),
            managerButton,
          ],
        ),
      );
      if (controller.inspectionWarning != null &&
          controller.inspectionWarning!.isNotEmpty) {
        header.add(const SizedBox(height: OdeSpace.sm));
        header.add(
          Text(
            _l.t('assistant.inspect_warning'),
            style: theme.bodySmall?.copyWith(color: c.warning),
          ),
        );
      }
    }

    return header;
  }

  Widget _disabledBanner(BuildContext context, AppSettings settings) {
    final c = context.colors;
    final theme = Theme.of(context).textTheme;
    return SoftCard(
      key: const ValueKey('assistant-disabled-banner'),
      padding: const EdgeInsets.fromLTRB(14, 12, 14, 12),
      color: c.cardAlt,
      elevated: false,
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          Row(
            crossAxisAlignment: CrossAxisAlignment.start,
            children: [
              Icon(Icons.power_settings_new_rounded, color: c.accent, size: 20),
              const SizedBox(width: OdeSpace.sm),
              Expanded(
                child: Column(
                  crossAxisAlignment: CrossAxisAlignment.start,
                  children: [
                    Text(
                      _l.t('assistant.disabled.title'),
                      style: theme.titleSmall?.copyWith(
                        fontWeight: FontWeight.w700,
                      ),
                    ),
                    const SizedBox(height: 2),
                    Text(
                      _l.t('assistant.enable.subtitle'),
                      style: theme.bodySmall,
                    ),
                  ],
                ),
              ),
            ],
          ),
          const SizedBox(height: OdeSpace.sm),
          Wrap(
            spacing: OdeSpace.sm,
            runSpacing: OdeSpace.sm,
            children: [
              FilledButton.icon(
                key: const ValueKey('assistant-enable'),
                onPressed: () => unawaited(settings.setAssistantEnabled(true)),
                icon: const Icon(Icons.power_settings_new_rounded, size: 18),
                label: Text(_l.t('assistant.disabled.enable')),
              ),
              OutlinedButton.icon(
                key: const ValueKey('assistant-model-settings'),
                onPressed: () => showAssistantModelSettingsSheet(
                  context,
                  settings: settings,
                  l10n: _l,
                  onManageModels: _openManager,
                ),
                icon: const Icon(Icons.tune_rounded, size: 17),
                label: Text(_l.t('ui.model_settings')),
              ),
            ],
          ),
        ],
      ),
    );
  }

  Widget _offlineBanner(
    BuildContext context, {
    required Key key,
    required String title,
    required String message,
    required String note,
    required List<Widget> actions,
    IconData icon = Icons.psychology_alt_rounded,
  }) {
    final c = context.colors;
    final theme = Theme.of(context).textTheme;
    return SoftCard(
      key: key,
      padding: const EdgeInsets.fromLTRB(14, 12, 14, 12),
      color: c.cardAlt,
      elevated: false,
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          Row(
            crossAxisAlignment: CrossAxisAlignment.start,
            children: [
              Icon(icon, color: c.accent, size: 20),
              const SizedBox(width: OdeSpace.sm),
              Expanded(
                child: Column(
                  crossAxisAlignment: CrossAxisAlignment.start,
                  children: [
                    Text(
                      title,
                      style: theme.titleSmall?.copyWith(
                        fontWeight: FontWeight.w700,
                      ),
                    ),
                    const SizedBox(height: 2),
                    Text(message, style: theme.bodySmall),
                    const SizedBox(height: 4),
                    Text(
                      note,
                      style: theme.bodySmall?.copyWith(
                        color: c.accent,
                        fontWeight: FontWeight.w600,
                      ),
                    ),
                  ],
                ),
              ),
            ],
          ),
          if (actions.isNotEmpty) ...[
            const SizedBox(height: OdeSpace.sm),
            Wrap(
              spacing: OdeSpace.sm,
              runSpacing: OdeSpace.sm,
              children: actions,
            ),
          ],
        ],
      ),
    );
  }

  Widget _loadStatusCard(
    BuildContext context, {
    required String title,
    required String message,
    Widget? trailing,
    List<Widget> actions = const [],
  }) {
    final c = context.colors;
    final theme = Theme.of(context).textTheme;
    return SoftCard(
      key: const ValueKey('assistant-load-card'),
      color: c.cardAlt,
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          Row(
            crossAxisAlignment: CrossAxisAlignment.start,
            children: [
              Icon(Icons.memory_rounded, color: c.accent),
              const SizedBox(width: OdeSpace.sm),
              Expanded(
                child: Column(
                  crossAxisAlignment: CrossAxisAlignment.start,
                  children: [
                    Text(
                      title.isEmpty ? _l.t('assistant.title') : title,
                      style: theme.titleMedium?.copyWith(
                        fontWeight: FontWeight.w700,
                      ),
                    ),
                    const SizedBox(height: 4),
                    Text(message, style: theme.bodySmall),
                  ],
                ),
              ),
              if (trailing != null) ...[
                const SizedBox(width: OdeSpace.sm),
                trailing,
              ],
            ],
          ),
          if (actions.isNotEmpty) ...[
            const SizedBox(height: OdeSpace.md),
            Wrap(
              spacing: OdeSpace.sm,
              runSpacing: OdeSpace.sm,
              children: actions,
            ),
          ],
        ],
      ),
    );
  }
}
