// Notebook semantics live here, not in the widget tree.
//
// The controller owns the document, the Dart-side session, the execution
// queue and the stale rules.  A page asks for an intent and renders the state;
// it never builds an environment from the cells above the cursor.
import 'dart:async';

import 'package:flutter/foundation.dart';

import '../../../engine/native_engine.dart';
import '../../../shared/i18n/l10n.dart';
import '../../../shared/models/models.dart';
import '../data/kernel_client.dart';
import '../model/kernel_result.dart';
import '../model/notebook_document.dart';
import '../model/notebook_session.dart';
import 'package:infinit/src/shared/i18n/i18n_keys.g.dart';

class NotebookController extends ChangeNotifier {
  NotebookController({
    required this.document,
    required this.l10n,
    this.client,
    this.engineError,
  });

  NotebookDocument document;
  final KernelClient? client;
  final String? engineError;
  L10n l10n;

  final NotebookSession session = NotebookSession();
  String? _focusRequest;
  int _epoch = 0;
  bool _runningAll = false;
  bool _disposed = false;
  final List<_NotebookUndoOp> _undoStack = [];
  final ValueNotifier<int> _contentRevision = ValueNotifier<int>(0);
  static const int maxUndo = 20;

  /// Bumped on every source edit without notifying the whole page, so the
  /// workspace can still schedule an autosave while typing stays local.
  ValueListenable<int> get contentRevision => _contentRevision;

  static final _functionDefinition = RegExp(
    r'^\s*([A-Za-z_]\w*)\s*\(\s*([A-Za-z_]\w*(?:\s*,\s*[A-Za-z_]\w*)*)\s*\)\s*:=\s*(.+)$',
  );
  static final _variableDefinition = RegExp(r'^\s*([A-Za-z_]\w*)\s*:=\s*(.+)$');
  static final _identifier = RegExp(r'[A-Za-z_]\w*');
  static final _namePattern = RegExp(r'^[A-Za-z_]\w*$');

  List<NotebookCell> get cells => document.cells;
  bool get runningAll => _runningAll;
  bool get busy => cells.any(
    (cell) =>
        cell.state == NotebookCellState.running ||
        cell.state == NotebookCellState.queued,
  );
  String? get focusRequest => _focusRequest;
  bool get canRun => client != null && !_runningAll && !busy;
  bool get hasStaleCells => cells.any(
    (cell) =>
        !cell.isMarkdown &&
        cell.source.trim().isNotEmpty &&
        (cell.state == NotebookCellState.stale || isStale(cell)),
  );
  bool get hasUndo => _undoStack.isNotEmpty;
  List<CommittedDefinition> get definitions => session.definitions;

  NotebookCell? byId(String id) => document.byId(id);

  bool isStale(NotebookCell cell) {
    final stamp = cell.producedUnder;
    if (stamp == null) return false;
    final outDependencies = cell.outDependencies;
    if (outDependencies != null) {
      for (final entry in outDependencies.entries) {
        final producer = document.byId(entry.value);
        if (producer == null || producer.executionCount != entry.key) {
          return true;
        }
      }
    }
    if (cell.outputs.every(
      (output) =>
          output.kind == NotebookOutputKind.definition ||
          output.kind == NotebookOutputKind.note,
    )) {
      return false;
    }
    final dependencies = cell.dependencies;
    if (dependencies != null) {
      for (final entry in dependencies.entries) {
        if ((session.fingerprint(entry.key) ?? '') != entry.value) return true;
      }
      return false;
    }
    // Phase 1 documents carry no dependency map; the environment stamp is the
    // conservative fallback until they run again.
    return stamp != session.stamp();
  }

  /// Replaces the whole document, as Open, Import and autosave restore do.
  void replaceDocument(NotebookDocument next) {
    document = next;
    _epoch++;
    _undoStack.clear();
    _focusRequest = null;
    session.reset();
    for (final cell in document.cells) {
      if (cell.state == NotebookCellState.running ||
          cell.state == NotebookCellState.queued) {
        cell.state = NotebookCellState.idle;
      }
    }
    _refreshStale();
    _notify();
  }

