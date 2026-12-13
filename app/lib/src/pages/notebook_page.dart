import 'dart:async';

import 'package:flutter/material.dart';

import '../l10n.dart';
import '../models.dart';
import '../native_engine.dart';
import '../ux/math_editor_field.dart';
import '../widgets.dart';

/// One notebook cell: its text, the last answer and the current run state.
class NotebookCell {
  NotebookCell({required this.id, String initial = ''})
    : controller = TextEditingController(text: initial);

  final String id;
  final TextEditingController controller;
  SolveResult? result;
  String? definitionNote;
  String? error;
  bool busy = false;

  void dispose() => controller.dispose();
}

/// A reactive notebook: definitions in earlier cells feed later cells through
/// the kernel's `env`, and editing a cell recomputes it and every cell below.
class NotebookPage extends StatefulWidget {
  const NotebookPage({super.key, required this.engine, required this.l10n});

  final NativeEngine? engine;
  final L10n l10n;

  @override
  State<NotebookPage> createState() => _NotebookPageState();
}

class _NotebookPageState extends State<NotebookPage> {
  final _cells = <NotebookCell>[];
  int _nextCellId = 1;
  int _generation = 0;
  int? _dirtyFrom;
  Timer? _debounce;

  static final _fnDefRx = RegExp(
    r'^\s*([a-zA-Z]\w*)\s*\(([a-zA-Z]\w*)\)\s*:=\s*(.+)$',
  );
  static final _varDefRx = RegExp(r'^\s*([a-zA-Z]\w*)\s*:=\s*(.+)$');

  @override
  void initState() {
    super.initState();
    _cells.addAll([
      _newCell('f(x) := x^3 - 3*x'),
      _newCell("solve(f'(x) = 0)"),
      _newCell('integral(f(x), x, -1, 1)'),
      _newCell('a := 2'),
      _newCell('a^3 + f(1)'),
    ]);
    WidgetsBinding.instance.addPostFrameCallback((_) => _evaluateFrom(0));
  }

  NotebookCell _newCell(String initial) {
    final cell = NotebookCell(id: 'c${_nextCellId++}', initial: initial);
    cell.controller.addListener(() => _onCellChanged(cell));
    return cell;
  }

  @override
  void didUpdateWidget(covariant NotebookPage oldWidget) {
    super.didUpdateWidget(oldWidget);
    // The answer text is localised, so a language switch has to recompute
    // every cell with the new locale.
    if (oldWidget.l10n.code != widget.l10n.code) {
      _evaluateFrom(0);
    }
  }

  @override
  void dispose() {
    _debounce?.cancel();
    for (final cell in _cells) {
      cell.dispose();
    }
    super.dispose();
  }

  void _onCellChanged(NotebookCell cell) {
    final index = _cells.indexOf(cell);
    if (index < 0) return;
    _dirtyFrom = _dirtyFrom == null
        ? index
        : (index < _dirtyFrom! ? index : _dirtyFrom);
    _debounce?.cancel();
    _debounce = Timer(const Duration(milliseconds: 650), () {
      final from = _dirtyFrom ?? index;
      _dirtyFrom = null;
      _evaluateFrom(from);
    });
  }

  bool _collectDefinition(
    String text,
    Map<String, String> variables,
    Map<String, Map<String, dynamic>> functions,
  ) {
    final function = _fnDefRx.firstMatch(text);
    if (function != null) {
      functions[function.group(1)!] = {
        'params': [function.group(2)!],
        'body': function.group(3)!.trim(),
      };
      return true;
    }
    final variable = _varDefRx.firstMatch(text);
    if (variable != null) {
      variables[variable.group(1)!] = variable.group(2)!.trim();
      return true;
    }
    return false;
  }

