import 'dart:async';

import 'package:flutter/material.dart';

import '../../../shared/i18n/l10n.dart';
import '../../../shared/ui/design.dart';
import '../../../shared/ui/theme.dart';
import '../../../shared/widgets/widgets.dart';
import '../catalog/model_catalog.dart';
import '../data/ffi_llm_engine.dart';
import '../data/llm_engine.dart';
import '../data/model_downloader.dart';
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

enum _AssistantStatus { loading, noModel, error, ready }

/// Local reasoning assistant: exact-core tools plus a guarded explanation
/// stream, driven by [MathOrchestrator].
class AssistantPage extends StatefulWidget {
  const AssistantPage({
    super.key,
    required this.l10n,
    this.engine,
    this.coreBridge,
    this.storage,
    this.catalog = kModelCatalog,
    this.activeModelId,
    this.llmThreads = 0,
    this.llmMaxCtx = 4096,
    this.notebookEnv = const {},
    this.notebookEnvProvider,
    this.seed,
    this.maxSteps = 6,
    this.onActiveModelChanged,
  });

  final L10n l10n;

  /// Injected runtime for tests; production creates an [FfiLlmEngine].
  final LlmEngine? engine;
  final MathCoreBridge? coreBridge;
  final ModelStorage? storage;
  final List<ModelSpec> catalog;
  final String? activeModelId;
  final int llmThreads;
  final int llmMaxCtx;
  final Map<String, dynamic> notebookEnv;
  final Map<String, dynamic> Function()? notebookEnvProvider;
  final AssistantSeed? seed;
  final int maxSteps;
  final Future<void> Function(String? id)? onActiveModelChanged;

  @override
  State<AssistantPage> createState() => _AssistantPageState();
}

class _AssistantPageState extends State<AssistantPage> {
  final _input = TextEditingController();
  final _messages = <AssistantChatMessage>[];
  _AssistantStatus _status = _AssistantStatus.loading;
  String? _loadError;
  String? _modelId;
  ModelStorage? _storage;
  LlmEngine? _engine;
  bool _ownsEngine = false;
  MathOrchestrator? _orchestrator;
  bool _sending = false;
  int _generation = 0;

  L10n get _l => widget.l10n;

  @override
  void initState() {
    super.initState();
    unawaited(_bootstrap());
  }

  @override
  void didUpdateWidget(covariant AssistantPage oldWidget) {
    super.didUpdateWidget(oldWidget);
    if (oldWidget.activeModelId != widget.activeModelId ||
        oldWidget.llmThreads != widget.llmThreads ||
        oldWidget.llmMaxCtx != widget.llmMaxCtx) {
      unawaited(_bootstrap());
    }
  }

  Future<void> _bootstrap() async {
    final generation = ++_generation;
    await _releaseEngine();
    if (!mounted) return;
    setState(() {
      _status = _AssistantStatus.loading;
      _loadError = null;
    });
    try {
      final storage =
          widget.storage ?? ModelStorage(await ModelStorage.defaultDirectory());
      if (!mounted || generation != _generation) return;
      _storage = storage;
      final installed = await storage.installedIds(widget.catalog);
      if (!mounted || generation != _generation) return;
      String? modelId;
      if (widget.activeModelId != null &&
          installed.contains(widget.activeModelId)) {
        modelId = widget.activeModelId;
      } else if (installed.isNotEmpty) {
        modelId = installed.first;
      }
      if (modelId == null) {
        setState(() {
          _modelId = null;
          _status = _AssistantStatus.noModel;
        });
        return;
      }
      final path = storage.modelFile(modelId).path;
      final engine = widget.engine ?? FfiLlmEngine();
      if (!mounted || generation != _generation) {
        if (widget.engine == null) await engine.dispose();
        return;
      }
      _engine = engine;
      _ownsEngine = widget.engine == null;
      try {
        await engine.loadModel(
          path,
          LlmParams(nCtx: widget.llmMaxCtx, nThreads: widget.llmThreads),
        );
      } catch (error) {
        if (!mounted || generation != _generation) return;
        final code = error is LlmException
            ? error.code
            : LlmException.modelLoad;
        setState(() {
          _modelId = modelId;
          _loadError = code;
          _status = _AssistantStatus.error;
        });
        return;
      }
      if (!mounted || generation != _generation) {
        if (_ownsEngine) await engine.dispose();
        return;
      }
      _modelId = modelId;
      _orchestrator = MathOrchestrator(
        engine: engine,
        dispatcher: ToolDispatcher(
          bridge: widget.coreBridge ?? NativeMathCoreBridge(),
        ),
        maxSteps: widget.maxSteps,
      );
      setState(() => _status = _AssistantStatus.ready);
      if (widget.seed != null && _messages.isEmpty) {
        unawaited(_runTurn(_seedPrompt(widget.seed!)));
      }
    } catch (error) {
      if (!mounted || generation != _generation) return;
      final code = error is LlmException
          ? error.code
          : (error is ModelDownloadException
                ? error.code
                : LlmException.modelLoad);
      setState(() {
        _loadError = code;
        _status = _AssistantStatus.error;
      });
    }
  }

