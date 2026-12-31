import 'dart:async';
import 'dart:convert';

import 'package:flutter/material.dart';
import 'package:flutter/services.dart';

import '../../../shared/editor/math_editor_controller.dart';
import '../../../shared/editor/math_editor_view.dart';
import '../../../shared/i18n/l10n.dart';
import '../../../shared/models/models.dart';
import '../../../shared/ui/design.dart';
import '../../../shared/ui/theme.dart';
import '../../../shared/widgets/widgets.dart';
import '../controller/notebook_controller.dart';
import '../data/notebook_export.dart';
import '../data/notebook_export_saver.dart';
import '../model/notebook_document.dart';
import 'notebook_markdown.dart';
import 'notebook_result_view.dart';
import 'package:infinit/src/shared/i18n/i18n_keys.g.dart';

/// One code cell: editor, live preview, ambiguity chips, templates and the
/// kernel-native output.  All durable state lives in the controller; the text
/// controller and focus node here are view state keyed by the cell id.
enum _CellMenu {
  code,
  markdown,
  moveUp,
  moveDown,
  duplicate,
  downloadMarkdown,
  downloadJson,
  downloadText,
  delete,
}

class NotebookCellCard extends StatefulWidget {
  const NotebookCellCard({
    super.key,
    required this.controller,
    required this.cell,
    required this.l10n,
    required this.canDelete,
    this.onDelete,
  });

  final NotebookController controller;
  final NotebookCell cell;
  final L10n l10n;
  final bool canDelete;
  final VoidCallback? onDelete;

  @override
  State<NotebookCellCard> createState() => _NotebookCellCardState();
}

class _NotebookCellCardState extends State<NotebookCellCard> {
  late final TextEditingController _source;
  late final FocusNode _focus;
  late final MathEditorController _mathController;
  late final FocusNode _mathFocus;
  bool _mathMode = false;
  bool _syncingFromMath = false;
  Timer? _debounce;
  int _previewGeneration = 0;
  ExView? _preview;
  String? _previewFor;
  List<({String labelLatex, String expression})> _ambiguities = const [];
  bool _outputCollapsed = false;

  static const _templates = <({String label, String insert, int back})>[
    (label: '∫', insert: 'integral()', back: 1),
    (label: 'lim', insert: 'lim(, x->0)', back: 7),
    (label: 'd/dx', insert: 'diff(, x)', back: 4),
    (label: 'Σ', insert: 'sum(, k, 1, n)', back: 11),
    (label: 'det', insert: 'det([[]])', back: 3),
    (label: 'solve', insert: 'solve()', back: 1),
    (label: ':=', insert: ' := ', back: 0),
    (label: 'f(x) :=', insert: 'f(x) := ', back: 0),
    (label: 'Out[]', insert: 'Out[]', back: 1),
    (label: "y' =", insert: "y' = ", back: 0),
  ];

  static const _mono = TextStyle(
    fontFamily: 'DejaVu Sans Mono',
    fontFamilyFallback: ['monospace', 'Vazirmatn'],
    fontSize: OdeType.body,
    height: 1.5,
  );

  @override
  void initState() {
    super.initState();
    _source = TextEditingController(text: widget.cell.source);
    _focus = FocusNode();
    _focus.addListener(_onFocusChanged);
    _mathController = MathEditorController()..addListener(_onMathChanged);
    _mathFocus = FocusNode();
    _mathFocus.addListener(_onFocusChanged);
    _maybeFocus();
  }

  @override
  void didUpdateWidget(covariant NotebookCellCard oldWidget) {
    super.didUpdateWidget(oldWidget);
    if (widget.cell.source != _source.text) {
      _source.value = TextEditingValue(
        text: widget.cell.source,
        selection: TextSelection.collapsed(offset: widget.cell.source.length),
      );
      if (_mathMode) _reloadMathTree(widget.cell.source);
    }
    if (widget.cell.isMarkdown && _mathMode) {
      _mathMode = false;
      WidgetsBinding.instance.addPostFrameCallback((_) {
        if (mounted) _mathFocus.unfocus();
      });
    }
    if (oldWidget.l10n.code != widget.l10n.code) {
      _preview = null;
      _previewFor = null;
      if (!widget.cell.isMarkdown) _schedulePreview();
    }
    _maybeFocus();
  }

  void _maybeFocus() {
    if (widget.controller.focusRequest != widget.cell.id) return;
    WidgetsBinding.instance.addPostFrameCallback((_) {
      if (!mounted) return;
      widget.controller.consumeFocusRequest(widget.cell.id);
      if (_mathMode) {
        _mathFocus.requestFocus();
        return;
      }
      _focus.requestFocus();
      _source.selection = TextSelection.collapsed(offset: _source.text.length);
    });
  }

