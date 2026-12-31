import 'dart:async';

import 'package:flutter/material.dart';
import 'package:flutter/rendering.dart';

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
import 'package:infinit/src/shared/i18n/i18n_keys.g.dart';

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
    this.hideFloatingButton = false,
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

  /// Hides the floating trigger on routes that own the full surface or already
  /// offer their own assistant entry (for example the hosted study browser).
  final bool hideFloatingButton;
  final bool enabled;
  final bool floatingButton;

  @override
  State<GlobalAssistantHost> createState() => _GlobalAssistantHostState();
}

class _GlobalAssistantHostState extends State<GlobalAssistantHost> {
  bool _open = false;
  bool _expanded = false;
  bool _instantiated = false;
  bool _scrolling = false;
  Timer? _scrollTimer;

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
      _expanded = false;
      _instantiated = false;
      _scrollTimer?.cancel();
      _scrolling = false;
    }
  }

  @override
  void dispose() {
    _scrollTimer?.cancel();
    _unbindController();
    super.dispose();
  }

  /// Steps the floating trigger aside while the reader scrolls, then brings it
  /// back once the page settles so it never sits on top of moving content.
  bool _onScrollNotification(ScrollNotification notification) {
    if (notification is ScrollStartNotification ||
        notification is ScrollUpdateNotification) {
      _scrollTimer?.cancel();
      if (!_scrolling) setState(() => _scrolling = true);
    } else if (notification is ScrollEndNotification ||
        (notification is UserScrollNotification &&
            notification.direction == ScrollDirection.idle)) {
      _scrollTimer?.cancel();
      if (_scrolling) {
        _scrollTimer = Timer(const Duration(milliseconds: 550), () {
          if (mounted && _scrolling) setState(() => _scrolling = false);
        });
      }
    }
    return false;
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
    setState(() {
      _open = false;
      _expanded = false;
    });
    _controller?.scheduleIdleUnload();
  }

  void _toggleExpanded() {
    if (!_open) return;
    setState(() => _expanded = !_expanded);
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
    final scopedChild = NotificationListener<ScrollNotification>(
      onNotification: _onScrollNotification,
      child: KeyedSubtree(
        key: _hostChildKey,
        child: AssistantHostScope(
          enabled: widget.floatingButton,
          open: _open,
          onToggle: _toggle,
          child: widget.child,
        ),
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
                          child: AnimatedContainer(
                            duration: OdeMotion.of(context, OdeMotion.base),
                            curve: Curves.easeOutCubic,
                            width: _expanded
                                ? (constraints.maxWidth * 0.52).clamp(
                                    400.0,
                                    720.0,
                                  )
                                : 400,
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
                !_fabHidden(context) &&
                widget.floatingButton &&
                constraints.maxWidth < OdeBreakpoints.medium)
              PositionedDirectional(
                end: 12,
                bottom: 12 + MediaQuery.paddingOf(context).bottom,
                child: _AssistantFab(
                  label: widget.l10n.t(I18nKeys.assistant_open_global),
                  onTap: _show,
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
                          final expanded = _expanded && !compact;
                          final width = expanded
                              ? (constraints.maxWidth - 32).clamp(480.0, 760.0)
                              : (constraints.maxWidth - 32).clamp(280.0, 480.0);
                          return Align(
                            alignment: AlignmentDirectional.centerEnd,
                            child: Padding(
                              padding: const EdgeInsets.all(16),
                              child: AnimatedContainer(
                                duration: OdeMotion.of(context, OdeMotion.base),
                                curve: Curves.easeOutCubic,
                                width: width,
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

  bool _fabHidden(BuildContext context) =>
      !widget.floatingButton ||
      widget.hideOnAssistantPage ||
      widget.hideFloatingButton ||
      _scrolling ||
      View.of(context).viewInsets.bottom > 0;

  Widget _panel(
    BuildContext context, {
    required bool compact,
    required String pageTitle,
    bool docked = false,
  }) {
    final c = context.colors;
    final radius = compact || docked
        ? BorderRadius.zero
        : BorderRadius.circular(OdeRadius.xxl);
    return Material(
      key: const ValueKey('global-assistant-panel'),
      color: c.card,
      elevation: compact || docked ? 0 : 12,
      borderRadius: radius,
      clipBehavior: Clip.antiAlias,
      child: DecoratedBox(
        decoration: BoxDecoration(
          borderRadius: radius,
          border: compact
              ? null
              : Border.all(color: c.line, width: OdeBorder.hairline),
        ),
        child: AssistantPage(
          key: const ValueKey('global-assistant-page'),
          l10n: widget.l10n,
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
          onPanelClose: _close,
          onPanelExpand: compact ? null : _toggleExpanded,
          panelExpanded: _expanded,
          panelDocked: docked,
        ),
      ),
    );
  }
}

/// Compact assistant trigger: a 42 dp visual circle inside a full 48 dp tap
/// target, so it stays reachable without covering dense phone content.
class _AssistantFab extends StatelessWidget {
  const _AssistantFab({required this.label, required this.onTap});

  final String label;
  final VoidCallback onTap;

  @override
  Widget build(BuildContext context) {
    final scheme = Theme.of(context).colorScheme;
    final dark = Theme.of(context).brightness == Brightness.dark;
    return Semantics(
      button: true,
      label: label,
      onTap: onTap,
      child: Tooltip(
        message: label,
        excludeFromSemantics: true,
        child: SizedBox(
          width: OdeTarget.min,
          height: OdeTarget.min,
          child: Material(
            type: MaterialType.transparency,
            child: InkWell(
              key: const ValueKey('global-assistant-fab'),
              excludeFromSemantics: true,
              onTap: onTap,
              customBorder: const CircleBorder(),
              splashColor: scheme.primary.withValues(alpha: 0.18),
              highlightColor: scheme.primary.withValues(alpha: 0.10),
              child: Center(
                child: Container(
                  width: 42,
                  height: 42,
                  decoration: BoxDecoration(
                    color: scheme.primary,
                    shape: BoxShape.circle,
                    boxShadow: OdeElevation.card(dark),
                  ),
                  child: Icon(
                    Icons.psychology_alt_rounded,
                    size: 20,
                    color: scheme.onPrimary,
                  ),
                ),
              ),
            ),
          ),
        ),
      ),
    );
  }
}
