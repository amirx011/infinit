part of 'charts.dart';

/// Shared interaction state for a [MathPlot]: zoom/pan, grid visibility and
/// which labelled series the reader has hidden through the legend pills.
///
/// A controller lets the plot card's toolbar drive the canvas while the plot
/// itself stays a pure coordinate system.  Callers that show a bare [MathPlot]
/// can omit it and the widget keeps an internal one.
class MathPlotController extends ChangeNotifier {
  PlotWindow? _view;
  bool? _showGrid;
  final Set<String> _hidden = <String>{};

  PlotWindow? get view => _view;
  bool? get showGridOverride => _showGrid;
  Set<String> get hiddenLabels => Set<String>.unmodifiable(_hidden);

  bool isHidden(String label) => _hidden.contains(label);

  PlotWindow effectiveWindow(PlotWindow base) => _view ?? base;

  bool gridVisible(PlotSpec spec) => _showGrid ?? spec.showGrid;

  void resetView() {
    if (_view == null) return;
    _view = null;
    notifyListeners();
  }

  void reset() {
    _view = null;
    _showGrid = null;
    _hidden.clear();
    notifyListeners();
  }

  void toggleGrid(PlotSpec spec) {
    _showGrid = !gridVisible(spec);
    notifyListeners();
  }

  void toggleLabel(String label) {
    if (!_hidden.remove(label)) _hidden.add(label);
    notifyListeners();
  }

  void setView(PlotWindow view) {
    _view = view;
    notifyListeners();
  }

  PlotWindow _clamped(PlotWindow base, PlotWindow next) {
    final xSpan = next.xSpan.clamp(base.xSpan / 64, base.xSpan * 4);
    final ySpan = next.ySpan.clamp(base.ySpan / 64, base.ySpan * 4);
    final cx = (next.x0 + next.x1) / 2;
    final cy = (next.y0 + next.y1) / 2;
    return PlotWindow(
      cx - xSpan / 2,
      cx + xSpan / 2,
      cy - ySpan / 2,
      cy + ySpan / 2,
    );
  }

  void zoomBy(PlotWindow base, double factor) {
    if (!(factor > 0) || !factor.isFinite) return;
    final current = effectiveWindow(base);
    if ((current.xSpan - base.xSpan).abs() < 1e-12 &&
        (factor - 1).abs() < 1e-12) {
      return;
    }
    final next = _clamped(
      base,
      PlotWindow(
        current.x0,
        current.x1,
        current.y0,
        current.y1,
      ),
    );
    final cx = (next.x0 + next.x1) / 2;
    final cy = (next.y0 + next.y1) / 2;
    final xSpan = next.xSpan / factor;
    final ySpan = next.ySpan / factor;
    final zoomed = _clamped(
      base,
      PlotWindow(cx - xSpan / 2, cx + xSpan / 2, cy - ySpan / 2, cy + ySpan / 2),
    );
    _view = _isBase(base, zoomed) ? null : zoomed;
    notifyListeners();
  }

  void zoomAt(PlotWindow base, Offset focal, Rect rect, double factor) {
    if (rect.width <= 0 || rect.height <= 0 || !(factor > 0)) return;
    final current = effectiveWindow(base);
    final fx = ((focal.dx - rect.left) / rect.width).clamp(0.0, 1.0);
    final fy = ((focal.dy - rect.top) / rect.height).clamp(0.0, 1.0);
    final dataX = current.x0 + fx * current.xSpan;
    final dataY = current.y1 - fy * current.ySpan;
    final xSpan = current.xSpan / factor;
    final ySpan = current.ySpan / factor;
    final next = _clamped(
      base,
      PlotWindow(
        dataX - fx * xSpan,
        dataX + (1 - fx) * xSpan,
        dataY - (1 - fy) * ySpan,
        dataY + fy * ySpan,
      ),
    );
    _view = _isBase(base, next) ? null : next;
    notifyListeners();
  }

  void panBy(PlotWindow base, Offset deltaPixels, Size size) {
    if (size.width <= 0 || size.height <= 0) return;
    final current = effectiveWindow(base);
    final dx = deltaPixels.dx / size.width * current.xSpan;
    final dy = deltaPixels.dy / size.height * current.ySpan;
    final next = _clamped(
      base,
      PlotWindow(
        current.x0 - dx,
        current.x1 - dx,
        current.y0 + dy,
        current.y1 + dy,
      ),
    );
    _view = _isBase(base, next) ? null : next;
    notifyListeners();
  }

