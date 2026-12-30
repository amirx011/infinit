import 'dart:async';

import 'package:flutter/material.dart';

import '../../../shared/i18n/l10n.dart';
import '../../../shared/ui/breakpoints.dart';
import '../../../shared/ui/design.dart';
import '../../../shared/ui/theme.dart';
import '../catalog/model_catalog.dart';
import '../data/assistant_engine_controller.dart';
import '../data/gguf_inspector.dart';
import '../data/llm_engine.dart';
import '../data/model_downloader.dart';
import '../data/model_memory_lifecycle.dart';
import '../knowledge/knowledge_retriever.dart';
import '../pages/assistant_page.dart';

/// Publishes the assistant panel state to the shell header.
///
/// On desktop the shell header owns the docked assistant trigger instead of a
/// floating button, so it needs to know whether the panel is available and
/// open, and how to toggle it.
class AssistantHostScope extends InheritedWidget {
  const AssistantHostScope({
    super.key,
    required this.enabled,
    required this.open,
    required this.onToggle,
    required super.child,
  });

  final bool enabled;
  final bool open;
  final VoidCallback onToggle;

  static AssistantHostScope? maybeOf(BuildContext context) =>
      context.dependOnInheritedWidgetOfExactType<AssistantHostScope>();

  @override
  bool updateShouldNotify(AssistantHostScope oldWidget) =>
      enabled != oldWidget.enabled || open != oldWidget.open;
}

/// Shell-level host that makes the assistant reachable from every page.
///
/// The assistant is instantiated lazily on first use and kept alive offstage so
/// closing the panel does not unload the model.  Each question carries the
/// current page context supplied by [contextProvider].
class GlobalAssistantHost extends StatefulWidget {
  const GlobalAssistantHost({
    super.key,
    required this.l10n,
    required this.child,
    required this.contextProvider,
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
    this.notebookEnvProvider,
    this.knowledgeRetrieverLoader,
    this.onActiveModelChanged,
    this.onHfHostChanged,
    this.onHfTokenChanged,
    this.hideOnAssistantPage = false,
    this.enabled = true,
    this.floatingButton = true,
  });

  final L10n l10n;
  final Widget child;
  final Map<String, dynamic> Function() contextProvider;
  final AssistantEngineController? controller;
  final LlmEngine? engine;
  final Object? coreBridge;
  final ModelStorage? storage;
  final List<ModelSpec> catalog;
  final String? activeModelId;
  final GgufInspector? ggufInspector;
  final int llmThreads;
  final int llmMaxCtx;
  final String? hfHost;
  final String? hfToken;
  final Map<String, dynamic> Function()? notebookEnvProvider;
  final Future<KnowledgeRetriever?> Function()? knowledgeRetrieverLoader;
  final Future<void> Function(String? id)? onActiveModelChanged;
  final Future<void> Function(String host)? onHfHostChanged;
  final Future<void> Function(String token)? onHfTokenChanged;
  final bool hideOnAssistantPage;
  final bool enabled;
  final bool floatingButton;

  @override
  State<GlobalAssistantHost> createState() => _GlobalAssistantHostState();
}

class _GlobalAssistantHostState extends State<GlobalAssistantHost> {
  bool _open = false;
  bool _instantiated = false;

  /// Keeps the shell subtree alive when the host crosses the dock threshold
  /// and moves between the overlay and docked layouts.
  final _hostChildKey = GlobalKey();
  AssistantEngineController? _controller;
  ModelMemoryLifecycle? _lifecycle;
  bool _ownsController = false;

  @override
  void initState() {
    super.initState();
    if (widget.enabled) _bindController();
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
    _configureController();
    if (_ownsController) {
      _lifecycle = ModelMemoryLifecycle(controller: controller);
      unawaited(
        controller.detectResourceProfile().then((profile) {
          if (_controller == controller) _lifecycle?.setProfile(profile);
        }),
      );
    }
    unawaited(controller.resolveSelection());
  }

  void _unbindController() {
    final old = _controller;
    _lifecycle?.dispose();
    _lifecycle = null;
    if (_ownsController) old?.dispose();
    _controller = null;
    _ownsController = false;
  }

