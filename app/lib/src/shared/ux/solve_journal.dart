import 'package:flutter/widgets.dart';

/// Tells a workbench which navigation slot it occupies, so the result card can
/// save the problem to the bookmark list without knowing the shell's indices.
///
/// [HomeScreen] installs one journal per page.  Solving no longer writes a
/// history list; only the reader's bookmarks are kept.
class SolveJournal extends InheritedWidget {
  const SolveJournal({
    super.key,
    required this.page,
    required super.child,
  });

  /// Navigation index of the workbench this journal belongs to.
  final int page;

  static SolveJournal? maybeOf(BuildContext context) =>
      context.dependOnInheritedWidgetOfExactType<SolveJournal>();

  @override
  bool updateShouldNotify(SolveJournal oldWidget) => oldWidget.page != page;
}