  static bool _isBase(PlotWindow base, PlotWindow candidate) =>
      (candidate.x0 - base.x0).abs() < base.xSpan * 1e-6 &&
      (candidate.x1 - base.x1).abs() < base.xSpan * 1e-6 &&
      (candidate.y0 - base.y0).abs() < base.ySpan * 1e-6 &&
      (candidate.y1 - base.y1).abs() < base.ySpan * 1e-6;
}

/// Responsive plot height: compact phones stay around 250-280 dp, wide
/// desktops grow to a generous 360-440 dp, and mid-size screens keep the
/// caller's requested height.
double responsivePlotHeight(BuildContext context, double requested) {
  final width = MediaQuery.sizeOf(context).width;
  if (width < 600) return requested.clamp(240.0, 280.0);
  if (width >= 1024) return requested.clamp(340.0, 440.0);
  return requested;
}

/// Height a fullscreen [MathPlot] can use, leaving room for the legend pills
/// and optional caption below the canvas.
double fullscreenPlotHeight(
  double available,
  PlotSpec spec, {
  String? caption,
}) {
  final legendRows = spec.legend.length > 4 ? 2.0 : 1.0;
  final legend = spec.legend.isEmpty ? 0.0 : 10.0 + legendRows * 30.0;
  final cap = caption == null ? 0.0 : 34.0;
  return math.max(180.0, available - legend - cap - 6);
}

/// One compact icon action in a [PlotToolbar].  Implemented without a
/// [Material] ancestor's ink layer so schematic canvases can keep their
/// painting tree minimal while still offering hover and press feedback.
class PlotActionButton extends StatefulWidget {
  const PlotActionButton({
    super.key,
    required this.icon,
    required this.tooltip,
    this.onPressed,
    this.active = false,
    this.size = 18,
  });

  final IconData icon;
  final String tooltip;
  final VoidCallback? onPressed;
  final bool active;
  final double size;

  @override
  State<PlotActionButton> createState() => _PlotActionButtonState();
}

class _PlotActionButtonState extends State<PlotActionButton> {
  bool _hover = false;
  bool _down = false;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final radius = BorderRadius.circular(OdeRadius.sm);
    final enabled = widget.onPressed != null;
    final background = widget.active
        ? c.accentSoft
        : _down && enabled
        ? c.line.withValues(alpha: 0.55)
        : _hover && enabled
        ? c.cardAlt
        : Colors.transparent;
    return Tooltip(
      message: widget.tooltip,
      child: Semantics(
        button: true,
        enabled: enabled,
        label: widget.tooltip,
        child: MouseRegion(
          cursor: enabled
              ? SystemMouseCursors.click
              : SystemMouseCursors.basic,
          onEnter: (_) => setState(() => _hover = true),
          onExit: (_) => setState(() {
            _hover = false;
            _down = false;
          }),
          child: GestureDetector(
            behavior: HitTestBehavior.opaque,
            onTapDown: enabled ? (_) => setState(() => _down = true) : null,
            onTapUp: enabled ? (_) => setState(() => _down = false) : null,
            onTapCancel: enabled ? () => setState(() => _down = false) : null,
            onTap: widget.onPressed,
            child: AnimatedContainer(
              duration: const Duration(milliseconds: 120),
              curve: Curves.easeOut,
              width: 34,
              height: 34,
              decoration: BoxDecoration(
                color: background,
                borderRadius: radius,
                border: Border.all(
                  color: widget.active
                      ? c.accent.withValues(alpha: 0.24)
                      : Colors.transparent,
                ),
              ),
              alignment: Alignment.center,
              child: Icon(
                widget.icon,
                size: widget.size,
                color: !enabled
                    ? c.muted.withValues(alpha: 0.45)
                    : widget.active
                    ? c.accent
                    : _hover
                    ? c.text
                    : c.muted,
              ),
            ),
          ),
        ),
      ),
    );
  }
}

/// Unified chart toolbar: zoom, reset, grid and fullscreen actions.
class PlotToolbar extends StatelessWidget {
  const PlotToolbar({
    super.key,
    this.onZoomIn,
    this.onZoomOut,
    this.onReset,
    this.onToggleGrid,
    this.gridVisible,
    this.onFullscreen,
    this.resetTooltip,
    this.extra = const <Widget>[],
  });