  /// Recomputes the notebook from [fromIndex] down.
  ///
  /// Definitions above the start are folded into the environment first; each
  /// later cell then either extends that environment or asks the kernel with
  /// it attached.  A stale run is dropped as soon as a newer one starts.
  Future<void> _evaluateFrom(int fromIndex) async {
    final engine = widget.engine;
    if (engine == null) return;
    final start = fromIndex < 0
        ? 0
        : (fromIndex > _cells.length ? _cells.length : fromIndex);
    final generation = ++_generation;

    final variables = <String, String>{};
    final functions = <String, Map<String, dynamic>>{};
    for (var i = 0; i < start; i++) {
      _collectDefinition(
        _cells[i].controller.text.trim(),
        variables,
        functions,
      );
    }

    for (var i = start; i < _cells.length; i++) {
      if (generation != _generation) return;
      final cell = _cells[i];
      final text = cell.controller.text.trim();

      if (text.isEmpty) {
        setState(() {
          cell.result = null;
          cell.definitionNote = null;
          cell.busy = false;
          cell.error = null;
        });
        continue;
      }

      if (_collectDefinition(text, variables, functions)) {
        setState(() {
          cell.result = null;
          cell.definitionNote = widget.l10n.t('ui.notebook_defined', {
            'definition': text,
          });
          cell.busy = false;
          cell.error = null;
        });
        continue;
      }

      setState(() {
        cell.busy = true;
        cell.result = null;
        cell.definitionNote = null;
        cell.error = null;
      });

      try {
        final result = await engine.solveAnythingAsync(
          text,
          lang: widget.l10n.isFa ? 'fa' : 'en',
          env: {
            'variables': Map<String, String>.from(variables),
            'functions': Map<String, dynamic>.from(functions),
          },
        );
        if (!mounted || generation != _generation) return;
        setState(() {
          cell.result = result;
          cell.busy = false;
        });
      } catch (e) {
        if (!mounted || generation != _generation) return;
        setState(() {
          cell.error = engineFailureMessage(e, widget.l10n);
          cell.busy = false;
        });
      }
    }
  }

  void _addCell() {
    final cell = _newCell('');
    setState(() => _cells.add(cell));
  }

  void _removeCell(NotebookCell cell) {
    if (_cells.length <= 1) return;
    final index = _cells.indexOf(cell);
    if (index < 0) return;
    setState(() => _cells.removeAt(index));
    cell.dispose();
    final from = index > _cells.length - 1 ? _cells.length - 1 : index;
    _evaluateFrom(from);
  }

  @override
  Widget build(BuildContext context) {
    final l = widget.l10n;
    final theme = Theme.of(context);
    return Column(
      mainAxisSize: MainAxisSize.min,
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        Text(l.t('ui.notebook_hint'), style: theme.textTheme.bodyMedium),
        const SizedBox(height: 14),
        for (var i = 0; i < _cells.length; i++) ...[
          SoftCard(
            padding: const EdgeInsets.all(16),
            child: Column(
              crossAxisAlignment: CrossAxisAlignment.start,
              children: [
                Row(
                  children: [
                    Text('[${i + 1}]', style: theme.textTheme.bodySmall),
                    const SizedBox(width: 10),
                    Expanded(
                      child: MathEditorField(
                        plainController: _cells[i].controller,
                        l10n: l,
                        engine: widget.engine,
                        compact: true,
                        showScanner: false,
                        initialMode2D: false,
                        onSubmitted: () => _evaluateFrom(i),
                      ),
                    ),
                    IconButton(
                      icon: const Icon(Icons.play_arrow_rounded),
                      tooltip: l.t('ui.editor_evaluate'),
                      onPressed: () => _evaluateFrom(i),
                    ),
                    if (_cells.length > 1)
                      IconButton(
                        icon: const Icon(Icons.delete_outline_rounded),
                        tooltip: l.t('ui.clear'),
                        onPressed: () => _removeCell(_cells[i]),
                      ),
                  ],
                ),
                if (_cells[i].definitionNote != null) ...[
                  const SizedBox(height: 8),
                  Text(
                    _cells[i].definitionNote!,
                    style: theme.textTheme.bodySmall,
                  ),
                ],
                if (_cells[i].busy) ...[
                  const SizedBox(height: 12),
                  const LinearProgressIndicator(minHeight: 2),
                ],
                if (_cells[i].error != null) ...[
                  const SizedBox(height: 10),
                  Text(
                    _cells[i].error!,
                    style: theme.textTheme.bodySmall?.copyWith(
                      color: Theme.of(context).colorScheme.error,
                    ),
                  ),
                ],
                if (_cells[i].result != null) ...[
                  const SizedBox(height: 12),
                  ResultView(result: _cells[i].result!, l10n: l),
                ],
              ],
            ),
          ),
          const SizedBox(height: 12),
        ],
        OutlinedButton.icon(
          onPressed: _addCell,
          icon: const Icon(Icons.add_rounded),
          label: Text(l.t('ui.notebook_add_cell')),
        ),
      ],
    );
  }
}
