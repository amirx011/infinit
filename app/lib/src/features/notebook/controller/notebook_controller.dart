// Notebook semantics live here, not in the widget tree.
//
// The controller owns the document, the Dart-side session, the execution
// queue and the stale rules.  A page asks for an intent and renders the state;
// it never builds an environment from the cells above the cursor.
import 'dart:async';

import 'package:flutter/foundation.dart';

import '../../../engine/native_engine.dart';
import '../../../shared/i18n/l10n.dart';
import '../data/kernel_client.dart';
import '../model/kernel_result.dart';
import '../model/notebook_document.dart';
import '../model/notebook_session.dart';

class NotebookController extends ChangeNotifier {
  NotebookController({
    required this.document,
    required this.l10n,
    this.client,
    this.engineError,
  });

  final NotebookDocument document;
  final KernelClient? client;
  final String? engineError;
  L10n l10n;

  final NotebookSession session = NotebookSession();
  String? _focusRequest;
  int _epoch = 0;
  bool _runningAll = false;
  bool _disposed = false;
  _Removal? _lastRemoval;

  static final _functionDefinition = RegExp(
    r'^\s*([A-Za-z_]\w*)\s*\(\s*([A-Za-z_]\w*)\s*\)\s*:=\s*(.+)$',
  );
  static final _variableDefinition = RegExp(r'^\s*([A-Za-z_]\w*)\s*:=\s*(.+)$');
  static final _identifier = RegExp(r'^[A-Za-z_]\w*$');

  List<NotebookCell> get cells => document.cells;
  bool get runningAll => _runningAll;
  bool get busy => cells.any(
    (cell) =>
        cell.state == NotebookCellState.running ||
        cell.state == NotebookCellState.queued,
  );
  String? get focusRequest => _focusRequest;
  bool get canRun => client != null && !_runningAll && !busy;
  bool get hasUndo => _lastRemoval != null;
  List<CommittedDefinition> get definitions => session.definitions;

  NotebookCell? byId(String id) => document.byId(id);

  bool isStale(NotebookCell cell) {
    final stamp = cell.producedUnder;
    if (stamp == null) return false;
    if (cell.outputs.every(
      (output) =>
          output.kind == NotebookOutputKind.definition ||
          output.kind == NotebookOutputKind.note,
    )) {
      return false;
    }
    return stamp != session.stamp();
  }

  void setL10n(L10n value) {
    if (l10n.code == value.code) return;
    l10n = value;
    _notify();
  }

  void updateSource(String cellId, String source) {
    final cell = byId(cellId);
    if (cell == null) return;
    if (!document.setSource(cell, source)) return;
    if (cell.hasOutputs && cell.state != NotebookCellState.running) {
      cell.state = NotebookCellState.edited;
    }
    _notify();
  }

  NotebookCell addCell({String source = '', int? afterIndex}) {
    final cell = document.addCell(source: source, afterIndex: afterIndex);
    _focusRequest = cell.id;
    _notify();
    return cell;
  }

  NotebookCell? duplicateCellAfter(String cellId) {
    final index = document.indexOf(cellId);
    if (index < 0) return null;
    return addCell(source: document.cells[index].source, afterIndex: index);
  }

  Future<NotebookCell> insertAfter(
    String cellId,
    String source, {
    bool run = false,
  }) async {
    final index = document.indexOf(cellId);
    final cell = addCell(source: source, afterIndex: index < 0 ? null : index);
    _focusRequest = run ? null : cell.id;
    _notify();
    if (run) await runCell(cell.id);
    return cell;
  }

  void requestFocus(String cellId) {
    _focusRequest = cellId;
    _notify();
  }

  void consumeFocusRequest(String cellId) {
    if (_focusRequest != cellId) return;
    _focusRequest = null;
  }