  @override
  void dispose() {
    _debounce?.cancel();
    _focus.removeListener(_onFocusChanged);
    _mathFocus.removeListener(_onFocusChanged);
    _mathController.removeListener(_onMathChanged);
    _source.dispose();
    _focus.dispose();
    _mathFocus.dispose();
    _mathController.dispose();
    super.dispose();
  }

  void _onFocusChanged() {
    if (mounted) setState(() {});
  }

  void _onChanged(String value) {
    widget.controller.updateSource(widget.cell.id, value);
    if (!widget.cell.isMarkdown) _schedulePreview();
  }

  void _reloadMathTree(String text) {
    _syncingFromMath = true;
    final trimmed = text.trim();
    if (trimmed.isEmpty) {
      _mathController.clear();
    } else {
      _mathController.loadFromCanonical(trimmed);
    }
    _syncingFromMath = false;
  }

  /// The 2D tree is the source of truth while its mode is active; every edit
  /// writes its canonical reading back so the cell, preview and run button
  /// always see the same expression.
  void _onMathChanged() {
    if (_syncingFromMath || !_mathMode || !mounted) return;
    final canonical = _mathController.canonicalText;
    if (canonical == _source.text) return;
    _source.value = TextEditingValue(
      text: canonical,
      selection: TextSelection.collapsed(offset: canonical.length),
    );
    widget.controller.updateSource(widget.cell.id, canonical);
  }

  void _setSource(String text) {
    _source.value = TextEditingValue(
      text: text,
      selection: TextSelection.collapsed(offset: text.length),
    );
    widget.controller.updateSource(widget.cell.id, text);
    if (_mathMode) _reloadMathTree(text);
  }

  void _toggleMathMode() {
    if (widget.cell.isMarkdown) return;
    final next = !_mathMode;
    if (next) _reloadMathTree(_source.text);
    setState(() => _mathMode = next);
    if (next) {
      _schedulePreview();
      WidgetsBinding.instance.addPostFrameCallback((_) {
        if (mounted && _mathMode) _mathFocus.requestFocus();
      });
    } else {
      _schedulePreview();
      WidgetsBinding.instance.addPostFrameCallback((_) {
        if (mounted && !_mathMode) _focus.requestFocus();
      });
    }
  }

  void _runFromMathEditor() {
    if (HardwareKeyboard.instance.isShiftPressed) {
      _runAndAdvance();
    } else {
      _run();
    }
  }

  /// A debounced display preview.  It never solves: `mode: "format"` only
  /// converts what the reader typed, so an unbalanced bracket is visible
  /// before the run button is pressed.
  void _schedulePreview() {
    _debounce?.cancel();
    final text = _source.text.trim();
    final generation = ++_previewGeneration;
    if (text.isEmpty) {
      if (mounted) {
        setState(() {
          _preview = null;
          _previewFor = null;
          _ambiguities = const [];
        });
      }
      return;
    }
    final client = widget.controller.client;
    if (client == null) return;
    _debounce = Timer(const Duration(milliseconds: 350), () async {
      final parsed = client.parseHuman(
        text,
        env: widget.controller.session.snapshot(),
      );
      final ambiguities = <({String labelLatex, String expression})>[];
      if (parsed != null && parsed['ambiguities'] is List) {
        for (final item in parsed['ambiguities'] as List) {
          if (item is Map &&
              item['label_latex'] is String &&
              item['expression'] is String) {
            ambiguities.add((
              labelLatex: item['label_latex'] as String,
              expression: item['expression'] as String,
            ));
          }
        }
      }
      final canonical =
          (parsed?['ok'] == true &&
              parsed?['canonical_expr'] is String &&
              (parsed!['canonical_expr'] as String).isNotEmpty)
          ? parsed['canonical_expr'] as String
          : text;
      final latex = await client.formatLatex(
        canonical,
        lang: widget.l10n.isFa ? 'fa' : 'en',
      );
      if (!mounted || generation != _previewGeneration) return;
      setState(() {
        _ambiguities = ambiguities;
        if (latex != null && latex.trim().isNotEmpty) {
          _preview = ExView(plain: text, pretty: text, latex: latex);
          _previewFor = text;
        } else {
          _preview = null;
          _previewFor = null;
        }
      });
    });
  }