  final VoidCallback? onZoomIn;
  final VoidCallback? onZoomOut;
  final VoidCallback? onReset;
  final VoidCallback? onToggleGrid;
  final bool? gridVisible;
  final VoidCallback? onFullscreen;
  final String? resetTooltip;
  final List<Widget> extra;

  @override
  Widget build(BuildContext context) {
    final l10n = L10n.of(context);
    final actions = <Widget>[
      ...extra,
      if (onZoomIn != null)
        PlotActionButton(
          key: const ValueKey('plot-zoom-in'),
          icon: Icons.add_rounded,
          tooltip: l10n.t(I18nKeys.ui_zoom_in),
          onPressed: onZoomIn,
        ),
      if (onZoomOut != null)
        PlotActionButton(
          key: const ValueKey('plot-zoom-out'),
          icon: Icons.remove_rounded,
          tooltip: l10n.t(I18nKeys.ui_zoom_out),
          onPressed: onZoomOut,
        ),
      if (onReset != null)
        PlotActionButton(
          key: const ValueKey('plot-reset-view'),
          icon: Icons.restart_alt_rounded,
          tooltip: resetTooltip ?? l10n.t(I18nKeys.ui_reset_view),
          onPressed: onReset,
        ),
      if (onToggleGrid != null)
        PlotActionButton(
          key: const ValueKey('plot-toggle-grid'),
          icon: Icons.grid_4x4_rounded,
          tooltip: l10n.t(I18nKeys.ui_toggle_grid),
          active: gridVisible ?? false,
          onPressed: onToggleGrid,
        ),
      if (onFullscreen != null)
        PlotActionButton(
          key: const ValueKey('plot-fullscreen'),
          icon: Icons.fullscreen_rounded,
          tooltip: l10n.t(I18nKeys.ui_fullscreen),
          onPressed: onFullscreen,
        ),
    ];
    if (actions.isEmpty) return const SizedBox.shrink();
    return Wrap(
      spacing: 2,
      runSpacing: 2,
      crossAxisAlignment: WrapCrossAlignment.center,
      alignment: WrapAlignment.end,
      children: actions,
    );
  }
}

/// Unified chart card: hairline frame, accent header bar, title/formula and
/// toolbar on the end.  When [fullscreen] is supplied the toolbar gains a
/// fullscreen button that opens a themed modal with a generous canvas.
class PlotCard extends StatelessWidget {
  const PlotCard({
    super.key,
    required this.child,
    this.title,
    this.header,
    this.accent,
    this.actions = const <Widget>[],
    this.fullscreen,
    this.padding = const EdgeInsets.all(18),
    this.framed = true,
  });

  final Widget child;
  final String? title;

  /// Optional widget shown in place of (or before) the plain [title], for
  /// example a typeset formula line.
  final Widget? header;
  final Color? accent;
  final List<Widget> actions;
  final Widget Function(BuildContext context, double height)? fullscreen;
  final EdgeInsetsGeometry padding;
  final bool framed;