  Future<void> removeCell(String cellId) async {
    final index = document.indexOf(cellId);
    if (index < 0) return;
    if (document.cells.length <= 1) return;
    final removed = byId(cellId)!;
    removed.runToken++;
    final commitIndex = session.commitIndexForCell(cellId);
    final commits = session.removeCell(cellId);
    document.removeCell(cellId);
    _lastRemoval = _Removal(
      cell: removed,
      index: index,
      commits: commits,
      commitIndex: commitIndex,
    );
    _refreshStale();
    _notify();
  }

  void undoRemove() {
    final removal = _lastRemoval;
    if (removal == null) return;
    _lastRemoval = null;
    document.insertCell(removal.cell, removal.index);
    session.restoreCell(removal.commits, index: removal.commitIndex);
    _focusRequest = removal.cell.id;
    _refreshStale();
    _notify();
  }

  Future<void> runCell(String cellId) async {
    if (!canRun) return;
    final cell = byId(cellId);
    if (cell == null) return;
    cell.runToken++;
    final token = cell.runToken;
    final epoch = _epoch;
    cell.state = NotebookCellState.running;
    cell.outputs = [];
    _notify();
    await _execute(cell, token: token, epoch: epoch);
  }

  Future<void> runAll() async {
    if (client == null || _runningAll) return;
    _runningAll = true;
    _epoch++;
    for (final cell in cells) {
      cell.runToken++;
      cell.outputs = [];
      cell.executionCount = null;
      cell.producedUnder = null;
      cell.state = NotebookCellState.idle;
    }
    session.reset();
    _notify();
    try {
      for (final cell in List<NotebookCell>.of(cells)) {
        if (cell.source.trim().isEmpty) continue;
        cell.runToken++;
        final token = cell.runToken;
        final epoch = _epoch;
        cell.state = NotebookCellState.running;
        _notify();
        await _execute(cell, token: token, epoch: epoch);
      }
    } finally {
      _runningAll = false;
      _refreshStale();
      _notify();
    }
  }

  void restartSession() {
    _epoch++;
    for (final cell in cells) {
      cell.runToken++;
      cell.outputs = [];
      cell.executionCount = null;
      cell.producedUnder = null;
      cell.state = NotebookCellState.idle;
    }
    session.reset();
    _notify();
  }

  void clearOutputs() {
    _epoch++;
    for (final cell in cells) {
      cell.runToken++;
      cell.outputs = [];
      cell.executionCount = null;
      cell.producedUnder = null;
      cell.state = NotebookCellState.idle;
    }
    _notify();
  }

  Future<void> _execute(
    NotebookCell cell, {
    required int token,
    required int epoch,
  }) async {
    final source = cell.source.trim();
    if (source.isEmpty) {
      if (!_current(cell, token, epoch)) return;
      cell.state = NotebookCellState.idle;
      cell.outputs = [];
      cell.executionCount = null;
      cell.producedUnder = null;
      _notify();
      return;
    }

    final definition = parseDefinition(source);
    if (definition != null) {
      await _commitDefinition(cell, definition, token: token, epoch: epoch);
      return;
    }

    // A cell that used to be a definition contributes nothing once its source
    // is an ordinary expression.  Remove the stale contribution before
    // snapshotting the environment for this run.
    final removed = session.removeCell(cell.id);
    if (removed.isNotEmpty) _refreshStale();

    final env = session.snapshot();
    final stamp = session.stamp();
    final kernel = client;
    if (kernel == null) {
      _writeError(
        cell,
        engineError ?? l10n.t('ui.the_computation_engine_is_unavailable'),
        stamp: stamp,
        token: token,
        epoch: epoch,
      );
      return;
    }

    try {
      final result = await kernel.evaluate(
        source,
        variable: variableFor(source),
        lang: l10n.isFa ? 'fa' : 'en',
        env: env,
      );
      if (!_current(cell, token, epoch)) return;
      final count = session.allocateExecutionCount();
      cell.executionCount = count;
      cell.outputs = [NotebookOutput.result(result, stamp: stamp)];
      cell.producedUnder = stamp;
      cell.state = result.ok ? NotebookCellState.ok : NotebookCellState.error;
      session.record(
        NotebookHistoryEntry(
          executionCount: count,
          cellId: cell.id,
          source: source,
          result: result,
        ),
      );
      _refreshStale();
      _notify();
    } on KernelProtocolException catch (error) {
      if (!_current(cell, token, epoch)) return;
      _writeError(
        cell,
        error.message,
        stamp: stamp,
        token: token,
        epoch: epoch,
        code: 'calc.protocol',
      );
    } catch (error) {
      if (!_current(cell, token, epoch)) return;
      _writeError(
        cell,
        engineFailureMessage(error, l10n) ?? l10n.t('ui.engine_error'),
        stamp: stamp,
        token: token,
        epoch: epoch,
      );
    }
  }