  void _insertTemplate(String insert, int back) {
    final value = _source.value;
    final selection = value.selection;
    final start = selection.isValid ? selection.start : value.text.length;
    final end = selection.isValid ? selection.end : value.text.length;
    final text = value.text.replaceRange(start, end, insert);
    _source.value = TextEditingValue(
      text: text,
      selection: TextSelection.collapsed(
        offset: (start + insert.length - back).clamp(0, text.length),
      ),
    );
    widget.controller.updateSource(widget.cell.id, text);
    _focus.requestFocus();
    _schedulePreview();
  }

  void _run() {
    if (widget.cell.isMarkdown) return;
    widget.controller.runCell(widget.cell.id);
  }

  void _moveUp() => widget.controller.moveCell(widget.cell.id, -1);

  void _moveDown() => widget.controller.moveCell(widget.cell.id, 1);

  void _runAndAdvance() {
    final controller = widget.controller;
    final index = controller.document.indexOf(widget.cell.id);
    if (index < 0) return;
    if (widget.cell.isMarkdown) {
      // Leaving the editor renders the markdown preview, like a Jupyter cell.
      _focus.unfocus();
    } else {
      _run();
    }
    if (index + 1 < controller.cells.length) {
      controller.requestFocus(controller.cells[index + 1].id);
    } else {
      controller.addCell();
    }
  }

  void _useAmbiguity(String expression) {
    _setSource(expression);
    _run();
  }

  void _useExample(String example) {
    _setSource(example);
    _run();
  }

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final theme = Theme.of(context);
    final l = widget.l10n;
    final cell = widget.cell;
    final isMarkdown = cell.isMarkdown;
    final prompt = cell.executionCount?.toString() ?? ' ';
    final stale = !isMarkdown && widget.controller.isStale(cell);
    final canMoveUp = widget.controller.canMoveCell(cell.id, -1);
    final canMoveDown = widget.controller.canMoveCell(cell.id, 1);
    final focused = _focus.hasFocus || _mathFocus.hasFocus;
    final border = focused
        ? c.accent
        : switch (cell.state) {
            NotebookCellState.running => c.accent,
            NotebookCellState.error => c.warning,
            NotebookCellState.stale => c.warning,
            NotebookCellState.edited => c.info,
            _ => stale ? c.warning : c.line,
          };
    final showEditor =
        !isMarkdown || _focus.hasFocus || _source.text.trim().isEmpty;
    final promptText = isMarkdown ? 'MD' : 'In [$prompt]';
    final labelText = Text(
      l.t(isMarkdown ? I18nKeys.ui_notebook_markdown : I18nKeys.ui_notebook),
      style: theme.textTheme.bodySmall?.copyWith(
        color: c.muted,
        fontWeight: FontWeight.w600,
      ),
    );
    final actions = <Widget>[
      if (!isMarkdown)
        IconButton(
          icon: const Icon(Icons.play_arrow_rounded, size: 20),
          tooltip: l.t(I18nKeys.ui_editor_evaluate),
          padding: EdgeInsets.zero,
          constraints: const BoxConstraints.tightFor(width: 48, height: 48),
          onPressed: widget.controller.canRun ? _run : null,
        )
      else
        IconButton(
          icon: Icon(
            showEditor ? Icons.visibility_outlined : Icons.edit_outlined,
            size: 19,
          ),
          tooltip: l.t(
            showEditor
                ? I18nKeys.ui_notebook_preview_markdown
                : I18nKeys.ui_notebook_edit_markdown,
          ),
          padding: EdgeInsets.zero,
          constraints: const BoxConstraints.tightFor(width: 48, height: 48),
          onPressed: () =>
              showEditor ? _focus.unfocus() : _focus.requestFocus(),
        ),
      PopupMenuButton<_CellMenu>(
        tooltip: l.t(I18nKeys.ui_notebook_cell_type),
        icon: const Icon(Icons.more_vert_rounded, size: 18),
        padding: const EdgeInsets.all(15),
        onSelected: _onMenu,
        itemBuilder: (context) => [
          CheckedPopupMenuItem(
            value: _CellMenu.code,
            checked: !isMarkdown,
            child: Text(l.t(I18nKeys.ui_notebook_code)),
          ),
          CheckedPopupMenuItem(
            value: _CellMenu.markdown,
            checked: isMarkdown,
            child: Text(l.t(I18nKeys.ui_notebook_markdown)),
          ),
          const PopupMenuDivider(),
          PopupMenuItem(
            value: _CellMenu.moveUp,
            enabled: canMoveUp,
            child: Text(l.t(I18nKeys.ui_notebook_move_up)),
          ),
          PopupMenuItem(
            value: _CellMenu.moveDown,
            enabled: canMoveDown,
            child: Text(l.t(I18nKeys.ui_notebook_move_down)),
          ),
          const PopupMenuDivider(),
          PopupMenuItem(
            value: _CellMenu.duplicate,
            child: Text(l.t(I18nKeys.ui_notebook_duplicate)),
          ),
          const PopupMenuDivider(),
          PopupMenuItem(
            value: _CellMenu.downloadMarkdown,
            child: Text(l.t(I18nKeys.ui_cell_download_md)),
          ),
          PopupMenuItem(
            value: _CellMenu.downloadJson,
            child: Text(l.t(I18nKeys.ui_cell_download_json)),
          ),
          PopupMenuItem(
            value: _CellMenu.downloadText,
            child: Text(l.t(I18nKeys.ui_cell_download_txt)),
          ),
          const PopupMenuDivider(),
          PopupMenuItem(
            value: _CellMenu.delete,
            enabled: widget.canDelete,
            child: Text(l.t(I18nKeys.ui_delete)),
          ),
        ],
      ),
    ];
    // The header keeps everything on one line when there is room. At large
    // text scales the fixed badge and the two 48 dp controls leave no room
    // for the label, so the label moves to its own line instead of clipping.
    const promptStyle = TextStyle(
      fontFamily: 'DejaVu Sans Mono',
      fontFamilyFallback: ['monospace', 'Vazirmatn'],
      fontSize: OdeType.caption,
      fontWeight: FontWeight.w600,
    );
    final promptPainter = TextPainter(
      text: TextSpan(
        text: promptText,
        style: DefaultTextStyle.of(context).style.merge(promptStyle),
      ),
      textDirection: TextDirection.ltr,
      textScaler: MediaQuery.textScalerOf(context),
      maxLines: 1,
    )..layout();
    final badgeWidth = promptPainter.width + 18;
    promptPainter.dispose();
    const gap = 8.0;
    const controlsWidth = 96.0;
    final fixedWidth =
        badgeWidth + gap + (isMarkdown ? 0.0 : 7.0 + gap) + controlsWidth;

