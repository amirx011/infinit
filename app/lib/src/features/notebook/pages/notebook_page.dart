import 'package:flutter/material.dart';
import 'package:flutter/services.dart';

import '../../../shared/ui/design.dart';
import '../../../shared/i18n/l10n.dart';
import '../../../shared/models/models.dart';
import '../../../engine/native_engine.dart';
import '../../../shared/ui/theme.dart';
import '../../../shared/widgets/widgets.dart';

/// One notebook cell: its text, the last answer and its own run state.
class NotebookCell {
  NotebookCell({required this.id, String initial = ''})
    : controller = TextEditingController(text: initial);

  final String id;
  final TextEditingController controller;
  final FocusNode focus = FocusNode();
  SolveResult? result;
  String? definitionNote;
  String? error;
  bool busy = false;

  /// The execution number shown in `In [n]` / `Out [n]`, or null before the
  /// cell has run.
  int? executionCount;

  /// Guards an in-flight run so a slower earlier request can never overwrite
  /// the answer of a newer one.
  int runToken = 0;

  void dispose() {
    controller.dispose();
    focus.dispose();
  }
}

/// A Jupyter-style math notebook.
///
/// Every cell holds one plain-text expression. Earlier `name := value` and
/// `f(x) := body` definitions are folded into the environment of later cells,
/// so a reader can build a calculation one line at a time. Cells run on
/// demand, like Colab: the run button, Ctrl+Enter, or Run all.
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
  int _executionCounter = 0;
  bool _runningAll = false;

  static final _fnDefRx = RegExp(
    r'^\s*([a-zA-Z]\w*)\s*\(([a-zA-Z]\w*)\)\s*:=\s*(.+)$',
  );
  static final _varDefRx = RegExp(r'^\s*([a-zA-Z]\w*)\s*:=\s*(.+)$');

  @override
  void initState() {
    super.initState();
    // A new notebook starts empty. The reader types the first expression; no
    // example is preloaded into a cell.
    _cells.add(_newCell());
  }

  NotebookCell _newCell() {
    return NotebookCell(id: 'c${_nextCellId++}');
  }

  @override
  void didUpdateWidget(covariant NotebookPage oldWidget) {
    super.didUpdateWidget(oldWidget);
    // The answer text is localised, so a language switch recomputes every
    // cell that has already run with the new locale.
    if (oldWidget.l10n.code != widget.l10n.code) {
      WidgetsBinding.instance.addPostFrameCallback((_) {
        if (mounted) _runAll();
      });
    }
  }

  @override
  void dispose() {
    for (final cell in _cells) {
      cell.dispose();
    }
    super.dispose();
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

  /// Definitions from every cell above [index], in notebook order.
  ({Map<String, String> variables, Map<String, Map<String, dynamic>> functions})
  _environmentBefore(int index) {
    final variables = <String, String>{};
    final functions = <String, Map<String, dynamic>>{};
    for (var i = 0; i < index && i < _cells.length; i++) {
      _collectDefinition(
        _cells[i].controller.text.trim(),
        variables,
        functions,
      );
    }
    return (variables: variables, functions: functions);
  }

  Map<String, dynamic> _envPayload(
    Map<String, String> variables,
    Map<String, Map<String, dynamic>> functions,
  ) {
    return {
      'variables': Map<String, String>.from(variables),
      'functions': Map<String, dynamic>.from(functions),
    };
  }

  void _setBusy(NotebookCell cell, int token) {
    if (!mounted || cell.runToken != token) return;
    setState(() {
      cell.busy = true;
      cell.result = null;
      cell.definitionNote = null;
      cell.error = null;
      cell.executionCount = ++_executionCounter;
    });
  }

  void _clearCell(NotebookCell cell) {
    setState(() {
      cell.busy = false;
      cell.result = null;
      cell.definitionNote = null;
      cell.error = null;
      cell.executionCount = null;
    });
  }

  Future<void> _runCell(int index) async {
    final engine = widget.engine;
    if (engine == null || index < 0 || index >= _cells.length) return;
    final cell = _cells[index];
    final text = cell.controller.text.trim();
    final token = ++cell.runToken;

    if (text.isEmpty) {
      _clearCell(cell);
      return;
    }

    final env = _environmentBefore(index);
    if (_collectDefinition(text, env.variables, env.functions)) {
      setState(() {
        cell.busy = false;
        cell.result = null;
        cell.error = null;
        cell.definitionNote = widget.l10n.t('ui.notebook_defined', {
          'definition': text,
        });
        cell.executionCount = ++_executionCounter;
      });
      return;
    }

    _setBusy(cell, token);
    try {
      final result = await engine.solveAnythingAsync(
        text,
        lang: widget.l10n.isFa ? 'fa' : 'en',
        env: _envPayload(env.variables, env.functions),
      );
      if (!mounted || cell.runToken != token) return;
      setState(() {
        cell.result = result;
        cell.busy = false;
      });
    } catch (e) {
      if (!mounted || cell.runToken != token) return;
      setState(() {
        cell.error = engineFailureMessage(e, widget.l10n);
        cell.busy = false;
      });
    }
  }

  /// Runs every cell from top to bottom, carrying definitions forward.
  Future<void> _runAll() async {
    final engine = widget.engine;
    if (engine == null || _runningAll) return;
    setState(() => _runningAll = true);
    final variables = <String, String>{};
    final functions = <String, Map<String, dynamic>>{};
    try {
      for (var i = 0; i < _cells.length; i++) {
        if (!mounted) return;
        final cell = _cells[i];
        final text = cell.controller.text.trim();
        final token = ++cell.runToken;
        if (text.isEmpty) {
          _clearCell(cell);
          continue;
        }
        if (_collectDefinition(text, variables, functions)) {
          setState(() {
            cell.busy = false;
            cell.result = null;
            cell.error = null;
            cell.definitionNote = widget.l10n.t('ui.notebook_defined', {
              'definition': text,
            });
            cell.executionCount = ++_executionCounter;
          });
          continue;
        }
        _setBusy(cell, token);
        try {
          final result = await engine.solveAnythingAsync(
            text,
            lang: widget.l10n.isFa ? 'fa' : 'en',
            env: _envPayload(variables, functions),
          );
          if (!mounted || cell.runToken != token) return;
          setState(() {
            cell.result = result;
            cell.busy = false;
          });
        } catch (e) {
          if (!mounted || cell.runToken != token) return;
          setState(() {
            cell.error = engineFailureMessage(e, widget.l10n);
            cell.busy = false;
          });
        }
      }
    } finally {
      if (mounted) setState(() => _runningAll = false);
    }
  }

  void _addCell({bool focus = true}) {
    final cell = _newCell();
    setState(() => _cells.add(cell));
    if (focus) {
      WidgetsBinding.instance.addPostFrameCallback((_) {
        if (mounted) cell.focus.requestFocus();
      });
    }
  }

  void _removeCell(NotebookCell cell) {
    if (_cells.length <= 1) return;
    final index = _cells.indexOf(cell);
    if (index < 0) return;
    final removed = _cells[index];
    setState(() {
      _cells.removeAt(index);
      // A request still in flight must not write into a removed cell.
      removed.runToken++;
    });
    removed.dispose();
  }

  void _clearOutputs() {
    setState(() {
      for (final cell in _cells) {
        // Invalidate a request that is still in flight, so clearing cannot be
        // overwritten by its answer a moment later.
        cell.runToken++;
        cell.result = null;
        cell.definitionNote = null;
        cell.error = null;
        cell.busy = false;
        cell.executionCount = null;
      }
    });
  }

  @override
  Widget build(BuildContext context) {
    final l = widget.l10n;
    final theme = Theme.of(context);
    final c = context.colors;
    return Column(
      mainAxisSize: MainAxisSize.min,
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        Text(l.t('ui.notebook_hint'), style: theme.textTheme.bodyMedium),
        const SizedBox(height: 12),
        Wrap(
          spacing: 8,
          runSpacing: 8,
          crossAxisAlignment: WrapCrossAlignment.center,
          children: [
            FilledButton.tonalIcon(
              onPressed: _runningAll ? null : _runAll,
              icon: const Icon(Icons.play_arrow_rounded, size: 18),
              label: Text(l.t('ui.notebook_run_all')),
            ),
            OutlinedButton.icon(
              onPressed: () => _addCell(),
              icon: const Icon(Icons.add_rounded, size: 18),
              label: Text(l.t('ui.notebook_add_cell')),
            ),
            TextButton.icon(
              onPressed: _clearOutputs,
              icon: const Icon(Icons.layers_clear_rounded, size: 18),
              label: Text(l.t('ui.notebook_clear_outputs')),
            ),
          ],
        ),
        const SizedBox(height: 14),
        for (var i = 0; i < _cells.length; i++) ...[
          _CellCard(
            l10n: l,
            cell: _cells[i],
            canDelete: _cells.length > 1,
            onRun: () => _runCell(i),
            onDelete: () => _removeCell(_cells[i]),
            colors: c,
          ),
          const SizedBox(height: 12),
        ],
        OutlinedButton.icon(
          onPressed: () => _addCell(),
          icon: const Icon(Icons.add_rounded),
          label: Text(l.t('ui.notebook_add_cell')),
        ),
      ],
    );
  }
}