  Future<void> _commitDefinition(
    NotebookCell cell,
    ParsedDefinition definition, {
    required int token,
    required int epoch,
  }) async {
    final kernel = client;
    if (kernel == null) {
      _writeError(
        cell,
        engineError ?? l10n.t('ui.the_computation_engine_is_unavailable'),
        stamp: session.stamp(),
        token: token,
        epoch: epoch,
      );
      return;
    }

    if (!_identifier.hasMatch(definition.name)) {
      _writeError(
        cell,
        l10n.t('ui.notebook_invalid_definition'),
        stamp: session.stamp(),
        token: token,
        epoch: epoch,
      );
      return;
    }
    if (definition.parameter != null &&
        !_identifier.hasMatch(definition.parameter!)) {
      _writeError(
        cell,
        l10n.t('ui.notebook_invalid_definition'),
        stamp: session.stamp(),
        token: token,
        epoch: epoch,
      );
      return;
    }

    // A definition that mentions its own name would recurse forever in the
    // kernel's textual expansion.  The parameter is excluded: `f(f) := f + 1`
    // is unusual but not recursive.
    if (definition.name != definition.parameter) {
      final self = RegExp(r'\b' + RegExp.escape(definition.name) + r'\b');
      if (self.hasMatch(definition.body)) {
        _writeError(
          cell,
          l10n.t('ui.notebook_recursive_definition'),
          stamp: session.stamp(),
          token: token,
          epoch: epoch,
        );
        return;
      }
    }

    final parsed = kernel.parseHuman(definition.body, env: session.snapshot());
    if (parsed != null && parsed['ok'] != true) {
      final message = (parsed['error'] ?? '').toString();
      _writeError(
        cell,
        message.isEmpty ? l10n.t('ui.notebook_invalid_definition') : message,
        stamp: session.stamp(),
        token: token,
        epoch: epoch,
      );
      return;
    }

    if (!_current(cell, token, epoch)) return;
    session.commit(
      DefinitionCommit(
        cellId: cell.id,
        name: definition.name,
        kind: definition.parameter == null
            ? DefinitionKind.variable
            : DefinitionKind.function,
        body: definition.body,
        parameter: definition.parameter,
      ),
    );
    final count = session.allocateExecutionCount();
    final display = definition.parameter == null
        ? '${definition.name} := ${definition.body}'
        : '${definition.name}(${definition.parameter}) := '
              '${definition.body}';
    cell.executionCount = count;
    cell.outputs = [
      NotebookOutput.definition(
        name: definition.name,
        params: definition.parameter == null
            ? const []
            : [definition.parameter!],
        text: display,
        stamp: session.stamp(),
      ),
    ];
    cell.producedUnder = session.stamp();
    cell.state = NotebookCellState.ok;
    session.record(
      NotebookHistoryEntry(
        executionCount: count,
        cellId: cell.id,
        source: cell.source.trim(),
      ),
    );
    _refreshStale();
    _notify();
  }

