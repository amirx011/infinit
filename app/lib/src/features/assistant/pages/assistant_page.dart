import 'dart:async';

import 'package:flutter/material.dart';

import '../../../shared/i18n/l10n.dart';
import '../../../shared/ui/design.dart';
import '../../../shared/ui/theme.dart';
import '../../../shared/widgets/widgets.dart';
import '../catalog/model_catalog.dart';
import '../data/assistant_engine_controller.dart';
import '../data/gguf_inspector.dart';
import '../data/llm_engine.dart';
import '../data/model_downloader.dart';
import '../harness/assistant_harness.dart';
import '../harness/tool_gatekeeper.dart';
import '../orchestrator/math_orchestrator.dart';
import '../orchestrator/tool_dispatcher.dart';
import '../widgets/assistant_message_tile.dart';
import 'model_manager_page.dart';
import '../widgets/tool_trace_chip.dart';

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

/// Local reasoning assistant: exact-core tools plus a guarded explanation
/// stream, driven by [MathOrchestrator].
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
  });

  final L10n l10n;

  /// Shared app-level engine controller. When omitted (widget tests), the page
  /// creates and owns its own controller around [engine].
  final AssistantEngineController? controller;

  /// Injected runtime for tests; production creates an [FfiLlmEngine].
  final LlmEngine? engine;
  final MathCoreBridge? coreBridge;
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

  /// Lightweight description of the page the reader is currently on.  It is
  /// attached to the turn only when non-empty so the assistant can answer in
  /// the context of that page.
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

  @override
  State<AssistantPage> createState() => _AssistantPageState();
}

class _AssistantPageState extends State<AssistantPage> {
  final _input = TextEditingController();
  final _messages = <AssistantChatMessage>[];
  AssistantEngineController? _controller;
  bool _ownsController = false;
  Object? _loadedSnapshot;
  MathOrchestrator? _orchestrator;
  AssistantHarness? _harness;
  bool _sending = false;
  bool _seedDispatched = false;
  String? _activeModelId;

  L10n get _l => widget.l10n;