/// One code cell with a Colab-like input prompt and output pane.
class _CellCard extends StatelessWidget {
  const _CellCard({
    required this.l10n,
    required this.cell,
    required this.canDelete,
    required this.onRun,
    required this.onDelete,
    required this.colors,
  });

  final L10n l10n;
  final NotebookCell cell;
  final bool canDelete;
  final VoidCallback onRun;
  final VoidCallback onDelete;
  final OdeColors colors;

  static const _mono = TextStyle(
    fontFamily: 'DejaVu Sans Mono',
    fontFamilyFallback: ['monospace', 'Vazirmatn'],
    fontSize: 14,
    height: 1.5,
  );

  @override
  Widget build(BuildContext context) {
    final theme = Theme.of(context);
    // The blank execution counter keeps the Jupyter `In [ ]` shape before the
    // first run.
    final prompt = cell.executionCount?.toString() ?? ' ';
    return Container(
      decoration: BoxDecoration(
        color: colors.card,
        borderRadius: BorderRadius.circular(OdeRadius.lg),
        border: Border.all(color: cell.busy ? colors.accent : colors.line),
      ),
      clipBehavior: Clip.antiAlias,
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.stretch,
        children: [
          Container(
            color: colors.accentSoft.withValues(alpha: 0.45),
            padding: const EdgeInsetsDirectional.fromSTEB(10, 4, 4, 4),
            child: Row(
              children: [
                _PromptBadge(text: 'In [$prompt]', colors: colors),
                const SizedBox(width: 8),
                Expanded(
                  child: Text(
                    l10n.t('ui.notebook'),
                    style: theme.textTheme.bodySmall?.copyWith(
                      color: colors.muted,
                      fontWeight: FontWeight.w600,
                    ),
                  ),
                ),
                IconButton(
                  icon: const Icon(Icons.play_arrow_rounded, size: 20),
                  tooltip: l10n.t('ui.editor_evaluate'),
                  visualDensity: VisualDensity.compact,
                  onPressed: cell.busy ? null : onRun,
                ),
                if (canDelete)
                  IconButton(
                    icon: const Icon(Icons.delete_outline_rounded, size: 18),
                    tooltip: l10n.t('ui.delete'),
                    visualDensity: VisualDensity.compact,
                    onPressed: onDelete,
                  ),
              ],
            ),
          ),
          Directionality(
            textDirection: TextDirection.ltr,
            child: CallbackShortcuts(
              bindings: {
                const SingleActivator(LogicalKeyboardKey.enter, control: true):
                    onRun,
                const SingleActivator(LogicalKeyboardKey.enter, meta: true):
                    onRun,
              },
              child: Padding(
                padding: const EdgeInsetsDirectional.fromSTEB(14, 8, 14, 8),
                child: TextField(
                  controller: cell.controller,
                  focusNode: cell.focus,
                  maxLines: null,
                  minLines: 1,
                  keyboardType: TextInputType.multiline,
                  textDirection: TextDirection.ltr,
                  textAlign: TextAlign.left,
                  style: _mono,
                  decoration: InputDecoration(
                    border: InputBorder.none,
                    isDense: true,
                    hintText: l10n.t('ui.notebook_cell_hint'),
                    hintStyle: _mono.copyWith(color: colors.muted),
                  ),
                  onTapOutside: (_) => cell.focus.unfocus(),
                ),
              ),
            ),
          ),
          if (cell.busy)
            const LinearProgressIndicator(minHeight: 2)
          else if (cell.error != null ||
              cell.definitionNote != null ||
              cell.result != null) ...[
            Divider(height: 1, color: colors.line),
            Padding(
              padding: const EdgeInsetsDirectional.fromSTEB(10, 10, 14, 12),
              child: Column(
                crossAxisAlignment: CrossAxisAlignment.stretch,
                children: [
                  _PromptBadge(text: 'Out [$prompt]', colors: colors),
                  const SizedBox(height: 8),
                  if (cell.error != null)
                    Text(
                      cell.error!,
                      style: theme.textTheme.bodySmall?.copyWith(
                        color: theme.colorScheme.error,
                      ),
                    )
                  else if (cell.definitionNote != null)
                    Text(
                      cell.definitionNote!,
                      style: theme.textTheme.bodySmall,
                    )
                  else if (cell.result != null)
                    ResultView(result: cell.result!, l10n: l10n),
                ],
              ),
            ),
          ],
        ],
      ),
    );
  }
}

/// The `In [n]` / `Out [n]` marker, in the notebook's monospace voice.
class _PromptBadge extends StatelessWidget {
  const _PromptBadge({required this.text, required this.colors});

  final String text;
  final OdeColors colors;

  @override
  Widget build(BuildContext context) {
    return Container(
      padding: const EdgeInsets.symmetric(horizontal: 8, vertical: 3),
      decoration: BoxDecoration(
        color: colors.card,
        borderRadius: BorderRadius.circular(6),
        border: Border.all(color: colors.line),
      ),
      child: Text(
        text,
        textDirection: TextDirection.ltr,
        style: const TextStyle(
          fontFamily: 'DejaVu Sans Mono',
          fontFamilyFallback: ['monospace', 'Vazirmatn'],
          fontSize: 11.5,
          fontWeight: FontWeight.w600,
        ),
      ),
    );
  }
}