    return Container(
      decoration: BoxDecoration(
        color: c.card,
        borderRadius: BorderRadius.circular(OdeRadius.lg),
        border: Border.all(
          color: border,
          width: focused ? OdeBorder.focusRing : OdeBorder.hairline,
        ),
      ),
      clipBehavior: Clip.antiAlias,
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.stretch,
        children: [
          Container(
            color: c.accentSoft.withValues(alpha: 0.45),
            padding: const EdgeInsetsDirectional.fromSTEB(10, 4, 4, 4),
            child: LayoutBuilder(
              builder: (context, constraints) {
                final stacked = fixedWidth + 64 > constraints.maxWidth;
                if (stacked) {
                  final maxBadgeWidth =
                      (constraints.maxWidth -
                              controlsWidth -
                              (isMarkdown ? 0.0 : gap + 7.0))
                          .clamp(0.0, double.infinity)
                          .toDouble();
                  return Column(
                    crossAxisAlignment: CrossAxisAlignment.stretch,
                    children: [
                      Row(
                        children: [
                          ConstrainedBox(
                            constraints: BoxConstraints(
                              maxWidth: maxBadgeWidth,
                            ),
                            child: _PromptBadge(text: promptText, colors: c),
                          ),
                          if (!isMarkdown) ...[
                            const SizedBox(width: 8),
                            _StateDot(state: cell.state, stale: stale),
                          ],
                          const Spacer(),
                          ...actions,
                        ],
                      ),
                      const SizedBox(height: 2),
                      labelText,
                    ],
                  );
                }
                return Row(
                  children: [
                    _PromptBadge(text: promptText, colors: c),
                    const SizedBox(width: 8),
                    if (!isMarkdown) ...[
                      _StateDot(state: cell.state, stale: stale),
                      const SizedBox(width: 8),
                    ],
                    Expanded(child: labelText),
                    ...actions,
                  ],
                );
              },
            ),
          ),
          TapRegion(
            groupId: widget.cell.id,
            onTapOutside: (_) {
              if (_focus.hasFocus) _focus.unfocus();
              if (_mathFocus.hasFocus) _mathFocus.unfocus();
            },
            child: Column(
              crossAxisAlignment: CrossAxisAlignment.stretch,
              children: [
                if (showEditor)
                  Directionality(
                    textDirection: isMarkdown ? l.direction : TextDirection.ltr,
                    child: CallbackShortcuts(
                      bindings: {
                        const SingleActivator(
                          LogicalKeyboardKey.enter,
                          control: true,
                        ): _run,
                        const SingleActivator(
                          LogicalKeyboardKey.enter,
                          meta: true,
                        ): _run,
                        const SingleActivator(
                          LogicalKeyboardKey.enter,
                          shift: true,
                        ): _runAndAdvance,
                        const SingleActivator(
                          LogicalKeyboardKey.arrowUp,
                          alt: true,
                        ): _moveUp,
                        const SingleActivator(
                          LogicalKeyboardKey.arrowDown,
                          alt: true,
                        ): _moveDown,
                      },
                      child: Padding(
                        padding: !isMarkdown && _mathMode
                            ? const EdgeInsetsDirectional.fromSTEB(8, 8, 8, 4)
                            : const EdgeInsetsDirectional.fromSTEB(
                                14,
                                8,
                                14,
                                4,
                              ),
                        child: Row(
                          crossAxisAlignment: CrossAxisAlignment.start,
                          children: [
                            Expanded(
                              child: !isMarkdown && _mathMode
                                  ? MathEditorView(
                                      controller: _mathController,
                                      focusNode: _mathFocus,
                                      onSubmitted: _runFromMathEditor,
                                      fontSize: OdeType.titleLarge,
                                      semanticsLabel: l.t(I18nKeys.ui_editor_2d),
                                    )
                                  : TextField(
                                      controller: _source,
                                      focusNode: _focus,
                                      groupId: widget.cell.id,
                                      maxLines: null,
                                      minLines: 1,
                                      keyboardType: TextInputType.multiline,
                                      textDirection: isMarkdown
                                          ? l.direction
                                          : TextDirection.ltr,
                                      textAlign: isMarkdown && l.isRtl
                                          ? TextAlign.right
                                          : TextAlign.left,
                                      style: isMarkdown
                                          ? _mono.copyWith(
                                              fontSize: OdeType.body,
                                            )
                                          : _mono,
                                      decoration: const InputDecoration(
                                        border: InputBorder.none,
                                        isDense: true,
                                      ),
                                      onChanged: _onChanged,
                                    ),
                            ),
                            if (!isMarkdown)
                              IconButton(
                                icon: Icon(
                                  _mathMode
                                      ? Icons.keyboard_alt_outlined
                                      : Icons.functions_rounded,
                                  size: 19,
                                ),
                                tooltip: l.t(
                                  _mathMode ? I18nKeys.ui_editor_text : I18nKeys.ui_editor_2d,
                                ),
                                padding: EdgeInsets.zero,
                                constraints: const BoxConstraints.tightFor(
                                  width: 48,
                                  height: 48,
                                ),
                                onPressed: _toggleMathMode,
                              ),
                          ],
                        ),
                      ),
                    ),
                  )
                else if (isMarkdown)
                  Tooltip(
                    message: l.t(I18nKeys.ui_notebook_edit_markdown),
                    child: GestureDetector(
                      onTap: () => _focus.requestFocus(),
                      behavior: HitTestBehavior.opaque,
                      child: Padding(
                        padding: const EdgeInsetsDirectional.fromSTEB(
                          14,
                          6,
                          14,
                          10,
                        ),
                        child: NotebookMarkdown(_source.text),
                      ),
                    ),
                  ),
                if (!isMarkdown &&
                    !_mathMode &&
                    _preview != null &&
                    _previewFor == _source.text.trim()) ...[
                  Padding(
                    padding: const EdgeInsetsDirectional.fromSTEB(14, 0, 14, 6),
                    child: Column(
                      crossAxisAlignment: CrossAxisAlignment.stretch,
                      children: [
                        Text(
                          l.t(I18nKeys.ui_input_preview),
                          style: theme.textTheme.bodySmall?.copyWith(
                            fontSize: OdeType.micro,
                            letterSpacing: 0.2,
                            color: c.muted,
                          ),
                        ),
                        MathBlock(math: _preview!, size: OdeType.titleLarge),
                      ],
                    ),
                  ),
                ],
                if (!isMarkdown && !_mathMode && _ambiguities.isNotEmpty)
                  Padding(
                    padding: const EdgeInsetsDirectional.fromSTEB(14, 0, 14, 6),
                    child: Wrap(
                      spacing: 8,
                      runSpacing: 6,
                      crossAxisAlignment: WrapCrossAlignment.center,
                      children: [
                        Text(
                          l.t(I18nKeys.ui_did_you_mean),
                          style: theme.textTheme.bodySmall?.copyWith(
                            color: c.warning,
                          ),
                        ),
                        for (final option in _ambiguities)
                          ActionChip(
                            label: MathText(
                              '\$${option.labelLatex}\$',
                              interactive: false,
                            ),
                            onPressed: () => _useAmbiguity(option.expression),
                          ),
                      ],
                    ),
                  ),
                if (!isMarkdown &&
                    !_mathMode &&
                    (_focus.hasFocus || _source.text.trim().isEmpty))
                  Padding(
                    padding: const EdgeInsetsDirectional.fromSTEB(10, 0, 10, 6),
                    child: Wrap(
                      spacing: 6,
                      runSpacing: 6,
                      children: [
                        for (final template in _templates)
                          ActionChip(
                            label: Text(template.label),
                            onPressed: () =>
                                _insertTemplate(template.insert, template.back),
                          ),
                      ],
                    ),
                  ),
              ],
            ),
          ),
          if (!isMarkdown && cell.state == NotebookCellState.running)
            const LinearProgressIndicator(minHeight: 2)
          else if (!isMarkdown && (cell.hasOutputs || stale)) ...[
            Container(
              decoration: BoxDecoration(
                color: c.backgroundAlt,
                border: Border(
                  top: BorderSide(color: c.line, width: OdeBorder.hairline),
                ),
              ),
              padding: const EdgeInsetsDirectional.fromSTEB(10, 8, 10, 12),
              child: Column(
                crossAxisAlignment: CrossAxisAlignment.stretch,
                children: [
                  Row(
                    children: [
                      Tooltip(
                        message: l.t(I18nKeys.ui_hide_the_detail),
                        child: InkWell(
                          borderRadius: BorderRadius.circular(6),
                          onTap: () => setState(
                            () => _outputCollapsed = !_outputCollapsed,
                          ),
                          child: Padding(
                            padding: const EdgeInsets.symmetric(vertical: 4),
                            child: Row(
                              mainAxisSize: MainAxisSize.min,
                              children: [
                                _PromptBadge(
                                  text: 'Out [$prompt]',
                                  colors: c,
                                  highlight: true,
                                ),
                                const SizedBox(width: 2),
                                Icon(
                                  _outputCollapsed
                                      ? Icons.expand_more_rounded
                                      : Icons.expand_less_rounded,
                                  size: 18,
                                  color: c.muted,
                                ),
                              ],
                            ),
                          ),
                        ),
                      ),
                      const Spacer(),
                      if (!_hasResultOutput(cell))
                        IconButton(
                          key: const ValueKey('notebook-copy-output'),
                          tooltip: l.t(I18nKeys.ui_copy),
                          icon: const Icon(Icons.copy_rounded, size: 17),
                          constraints: const BoxConstraints.tightFor(
                            width: 36,
                            height: 36,
                          ),
                          padding: EdgeInsets.zero,
                          onPressed: () => _copyOutput(),
                        ),
                      if (stale)
                        _StaleBadge(
                          label: l.t(I18nKeys.ui_notebook_stale),
                          onRun: widget.controller.canRun ? _run : null,
                          runLabel: l.t(I18nKeys.ui_notebook_run_stale),
                        ),
                    ],
                  ),
                  if (cell.state == NotebookCellState.edited) ...[
                    const SizedBox(height: 6),
                    Text(
                      l.t(I18nKeys.ui_notebook_source_changed),
                      style: theme.textTheme.bodySmall?.copyWith(color: c.info),
                    ),
                  ],
                  if (!_outputCollapsed) ...[
                    const SizedBox(height: 8),
                    for (final output in cell.outputs)
                      _Output(
                        output: output,
                        controller: widget.controller,
                        cell: cell,
                        l10n: l,
                        onExample: _useExample,
                      ),
                  ],
                ],
              ),
            ),
          ],
        ],
      ),
    );
  }

  bool _hasResultOutput(NotebookCell cell) => cell.outputs.any(
    (output) =>
        output.kind == NotebookOutputKind.result && output.result != null,
  );

  String? _outputCopyText() {
    for (final output in widget.cell.outputs.reversed) {
      if (output.kind == NotebookOutputKind.result) {
        final result = output.result;
        if (result == null) continue;
        if (result.resultExpr.isNotEmpty) return result.resultExpr;
        if (result.finiteSolutions.isNotEmpty) {
          return result.finiteSolutions.join(', ');
        }
        if (result.solutionSet.isNotEmpty) return result.solutionSet;
      } else if (output.kind == NotebookOutputKind.definition ||
          output.kind == NotebookOutputKind.note) {
        return output.text;
      }
    }
    return null;
  }

  Future<void> _copyOutput() async {
    final text = _outputCopyText();
    if (text == null || text.trim().isEmpty) return;
    await Clipboard.setData(ClipboardData(text: text));
    if (!mounted) return;
    ScaffoldMessenger.of(context)
        .showSnackBar(SnackBar(content: Text(widget.l10n.t(I18nKeys.ui_copied))));
  }

  void _onMenu(_CellMenu value) {
    switch (value) {
      case _CellMenu.code:
        widget.controller.setKind(widget.cell.id, NotebookCellKind.code);
        return;
      case _CellMenu.markdown:
        widget.controller.setKind(widget.cell.id, NotebookCellKind.markdown);
        return;
      case _CellMenu.moveUp:
        _moveUp();
        return;
      case _CellMenu.moveDown:
        _moveDown();
        return;
      case _CellMenu.duplicate:
        widget.controller.duplicateCellAfter(widget.cell.id);
        return;
      case _CellMenu.downloadMarkdown:
        unawaited(_downloadCell(_CellDownload.markdown));
        return;
      case _CellMenu.downloadJson:
        unawaited(_downloadCell(_CellDownload.json));
        return;
      case _CellMenu.downloadText:
        unawaited(_downloadCell(_CellDownload.text));
        return;
      case _CellMenu.delete:
        if (!widget.canDelete) return;
        if (widget.onDelete != null) {
          widget.onDelete!();
        } else {
          widget.controller.removeCell(widget.cell.id);
        }
        return;
    }
  }

  Future<void> _downloadCell(_CellDownload format) async {
    final cell = widget.cell;
    final l = widget.l10n;
    final index = widget.controller.cells.indexWhere(
      (item) => item.id == cell.id,
    );
    final stem = 'cell-${index < 0 ? 1 : index + 1}';
    final (extension, mimeType, content, typeGroup) = switch (format) {
      _CellDownload.markdown => (
        'md',
        'text/markdown',
        notebookCellToMarkdown(cell),
        kMarkdownExportType,
      ),
      _CellDownload.json => (
        'json',
        'application/json',
        notebookCellToJson(cell),
        kJsonExportType,
      ),
      _CellDownload.text => (
        'txt',
        'text/plain',
        notebookCellToText(cell),
        kTextExportType,
      ),
    };
    try {
      final saved = await saveNotebookExportFile(
        fileName: '$stem.$extension',
        mimeType: mimeType,
        bytes: Uint8List.fromList(utf8.encode(content)),
        typeGroup: typeGroup,
      );
      if (saved == null || !mounted) return;
      ScaffoldMessenger.of(context).showSnackBar(
        SnackBar(content: Text('${l.t(I18nKeys.ui_cell_exported)}\n$saved')),
      );
    } catch (_) {
      if (!mounted) return;
      ScaffoldMessenger.of(context)
          .showSnackBar(SnackBar(content: Text(l.t(I18nKeys.ui_cell_export_failed))));
    }
  }
}