  void setKind(String cellId, NotebookCellKind kind) {
    final cell = byId(cellId);
    if (cell == null) return;
    if (cell.kind == kind) return;
    final snapshot = _CellSnapshot(
      kind: cell.kind,
      source: cell.source,
      outputs: List.of(cell.outputs),
      executionCount: cell.executionCount,
      producedUnder: cell.producedUnder,
      dependencies: cell.dependencies == null
          ? null
          : Map.of(cell.dependencies!),
      outDependencies: cell.outDependencies == null
          ? null
          : Map.of(cell.outDependencies!),
      state: cell.state,
      commits: List.of(session.commitsForCell(cell.id)),
      commitIndex: session.commitIndexForCell(cell.id),
    );
    if (!document.setKind(cell, kind)) return;
    _pushUndo(_KindOp(cellId: cellId, before: snapshot));
    // A markdown cell has no outputs and contributes no definition.
    cell.runToken++;
    cell.outputs = [];
    cell.executionCount = null;
    cell.producedUnder = null;
    cell.dependencies = null;
    cell.outDependencies = null;
    cell.state = NotebookCellState.idle;
    final removed = session.removeCell(cell.id);
    if (removed.isNotEmpty) _refreshStale();
    _notify();
  }

  void setL10n(L10n value) {
    if (l10n.code == value.code) return;
    l10n = value;
    _notify();
  }

  void updateSource(String cellId, String source) {
    final cell = byId(cellId);
    if (cell == null) return;
    final hadContent = cell.source.trim().isNotEmpty;
    if (!document.setSource(cell, source)) return;
    // Any in-flight run for the old source is stale now. Bump its token
    // before the result can overwrite the edited cell, and stop showing a
    // running spinner for the superseded execution.
    cell.runToken++;
    // Typing is local to the cell editor: the page only needs a rebuild when
    // the output becomes stale or the empty/non-empty status changes the
    // notebook controls.  Autosave follows contentRevision instead.
    var rebuild = hadContent != source.trim().isNotEmpty;
    if (cell.state == NotebookCellState.running ||
        cell.state == NotebookCellState.queued) {
      cell.state = NotebookCellState.edited;
      rebuild = true;
    } else if (cell.hasOutputs) {
      if (cell.state != NotebookCellState.edited) {
        cell.state = NotebookCellState.edited;
        rebuild = true;
      }
    }
    if (!_disposed) _contentRevision.value++;
    if (rebuild) _notify();
  }

  NotebookCell addCell({
    String source = '',
    int? afterIndex,
    NotebookCellKind kind = NotebookCellKind.code,
  }) {
    final cell = document.addCell(
      source: source,
      afterIndex: afterIndex,
      kind: kind,
    );
    _focusRequest = cell.id;
    _notify();
    return cell;
  }