  void _configureController() {
    _controller?.configure(
      activeModelId: widget.activeModelId,
      storage: widget.storage,
      catalog: widget.catalog,
      ggufInspector: widget.ggufInspector,
      llmThreads: widget.llmThreads,
      llmMaxCtx: widget.llmMaxCtx,
    );
  }

  @override
  void didUpdateWidget(covariant GlobalAssistantHost oldWidget) {
    super.didUpdateWidget(oldWidget);
    if (!widget.enabled) {
      // Tear the binding down without touching the runtime while disabled.
      if (_controller != null || _lifecycle != null) _unbindController();
    } else if (oldWidget.controller != widget.controller ||
        _controller == null) {
      _unbindController();
      _bindController();
    } else {
      _configureController();
      if (oldWidget.activeModelId != widget.activeModelId) {
        final controller = _controller!;
        final wasLoaded = controller.isLoaded;
        unawaited(
          controller.resolveSelection().then((_) async {
            if (!mounted || _controller != controller) return;
            if (wasLoaded && controller.isLoaded) {
              await controller.loadActiveModel();
            }
          }),
        );
      }
    }
    if (!widget.enabled || !widget.floatingButton) {
      // The disabled host must not keep a hidden panel tree or model loaded.
      _open = false;
      _instantiated = false;
    }
  }

  @override
  void dispose() {
    _unbindController();
    super.dispose();
  }

  void _show() {
    if (!widget.enabled || !widget.floatingButton) return;
    _controller?.cancelIdleUnload();
    setState(() {
      _instantiated = true;
      _open = true;
    });
  }

  void _toggle() {
    if (_open) {
      _close();
    } else {
      _show();
    }
  }

  void _close() {
    if (!_open) return;
    setState(() => _open = false);
    _controller?.scheduleIdleUnload();
  }

  String _contextTitle() {
    final context = widget.contextProvider();
    final title = context['title'] ?? context['page'];
    return title == null ? '' : '$title';
  }

  @override
  Widget build(BuildContext context) {
    if (!widget.enabled) {
      // Completely hide the host: no FAB, no offstage AssistantPage and no
      // native engine calls while the assistant is disabled in settings.
      return widget.child;
    }
    final c = context.colors;
    final scopedChild = KeyedSubtree(
      key: _hostChildKey,
      child: AssistantHostScope(
        enabled: widget.floatingButton,
        open: _open,
        onToggle: _toggle,
        child: widget.child,
      ),
    );
    return LayoutBuilder(
      builder: (context, constraints) {
        final dockable = constraints.maxWidth >= OdeBreakpoints.assistantDock;
        if (dockable) {
          return Stack(
            children: [
              Positioned.fill(
                child: Row(
                  crossAxisAlignment: CrossAxisAlignment.stretch,
                  children: [
                    Expanded(child: scopedChild),
                    if (_instantiated) ...[
                      if (_open) Container(width: 1, color: c.line),
                      Offstage(
                        offstage: !_open,
                        child: IgnorePointer(
                          ignoring: !_open,
                          child: SizedBox(
                            width: 400,
                            child: _panel(
                              context,
                              compact: false,
                              docked: true,
                              pageTitle: _contextTitle(),
                            ),
                          ),
                        ),
                      ),
                    ],
                  ],
                ),
              ),
            ],
          );
        }
        return Stack(
          children: [
            Positioned.fill(child: scopedChild),
            if (_open)
              Positioned.fill(
                child: ModalBarrier(
                  key: const ValueKey('global-assistant-barrier'),
                  dismissible: true,
                  onDismiss: _close,
                  color: Theme.of(context).colorScheme.scrim
                      .withValues(alpha: 0.38),
                ),
              ),
            // From the desktop sidebar breakpoint up the shell header owns the
            // assistant trigger, so no floating button duplicates it. Between
            // the sidebar and the dock threshold the panel opens as an overlay
            // sheet instead of squeezing the workspace.
            if (!_open &&
                !widget.hideOnAssistantPage &&
                widget.floatingButton &&
                constraints.maxWidth < OdeBreakpoints.medium)
              PositionedDirectional(
                end: 16,
                bottom: 72,
                child: FloatingActionButton(
                  key: const ValueKey('global-assistant-fab'),
                  heroTag: 'global-assistant-fab',
                  tooltip: widget.l10n.t('assistant.open_global'),
                  onPressed: _show,
                  child: const Icon(Icons.psychology_alt_rounded),
                ),
              ),
            if (_instantiated)
              Positioned.fill(
                child: Offstage(
                  offstage: !_open,
                  child: IgnorePointer(
                    ignoring: !_open,
                    child: SafeArea(
                      child: LayoutBuilder(
                        builder: (context, constraints) {
                          final compact = constraints.maxWidth < 720;
                          final panel = _panel(
                            context,
                            compact: compact,
                            pageTitle: _contextTitle(),
                          );
                          if (compact) {
                            return Material(color: c.card, child: panel);
                          }
                          return Align(
                            alignment: AlignmentDirectional.centerEnd,
                            child: Padding(
                              padding: const EdgeInsets.all(16),
                              child: ConstrainedBox(
                                constraints: const BoxConstraints(
                                  maxWidth: 480,
                                ),
                                child: panel,
                              ),
                            ),
                          );
                        },
                      ),
                    ),
                  ),
                ),
              ),
          ],
        );
      },
    );
  }