  Future<void> _openFullscreen(BuildContext context) {
    final c = context.colors;
    final l10n = L10n.of(context);
    final bar = accent ?? c.accent;
    return showDialog<void>(
      context: context,
      barrierColor: c.background.withValues(alpha: 0.86),
      builder: (dialogContext) {
        return Dialog.fullscreen(
          backgroundColor: c.background,
          child: SafeArea(
            child: Padding(
              padding: const EdgeInsets.all(12),
              child: Column(
                crossAxisAlignment: CrossAxisAlignment.stretch,
                children: [
                  Row(
                    children: [
                      Container(
                        width: 3,
                        height: 18,
                        decoration: BoxDecoration(
                          color: bar,
                          borderRadius: BorderRadius.circular(4),
                        ),
                      ),
                      const SizedBox(width: 9),
                      Expanded(
                        child: header ??
                            MathText(
                              title ?? l10n.t(I18nKeys.ui_graph),
                              style: Theme.of(dialogContext)
                                  .textTheme
                                  .titleMedium
                                  ?.copyWith(fontSize: OdeType.body),
                            ),
                      ),
                      IconButton(
                        tooltip: l10n.t(I18nKeys.ui_exit_fullscreen),
                        onPressed: () => Navigator.of(dialogContext).pop(),
                        icon: const Icon(Icons.fullscreen_exit_rounded),
                      ),
                    ],
                  ),
                  const SizedBox(height: 10),
                  Expanded(
                    child: LayoutBuilder(
                      builder: (context, constraints) {
                        final height = math.max(
                          180.0,
                          constraints.maxHeight,
                        );
                        return SingleChildScrollView(
                          child: fullscreen!(context, height),
                        );
                      },
                    ),
                  ),
                ],
              ),
            ),
          ),
        );
      },
    );
  }

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final bar = accent ?? c.accent;
    // On the docked desktop plot pane the card receives the pane's tight
    // height. Stretch the canvas to that height so the graph reads like a
    // graphing workspace instead of a short card floating at the top.
    return LayoutBuilder(
      builder: (context, constraints) {
        final fill =
            PlotPaneScope.fills(context) &&
            constraints.hasBoundedHeight &&
            (constraints.maxHeight - constraints.minHeight).abs() < 0.01;
        final hasHeader = header != null || title != null;
        final content = Column(
          crossAxisAlignment: CrossAxisAlignment.stretch,
          children: [
            if (hasHeader || actions.isNotEmpty) ...[
              _PlotCardHeader(
                title: title,
                header: header,
                bar: bar,
                actions: [
                  ...actions,
                  if (fullscreen != null)
                    PlotActionButton(
                      key: const ValueKey('plot-fullscreen'),
                      icon: Icons.fullscreen_rounded,
                      tooltip: L10n.of(context).t(I18nKeys.ui_fullscreen),
                      onPressed: () => _openFullscreen(context),
                    ),
                ],
              ),
              const SizedBox(height: 12),
            ],
            if (fill)
              Expanded(
                child: _PlotFillScope(fills: true, child: child),
              )
            else
              _PlotFillScope(fills: false, child: child),
          ],
        );
        if (!framed) return content;
        return Container(
          decoration: BoxDecoration(
            color: c.card,
            borderRadius: BorderRadius.circular(22),
            border: Border.all(color: c.line),
          ),
          padding: padding,
          child: content,
        );
      },
    );
  }
}

/// Tells a chart body that [PlotCard] stretched it to the docked pane height,
/// so canvases and rows inside it may flex instead of using fixed heights.
class _PlotFillScope extends InheritedWidget {
  const _PlotFillScope({required this.fills, required super.child});

  final bool fills;

  static bool fillsOf(BuildContext context) =>
      context.dependOnInheritedWidgetOfExactType<_PlotFillScope>()?.fills ??
      false;

  @override
  bool updateShouldNotify(_PlotFillScope oldWidget) =>
      fills != oldWidget.fills;
}

class _PlotCardHeader extends StatelessWidget {
  const _PlotCardHeader({
    required this.title,
    required this.header,
    required this.bar,
    required this.actions,
  });

  final String? title;
  final Widget? header;
  final Color bar;
  final List<Widget> actions;

  @override
  Widget build(BuildContext context) {
    final l10n = L10n.of(context);
    final label =
        header ??
        MathText(
          title ?? l10n.t(I18nKeys.ui_graph),
          style: Theme.of(
            context,
          ).textTheme.titleMedium?.copyWith(fontSize: OdeType.body),
        );
    final lead = Row(
      children: [
        Container(
          width: 3,
          height: 17,
          decoration: BoxDecoration(
            color: bar,
            borderRadius: BorderRadius.circular(4),
          ),
        ),
        const SizedBox(width: 9),
        Expanded(child: label),
      ],
    );
    final toolbar = Wrap(
      spacing: 2,
      runSpacing: 2,
      alignment: WrapAlignment.end,
      children: actions,
    );
    return LayoutBuilder(
      builder: (context, constraints) {
        if (constraints.maxWidth < 460) {
          return Column(
            crossAxisAlignment: CrossAxisAlignment.stretch,
            children: [
              lead,
              if (actions.isNotEmpty) ...[
                const SizedBox(height: 6),
                Align(alignment: AlignmentDirectional.centerEnd, child: toolbar),
              ],
            ],
          );
        }
        return Row(
          crossAxisAlignment: CrossAxisAlignment.center,
          children: [
            Expanded(child: lead),
            if (actions.isNotEmpty) ...[
              const SizedBox(width: 8),
              Flexible(child: toolbar),
            ],
          ],
        );
      },
    );
  }
}

