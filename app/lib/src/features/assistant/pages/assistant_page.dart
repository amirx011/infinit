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
import 'package:infinit/src/shared/i18n/i18n_keys.g.dart';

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
    this.onPanelClose,
    this.onPanelExpand,
    this.panelExpanded = false,
    this.panelDocked = false,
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

  /// Host panel controls. Present only while embedded in the docked/overlay
  /// assistant panel; standalone pages leave them null.
  final VoidCallback? onPanelClose;
  final VoidCallback? onPanelExpand;
  final bool panelExpanded;
  final bool panelDocked;

  @override
  State<AssistantPage> createState() => _AssistantPageState();
}

class _AssistantPageState extends State<AssistantPage> {
  final _input = TextEditingController();
  final _composerFocus = FocusNode();
  bool _composerFocused = false;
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
    _composerFocus.addListener(_onComposerFocusChanged);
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
    final seedChanged = oldWidget.seed != widget.seed;
    if (oldWidget.controller != widget.controller ||
        oldWidget.chatController != widget.chatController) {
      _stopChat();
      _lifecycle?.dispose();
      _lifecycle = null;
      _controller?.removeListener(_onControllerChanged);
      if (_ownsController) _controller?.dispose();
      _activeModelId = widget.activeModelId;
      if (seedChanged) _seedDispatched = false;
      _bindController();
      unawaited(_detectProfile());
      unawaited(_initializeSelection());
      return;
    }
    _configureController();
    if (oldWidget.activeModelId != widget.activeModelId) {
      _activeModelId = widget.activeModelId;
      final wasLoaded = _controller!.isLoaded || _controller!.isLoading;
      unawaited(_refreshSelection(reloadIfLoaded: wasLoaded));
    }
    if (seedChanged) {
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
    _scheduleSeedIfReady();
  }

  void _onComposerFocusChanged() {
    if (!mounted) return;
    final focused = _composerFocus.hasFocus;
    if (focused != _composerFocused) {
      setState(() => _composerFocused = focused);
    }
  }