  @override
  void initState() {
    super.initState();
    _activeModelId = widget.activeModelId;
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
    _syncOrchestrator();
    unawaited(_initializeSelection());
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

  Future<void> _initializeSelection() async {
    final controller = _controller;
    if (controller == null) return;
    await controller.resolveSelection();
    if (!mounted || controller != _controller) return;
    setState(_syncOrchestrator);
    _scheduleSeedIfReady();
  }

  @override
  void didUpdateWidget(covariant AssistantPage oldWidget) {
    super.didUpdateWidget(oldWidget);
    if (oldWidget.controller != widget.controller) {
      _controller?.removeListener(_onControllerChanged);
      if (_ownsController) _controller?.dispose();
      _activeModelId = widget.activeModelId;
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
      _loadedSnapshot = null;
      _syncOrchestrator();
      unawaited(_initializeSelection());
      return;
    }
    _configureController();
    final modelChanged = oldWidget.activeModelId != widget.activeModelId;
    if (modelChanged) {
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
    setState(_syncOrchestrator);
    _scheduleSeedIfReady();
  }

  void _syncOrchestrator() {
    final controller = _controller;
    if (controller == null) return;
    if (!controller.isLoaded) {
      if (_loadedSnapshot != null) {
        _loadedSnapshot = null;
        _orchestrator = null;
        _harness = null;
        _sending = false;
      }
      return;
    }
    final loaded = controller.loaded;
    if (loaded == null || identical(_loadedSnapshot, loaded)) return;
    _loadedSnapshot = loaded;
    final engine = controller.engine;
    final overrides = loaded.overrides;
    final info = loaded.info;
    final spec = loaded.spec;
    _orchestrator = MathOrchestrator(
      engine: engine,
      dispatcher: ToolDispatcher(
        bridge: widget.coreBridge ?? NativeMathCoreBridge(),
      ),
      maxSteps: widget.maxSteps,
      enableToolCalling: overrides.enableToolCalling,
      enableThinking: overrides.enableThinking,
      thinkingMode: spec?.thinkingMode ?? kThinkingModeNone,
      chatTemplateMode: overrides.chatTemplateMode,
      ggufChatTemplate: info?.hasChatTemplate == true ? info!.chatTemplate : '',
      architecture: info?.architecture ?? '',
      gatekeeper: ToolGatekeeper(),
    );
    _harness = AssistantHarness(orchestrator: _orchestrator!);
  }

  void _scheduleSeedIfReady() {
    final seed = widget.seed;
    final controller = _controller;
    if (seed == null ||
        _seedDispatched ||
        _sending ||
        controller == null ||
        !controller.isLoaded ||
        _harness == null) {
      return;
    }
    _seedDispatched = true;
    WidgetsBinding.instance.addPostFrameCallback((_) {
      if (!mounted || _sending) return;
      if (!_controller!.isLoaded || _harness == null) return;
      unawaited(_runTurn(_seedPrompt(seed), explicitCompute: true));
    });
  }

  Future<void> _refreshSelection({required bool reloadIfLoaded}) async {
    final controller = _controller;
    if (controller == null) return;
    _configureController();
    await controller.resolveSelection();
    if (!mounted || controller != _controller) return;
    if (reloadIfLoaded && controller.isLoaded) {
      await controller.loadActiveModel();
      return;
    }
    setState(_syncOrchestrator);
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

  Future<void> _send() => _runTurn(_input.text);

  /// Explicit context comes only from a ResultView seed (or another explicit
  /// caller).  Page/route metadata is passive and routed separately so it
  /// cannot force contextualExplain.
  Map<String, dynamic>? _explicitContext() {
    final seed = widget.seed;
    if (seed == null) return null;
    final out = seed.toContext();
    return out.isEmpty ? null : out;
  }

  Map<String, dynamic>? _pageMetadata() {
    final page = widget.contextProvider?.call();
    if (page == null || page.isEmpty) return null;
    return Map<String, dynamic>.from(page);
  }

  Future<void> _runTurn(String rawText, {bool explicitCompute = false}) async {
    final text = rawText.trim();
    final harness = _harness;
    if (text.isEmpty || _sending || harness == null) return;
    final user = AssistantChatMessage(role: AssistantRole.user, text: text);
    final assistant = AssistantChatMessage(
      role: AssistantRole.assistant,
      text: '',
    );
    setState(() {
      _messages
        ..add(user)
        ..add(assistant);
      _sending = true;
    });
    _input.clear();
    try {
      await for (final event in harness.runTurn(
        userMessage: text,
        notebookEnv: _activeEnv(),
        activeWorkbenchContext: _explicitContext(),
        pageMetadata: _pageMetadata(),
        explicitCompute: explicitCompute,
      )) {
        if (!mounted) return;
        switch (event) {
          case TokenDeltaEvent():
            setState(() => assistant.text += event.text);
          case ThoughtDeltaEvent():
            setState(() => assistant.thought += event.text);
          case ToolStartedEvent():
            setState(() {
              assistant.traces = [
                ...assistant.traces,
                AssistantToolTrace(tool: event.tool, args: event.args),
              ];
            });
          case ToolResultEvent():
            final result = event.coreResult;
            final status = _traceStatusFor(result);
            setState(() {
              final traces = List<AssistantToolTrace>.of(assistant.traces);
              final index = traces.lastIndexWhere(
                (trace) =>
                    trace.tool == event.tool &&
                    trace.status == AssistantTraceStatus.running,
              );
              final trace = AssistantToolTrace(
                tool: event.tool,
                args: index >= 0 ? traces[index].args : const {},
                status: status,
                coreResult: result,
              );
              if (index >= 0) {
                traces[index] = trace;
              } else {
                traces.add(trace);
              }
              assistant.traces = traces;
            });
          case ErrorEvent():
            setState(() {
              assistant.errorCode = event.code;
              _sending = false;
            });
          case DoneEvent():
            setState(() => _sending = false);
        }
      }
    } catch (error) {
      if (mounted) {
        setState(() {
          assistant.errorCode = error is LlmException
              ? error.code
              : 'assistant.err.internal';
        });
      }
    } finally {
      if (mounted) setState(() => _sending = false);
      if (widget.autoIdleUnload) _controller?.scheduleIdleUnload();
    }
  }

  static AssistantTraceStatus _traceStatusFor(Map<String, dynamic> result) {
    bool nonEmpty(Object? value) =>
        value != null && value.toString().trim().isNotEmpty;
    if (result['ok'] == false) return AssistantTraceStatus.failed;
    if (result['closed_form'] == false) return AssistantTraceStatus.warning;
    if (nonEmpty(result['error']) ||
        nonEmpty(result['error_code']) ||
        nonEmpty(result['diagnostic_code'])) {
      return AssistantTraceStatus.warning;
    }
    return AssistantTraceStatus.done;
  }

  Future<void> _cancel() async {
    final harness = _harness;
    if (harness == null) return;
    await harness.cancel();
    if (mounted) setState(() => _sending = false);
  }

  Future<void> _unload() async {
    if (_sending) await _cancel();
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
    // Refresh the selected metadata/overrides without reloading a model that
    // is already resident in memory.
    await controller.resolveSelection();
    if (!mounted || controller != _controller) return;
    setState(_syncOrchestrator);
  }

  @override
  void dispose() {
    _controller?.removeListener(_onControllerChanged);
    if (_ownsController) _controller?.dispose();
    _controller = null;
    _orchestrator = null;
    _harness = null;
    _input.dispose();
    super.dispose();
  }

  @override
  Widget build(BuildContext context) {
    if (widget.embedded) {
      return Column(
        crossAxisAlignment: CrossAxisAlignment.stretch,
        children: _body(context),
      );
    }
    return Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        PageTitle(
          icon: Icons.psychology_alt_rounded,
          title: _l.t('assistant.title'),
          subtitle: _l.t('assistant.subtitle'),
        ),
        const SizedBox(height: OdeSpace.lg),
        ..._body(context),
      ],
    );
  }

  List<Widget> _body(BuildContext context) {
    final c = context.colors;
    final theme = Theme.of(context).textTheme;
    final controller = _controller;
    if (controller == null) {
      return const [LoadingSkeleton(lines: 4)];
    }
    final managerButton = OutlinedButton.icon(
      key: const ValueKey('assistant-manage-models'),
      onPressed: _openManager,
      icon: const Icon(Icons.memory_rounded, size: 18),
      label: Text(_l.t('assistant.models.manage')),
    );

    if (!controller.selectionResolved &&
        controller.state == AssistantEngineState.unloaded) {
      return const [LoadingSkeleton(lines: 4)];
    }

    if (controller.state == AssistantEngineState.error) {
      return [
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
                onPressed: () => unawaited(controller.loadActiveModel()),
                icon: const Icon(Icons.refresh_rounded, size: 18),
                label: Text(_l.t('assistant.retry')),
              ),
              managerButton,
            ],
          ),
        ),
      ];
    }

    if (controller.state == AssistantEngineState.loading) {
      return [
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
      ];
    }

    if (controller.state == AssistantEngineState.unloaded) {
      final selectedId = controller.selectedModelId;
      if (selectedId == null ||
          selectedId.isEmpty ||
          !controller.selectedAvailable) {
        return [
          EmptyState(
            icon: Icons.memory_rounded,
            title: _l.t('assistant.no_model_title'),
            message: _l.t('assistant.no_model_message'),
            action: FilledButton.icon(
              key: const ValueKey('assistant-open-model-manager'),
              onPressed: _openManager,
              icon: const Icon(Icons.download_rounded, size: 18),
              label: Text(_l.t('assistant.open_model_manager')),
            ),
          ),
        ];
      }
      final ramMb = controller.selectedMinRamMb;
      return [
        _loadStatusCard(
          context,
          title: controller.selectedName,
          message: ramMb > 0
              ? _l.t('assistant.model_ram_requirement', {'mb': '$ramMb'})
              : _l.t('assistant.model_load_hint'),
          actions: [
            FilledButton.icon(
              key: const ValueKey('assistant-load-model'),
              onPressed: () => unawaited(controller.loadActiveModel()),
              icon: const Icon(Icons.play_arrow_rounded, size: 18),
              label: Text(_l.t('assistant.load_model')),
            ),
            managerButton,
          ],
        ),
      ];
    }

    final loaded = controller.loaded;
    final modelLabel =
        controller.loadedSpec?.name ??
        loaded?.modelId ??
        controller.selectedName;
    return [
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
      if (controller.inspectionWarning != null &&
          controller.inspectionWarning!.isNotEmpty) ...[
        const SizedBox(height: OdeSpace.sm),
        Text(
          _l.t('assistant.inspect_warning'),
          style: theme.bodySmall?.copyWith(color: c.warning),
        ),
      ],
      const SizedBox(height: OdeSpace.lg),
      if (_messages.isEmpty)
        EmptyState(
          icon: Icons.psychology_alt_rounded,
          title: _l.t('assistant.empty_title'),
          message: _l.t('assistant.empty_message'),
        )
      else
        Column(
          crossAxisAlignment: CrossAxisAlignment.stretch,
          children: [
            for (var i = 0; i < _messages.length; i++) ...[
              AssistantMessageTile(
                message: _messages[i],
                l10n: _l,
                streaming: _sending && i == _messages.length - 1,
              ),
              const SizedBox(height: OdeSpace.md),
            ],
          ],
        ),
      const SizedBox(height: OdeSpace.sm),
      SoftCard(
        padding: const EdgeInsets.fromLTRB(14, 12, 14, 12),
        color: c.cardAlt,
        elevated: false,
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.stretch,
          children: [
            TextField(
              key: const ValueKey('assistant-input'),
              controller: _input,
              enabled: !_sending,
              minLines: 1,
              maxLines: 4,
              textInputAction: TextInputAction.send,
              onSubmitted: (_) => _sending ? null : _send(),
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
                    _sending
                        ? _l.t('assistant.thinking')
                        : _l.t('assistant.exact_core_note'),
                    style: theme.bodySmall,
                  ),
                ),
                const SizedBox(width: OdeSpace.sm),
                if (_sending)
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
      ),
    ];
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