/// A consistent loading placeholder for chart cards.
class PlotLoading extends StatelessWidget {
  const PlotLoading({super.key, required this.height, this.color});

  final double height;
  final Color? color;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    return SizedBox(
      height: height,
      child: Center(
        child: SizedBox(
          width: 26,
          height: 26,
          child: CircularProgressIndicator(
            strokeWidth: 2.4,
            color: color ?? c.accent,
          ),
        ),
      ),
    );
  }
}

/// Opens [MathPlot]-style content in a full-window themed modal.
Future<void> showPlotFullscreen(
  BuildContext context, {
  required Widget Function(BuildContext context, double height) builder,
  String? title,
  Widget? header,
  Color? accent,
}) {
  final c = context.colors;
  final l10n = L10n.of(context);
  final bar = accent ?? c.accent;
  return showDialog<void>(
    context: context,
    barrierColor: c.background.withValues(alpha: 0.86),
    builder: (dialogContext) {
      return Dialog.fullscreen(
        backgroundColor: c.background,
        child: SafeArea(
          child: Padding(
            padding: const EdgeInsets.all(12),
            child: Column(
              crossAxisAlignment: CrossAxisAlignment.stretch,
              children: [
                Row(
                  children: [
                    Container(
                      width: 3,
                      height: 18,
                      decoration: BoxDecoration(
                        color: bar,
                        borderRadius: BorderRadius.circular(4),
                      ),
                    ),
                    const SizedBox(width: 9),
                    Expanded(
                      child: header ??
                          MathText(
                            title ?? l10n.t(I18nKeys.ui_graph),
                            style: Theme.of(dialogContext).textTheme.titleMedium
                                ?.copyWith(fontSize: OdeType.body),
                          ),
                    ),
                    IconButton(
                      tooltip: l10n.t(I18nKeys.ui_exit_fullscreen),
                      onPressed: () => Navigator.of(dialogContext).pop(),
                      icon: const Icon(Icons.fullscreen_exit_rounded),
                    ),
                  ],
                ),
                const SizedBox(height: 10),
                Expanded(
                  child: LayoutBuilder(
                    builder: (context, constraints) {
                      final height = math.max(180.0, constraints.maxHeight);
                      return SingleChildScrollView(child: builder(context, height));
                    },
                  ),
                ),
              ],
            ),
          ),
        ),
      );
    },
  );
}

/// A complete interactive chart card backed by a [MathPlot].  Used by the
/// statistical, spline and distribution figures that do not sample through the
/// engine: it owns the zoom/grid controller and the fullscreen copy.
class InteractivePlot extends StatefulWidget {
  const InteractivePlot({
    super.key,
    required this.spec,
    this.title,
    this.header,
    this.caption,
    this.height = 280,
    this.readyKey,
    this.accent,
  });

  final PlotSpec spec;
  final String? title;
  final Widget? header;
  final String? caption;
  final double height;
  final Key? readyKey;
  final Color? accent;

  @override
  State<InteractivePlot> createState() => _InteractivePlotState();
}

class _InteractivePlotState extends State<InteractivePlot> {
  final _controller = MathPlotController();

  @override
  void dispose() {
    _controller.dispose();
    super.dispose();
  }

  @override
  Widget build(BuildContext context) {
    final base = resolvePlotBounds(widget.spec);
    final height = responsivePlotHeight(context, widget.height);
    return PlotCard(
      title: widget.title,
      header: widget.header,
      accent: widget.accent,
      actions: [
        PlotToolbar(
          onZoomIn: base == null
              ? null
              : () => _controller.zoomBy(base, 1.35),
          onZoomOut: base == null
              ? null
              : () => _controller.zoomBy(base, 1 / 1.35),
          onReset: _controller.resetView,
          onToggleGrid: () => _controller.toggleGrid(widget.spec),
          gridVisible: _controller.gridVisible(widget.spec),
        ),
      ],
      fullscreen: (context, available) => MathPlot(
        spec: widget.spec,
        height: fullscreenPlotHeight(
          available,
          widget.spec,
          caption: widget.caption,
        ),
        caption: widget.caption,
        controller: _controller,
      ),
      child: MathPlot(
        key: widget.readyKey,
        spec: widget.spec,
        height: height,
        caption: widget.caption,
        controller: _controller,
      ),
    );
  }
}