  Future<void> _releaseEngine() async {
    final engine = _engine;
    final owned = _ownsEngine;
    _engine = null;
    _orchestrator = null;
    _ownsEngine = false;
    if (engine != null) {
      try {
        await engine.cancel();
      } catch (_) {
        // A missing or cancelled session has nothing to stop.
      }
      if (owned) {
        try {
          await engine.dispose();
        } catch (_) {
          // Best effort teardown.
        }
      }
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

  Future<void> _runTurn(String rawText) async {
    final text = rawText.trim();
    final orchestrator = _orchestrator;
    if (text.isEmpty || _sending || orchestrator == null) return;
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
    final seed = widget.seed;
    final context = seed?.toContext() ?? const <String, dynamic>{};
    try {
      await for (final event in orchestrator.runTurn(
        userMessage: text,
        notebookEnv: _activeEnv(),
        activeWorkbenchContext: context.isEmpty ? null : context,
      )) {
        if (!mounted) return;
        switch (event) {
          case TokenDeltaEvent():
            setState(() => assistant.text += event.text);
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
    final orchestrator = _orchestrator;
    if (orchestrator == null) return;
    await orchestrator.cancel();
    if (mounted) setState(() => _sending = false);
  }

  Future<void> _openManager() async {
    await showModelManagerPage(
      context,
      l10n: _l,
      catalog: widget.catalog,
      storage: _storage,
      activeModelId: _modelId ?? widget.activeModelId,
      onActiveModelChanged: widget.onActiveModelChanged,
    );
    if (!mounted) return;
    await _bootstrap();
  }

  @override
  void dispose() {
    _generation++;
    final engine = _engine;
    final owns = _ownsEngine;
    _engine = null;
    _orchestrator = null;
    if (engine != null) {
      unawaited(engine.cancel().catchError((_) {}));
      if (owns) unawaited(engine.dispose().catchError((_) {}));
    }
    _input.dispose();
    super.dispose();
  }

  @override
  Widget build(BuildContext context) {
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
    final managerButton = OutlinedButton.icon(
      onPressed: _openManager,
      icon: const Icon(Icons.memory_rounded, size: 18),
      label: Text(_l.t('assistant.models.manage')),
    );

    switch (_status) {
      case _AssistantStatus.loading:
        return const [LoadingSkeleton(lines: 4)];
      case _AssistantStatus.noModel:
        return [
          EmptyState(
            icon: Icons.memory_rounded,
            title: _l.t('assistant.no_model_title'),
            message: _l.t('assistant.no_model_message'),
            action: FilledButton.icon(
              onPressed: _openManager,
              icon: const Icon(Icons.download_rounded, size: 18),
              label: Text(_l.t('assistant.open_model_manager')),
            ),
          ),
        ];
      case _AssistantStatus.error:
        return [
          EmptyState(
            icon: Icons.error_outline_rounded,
            title: _l.t('assistant.load_error_title'),
            message: _l.t(_loadError ?? LlmException.modelLoad),
            action: Wrap(
              spacing: OdeSpace.sm,
              runSpacing: OdeSpace.sm,
              alignment: WrapAlignment.center,
              children: [
                FilledButton.icon(
                  onPressed: () => unawaited(_bootstrap()),
                  icon: const Icon(Icons.refresh_rounded, size: 18),
                  label: Text(_l.t('assistant.retry')),
                ),
                managerButton,
              ],
            ),
          ),
        ];
      case _AssistantStatus.ready:
        return [
          Wrap(
            spacing: OdeSpace.sm,
            runSpacing: OdeSpace.sm,
            crossAxisAlignment: WrapCrossAlignment.center,
            children: [
              if (_modelId != null)
                TypeBadge(_modelId!, icon: Icons.check_circle_outline_rounded),
              managerButton,
            ],
          ),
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
  }
}