  Future<void> _startNewChat() async {
    final chat = _chat;
    if (chat == null || chat.busy) return;
    _input.clear();
    await chat.startNewConversation();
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
    WidgetsBinding.instance.addPostFrameCallback((_) {
      if (!mounted || _seedDispatched) return;
      if (seed != widget.seed) {
        _scheduleSeedIfReady();
        return;
      }
      if (controller != _controller || chat != _chat) {
        _scheduleSeedIfReady();
        return;
      }
      if (chat.busy || !controller.isLoaded) return;
      _seedDispatched = true;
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
    final buffer = StringBuffer()..writeln(_l.t(I18nKeys.assistant_seed_intro));
    buffer.writeln(_l.t(I18nKeys.assistant_seed_problem, {'problem': seed.problem}));
    if (seed.result.trim().isNotEmpty) {
      buffer.writeln(_l.t(I18nKeys.assistant_seed_result, {'result': seed.result}));
    }
    if (seed.steps.isNotEmpty) {
      buffer.writeln(_l.t(I18nKeys.assistant_seed_steps_title));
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
        title: Text(_l.t(I18nKeys.assistant_models_ram_warning_title)),
        content: Text(
          _l.t(I18nKeys.assistant_models_ram_warning_message, {
            'required': '${controller.selectedMinRamMb}',
            'available': '${profile.availableRamMb}',
          }),
        ),
        actions: [
          TextButton(
            onPressed: () => Navigator.of(context).pop(false),
            child: Text(_l.t(I18nKeys.assistant_models_cancel)),
          ),
          FilledButton(
            key: const ValueKey('assistant-confirm-load'),
            onPressed: () => Navigator.of(context).pop(true),
            child: Text(_l.t(I18nKeys.assistant_models_continue_anyway)),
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

  Future<void> _selectModel(String? id) async {
    final controller = _controller;
    if (controller == null) return;
    final normalized = id == null || id.trim().isEmpty ? null : id.trim();
    final wasLoaded = controller.isLoaded || controller.isLoading;
    if (controller.selectedModelId == normalized) return;
    _activeModelId = normalized;
    await widget.onActiveModelChanged?.call(normalized);
    if (!mounted || controller != _controller) return;
    _configureController();
    await controller.selectModel(normalized);
    if (!mounted || controller != _controller) return;
    if (wasLoaded) await _loadModel();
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
        final wasLoaded = controller.isLoaded || controller.isLoading;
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
    _composerFocus.removeListener(_onComposerFocusChanged);
    _composerFocus.dispose();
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
        return _layout(context, settings: settings, bounded: bounded);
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
    final c = context.colors;
    final busy = _chat?.busy ?? false;
    final disabledSettings = settings != null && !settings.assistantEnabled
        ? settings
        : null;
    final appHeader = _AssistantHeader(
      l10n: _l,
      controller: controller,
      contextTitle: _contextTitle(),
      onOpenSettings: settings == null || disabledSettings != null
          ? null
          : () => showAssistantModelSettingsSheet(
              context,
              settings: settings,
              l10n: _l,
              onManageModels: _openManager,
            ),
      onNewChat: _chat == null ? null : _startNewChat,
      newChatEnabled: !busy && (_chat?.initialized ?? false),
      onClose: widget.onPanelClose,
      onExpand: widget.onPanelExpand,
      expanded: widget.panelExpanded,
      docked: widget.panelDocked,
    );
    if (!controller.selectionResolved &&
        controller.state == AssistantEngineState.unloaded) {
      const skeleton = Padding(
        padding: EdgeInsets.all(16),
        child: LoadingSkeleton(lines: 4),
      );
      if (!bounded) {
        return Column(
          crossAxisAlignment: CrossAxisAlignment.stretch,
          children: [appHeader, skeleton],
        );
      }
      return Column(
        crossAxisAlignment: CrossAxisAlignment.stretch,
        children: [
          appHeader,
          const Expanded(child: SingleChildScrollView(child: skeleton)),
        ],
      );
    }
    final header = _headerWidgets(context);
    final messages = _chat?.messages ?? const <AssistantChatMessage>[];
    final messageBody = messages.isEmpty
        ? _emptyState(context)
        : Column(
            crossAxisAlignment: CrossAxisAlignment.stretch,
            children: [
              for (var i = 0; i < messages.length; i++) ...[
                AssistantMessageTile(
                  message: messages[i],
                  l10n: _l,
                  streaming: busy && i == messages.length - 1,
                ),
                if (i < messages.length - 1)
                  const SizedBox(height: OdeSpace.lg),
              ],
            ],
          );
    final scrollChildren = <Widget>[
      if (disabledSettings != null) ...[
        _disabledBanner(context, disabledSettings),
        const SizedBox(height: OdeSpace.md),
      ],
      ...header,
      if (header.isNotEmpty) const SizedBox(height: OdeSpace.lg),
      messageBody,
    ];
    final composer = _composer(context, busy: busy, c: c);
    if (!bounded) {
      return Column(
        crossAxisAlignment: CrossAxisAlignment.stretch,
        children: [
          appHeader,
          Padding(
            padding: const EdgeInsetsDirectional.fromSTEB(16, 12, 16, 0),
            child: Column(
              crossAxisAlignment: CrossAxisAlignment.stretch,
              children: [
                ...scrollChildren,
                const SizedBox(height: OdeSpace.md),
                composer,
              ],
            ),
          ),
        ],
      );
    }
    final viewInsets = MediaQuery.viewInsetsOf(context).bottom;
    return Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        appHeader,
        Expanded(
          child: ListView(
            key: const ValueKey('assistant-message-list'),
            padding: const EdgeInsets.fromLTRB(16, 14, 16, 16),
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

  String _contextTitle() {
    final context = widget.contextProvider?.call() ?? const {};
    final title = context['title'] ?? context['page'];
    return title == null ? '' : '$title';
  }

  List<String> _starterPrompts() {
    final context = widget.contextProvider?.call() ?? const {};
    final picks = <String>[];
    void add(String key) {
      final value = _l.t(key);
      if (value.trim().isNotEmpty && !picks.contains(value)) picks.add(value);
    }

    final visible = '${context['visible_result'] ?? context['problem'] ?? ''}'
        .trim();
    final fields = context['fields'];
    final hasPageContext =
        visible.isNotEmpty || (fields is Map && fields.isNotEmpty);
    if (hasPageContext) add(I18nKeys.assistant_starter_visible);

    final signature = [
      context['title'],
      context['workbench'],
      context['type_label'],
      context['typeLabel'],
      context['problem'],
      context['page'],
    ].where((value) => value != null).join(' ').toLowerCase();
    bool mentions(List<String> terms) =>
        terms.any((term) => signature.contains(term));

    if (mentions([
      'deriv',
      'differenti',
      'ableitung',
      'derivad',
      'dériv',
      'производ',
    ])) {
      add(I18nKeys.assistant_starter_derivative);
    } else if (mentions(['integral', 'integrat', 'intégr', 'интеграл'])) {
      add(I18nKeys.assistant_starter_integral);
    } else if (mentions(['limit', 'grenzwert', 'límite', 'limite', 'предел'])) {
      add(I18nKeys.assistant_starter_limit);
    } else if (mentions([
      'matrix',
      'determinant',
      'matri',
      'determin',
      'матриц',
      'определит',
    ])) {
      add(I18nKeys.assistant_starter_matrix);
    } else if (mentions([
      'ode',
      'differential equation',
      'differenzialgleichung',
      'ecuación diferencial',
      'équation différentielle',
      'дифференциальн',
    ])) {
      add(I18nKeys.assistant_starter_ode);
    } else if (!hasPageContext) {
      add(I18nKeys.assistant_starter_equation);
    }

    for (final key in const [
      I18nKeys.assistant_starter_equation,
      I18nKeys.assistant_starter_matrix,
      I18nKeys.assistant_starter_limit,
      I18nKeys.assistant_starter_integral,
      I18nKeys.assistant_starter_derivative,
      I18nKeys.assistant_starter_general,
    ]) {
      if (picks.length >= 3) break;
      add(key);
    }
    return picks.take(3).toList(growable: false);
  }

  Widget _emptyState(BuildContext context) {
    final c = context.colors;
    final theme = Theme.of(context).textTheme;
    final prompts = _starterPrompts();
    return Container(
      key: const ValueKey('assistant-empty-state'),
      width: double.infinity,
      padding: const EdgeInsets.symmetric(horizontal: 20, vertical: 24),
      decoration: BoxDecoration(
        color: c.cardAlt.withValues(alpha: 0.55),
        borderRadius: BorderRadius.circular(OdeRadius.xl),
        border: Border.all(color: c.line, width: OdeBorder.hairline),
      ),
      child: Column(
        mainAxisSize: MainAxisSize.min,
        children: [
          Container(
            width: 46,
            height: 46,
            decoration: BoxDecoration(
              color: c.accentSoft.withValues(alpha: 0.75),
              borderRadius: BorderRadius.circular(OdeRadius.md),
              border: Border.all(color: c.accent.withValues(alpha: 0.22)),
            ),
            child: Icon(
              Icons.psychology_alt_rounded,
              size: 23,
              color: c.accent,
            ),
          ),
          const SizedBox(height: OdeSpace.md),
          Text(
            _l.t(I18nKeys.assistant_empty_title),
            textAlign: TextAlign.center,
            style: theme.titleMedium?.copyWith(
              fontSize: OdeType.title,
              fontWeight: FontWeight.w700,
            ),
          ),
          const SizedBox(height: OdeSpace.xs + 2),
          Text(
            _l.t(I18nKeys.assistant_empty_message),
            textAlign: TextAlign.center,
            style: theme.bodySmall,
          ),
          if (prompts.isNotEmpty) ...[
            const SizedBox(height: OdeSpace.lg),
            Text(
              _l.t(I18nKeys.assistant_starter_title),
              textAlign: TextAlign.center,
              style: theme.labelSmall?.copyWith(
                color: c.muted,
                fontWeight: FontWeight.w600,
              ),
            ),
            const SizedBox(height: OdeSpace.sm),
            Wrap(
              alignment: WrapAlignment.center,
              spacing: OdeSpace.sm,
              runSpacing: OdeSpace.sm,
              children: [
                for (var i = 0; i < prompts.length; i++)
                  _StarterPromptChip(
                    key: ValueKey('assistant-starter-$i'),
                    l10n: _l,
                    label: prompts[i],
                    onTap: (_chat?.busy ?? false)
                        ? null
                        : () => unawaited(_sendText(prompts[i])),
                  ),
              ],
            ),
          ],
        ],
      ),
    );
  }

  Widget _composer(
    BuildContext context, {
    required bool busy,
    required OdeColors c,
  }) {
    final theme = Theme.of(context).textTheme;
    final borderColor = _composerFocused
        ? c.accent.withValues(alpha: 0.68)
        : c.line;
    return AnimatedContainer(
      key: const ValueKey('assistant-composer'),
      duration: OdeMotion.of(context, OdeMotion.fast),
      curve: Curves.easeOutCubic,
      padding: const EdgeInsetsDirectional.fromSTEB(12, 8, 8, 8),
      decoration: BoxDecoration(
        color: c.card,
        borderRadius: BorderRadius.circular(OdeRadius.field),
        border: Border.all(
          color: borderColor,
          width: _composerFocused ? OdeBorder.focusRing : OdeBorder.hairline,
        ),
        boxShadow: _composerFocused
            ? [
                BoxShadow(
                  color: c.accent.withValues(alpha: 0.12),
                  blurRadius: 14,
                  offset: const Offset(0, 3),
                ),
              ]
            : OdeElevation.card(
                Theme.of(context).brightness == Brightness.dark,
              ),
      ),
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.stretch,
        children: [
          TextField(
            key: const ValueKey('assistant-input'),
            controller: _input,
            focusNode: _composerFocus,
            enabled: !busy,
            minLines: 1,
            maxLines: 5,
            textInputAction: TextInputAction.send,
            onSubmitted: (_) => busy ? null : unawaited(_send()),
            style: theme.bodyMedium?.copyWith(height: 1.45),
            decoration: InputDecoration(
              hintText: _l.t(I18nKeys.assistant_input_hint),
              border: InputBorder.none,
              enabledBorder: InputBorder.none,
              focusedBorder: InputBorder.none,
              isDense: true,
              contentPadding: const EdgeInsets.symmetric(
                horizontal: 4,
                vertical: 8,
              ),
            ),
          ),
          const SizedBox(height: OdeSpace.xs),
          Row(
            children: [
              Expanded(
                child: Row(
                  children: [
                    Flexible(child: _modelPicker(context, busy: busy, c: c)),
                    if (busy) ...[
                      const SizedBox(width: OdeSpace.xs),
                      Icon(
                        Icons.hourglass_top_rounded,
                        size: 14,
                        color: c.muted,
                      ),
                      const SizedBox(width: 4),
                      Flexible(
                        child: Text(
                          _l.t(I18nKeys.assistant_thinking),
                          maxLines: 1,
                          overflow: TextOverflow.ellipsis,
                          style: theme.bodySmall,
                        ),
                      ),
                    ],
                  ],
                ),
              ),
              const SizedBox(width: OdeSpace.sm),
              if (busy)
                FilledButton.tonalIcon(
                  key: const ValueKey('assistant-cancel'),
                  onPressed: _cancel,
                  style: FilledButton.styleFrom(minimumSize: const Size(0, 44)),
                  icon: const Icon(Icons.stop_rounded, size: 18),
                  label: Text(_l.t(I18nKeys.assistant_cancel)),
                )
              else
                FilledButton.icon(
                  key: const ValueKey('assistant-send'),
                  onPressed: _send,
                  style: FilledButton.styleFrom(minimumSize: const Size(0, 44)),
                  icon: const Icon(Icons.arrow_upward_rounded, size: 18),
                  label: Text(_l.t(I18nKeys.assistant_send)),
                ),
            ],
          ),
        ],
      ),
    );
  }

  Widget _modelPicker(
    BuildContext context, {
    required bool busy,
    required OdeColors c,
  }) {
    final controller = _controller!;
    final theme = Theme.of(context).textTheme;
    final loaded = controller.loaded;
    final selectedName = controller.isLoaded
        ? (controller.loadedSpec?.name ??
              loaded?.modelId ??
              controller.selectedName)
        : controller.selectedName;
    final hasSelection = selectedName.trim().isNotEmpty;
    final title = hasSelection
        ? selectedName
        : _l.t(I18nKeys.assistant_models_none_active);
    final (statusLabel, statusColor) = switch (controller.state) {
      AssistantEngineState.loaded => (
        _l.t(I18nKeys.assistant_status_model_loaded),
        c.success,
      ),
      AssistantEngineState.loading => (
        _l.t(I18nKeys.assistant_status_model_loading),
        c.warning,
      ),
      AssistantEngineState.error => (
        _l.t(I18nKeys.assistant_status_offline_core_ready),
        c.warning,
      ),
      AssistantEngineState.unloaded => (
        _l.t(I18nKeys.assistant_status_offline_core_ready),
        c.muted,
      ),
    };

    // Vertical MenuAnchors unconstrain the cross axis for intrinsic sizing, so
    // children wider than maximumSize are clipped instead of wrapped. Pin every
    // entry to an explicit width that fits the viewport to keep long copy
    // wrapping cleanly (especially the empty-state message).
    final menuWidth = (MediaQuery.sizeOf(context).width - 24)
        .clamp(200.0, 320.0)
        .toDouble();

    return MenuAnchor(
      key: const ValueKey('assistant-model-picker-anchor'),
      alignmentOffset: const Offset(0, 6),
      style: MenuStyle(
        alignment: AlignmentDirectional.bottomStart,
        backgroundColor: WidgetStatePropertyAll(c.cardAlt),
        surfaceTintColor: const WidgetStatePropertyAll(Colors.transparent),
        elevation: const WidgetStatePropertyAll(8),
        padding: const WidgetStatePropertyAll(
          EdgeInsets.symmetric(vertical: 6),
        ),
        side: WidgetStatePropertyAll(
          BorderSide(color: c.line, width: OdeBorder.hairline),
        ),
        shape: WidgetStatePropertyAll(
          RoundedRectangleBorder(borderRadius: BorderRadius.circular(OdeRadius.md)),
        ),
        minimumSize: WidgetStatePropertyAll(Size(menuWidth, 0)),
        maximumSize: WidgetStatePropertyAll(Size(menuWidth, 420)),
      ),
      menuChildren: [
        for (final entry in _modelPickerMenu(context, c, theme))
          SizedBox(width: menuWidth, child: entry),
      ],
      builder: (context, menuController, _) {
        return Tooltip(
          message: _l.t(I18nKeys.assistant_model_picker_tooltip),
          child: OutlinedButton(
            key: const ValueKey('assistant-model-picker'),
            onPressed: () {
              if (menuController.isOpen) {
                menuController.close();
              } else {
                menuController.open();
              }
            },
            style: OutlinedButton.styleFrom(
              minimumSize: const Size(0, 44),
              padding: const EdgeInsetsDirectional.fromSTEB(10, 4, 8, 4),
              foregroundColor: c.text,
              backgroundColor: c.cardAlt,
              side: BorderSide(color: c.line, width: OdeBorder.hairline),
              shape: const StadiumBorder(),
              visualDensity: VisualDensity.compact,
            ),
            child: Row(
              mainAxisSize: MainAxisSize.min,
              children: [
                Icon(
                  controller.isLoaded
                      ? Icons.check_circle_rounded
                      : controller.state == AssistantEngineState.error
                      ? Icons.error_outline_rounded
                      : Icons.memory_rounded,
                  size: 16,
                  color: statusColor,
                ),
                const SizedBox(width: 7),
                Flexible(
                  child: Column(
                    mainAxisSize: MainAxisSize.min,
                    crossAxisAlignment: CrossAxisAlignment.start,
                    children: [
                      Text(
                        title,
                        maxLines: 1,
                        overflow: TextOverflow.ellipsis,
                        style: theme.labelMedium?.copyWith(
                          color: c.text,
                          fontWeight: FontWeight.w600,
                        ),
                      ),
                      Text(
                        statusLabel,
                        maxLines: 1,
                        overflow: TextOverflow.ellipsis,
                        style: theme.labelSmall?.copyWith(
                          color: c.muted,
                          fontSize: 10.5,
                        ),
                      ),
                    ],
                  ),
                ),
                const SizedBox(width: 4),
                Icon(Icons.expand_more_rounded, size: 18, color: c.muted),
              ],
            ),
          ),
        );
      },
    );
  }

  List<Widget> _modelPickerMenu(
    BuildContext context,
    OdeColors c,
    TextTheme theme,
  ) {
    final controller = _controller!;
    final selectedId = controller.selectedModelId ?? controller.loadedModelId;
    final choices = controller.modelChoices;
    final entries = <Widget>[
      Padding(
        padding: const EdgeInsetsDirectional.fromSTEB(12, 6, 12, 4),
        child: Text(
          _l.t(I18nKeys.assistant_model_picker_title),
          style: theme.labelSmall?.copyWith(
            color: c.muted,
            fontWeight: FontWeight.w600,
          ),
        ),
      ),
    ];
    if (choices.isEmpty) {
      entries.add(
        Padding(
          padding: const EdgeInsets.fromLTRB(12, 4, 12, 8),
          child: Text(
            _l.t(I18nKeys.assistant_models_none_installed),
            key: const ValueKey('assistant-picker-empty-message'),
            style: theme.bodySmall?.copyWith(height: 1.35),
          ),
        ),
      );
    } else {
      for (final choice in choices) {
        final selected = choice.id == selectedId;
        final subtitle = choice.quantization.isNotEmpty
            ? choice.quantization
            : choice.minRamMb > 0
            ? _l.t(I18nKeys.assistant_model_ram_requirement, {
                'mb': '${choice.minRamMb}',
              })
            : '';
        entries.add(
          MenuItemButton(
            key: ValueKey('assistant-model-option-${choice.id}'),
            onPressed: () => unawaited(_selectModel(choice.id)),
            leadingIcon: Icon(
              selected ? Icons.check_circle_rounded : Icons.circle_outlined,
              size: 18,
              color: selected ? c.accent : c.muted,
            ),
            child: Column(
              mainAxisSize: MainAxisSize.min,
              crossAxisAlignment: CrossAxisAlignment.start,
              children: [
                Text(
                  choice.name,
                  maxLines: 1,
                  overflow: TextOverflow.ellipsis,
                  style: theme.bodyMedium?.copyWith(
                    fontWeight: selected ? FontWeight.w600 : FontWeight.w500,
                  ),
                ),
                if (subtitle.isNotEmpty)
                  Text(
                    subtitle,
                    maxLines: 1,
                    overflow: TextOverflow.ellipsis,
                    style: theme.labelSmall?.copyWith(color: c.muted),
                  ),
              ],
            ),
          ),
        );
      }
    }
    entries.add(Divider(height: 9, color: c.line));
    if (controller.isLoading) {
      entries.add(
        Padding(
          padding: const EdgeInsets.fromLTRB(12, 4, 12, 8),
          child: Row(
            children: [
              const SizedBox(
                width: 14,
                height: 14,
                child: CircularProgressIndicator(strokeWidth: 2),
              ),
              const SizedBox(width: 8),
              Expanded(
                child: Text(
                  _l.t(I18nKeys.assistant_loading_model),
                  style: theme.bodySmall,
                ),
              ),
            ],
          ),
        ),
      );
    } else if (controller.isLoaded) {
      entries.add(
        MenuItemButton(
          key: const ValueKey('assistant-picker-unload'),
          onPressed: () => unawaited(_unload()),
          leadingIcon: Icon(Icons.eject_rounded, size: 18, color: c.muted),
          child: Text(_l.t(I18nKeys.assistant_unload_free_ram)),
        ),
      );
    } else if (selectedId != null &&
        selectedId.isNotEmpty &&
        controller.selectedAvailable) {
      entries.add(
        MenuItemButton(
          key: const ValueKey('assistant-picker-load'),
          onPressed: () => unawaited(_loadModel()),
          leadingIcon: Icon(
            Icons.play_arrow_rounded,
            size: 18,
            color: c.accent,
          ),
          child: Text(_l.t(I18nKeys.assistant_load_model)),
        ),
      );
    }
    if (selectedId != null &&
        selectedId.isNotEmpty &&
        !controller.selectedAvailable &&
        !controller.isLoaded &&
        !controller.isLoading) {
      entries.add(
        Padding(
          padding: const EdgeInsets.fromLTRB(12, 2, 12, 4),
          child: Text(
            _l.t(I18nKeys.assistant_models_missing_file),
            style: theme.labelSmall?.copyWith(color: c.warning),
          ),
        ),
      );
    }
    entries.add(
      MenuItemButton(
        key: const ValueKey('assistant-picker-manage'),
        onPressed: () => unawaited(_openManager()),
        leadingIcon: Icon(Icons.memory_rounded, size: 18, color: c.muted),
        child: Text(_l.t(I18nKeys.assistant_models_manage)),
      ),
    );
    entries.add(const SizedBox(height: 4));
    return entries;
  }

  List<Widget> _headerWidgets(BuildContext context) {
    final c = context.colors;
    final theme = Theme.of(context).textTheme;
    final controller = _controller!;
    final managerButton = OutlinedButton.icon(
      key: const ValueKey('assistant-manage-models'),
      onPressed: _openManager,
      icon: const Icon(Icons.memory_rounded, size: 18),
      label: Text(_l.t(I18nKeys.assistant_models_manage)),
    );

    final header = <Widget>[];
    if (controller.state == AssistantEngineState.error) {
      header.add(
        EmptyState(
          icon: Icons.error_outline_rounded,
          title: _l.t(I18nKeys.assistant_load_error_title),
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
                label: Text(_l.t(I18nKeys.assistant_retry)),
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
          message: _l.t(I18nKeys.assistant_loading_model),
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
            title: _l.t(I18nKeys.assistant_no_model_title),
            message: _l.t(I18nKeys.assistant_no_model_message),
            note: _l.t(I18nKeys.assistant_offline_core_docs_note),
            actions: [
              FilledButton.icon(
                key: const ValueKey('assistant-open-model-manager'),
                onPressed: _openManager,
                icon: const Icon(Icons.download_rounded, size: 18),
                label: Text(_l.t(I18nKeys.assistant_open_model_manager)),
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
                ? _l.t(I18nKeys.assistant_model_ram_requirement, {'mb': '$ramMb'})
                : _l.t(I18nKeys.assistant_model_load_hint),
            note: _l.t(I18nKeys.assistant_offline_core_docs_note),
            actions: [
              FilledButton.icon(
                key: const ValueKey('assistant-load-model'),
                onPressed: _loadModel,
                icon: const Icon(Icons.play_arrow_rounded, size: 18),
                label: Text(_l.t(I18nKeys.assistant_load_model)),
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
              label: Text(_l.t(I18nKeys.assistant_unload_free_ram)),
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
            _l.t(I18nKeys.assistant_inspect_warning),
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
                      _l.t(I18nKeys.assistant_disabled_title),
                      style: theme.titleSmall?.copyWith(
                        fontWeight: FontWeight.w700,
                      ),
                    ),
                    const SizedBox(height: 2),
                    Text(
                      _l.t(I18nKeys.assistant_enable_subtitle),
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
                label: Text(_l.t(I18nKeys.assistant_disabled_enable)),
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
                label: Text(_l.t(I18nKeys.ui_model_settings)),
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
                      title.isEmpty ? _l.t(I18nKeys.assistant_title) : title,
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

class _AssistantHeader extends StatelessWidget {
  const _AssistantHeader({
    required this.l10n,
    required this.controller,
    required this.contextTitle,
    required this.onOpenSettings,
    required this.onNewChat,
    this.newChatEnabled = true,
    this.onClose,
    this.onExpand,
    this.expanded = false,
    this.docked = false,
  });

  final L10n l10n;
  final AssistantEngineController controller;
  final String contextTitle;
  final VoidCallback? onOpenSettings;
  final VoidCallback? onNewChat;
  final bool newChatEnabled;
  final VoidCallback? onClose;
  final VoidCallback? onExpand;
  final bool expanded;
  final bool docked;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final theme = Theme.of(context).textTheme;
    final (statusLabel, statusColor) = switch (controller.state) {
      AssistantEngineState.loaded => (
        l10n.t(I18nKeys.assistant_status_model_loaded),
        c.success,
      ),
      AssistantEngineState.loading => (
        l10n.t(I18nKeys.assistant_status_model_loading),
        c.warning,
      ),
      AssistantEngineState.error => (
        l10n.t(I18nKeys.assistant_status_offline_core_ready),
        c.warning,
      ),
      AssistantEngineState.unloaded => (
        l10n.t(I18nKeys.assistant_status_offline_core_ready),
        c.accent,
      ),
    };
    final asking =
        contextTitle.trim().isEmpty ||
            contextTitle.trim() == l10n.t(I18nKeys.assistant_title)
        ? null
        : l10n.t(I18nKeys.assistant_asking_from, {'page': contextTitle});
    final closeKey = ValueKey(
      docked ? 'assistant-panel-toggle' : 'global-assistant-close',
    );

    Widget leading = Row(
      children: [
        Container(
          width: 32,
          height: 32,
          decoration: BoxDecoration(
            color: c.accentSoft.withValues(alpha: 0.75),
            borderRadius: BorderRadius.circular(9),
            border: Border.all(color: c.accent.withValues(alpha: 0.24)),
          ),
          child: Icon(Icons.psychology_alt_rounded, size: 17, color: c.accent),
        ),
        const SizedBox(width: 10),
        Expanded(
          child: Column(
            crossAxisAlignment: CrossAxisAlignment.start,
            mainAxisSize: MainAxisSize.min,
            children: [
              Text(
                l10n.t(I18nKeys.assistant_title),
                maxLines: 1,
                overflow: TextOverflow.ellipsis,
                style: theme.titleSmall?.copyWith(
                  fontWeight: FontWeight.w700,
                  letterSpacing: -0.1,
                ),
              ),
              if (asking != null)
                Text(
                  asking,
                  maxLines: 1,
                  overflow: TextOverflow.ellipsis,
                  style: theme.bodySmall?.copyWith(color: c.muted),
                ),
            ],
          ),
        ),
      ],
    );

    Widget iconButton({
      Key? key,
      required String tooltip,
      required IconData icon,
      required VoidCallback? onPressed,
    }) {
      return IconButton(
        key: key,
        tooltip: tooltip,
        onPressed: onPressed,
        padding: EdgeInsets.zero,
        visualDensity: VisualDensity.compact,
        constraints: const BoxConstraints(minWidth: 42, minHeight: 42),
        icon: Icon(icon, size: 19, color: c.muted),
      );
    }

    Widget actions({required bool includeClose}) => Row(
      mainAxisSize: MainAxisSize.min,
      children: [
        if (onOpenSettings != null)
          iconButton(
            key: const ValueKey('assistant-model-settings'),
            tooltip: l10n.t(I18nKeys.ui_model_settings),
            icon: Icons.tune_rounded,
            onPressed: onOpenSettings,
          ),
        if (onNewChat != null)
          iconButton(
            key: const ValueKey('assistant-new-chat'),
            tooltip: l10n.t(I18nKeys.assistant_new_chat),
            icon: Icons.add_comment_outlined,
            onPressed: newChatEnabled ? onNewChat : null,
          ),
        if (onExpand != null)
          iconButton(
            key: const ValueKey('assistant-panel-expand'),
            tooltip: l10n.t(
              expanded ? I18nKeys.assistant_collapse : I18nKeys.assistant_expand,
            ),
            icon: expanded
                ? Icons.close_fullscreen_rounded
                : Icons.open_in_full_rounded,
            onPressed: onExpand,
          ),
        if (includeClose && onClose != null)
          iconButton(
            key: closeKey,
            tooltip: l10n.t(I18nKeys.assistant_close),
            icon: Icons.close_rounded,
            onPressed: onClose,
          ),
      ],
    );

    final pill = _AssistantStatusPill(
      key: const ValueKey('assistant-status-pill'),
      label: statusLabel,
      color: statusColor,
    );

    return Container(
      key: const ValueKey('assistant-header'),
      decoration: BoxDecoration(
        color: c.card,
        border: Border(
          bottom: BorderSide(color: c.line, width: OdeBorder.hairline),
        ),
      ),
      padding: const EdgeInsets.symmetric(horizontal: 12, vertical: 8),
      child: LayoutBuilder(
        builder: (context, constraints) {
          final wide = constraints.maxWidth >= 560;
          if (wide) {
            return Row(
              children: [
                Expanded(child: leading),
                const SizedBox(width: OdeSpace.sm),
                pill,
                const SizedBox(width: OdeSpace.xs),
                actions(includeClose: true),
              ],
            );
          }
          return Column(
            crossAxisAlignment: CrossAxisAlignment.stretch,
            mainAxisSize: MainAxisSize.min,
            children: [
              Row(
                children: [
                  Expanded(child: leading),
                  if (onClose != null)
                    iconButton(
                      key: closeKey,
                      tooltip: l10n.t(I18nKeys.assistant_close),
                      icon: Icons.close_rounded,
                      onPressed: onClose,
                    ),
                ],
              ),
              const SizedBox(height: 6),
              Row(
                children: [
                  Expanded(
                    child: Align(
                      alignment: AlignmentDirectional.centerStart,
                      child: pill,
                    ),
                  ),
                  actions(includeClose: false),
                ],
              ),
            ],
          );
        },
      ),
    );
  }
}

class _AssistantStatusPill extends StatelessWidget {
  const _AssistantStatusPill({
    super.key,
    required this.label,
    required this.color,
  });

  final String label;
  final Color color;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final theme = Theme.of(context).textTheme;
    return Container(
      padding: const EdgeInsets.symmetric(horizontal: 9, vertical: 5),
      decoration: BoxDecoration(
        color: color.withValues(alpha: 0.10),
        borderRadius: BorderRadius.circular(OdeRadius.pill),
        border: Border.all(
          color: color.withValues(alpha: 0.28),
          width: OdeBorder.hairline,
        ),
      ),
      child: Row(
        mainAxisSize: MainAxisSize.min,
        children: [
          Container(
            key: const ValueKey('assistant-status-dot'),
            width: 7,
            height: 7,
            decoration: BoxDecoration(color: color, shape: BoxShape.circle),
          ),
          const SizedBox(width: 6),
          Flexible(
            child: Text(
              label,
              maxLines: 1,
              overflow: TextOverflow.ellipsis,
              style: theme.labelSmall?.copyWith(
                color: c.text,
                fontWeight: FontWeight.w600,
              ),
            ),
          ),
        ],
      ),
    );
  }
}

class _StarterPromptChip extends StatelessWidget {
  const _StarterPromptChip({
    super.key,
    required this.l10n,
    required this.label,
    required this.onTap,
  });

  final L10n l10n;
  final String label;
  final VoidCallback? onTap;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final theme = Theme.of(context).textTheme;
    final radius = BorderRadius.circular(OdeRadius.md);
    return ConstrainedBox(
      constraints: const BoxConstraints(maxWidth: 360),
      child: OdeTapSurface(
        onTap: onTap,
        borderRadius: radius,
        color: c.card,
        childBuilder: (context, hovered, focused) => AnimatedContainer(
          duration: OdeMotion.of(context, OdeMotion.fast),
          padding: const EdgeInsets.symmetric(horizontal: 12, vertical: 10),
          decoration: BoxDecoration(
            borderRadius: radius,
            border: Border.all(
              color: focused
                  ? c.accent
                  : hovered
                  ? c.accent.withValues(alpha: 0.45)
                  : c.line,
              width: hovered || focused
                  ? OdeBorder.focusRing
                  : OdeBorder.hairline,
            ),
          ),
          child: Row(
            mainAxisSize: MainAxisSize.min,
            children: [
              Icon(Icons.auto_awesome_rounded, size: 14, color: c.accent),
              const SizedBox(width: OdeSpace.sm),
              Flexible(
                child: Text(
                  label,
                  maxLines: 2,
                  overflow: TextOverflow.ellipsis,
                  style: theme.bodySmall?.copyWith(
                    color: c.text,
                    height: 1.35,
                    fontWeight: FontWeight.w500,
                  ),
                ),
              ),
            ],
          ),
        ),
      ),
    );
  }
}