  Widget _panel(
    BuildContext context, {
    required bool compact,
    required String pageTitle,
    bool docked = false,
  }) {
    final c = context.colors;
    final l10n = widget.l10n;
    return Material(
      key: const ValueKey('global-assistant-panel'),
      color: c.card,
      elevation: compact || docked ? 0 : 12,
      borderRadius: compact
          ? BorderRadius.zero
          : docked
          ? BorderRadius.zero
          : BorderRadius.circular(24),
      clipBehavior: Clip.antiAlias,
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.stretch,
        children: [
          Padding(
            padding: const EdgeInsetsDirectional.fromSTEB(16, 10, 8, 10),
            child: Row(
              children: [
                Icon(Icons.psychology_alt_rounded, color: c.accent),
                const SizedBox(width: OdeSpace.sm),
                Expanded(
                  child: Column(
                    crossAxisAlignment: CrossAxisAlignment.start,
                    children: [
                      Text(
                        l10n.t('assistant.title'),
                        style: Theme.of(context).textTheme.titleMedium
                            ?.copyWith(fontWeight: FontWeight.w700),
                      ),
                      if (pageTitle.isNotEmpty)
                        Text(
                          l10n.t('assistant.asking_from', {'page': pageTitle}),
                          style: Theme.of(context).textTheme.bodySmall,
                          maxLines: 1,
                          overflow: TextOverflow.ellipsis,
                        ),
                    ],
                  ),
                ),
                IconButton(
                  key: ValueKey(
                    docked
                        ? 'assistant-panel-toggle'
                        : 'global-assistant-close',
                  ),
                  tooltip: l10n.t('assistant.close'),
                  onPressed: _close,
                  icon: const Icon(Icons.close_rounded),
                ),
              ],
            ),
          ),
          Divider(height: 1, color: c.line),
          Expanded(
            child: AssistantPage(
              key: const ValueKey('global-assistant-page'),
              l10n: l10n,
              embedded: true,
              controller: _controller,
              engine: widget.engine,
              coreBridge: widget.coreBridge,
              storage: widget.storage,
              catalog: widget.catalog,
              activeModelId: widget.activeModelId,
              ggufInspector: widget.ggufInspector,
              llmThreads: widget.llmThreads,
              llmMaxCtx: widget.llmMaxCtx,
              hfHost: widget.hfHost,
              hfToken: widget.hfToken,
              notebookEnvProvider: widget.notebookEnvProvider,
              knowledgeRetrieverLoader: widget.knowledgeRetrieverLoader,
              contextProvider: widget.contextProvider,
              onActiveModelChanged: widget.onActiveModelChanged,
              onHfHostChanged: widget.onHfHostChanged,
              onHfTokenChanged: widget.onHfTokenChanged,
              autoIdleUnload: true,
            ),
          ),
        ],
      ),
    );
  }
}
