import 'package:flutter/widgets.dart';

import '../models.dart';

/// Lets a workbench report a successful solve to the local library without
/// knowing which navigation slot it occupies.
///
/// [HomeScreen] installs one journal per page, capturing the current index, so
/// a page only supplies the input it solved and the answer it received.
class SolveJournal extends InheritedWidget {
  const SolveJournal({
    super.key,
    required this.record,
    required super.child,
  });

  final void Function(
    String input,
    String answer,
    Map<String, String> fields,
  )
  record;

  static SolveJournal? maybeOf(BuildContext context) =>
      context.dependOnInheritedWidgetOfExactType<SolveJournal>();

  @override
  bool updateShouldNotify(SolveJournal oldWidget) =>
      oldWidget.record != record;
}

/// Convenience for workbenches: report the problem and its answer to the
/// nearest journal, using the same answer preference as the result card.
extension SolveReporting on BuildContext {
  void recordSolve(
    String input,
    SolveResult result, [
    Map<String, String> fields = const {},
  ]) {
    final text = input.trim();
    if (text.isEmpty) return;
    final answer =
        result.solution?.plain ?? result.explicitY?.plain ?? result.error;
    SolveJournal.maybeOf(this)?.record(text, answer, fields);
  }
}