  void _writeError(
    NotebookCell cell,
    String message, {
    required EnvironmentStamp stamp,
    required int token,
    required int epoch,
    String code = '',
  }) {
    if (!_current(cell, token, epoch)) return;
    final count = session.allocateExecutionCount();
    cell.executionCount = count;
    cell.outputs = [NotebookOutput.error(message, code: code)];
    cell.producedUnder = stamp;
    cell.state = NotebookCellState.error;
    session.record(
      NotebookHistoryEntry(
        executionCount: count,
        cellId: cell.id,
        source: cell.source.trim(),
        error: message,
      ),
    );
    _refreshStale();
    _notify();
  }

  void _refreshStale() {
    final current = session.stamp();
    for (final cell in cells) {
      if (cell.state == NotebookCellState.running ||
          cell.state == NotebookCellState.queued) {
        continue;
      }
      if (cell.outputs.isEmpty) {
        if (cell.state == NotebookCellState.stale) {
          cell.state = NotebookCellState.idle;
        }
        continue;
      }
      final stamp = cell.producedUnder;
      if (stamp == null) continue;
      final hasKernelOutput = cell.outputs.any(
        (output) =>
            output.kind == NotebookOutputKind.result ||
            output.kind == NotebookOutputKind.error,
      );
      if (!hasKernelOutput) continue;
      if (cell.state == NotebookCellState.edited) continue;
      final failed = cell.outputs.any(
        (output) =>
            output.kind == NotebookOutputKind.error ||
            (output.kind == NotebookOutputKind.result &&
                output.result?.ok == false),
      );
      cell.state = stamp == current
          ? (failed ? NotebookCellState.error : NotebookCellState.ok)
          : NotebookCellState.stale;
    }
  }

  bool _current(NotebookCell cell, int token, int epoch) {
    if (_disposed) return false;
    if (cell.runToken != token) return false;
    if (_epoch != epoch) return false;
    return document.byId(cell.id) != null;
  }

  void _notify() {
    if (_disposed) return;
    notifyListeners();
  }

  @override
  void dispose() {
    _disposed = true;
    super.dispose();
  }

  static ParsedDefinition? parseDefinition(String source) {
    final function = _functionDefinition.firstMatch(source);
    if (function != null) {
      return ParsedDefinition(
        name: function.group(1)!,
        parameter: function.group(2)!,
        body: function.group(3)!.trim(),
      );
    }
    final variable = _variableDefinition.firstMatch(source);
    if (variable != null) {
      return ParsedDefinition(
        name: variable.group(1)!,
        body: variable.group(2)!.trim(),
      );
    }
    return null;
  }

  static String variableFor(String text) {
    for (final variable in const ['x', 't', 'z', 'y']) {
      if (RegExp('(^|[^a-zA-Z])$variable([^a-zA-Z]|\$)').hasMatch(text)) {
        return variable;
      }
    }
    return 'x';
  }

  static String nearbyExample(String raw) {
    final text = raw.toLowerCase();
    if (text.startsWith('lim')) return 'lim(sin(x)/x, x->0)';
    if (text.startsWith('integral') || text.startsWith('int')) {
      return 'integral(x^2, x, 0, 1)';
    }
    if (text.startsWith('diff') || text.startsWith('deriv')) {
      return 'diff(x^3*sin(x), x)';
    }
    if (text.contains('sum')) return 'sum(k, k, 1, 10)';
    if (text.contains('det') || text.contains('[')) {
      return 'det([[1, 2], [3, 4]])';
    }
    return 'x^2 - 4 = 0';
  }
}

class ParsedDefinition {
  const ParsedDefinition({
    required this.name,
    required this.body,
    this.parameter,
  });

  final String name;
  final String body;
  final String? parameter;
}

class _Removal {
  const _Removal({
    required this.cell,
    required this.index,
    required this.commits,
    required this.commitIndex,
  });

  final NotebookCell cell;
  final int index;
  final List<DefinitionCommit> commits;
  final int commitIndex;
}
