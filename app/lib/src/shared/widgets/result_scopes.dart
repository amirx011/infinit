part of 'widgets.dart';

/// A solved result offered to the local reasoning assistant.
class AssistantExplainRequest {
  const AssistantExplainRequest({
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
}

/// Opens the assistant with a seeded problem, steps and exact result.
/// Absent outside the app shell or in bare widget tests.
class AssistantActionsScope extends InheritedWidget {
  const AssistantActionsScope({
    super.key,
    required this.onExplain,
    required super.child,
  });

  final void Function(AssistantExplainRequest request) onExplain;

  static AssistantActionsScope? maybeOf(BuildContext context) {
    return context.dependOnInheritedWidgetOfExactType<AssistantActionsScope>();
  }

  @override
  bool updateShouldNotify(AssistantActionsScope oldWidget) => false;
}

/// The live state a page currently shows, published by shared widgets such as
/// [ResultView] so the global assistant can read the current page.
///
/// It is a plain holder, not a [ChangeNotifier]: reporting from `build` must
/// not trigger another frame.  The shell clears it when the page changes.
class AssistantPageReading {
  Map<String, dynamic>? _result;

  Map<String, dynamic>? get result =>
      _result == null ? null : Map<String, dynamic>.unmodifiable(_result!);

  Map<String, dynamic> get snapshot =>
      _result == null ? const {} : Map<String, dynamic>.of(_result!);

  void reportResult(Map<String, dynamic> value) {
    _result = {
      for (final entry in value.entries)
        if (entry.value != null &&
            (entry.value is! String ||
                (entry.value as String).trim().isNotEmpty))
          entry.key: entry.value,
    };
  }

  void clearResult() {
    _result = null;
  }
}

/// Makes the current page's [AssistantPageReading] reachable from widgets.
class AssistantPageReadingScope extends InheritedWidget {
  const AssistantPageReadingScope({
    super.key,
    required this.reading,
    required super.child,
  });

  final AssistantPageReading reading;

  static AssistantPageReading? maybeOf(BuildContext context) {
    return context
        .dependOnInheritedWidgetOfExactType<AssistantPageReadingScope>()
        ?.reading;
  }

  @override
  bool updateShouldNotify(AssistantPageReadingScope oldWidget) =>
      !identical(reading, oldWidget.reading);
}

/// Tells a [ResultView] that its plot already lives in a dedicated pane.
///
/// On a wide monitor the two-pane workbench docks the plot to the right of the
/// input and answer, so the result must not repeat it as a tab.
class ResultPlotPaneScope extends InheritedWidget {
  const ResultPlotPaneScope({
    super.key,
    this.docked = false,
    required super.child,
  });

  final bool docked;

  static bool dockedOf(BuildContext context) {
    return context
            .dependOnInheritedWidgetOfExactType<ResultPlotPaneScope>()
            ?.docked ??
        false;
  }

  @override
  bool updateShouldNotify(ResultPlotPaneScope oldWidget) =>
      docked != oldWidget.docked;
}

/// Tells a chart inside the docked plot pane that it owns the pane height.
///
/// The workbench gives the right pane a fixed tall slot so the graph reads
/// like a graphing canvas instead of a short inline card. Chart cards check
/// this scope together with tight incoming height and stretch their canvas to
/// the pane; everywhere else plots keep their natural inline height.
class PlotPaneScope extends InheritedWidget {
  const PlotPaneScope({super.key, required super.child});

  static bool fills(BuildContext context) =>
      context.dependOnInheritedWidgetOfExactType<PlotPaneScope>() != null;

  @override
  bool updateShouldNotify(PlotPaneScope oldWidget) => false;
}

/// Lets a solved workbench append its problem to the active notebook without
/// knowing where the shared workspace lives.  Absent outside the app shell.
class NotebookActionsScope extends InheritedWidget {
  const NotebookActionsScope({
    super.key,
    required this.onSend,
    required super.child,
  });

  final Future<void> Function(String source) onSend;

  static NotebookActionsScope? maybeOf(BuildContext context) {
    return context.dependOnInheritedWidgetOfExactType<NotebookActionsScope>();
  }

  @override
  bool updateShouldNotify(NotebookActionsScope oldWidget) => false;
}