/// A hairline card for schematic (non-[MathPlot]) diagrams with zoom, pan,
/// reset and fullscreen controls.  The diagram itself is painted through
/// [builder] and scaled by an [InteractiveViewer], so dragging and pinching
/// work with mouse and touch alike.
class ZoomableDiagramCard extends StatefulWidget {
  const ZoomableDiagramCard({
    super.key,
    required this.builder,
    this.title,
    this.header,
    this.height = 300,
    this.accent,
  });

  final Widget Function(BuildContext context, double height) builder;
  final String? title;
  final Widget? header;
  final double height;
  final Color? accent;

  @override
  State<ZoomableDiagramCard> createState() => _ZoomableDiagramCardState();
}

class _ZoomableDiagramCardState extends State<ZoomableDiagramCard> {
  final _transform = TransformationController();

  @override
  void dispose() {
    _transform.dispose();
    super.dispose();
  }

  double get _scale => _transform.value.getMaxScaleOnAxis();

  void _zoomBy(double factor) {
    final next = (_scale * factor).clamp(0.5, 8.0);
    _transform.value = Matrix4.diagonal3Values(next, next, 1);
    setState(() {});
  }

  void _reset() {
    _transform.value = Matrix4.identity();
    setState(() {});
  }

  Widget _canvas(BuildContext context, double height) {
    return SizedBox(
      height: height,
      child: ClipRRect(
        borderRadius: BorderRadius.circular(16),
        child: InteractiveViewer(
          transformationController: _transform,
          minScale: 0.5,
          maxScale: 8,
          boundaryMargin: const EdgeInsets.all(80),
          onInteractionUpdate: (_) => setState(() {}),
          child: SizedBox.expand(child: widget.builder(context, height)),
        ),
      ),
    );
  }

  @override
  Widget build(BuildContext context) {
    return LayoutBuilder(
      builder: (context, constraints) {
        var height = responsivePlotHeight(context, widget.height);
        if (constraints.hasBoundedHeight) {
          final reserve = constraints.maxWidth < 460 ? 120.0 : 82.0;
          final fit = constraints.maxHeight - reserve;
          if (fit >= 120 && fit < height) height = fit;
        }
        return PlotCard(
          title: widget.title,
          header: widget.header,
          accent: widget.accent,
          actions: [
            PlotToolbar(
              onZoomIn: () => _zoomBy(1.3),
              onZoomOut: () => _zoomBy(1 / 1.3),
              onReset: _reset,
            ),
          ],
          fullscreen: (context, available) => SizedBox(
            height: available,
            child: ClipRRect(
              borderRadius: BorderRadius.circular(16),
              child: InteractiveViewer(
                minScale: 0.5,
                maxScale: 8,
                boundaryMargin: const EdgeInsets.all(80),
                child: SizedBox.expand(
                  child: widget.builder(context, available),
                ),
              ),
            ),
          ),
          child: _canvas(context, height),
        );
      },
    );
  }
}

/// Shared zoom/pan state for 2.5D canvases such as heat maps and geometry
/// scenes.  A controller keeps an inline canvas and its fullscreen copy in
/// sync when the toolbar or a gesture changes the view.
class PlotCanvasController extends ChangeNotifier {
  PlotCanvasController({this.minZoom = 0.6, this.maxZoom = 12.0});

  final double minZoom;
  final double maxZoom;
  double zoom = 1.0;
  Offset pan = Offset.zero;

  bool get isDefault => (zoom - 1.0).abs() < 1e-6 && pan == Offset.zero;

  void reset() {
    if (isDefault) return;
    zoom = 1.0;
    pan = Offset.zero;
    notifyListeners();
  }

  void zoomBy(double factor) {
    if (!(factor > 0) || !factor.isFinite) return;
    final next = (zoom * factor).clamp(minZoom, maxZoom);
    if ((next - zoom).abs() < 1e-6) return;
    zoom = next;
    notifyListeners();
  }

  void setView(double nextZoom, Offset nextPan) {
    final z = nextZoom.clamp(minZoom, maxZoom);
    if ((z - zoom).abs() < 1e-6 && nextPan == pan) return;
    zoom = z;
    pan = nextPan;
    notifyListeners();
  }
}