enum _CellDownload { markdown, json, text }

class _Output extends StatelessWidget {
  const _Output({
    required this.output,
    required this.controller,
    required this.cell,
    required this.l10n,
    required this.onExample,
  });

  final NotebookOutput output;
  final NotebookController controller;
  final NotebookCell cell;
  final L10n l10n;
  final ValueChanged<String> onExample;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final theme = Theme.of(context);
    switch (output.kind) {
      case NotebookOutputKind.result:
        final result = output.result;
        if (result == null) return const SizedBox.shrink();
        return NotebookResultView(
          result: result,
          l10n: l10n,
          variable: result.variable,
          source: cell.source,
          stamp: controller.session.stamp(),
          onSample: controller.sample,
          onAction: (source) =>
              controller.insertAfter(cell.id, source, run: true),
        );
      case NotebookOutputKind.definition:
        return Row(
          crossAxisAlignment: CrossAxisAlignment.start,
          children: [
            Icon(
              Icons.check_circle_outline_rounded,
              size: 17,
              color: c.success,
            ),
            const SizedBox(width: 8),
            Expanded(
              child: MathText(
                l10n.t(I18nKeys.ui_notebook_defined, {'definition': output.text}),
                style: theme.textTheme.bodyMedium,
              ),
            ),
          ],
        );
      case NotebookOutputKind.error:
        return _ErrorOutput(
          message: output.text,
          code: output.code,
          source: cell.source,
          l10n: l10n,
          onExample: onExample,
        );
      case NotebookOutputKind.note:
        return MathText(output.text, style: theme.textTheme.bodySmall);
    }
  }
}