  NotebookCell? duplicateCellAfter(String cellId) {
    final index = document.indexOf(cellId);
    if (index < 0) return null;
    return addCell(
      source: document.cells[index].source,
      afterIndex: index,
      kind: document.cells[index].kind,
    );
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

  /// Whether the cell can move by [delta] slots without leaving the list.
  bool canMoveCell(String cellId, int delta) {
    final target = document.indexOf(cellId) + delta;
    return target >= 0 && target < document.cells.length;
  }

  /// Reorders a cell by [delta] slots.  Returns true when the order changed.
  bool moveCell(String cellId, int delta) {
    final from = document.indexOf(cellId);
    if (!document.moveCell(cellId, delta)) return false;
    final to = document.indexOf(cellId);
    _pushUndo(_MoveOp(cellId: cellId, from: from, to: to));
    _refreshStale();
    _notify();
    return true;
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
    _pushUndo(
      _RemovalOp(
        cell: removed,
        index: index,
        commits: commits,
        commitIndex: commitIndex,
      ),
    );
    _refreshStale();
    _notify();
  }

  void _pushUndo(_NotebookUndoOp op) {
    _undoStack.add(op);
    if (_undoStack.length > maxUndo) _undoStack.removeAt(0);
  }

  /// Reverts the most recent structural edit: delete, reorder or kind switch.
  void undo() {
    if (_undoStack.isEmpty) return;
    final op = _undoStack.removeLast();
    switch (op) {
      case _RemovalOp():
        _undoRemoval(op);
      case _MoveOp():
        _undoMove(op);
      case _KindOp():
        _undoKind(op);
    }
    _notify();
  }

  /// Kept for the delete snackbar and earlier callers.
  void undoRemove() => undo();

  void _undoRemoval(_RemovalOp op) {
    if (document.byId(op.cell.id) != null) return;
    document.insertCell(op.cell, op.index);
    session.restoreCell(op.commits, index: op.commitIndex);
    _focusRequest = op.cell.id;
    _refreshStale();
  }

  void _undoMove(_MoveOp op) {
    final cell = byId(op.cellId);
    if (cell == null) return;
    if (document.moveCell(op.cellId, op.from - op.to)) {
      _refreshStale();
    }
  }

  void _undoKind(_KindOp op) {
    final cell = byId(op.cellId);
    if (cell == null) return;
    final before = op.before;
    document.setKind(cell, before.kind);
    cell.runToken++;
    if (cell.source == before.source) {
      cell.outputs = List.of(before.outputs);
      cell.executionCount = before.executionCount;
      cell.producedUnder = before.producedUnder;
      cell.dependencies = before.dependencies == null
          ? null
          : Map.of(before.dependencies!);
      cell.outDependencies = before.outDependencies == null
          ? null
          : Map.of(before.outDependencies!);
      cell.state = before.state;
      session.restoreCell(before.commits, index: before.commitIndex);
    } else {
      cell.outputs = [];
      cell.executionCount = null;
      cell.producedUnder = null;
      cell.dependencies = null;
      cell.outDependencies = null;
      cell.state = NotebookCellState.idle;
    }
    _refreshStale();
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
    await _executeGuarded(cell, token: token, epoch: epoch);
  }

  Future<void> runAll() async {
    if (client == null || _runningAll) return;
    _runningAll = true;
    final runEpoch = ++_epoch;
    for (final cell in cells) {
      cell.runToken++;
      cell.outputs = [];
      cell.executionCount = null;
      cell.producedUnder = null;
      cell.dependencies = null;
      cell.outDependencies = null;
      cell.state = NotebookCellState.idle;
    }
    session.reset();
    _notify();
    try {
      for (final cell in List<NotebookCell>.of(cells)) {
        if (_disposed || _epoch != runEpoch) break;
        if (cell.isMarkdown || cell.source.trim().isEmpty) continue;
        if (document.byId(cell.id) == null) continue;
        cell.runToken++;
        final token = cell.runToken;
        cell.state = NotebookCellState.running;
        _notify();
        await _executeGuarded(cell, token: token, epoch: runEpoch);
      }
    } finally {
      _runningAll = false;
      if (!_disposed) {
        _refreshStale();
        _notify();
      }
    }
  }

  /// Re-executes only the cells whose answers went stale after a definition
  /// or an `Out[n]` producer changed, in document order.  Unlike Run all it
  /// keeps the session and every still-valid answer intact.
  Future<void> runStaleCells() async {
    if (client == null || _runningAll || busy) return;
    bool needsRun(NotebookCell cell) =>
        !cell.isMarkdown &&
        cell.source.trim().isNotEmpty &&
        (cell.state == NotebookCellState.stale || isStale(cell));
    if (!cells.any(needsRun)) return;
    _runningAll = true;
    final runEpoch = ++_epoch;
    _notify();
    try {
      for (final id in [for (final cell in cells) cell.id]) {
        if (_disposed || _epoch != runEpoch) break;
        final cell = document.byId(id);
        if (cell == null || !needsRun(cell)) continue;
        cell.runToken++;
        final token = cell.runToken;
        cell.state = NotebookCellState.running;
        _notify();
        await _executeGuarded(cell, token: token, epoch: runEpoch);
      }
    } finally {
      _runningAll = false;
      if (!_disposed) {
        _refreshStale();
        _notify();
      }
    }
  }

  void restartSession() {
    _epoch++;
    for (final cell in cells) {
      cell.runToken++;
      cell.outputs = [];
      cell.executionCount = null;
      cell.producedUnder = null;
      cell.dependencies = null;
      cell.outDependencies = null;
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
      cell.dependencies = null;
      cell.outDependencies = null;
      cell.state = NotebookCellState.idle;
    }
    _notify();
  }

  Future<void> _executeGuarded(
    NotebookCell cell, {
    required int token,
    required int epoch,
  }) async {
    try {
      await _execute(cell, token: token, epoch: epoch);
    } catch (error) {
      if (!_current(cell, token, epoch)) return;
      _writeError(
        cell,
        engineFailureMessage(error, l10n) ?? l10n.t(I18nKeys.ui_engine_error),
        stamp: session.stamp(),
        token: token,
        epoch: epoch,
      );
    }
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
      cell.dependencies = null;
      _notify();
      return;
    }

    if (cell.isMarkdown) {
      if (!_current(cell, token, epoch)) return;
      cell.state = NotebookCellState.idle;
      cell.outputs = [];
      cell.executionCount = null;
      cell.producedUnder = null;
      cell.dependencies = null;
      _notify();
      return;
    }

    final resolved = _resolveOut(source);
    if (resolved.error != null) {
      _writeError(
        cell,
        resolved.error!,
        stamp: session.stamp(),
        token: token,
        epoch: epoch,
        code: 'notebook.out_reference',
        outDependencies: resolved.outDeps,
      );
      return;
    }
    final expression = resolved.text;
    final outDeps = resolved.outDeps;

    final definition = parseDefinition(expression);
    if (definition != null) {
      await _commitDefinition(
        cell,
        definition,
        outDependencies: outDeps,
        token: token,
        epoch: epoch,
      );
      return;
    }

    // A cell that used to be a definition contributes nothing once its source
    // is an ordinary expression.  Remove the stale contribution before
    // snapshotting the environment for this run.
    final removed = session.removeCell(cell.id);
    if (removed.isNotEmpty) _refreshStale();

    final env = session.snapshot();
    final stamp = session.stamp();
    final dependencies = _dependenciesFor(expression);
    final kernel = client;
    if (kernel == null) {
      _writeError(
        cell,
        engineError ?? l10n.t(I18nKeys.ui_the_computation_engine_is_unavailable),
        stamp: stamp,
        token: token,
        epoch: epoch,
        dependencies: dependencies,
        outDependencies: outDeps,
      );
      return;
    }

    final plotCell = plotExpressions(expression);
    if (plotCell != null) {
      final result = _plotResult(
        variableFor(plotCell.first, defined: env.variables.keys.toSet()),
      );
      final count = session.allocateExecutionCount();
      cell.executionCount = count;
      cell.outputs = [NotebookOutput.result(result, stamp: stamp)];
      cell.producedUnder = stamp;
      cell.dependencies = dependencies;
      cell.outDependencies = outDeps;
      cell.state = NotebookCellState.ok;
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
      return;
    }

    try {
      final result = await kernel.evaluate(
        expression,
        variable: variableFor(expression, defined: env.variables.keys.toSet()),
        lang: l10n.isFa ? 'fa' : 'en',
        env: env,
      );
      if (!_current(cell, token, epoch)) return;
      final count = session.allocateExecutionCount();
      cell.executionCount = count;
      cell.outputs = [NotebookOutput.result(result, stamp: stamp)];
      cell.producedUnder = stamp;
      cell.dependencies = dependencies;
      cell.outDependencies = outDeps;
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
        dependencies: dependencies,
        outDependencies: outDeps,
      );
    } catch (error) {
      if (!_current(cell, token, epoch)) return;
      _writeError(
        cell,
        engineFailureMessage(error, l10n) ?? l10n.t(I18nKeys.ui_engine_error),
        stamp: stamp,
        token: token,
        epoch: epoch,
        dependencies: dependencies,
        outDependencies: outDeps,
      );
    }
  }

  Future<void> _commitDefinition(
    NotebookCell cell,
    ParsedDefinition definition, {
    Map<int, String>? outDependencies,
    required int token,
    required int epoch,
  }) async {
    final removed = session.removeCell(cell.id);
    if (removed.isNotEmpty) _refreshStale();
    final kernel = client;
    if (kernel == null) {
      _writeError(
        cell,
        engineError ?? l10n.t(I18nKeys.ui_the_computation_engine_is_unavailable),
        stamp: session.stamp(),
        token: token,
        epoch: epoch,
        outDependencies: outDependencies,
      );
      return;
    }

    if (!_namePattern.hasMatch(definition.name)) {
      _writeError(
        cell,
        l10n.t(I18nKeys.ui_notebook_invalid_definition),
        stamp: session.stamp(),
        token: token,
        epoch: epoch,
        outDependencies: outDependencies,
      );
      return;
    }
    final seenParameters = <String>{};
    for (final parameter in definition.parameters) {
      if (!_namePattern.hasMatch(parameter) || !seenParameters.add(parameter)) {
        _writeError(
          cell,
          l10n.t(I18nKeys.ui_notebook_invalid_definition),
          stamp: session.stamp(),
          token: token,
          epoch: epoch,
          outDependencies: outDependencies,
        );
        return;
      }
    }

    // A definition that can reach its own name through the current session
    // would recurse forever in the kernel's textual expansion.  Parameters
    // are excluded: `f(f) := f + 1` is unusual but not recursive.
    if (_wouldRecurse(definition)) {
      _writeError(
        cell,
        l10n.t(I18nKeys.ui_notebook_recursive_definition),
        stamp: session.stamp(),
        token: token,
        epoch: epoch,
        outDependencies: outDependencies,
      );
      return;
    }

    final parsed = kernel.parseHuman(definition.body, env: session.snapshot());
    if (parsed != null && parsed['ok'] != true) {
      final message = (parsed['error'] ?? '').toString();
      _writeError(
        cell,
        message.isEmpty ? l10n.t(I18nKeys.ui_notebook_invalid_definition) : message,
        stamp: session.stamp(),
        token: token,
        epoch: epoch,
        outDependencies: outDependencies,
      );
      return;
    }

    if (!_current(cell, token, epoch)) return;
    session.commit(
      DefinitionCommit(
        cellId: cell.id,
        name: definition.name,
        kind: definition.parameters.isEmpty
            ? DefinitionKind.variable
            : DefinitionKind.function,
        body: definition.body,
        parameters: definition.parameters,
      ),
    );
    final count = session.allocateExecutionCount();
    final display = definition.parameters.isEmpty
        ? '${definition.name} := ${definition.body}'
        : '${definition.name}(${definition.parameters.join(', ')}) := '
              '${definition.body}';
    cell.executionCount = count;
    cell.outputs = [
      NotebookOutput.definition(
        name: definition.name,
        params: definition.parameters,
        text: display,
        stamp: session.stamp(),
      ),
    ];
    cell.producedUnder = session.stamp();
    cell.outDependencies = outDependencies ?? const {};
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
    Map<String, String>? dependencies,
    Map<int, String>? outDependencies,
  }) {
    if (!_current(cell, token, epoch)) return;
    final count = session.allocateExecutionCount();
    cell.executionCount = count;
    cell.outputs = [NotebookOutput.error(message, code: code)];
    cell.producedUnder = stamp;
    if (dependencies != null) cell.dependencies = dependencies;
    if (outDependencies != null) cell.outDependencies = outDependencies;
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
      cell.state = isStale(cell)
          ? NotebookCellState.stale
          : (failed ? NotebookCellState.error : NotebookCellState.ok);
    }
  }

  bool _current(NotebookCell cell, int token, int epoch) {
    if (_disposed) return false;
    if (cell.runToken != token) return false;
    if (_epoch != epoch) return false;
    return document.byId(cell.id) != null;
  }

  /// Resolves `Out[n]` references against this session before the kernel sees
  /// the cell.  An unknown reference is an error the reader can fix, not a
  /// silent free symbol.
  ({String text, String? error, Map<int, String> outDeps}) _resolveOut(
    String source,
  ) {
    final pattern = RegExp(r'\bOut\s*\[\s*(\d+)\s*\]');
    final matches = pattern.allMatches(source).toList();
    if (matches.isEmpty) {
      return (text: source, error: null, outDeps: const {});
    }
    var text = source;
    final outDeps = <int, String>{};
    for (final match in matches.reversed) {
      final rawNum = match.group(1)!;
      final number = int.tryParse(rawNum);
      if (number == null || number <= 0) {
        return (
          text: source,
          error: l10n.t(I18nKeys.ui_notebook_out_missing, {'n': rawNum}),
          outDeps: outDeps,
        );
      }
      var entry = session.entryFor(number);
      if (entry == null) {
        return (
          text: source,
          error: l10n.t(I18nKeys.ui_notebook_out_missing, {'n': '$number'}),
          outDeps: outDeps,
        );
      }
      // If the cell that produced Out[n] has run again since, follow its
      // latest output.  A stale cell referencing the old count then refreshes
      // to the new answer instead of re-expanding the superseded value.
      final producer = document.byId(entry.cellId);
      final latestCount = producer?.executionCount;
      if (latestCount != null && latestCount != number) {
        final latest = session.entryFor(latestCount);
        if (latest != null) entry = latest;
      }
      final value = entry.result?.actionExpression ?? '';
      if (value.isEmpty) {
        return (
          text: source,
          error: l10n.t(I18nKeys.ui_notebook_out_empty, {'n': '$number'}),
          outDeps: outDeps,
        );
      }
      outDeps[entry.executionCount] = entry.cellId;
      text = text.replaceRange(match.start, match.end, '($value)');
    }
    return (text: text, error: null, outDeps: outDeps);
  }

  /// Checks whether a pending definition is already reachable from the
  /// current session dependency graph, catching indirect mutual recursion.
  bool _wouldRecurse(ParsedDefinition definition) {
    final env = session.snapshot();
    final seen = <String>{};
    final pending = <String>[];
    void add(String name) {
      if (name.isEmpty || !seen.add(name)) return;
      pending.add(name);
    }

    final parameters = definition.parameters.toSet();
    for (final match in _identifier.allMatches(definition.body)) {
      final name = match.group(0)!;
      if (parameters.contains(name)) continue;
      add(name);
    }
    while (pending.isNotEmpty) {
      final name = pending.removeLast();
      if (name == definition.name) return true;
      final variable = env.variables[name];
      if (variable != null) {
        for (final match in _identifier.allMatches(variable)) {
          add(match.group(0)!);
        }
        continue;
      }
      final function = env.functions[name];
      if (function != null) {
        for (final match in _identifier.allMatches(function.body)) {
          final identifier = match.group(0)!;
          if (function.parameters.contains(identifier)) continue;
          add(identifier);
        }
      }
    }
    return false;
  }

  /// The session names a cell reads, with the fingerprint each had when the
  /// cell ran.  Function calls are followed through their bodies, so a cell
  /// that calls `f` also depends on the names `f` reads.
  Map<String, String> _dependenciesFor(String source) {
    final definition = parseDefinition(source);
    final text = definition?.body ?? source;
    final excluded = <String>{};
    if (definition != null) {
      excluded.add(definition.name);
      excluded.addAll(definition.parameters);
    }

    final names = <String>{};
    final pending = <String>[];
    final env = session.snapshot();
    void add(String name) {
      if (name.isEmpty || excluded.contains(name)) return;
      if (names.add(name)) pending.add(name);
    }

    for (final match in _identifier.allMatches(text)) {
      add(match.group(0)!);
    }
    while (pending.isNotEmpty) {
      final name = pending.removeLast();
      final function = env.functions[name];
      if (function != null) {
        for (final match in _identifier.allMatches(function.body)) {
          final identifier = match.group(0)!;
          if (function.parameters.contains(identifier)) continue;
          add(identifier);
        }
        continue;
      }
      final variable = env.variables[name];
      if (variable == null) continue;
      // A variable body can read another name, and the kernel expands the
      // whole chain before evaluating.  Record every link so a change deep in
      // the chain still invalidates the answer.
      for (final match in _identifier.allMatches(variable)) {
        add(match.group(0)!);
      }
    }

    return {for (final name in names) name: session.fingerprint(name) ?? ''};
  }

  /// Samples the answer for the optional plot.  The graph endpoint substitutes
  /// numeric session variables as constants; a definition that is not a plain
  /// number stays symbolic rather than being guessed.
  Future<SampleResult?> sample(
    String expression, {
    double xmin = -10,
    double xmax = 10,
  }) async {
    final kernel = client;
    if (kernel == null) return null;
    if (!xmin.isFinite || !xmax.isFinite || xmin >= xmax) return null;
    try {
      final env = session.snapshot();
      return await kernel.sample(
        expression,
        variable: variableFor(expression, defined: env.variables.keys.toSet()),
        xmin: xmin,
        xmax: xmax,
        constants: session.numericVariables(),
      );
    } catch (_) {
      return null;
    }
  }

  void _notify() {
    if (_disposed) return;
    notifyListeners();
  }

  @override
  void dispose() {
    _disposed = true;
    _contentRevision.dispose();
    super.dispose();
  }

  /// Parses a cell whose entire source is `plot(f, g, ...)`.  Commas inside
  /// nested calls such as `plot(sin(x), atan2(x, 1))` stay in their argument.
  static final RegExp _plotCall = RegExp(r'^plot\s*\((.*)\)$', dotAll: true);

  static List<String>? plotExpressions(String source) {
    final match = _plotCall.firstMatch(source.trim());
    if (match == null) return null;
    final body = match.group(1)!;
    final out = <String>[];
    var depth = 0;
    var start = 0;
    for (var i = 0; i < body.length; i++) {
      final char = body[i];
      if (char == '(' || char == '[' || char == '{') {
        depth++;
      } else if (char == ')' || char == ']' || char == '}') {
        depth--;
        if (depth < 0) return null;
      } else if (char == ',' && depth == 0) {
        out.add(body.substring(start, i).trim());
        start = i + 1;
      }
    }
    if (depth != 0) return null;
    out.add(body.substring(start).trim());
    if (out.any((item) => item.isEmpty)) return null;
    return out;
  }

  static KernelResult _plotResult(String variable) => KernelResult(
    ok: true,
    engine: 'notebook/plot',
    action: 'plot',
    kind: 'plot',
    variable: variable,
    closedForm: true,
    numericOnly: false,
    resultExpr: '',
    resultLatex: '',
    resultIr: null,
    finiteSolutions: const [],
    finiteSolutionsLatex: const [],
    solutionSet: '',
    diagnosticCode: '',
    error: '',
    nextActions: const [],
    steps: const [],
  );

  static ParsedDefinition? parseDefinition(String source) {
    final function = _functionDefinition.firstMatch(source);
    if (function != null) {
      return ParsedDefinition(
        name: function.group(1)!,
        parameters: [
          for (final parameter in function.group(2)!.split(','))
            parameter.trim(),
        ],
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

  static String variableFor(String text, {Set<String> defined = const {}}) {
    for (final variable in const ['x', 't', 'z', 'y']) {
      if (defined.contains(variable)) continue;
      if (RegExp(r'\b' + variable + r'\b').hasMatch(text)) {
        return variable;
      }
    }
    return 'x';
  }

  static String nearbyExample(String raw) {
    final text = raw.toLowerCase();
    final trimmed = raw.trim();
    if (trimmed.contains(':=')) {
      final function = RegExp(r'^([A-Za-z_]\w*)\s*\(').firstMatch(trimmed);
      if (function != null) return '${function.group(1)}(x) := x^2 + 1';
      return 'a := 5';
    }
    if (text.startsWith('dsolve') ||
        text.contains("y'") ||
        RegExp(r'\bdy\s*/\s*d[a-z]').hasMatch(text)) {
      return "y' + 2*y = exp(x)";
    }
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
    this.parameters = const [],
  });

  final String name;
  final String body;
  final List<String> parameters;
}

sealed class _NotebookUndoOp {
  const _NotebookUndoOp();
}

class _RemovalOp extends _NotebookUndoOp {
  const _RemovalOp({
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

class _MoveOp extends _NotebookUndoOp {
  const _MoveOp({required this.cellId, required this.from, required this.to});

  final String cellId;
  final int from;
  final int to;
}

class _CellSnapshot {
  const _CellSnapshot({
    required this.kind,
    required this.source,
    required this.outputs,
    required this.executionCount,
    required this.producedUnder,
    required this.dependencies,
    required this.outDependencies,
    required this.state,
    required this.commits,
    required this.commitIndex,
  });

  final NotebookCellKind kind;
  final String source;
  final List<NotebookOutput> outputs;
  final int? executionCount;
  final EnvironmentStamp? producedUnder;
  final Map<String, String>? dependencies;
  final Map<int, String>? outDependencies;
  final NotebookCellState state;
  final List<DefinitionCommit> commits;
  final int commitIndex;
}

class _KindOp extends _NotebookUndoOp {
  const _KindOp({required this.cellId, required this.before});

  final String cellId;
  final _CellSnapshot before;
}