class _ErrorOutput extends StatelessWidget {
  const _ErrorOutput({
    required this.message,
    required this.code,
    required this.source,
    required this.l10n,
    required this.onExample,
  });

  final String message;
  final String code;
  final String source;
  final L10n l10n;
  final ValueChanged<String> onExample;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final theme = Theme.of(context);
    final example = NotebookController.nearbyExample(source);
    return Container(
      padding: const EdgeInsets.all(OdeSpace.md),
      decoration: BoxDecoration(
        color: c.warningSoft,
        borderRadius: BorderRadius.circular(OdeRadius.md),
        border: Border.all(color: c.warning.withValues(alpha: 0.4)),
      ),
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          Row(
            crossAxisAlignment: CrossAxisAlignment.start,
            children: [
              Icon(Icons.error_outline_rounded, size: 18, color: c.warning),
              const SizedBox(width: 8),
              Expanded(
                child: MathText(
                  message,
                  style: theme.textTheme.bodyMedium?.copyWith(height: 1.5),
                ),
              ),
            ],
          ),
          if (source.trim().isNotEmpty) ...[
            const SizedBox(height: 8),
            Wrap(
              spacing: 8,
              runSpacing: 6,
              crossAxisAlignment: WrapCrossAlignment.center,
              children: [
                Text(
                  l10n.t(I18nKeys.ui_try_a_nearby_example, {'example': example}),
                  style: theme.textTheme.bodySmall?.copyWith(
                    color: c.warning,
                    height: 1.45,
                  ),
                ),
                ActionChip(
                  label: Text(example),
                  visualDensity: VisualDensity.compact,
                  onPressed: () => onExample(example),
                ),
              ],
            ),
          ],
          if (code.isNotEmpty) ...[
            const SizedBox(height: 4),
            Text(
              code,
              textDirection: TextDirection.ltr,
              style: theme.textTheme.bodySmall?.copyWith(
                color: c.muted,
                fontFamily: 'DejaVu Sans Mono',
                fontFamilyFallback: const ['monospace', 'Vazirmatn'],
                fontSize: OdeType.micro,
              ),
            ),
          ],
        ],
      ),
    );
  }
}

class _StaleBadge extends StatelessWidget {
  const _StaleBadge({
    required this.label,
    required this.onRun,
    required this.runLabel,
  });

  final String label;
  final VoidCallback? onRun;
  final String runLabel;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    return Row(
      mainAxisSize: MainAxisSize.min,
      children: [
        Container(
          padding: const EdgeInsets.symmetric(horizontal: 8, vertical: 3),
          decoration: BoxDecoration(
            color: c.warningSoft,
            borderRadius: BorderRadius.circular(OdeRadius.xs),
            border: Border.all(color: c.warning.withValues(alpha: 0.4)),
          ),
          child: Text(
            label,
            style: Theme.of(context).textTheme.bodySmall?.copyWith(
              color: c.warning,
              fontSize: OdeType.micro,
              fontWeight: FontWeight.w700,
            ),
          ),
        ),
        const SizedBox(width: 4),
        TextButton(
          onPressed: onRun,
          style: TextButton.styleFrom(
            visualDensity: VisualDensity.compact,
            minimumSize: const Size(0, 32),
          ),
          child: Text(runLabel),
        ),
      ],
    );
  }
}

class _StateDot extends StatelessWidget {
  const _StateDot({required this.state, required this.stale});

  final NotebookCellState state;
  final bool stale;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final color = stale
        ? c.warning
        : switch (state) {
            NotebookCellState.running => c.accent,
            NotebookCellState.ok => c.success,
            NotebookCellState.error => c.warning,
            NotebookCellState.stale => c.warning,
            NotebookCellState.edited => c.info,
            _ => c.line,
          };
    return Semantics(
      label: state.name,
      child: Container(
        width: 7,
        height: 7,
        decoration: BoxDecoration(color: color, shape: BoxShape.circle),
      ),
    );
  }
}

/// The `In [n]` / `Out [n]` marker, in the notebook's monospace voice.
class _PromptBadge extends StatelessWidget {
  const _PromptBadge({
    required this.text,
    required this.colors,
    this.highlight = false,
  });

  final String text;
  final OdeColors colors;
  final bool highlight;

  @override
  Widget build(BuildContext context) {
    return Container(
      padding: const EdgeInsets.symmetric(horizontal: 8, vertical: 3),
      decoration: BoxDecoration(
        color: highlight ? colors.accentSoft : colors.card,
        borderRadius: BorderRadius.circular(6),
        border: Border.all(
          color: highlight
              ? colors.accent.withValues(alpha: 0.35)
              : colors.line,
        ),
      ),
      child: Text(
        text,
        maxLines: 1,
        overflow: TextOverflow.ellipsis,
        textDirection: TextDirection.ltr,
        style: TextStyle(
          fontFamily: 'DejaVu Sans Mono',
          fontFamilyFallback: const ['monospace', 'Vazirmatn'],
          fontSize: OdeType.caption,
          fontWeight: FontWeight.w600,
          color: highlight ? colors.accent : colors.text,
        ),
      ),
    );
  }
}
