// Matrix entry as a real grid: rows × columns selectors plus one small box
// per cell. The core's matrix fields still take the compact text form
// "a, b; c, d"; this widget is the only place that string is assembled, so a
// user never has to type a semicolon.
import 'package:flutter/material.dart';
import 'package:flutter/services.dart';

import '../../../shared/i18n/l10n.dart';
import '../../../shared/ui/theme.dart';
import '../../../shared/ui/design.dart';
import 'package:infinit/src/shared/i18n/i18n_keys.g.dart';

const int kMatrixMaxSize = 8;

/// Splits the compact matrix text into rows of cells. Accepts the Arabic
/// semicolon and comma too, and pads ragged rows so the grid stays square.
List<List<String>> parseMatrixCells(String text) {
  final trimmed = text.trim();
  if (trimmed.isEmpty) {
    return [
      <String>['', ''],
      <String>['', ''],
    ];
  }
  final rows = trimmed
      .split(RegExp('[;\u061B]'))
      .map(
        (row) =>
            row.split(RegExp('[,\u060C]')).map((cell) => cell.trim()).toList(),
      )
      .toList();
  var columns = 1;
  for (final row in rows) {
    if (row.length > columns) columns = row.length;
  }
  for (final row in rows) {
    while (row.length < columns) {
      row.add('');
    }
  }
  return rows;
}

/// Reads a pasted block — the shape a spreadsheet or another matrix field
/// copies — into rows. Tabs and newlines separate as well as `,` and `;`, so
/// a paste from a spreadsheet lands in the right cells.
List<List<String>> parsePastedMatrix(String text) {
  final rows = text
      .replaceAll('\r\n', '\n')
      .split(RegExp('[;\u061B\n]'))
      .map((row) => row.trim())
      .where((row) => row.isNotEmpty)
      .map(
        (row) => row
            .split(RegExp('[,\u060C\t]'))
            .map((cell) => cell.trim())
            .toList(),
      )
      .toList();
  return rows;
}

/// Joins the grid back into the compact text the core parses.
String joinMatrixCells(List<List<String>> cells) {
  return cells
      .map((row) => row.map((cell) => cell.trim()).join(', '))
      .join('; ');
}

class MatrixInput extends StatefulWidget {
  const MatrixInput({
    super.key,
    required this.controller,
    required this.l10n,
    this.width,
    this.focusNode,
  });

  /// The field value, kept in the core's compact text form.
  final TextEditingController controller;
  final L10n l10n;
  /// Explicit width for legacy callers; null fills the parent's width.
  final double? width;

  /// Focus for the first cell, so the workbench's keyboard shortcut can put
  /// the caret in the grid. The widget does not dispose a node it did not
  /// create.
  final FocusNode? focusNode;

  @override
  State<MatrixInput> createState() => _MatrixInputState();
}

class _MatrixInputState extends State<MatrixInput> {
  List<List<TextEditingController>> _cells = const [];
  var _rows = 2;
  var _columns = 2;
  var _syncing = false;
  final _focus = <List<FocusNode>>[];

  L10n get l => widget.l10n;

  @override
  void initState() {
    super.initState();
    _rebuild(parseMatrixCells(widget.controller.text));
    widget.controller.addListener(_onExternalChange);
  }

  @override
  void didUpdateWidget(covariant MatrixInput oldWidget) {
    super.didUpdateWidget(oldWidget);
    if (oldWidget.controller != widget.controller) {
      oldWidget.controller.removeListener(_onExternalChange);
      widget.controller.addListener(_onExternalChange);
      _rebuild(parseMatrixCells(widget.controller.text));
    }
  }

  @override
  void dispose() {
    widget.controller.removeListener(_onExternalChange);
    for (final row in _cells) {
      for (final cell in row) {
        cell.dispose();
      }
    }
    for (final row in _focus) {
      for (final node in row) {
        if (node != widget.focusNode) node.dispose();
      }
    }
    super.dispose();
  }

  /// Replaces the cell controllers with the parsed grid. Values that already
  /// exist are copied into the new shape; the rest start empty.
  void _rebuild(List<List<String>> parsed) {
    final old = <List<String>>[
      for (final row in _cells) [for (final cell in row) cell.text],
    ];
    for (final row in _cells) {
      for (final cell in row) {
        cell.dispose();
      }
    }
    _rows = parsed.length.clamp(1, kMatrixMaxSize);
    _columns = parsed.first.length.clamp(1, kMatrixMaxSize);
    _cells = [
      for (var r = 0; r < _rows; r++)
        [
          for (var c = 0; c < _columns; c++)
            TextEditingController(
              // The parsed text is the external source of truth: a scanned or
              // pasted matrix must overwrite the grid, not lose to the cells
              // that happened to be there before.
              text: r < parsed.length && c < parsed[r].length
                  ? parsed[r][c]
                  : r < old.length && c < old[r].length
                  ? old[r][c]
                  : '',
            ),
        ],
    ];
    for (final row in _focus) {
      for (final node in row) {
        if (node != widget.focusNode) node.dispose();
      }
    }
    _focus.clear();
    for (var r = 0; r < _rows; r++) {
      final row = <FocusNode>[];
      for (var c = 0; c < _columns; c++) {
        final node = r == 0 && c == 0 && widget.focusNode != null
            ? widget.focusNode!
            : FocusNode(debugLabel: 'matrix-$r-$c');
        node.onKeyEvent = (node, event) => _onCellKey(event, r, c);
        row.add(node);
        _cells[r][c].addListener(() => _onCellEdited(r, c));
      }
      _focus.add(row);
    }
  }

  KeyEventResult _onCellKey(KeyEvent event, int row, int column) {
    if (event is! KeyDownEvent) return KeyEventResult.ignored;
    // Left/right belong to the caret inside the cell. Up/down move between
    // cells, the way a spreadsheet grid behaves.
    if (event.logicalKey == LogicalKeyboardKey.arrowDown) {
      _focusCell(row + 1, column);
      return KeyEventResult.handled;
    }
    if (event.logicalKey == LogicalKeyboardKey.arrowUp) {
      _focusCell(row - 1, column);
      return KeyEventResult.handled;
    }
    return KeyEventResult.ignored;
  }

  void _focusCell(int row, int column) {
    if (row < 0 || row >= _rows || column < 0 || column >= _columns) return;
    _focus[row][column].requestFocus();
  }

  void _onCellEdited(int row, int column) {
    if (_syncing) return;
    final text = _cells[row][column].text;
    if (text.contains('\n') ||
        text.contains('\t') ||
        text.contains(';') ||
        text.contains('\u061B') ||
        text.contains(',') ||
        text.contains('\u060C')) {
      // The cell's controller is mid-notification, so resizing (which disposes
      // controllers) has to wait for the frame to finish.
      _syncing = true;
      _cells[row][column].clear();
      _syncing = false;
      WidgetsBinding.instance.addPostFrameCallback((_) {
        if (mounted) _applyPasted(text, row, column);
      });
      return;
    }
    _pushToField();
  }

  /// Spreads a pasted block across the grid, starting at the focused cell. The
  /// grid grows when the block is larger than the current shape; nothing is
  /// silently truncated.
  void _applyPasted(String text, int row, int column) {
    final parsed = parsePastedMatrix(text);
    if (parsed.isEmpty) return;
    var width = 0;
    for (final line in parsed) {
      if (line.length > width) width = line.length;
    }
    if (row + parsed.length > kMatrixMaxSize ||
        column + width > kMatrixMaxSize) {
      ScaffoldMessenger.maybeOf(context)?.showSnackBar(
        SnackBar(content: Text(l.t(I18nKeys.error_linalg_too_large))),
      );
      return;
    }
    final rows = (row + parsed.length) > _rows ? row + parsed.length : _rows;
    final columns = (column + width) > _columns ? column + width : _columns;
    _syncing = true;
    if (rows != _rows || columns != _columns) _resize(rows, columns);
    for (var r = 0; r < parsed.length && row + r < _rows; r++) {
      for (var c = 0; c < parsed[r].length && column + c < _columns; c++) {
        _cells[row + r][column + c].text = parsed[r][c];
      }
    }
    _syncing = false;
    _pushToField();
  }

  Future<void> _pasteFromClipboard() async {
    final data = await Clipboard.getData(Clipboard.kTextPlain);
    if (!mounted) return;
    final text = data?.text;
    if (text == null || text.trim().isEmpty) return;
    _applyPasted(text, 0, 0);
  }

  Future<void> _pasteIntoCell(int row, int column) async {
    final data = await Clipboard.getData(Clipboard.kTextPlain);
    if (!mounted) return;
    final text = data?.text;
    if (text == null || text.trim().isEmpty) return;
    _applyPasted(text, row, column);
  }

  void _onExternalChange() {
    if (_syncing) return;
    final current = joinMatrixCells([
      for (final row in _cells) [for (final cell in row) cell.text],
    ]);
    if (current == widget.controller.text) return;
    setState(() => _rebuild(parseMatrixCells(widget.controller.text)));
  }

  void _pushToField() {
    final text = joinMatrixCells([
      for (final row in _cells) [for (final cell in row) cell.text],
    ]);
    final wasSyncing = _syncing;
    _syncing = true;
    widget.controller.text = text;
    _syncing = wasSyncing;
  }

  void _resize(int rows, int columns) {
    final old = [
      for (final row in _cells) [for (final cell in row) cell.text],
    ];
    for (final row in _cells) {
      for (final cell in row) {
        cell.dispose();
      }
    }
    setState(() {
      _rows = rows.clamp(1, kMatrixMaxSize);
      _columns = columns.clamp(1, kMatrixMaxSize);
      _cells = [
        for (var r = 0; r < _rows; r++)
          [
            for (var c = 0; c < _columns; c++)
              TextEditingController(
                text: r < old.length && c < old[r].length ? old[r][c] : '',
              ),
          ],
      ];
      for (final row in _focus) {
        for (final node in row) {
          // Never dispose the page's own FocusNode.
          if (node != widget.focusNode) node.dispose();
        }
      }
      _focus.clear();
      for (var r = 0; r < _rows; r++) {
        final row = <FocusNode>[];
        for (var c = 0; c < _columns; c++) {
          final node = r == 0 && c == 0 && widget.focusNode != null
              ? widget.focusNode!
              : FocusNode(debugLabel: 'matrix-$r-$c');
          node.onKeyEvent = (node, event) => _onCellKey(event, r, c);
          row.add(node);
          _cells[r][c].addListener(() => _onCellEdited(r, c));
        }
        _focus.add(row);
      }
    });
    _pushToField();
  }

  void _clear() {
    _syncing = true;
    for (final row in _cells) {
      for (final cell in row) {
        cell.text = '';
      }
    }
    _syncing = false;
    _pushToField();
  }

  void _fill(String Function(int row, int column) value) {
    _syncing = true;
    for (var r = 0; r < _rows; r++) {
      for (var c = 0; c < _columns; c++) {
        _cells[r][c].text = value(r, c);
      }
    }
    _syncing = false;
    _pushToField();
  }

  void _identity() => _fill((r, c) => r == c ? '1' : '0');

  void _transpose() {
    final values = [
      for (var r = 0; r < _rows; r++)
        [for (var c = 0; c < _columns; c++) _cells[r][c].text],
    ];
    setState(
      () => _rebuild([
        for (var c = 0; c < _columns; c++)
          [for (var r = 0; r < _rows; r++) values[r][c]],
      ]),
    );
    _pushToField();
  }

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final child = Column(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          Wrap(
            spacing: 10,
            runSpacing: 6,
            crossAxisAlignment: WrapCrossAlignment.center,
            children: [
              Wrap(
                spacing: 6,
                runSpacing: 4,
                crossAxisAlignment: WrapCrossAlignment.center,
                children: [
                  Text(
                    l.t(I18nKeys.scan_matrix_rows),
                    style: Theme.of(context).textTheme.bodySmall
                        ?.copyWith(color: c.muted),
                  ),
                  _SizePicker(
                    value: _rows,
                    l10n: l,
                    onChanged: (value) => _resize(value, _columns),
                  ),
                ],
              ),
              Wrap(
                spacing: 6,
                runSpacing: 4,
                crossAxisAlignment: WrapCrossAlignment.center,
                children: [
                  Text(
                    l.t(I18nKeys.scan_matrix_columns),
                    style: Theme.of(context).textTheme.bodySmall
                        ?.copyWith(color: c.muted),
                  ),
                  _SizePicker(
                    value: _columns,
                    l10n: l,
                    onChanged: (value) => _resize(_rows, value),
                  ),
                ],
              ),
              IconButton(
                tooltip: l.t(I18nKeys.scan_matrix_identity),
                visualDensity: VisualDensity.compact,
                iconSize: 18,
                icon: const Icon(Icons.filter_1_rounded),
                onPressed: _identity,
              ),
              IconButton(
                tooltip: l.t(I18nKeys.scan_matrix_zero),
                visualDensity: VisualDensity.compact,
                iconSize: 18,
                icon: const Icon(Icons.dialpad_rounded),
                onPressed: () => _fill((_, _) => '0'),
              ),
              IconButton(
                tooltip: l.t(I18nKeys.scan_matrix_transpose),
                visualDensity: VisualDensity.compact,
                iconSize: 18,
                icon: const Icon(Icons.swap_horiz_rounded),
                onPressed: _transpose,
              ),
              IconButton(
                tooltip: l.t(I18nKeys.scan_matrix_paste),
                visualDensity: VisualDensity.compact,
                iconSize: 18,
                icon: const Icon(Icons.content_paste_rounded),
                onPressed: _pasteFromClipboard,
              ),
              IconButton(
                tooltip: l.t(I18nKeys.scan_matrix_clear),
                visualDensity: VisualDensity.compact,
                iconSize: 18,
                icon: const Icon(Icons.backspace_outlined),
                onPressed: _clear,
              ),
            ],
          ),
          const SizedBox(height: 4),
          FocusTraversalGroup(
            child: SingleChildScrollView(
              scrollDirection: Axis.horizontal,
              // A matrix is written left-to-right in every language; only the
              // labels around it follow the interface direction.
              child: Directionality(
                textDirection: TextDirection.ltr,
                child: Container(
                  padding: const EdgeInsets.all(8),
                  decoration: BoxDecoration(
                    color: c.cardAlt,
                    borderRadius: BorderRadius.circular(12),
                    border: Border.all(color: c.line),
                  ),
                  child: Column(
                    mainAxisSize: MainAxisSize.min,
                    children: [
                      for (var r = 0; r < _rows; r++)
                        Padding(
                          padding: EdgeInsets.only(
                            bottom: r == _rows - 1 ? 0 : 6,
                          ),
                          child: Row(
                            mainAxisSize: MainAxisSize.min,
                            children: [
                              for (var col = 0; col < _columns; col++)
                                Padding(
                                  padding: EdgeInsets.only(
                                    right: col == _columns - 1 ? 0 : 6,
                                  ),
                                  child: SizedBox(
                                    width: 64,
                                    child: CallbackShortcuts(
                                      bindings: {
                                        const SingleActivator(
                                          LogicalKeyboardKey.keyV,
                                          control: true,
                                        ): () =>
                                            _pasteIntoCell(r, col),
                                        const SingleActivator(
                                          LogicalKeyboardKey.keyV,
                                          meta: true,
                                        ): () =>
                                            _pasteIntoCell(r, col),
                                      },
                                      child: TextField(
                                        controller: _cells[r][col],
                                        focusNode: _focus[r][col],
                                        textInputAction: TextInputAction.next,
                                        onSubmitted: (_) =>
                                            _focusCell(r + 1, col),
                                        textDirection: TextDirection.ltr,
                                        textAlign: TextAlign.center,
                                        style: const TextStyle(
                                          fontFamily: 'DejaVu Sans Mono',
                                          fontFamilyFallback: ['monospace'],
                                          fontSize: OdeType.body,
                                        ),
                                        decoration: InputDecoration(
                                          isDense: true,
                                          contentPadding:
                                              const EdgeInsets.symmetric(
                                                horizontal: 6,
                                                vertical: 10,
                                              ),
                                          hintText: '0',
                                        ),
                                      ),
                                    ),
                                  ),
                                ),
                            ],
                          ),
                        ),
                    ],
                  ),
                ),
              ),
            ),
          ),
          const SizedBox(height: 6),
          Text(
            l.t(I18nKeys.scan_matrix_hint),
            style: Theme.of(context).textTheme.bodySmall
                ?.copyWith(color: c.muted),
          ),
        ],
      );
    return widget.width == null
        ? child
        : SizedBox(width: widget.width, child: child);
  }
}

class _SizePicker extends StatelessWidget {
  const _SizePicker({
    required this.value,
    required this.l10n,
    required this.onChanged,
  });

  final int value;
  final L10n l10n;
  final ValueChanged<int> onChanged;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    return Container(
      padding: const EdgeInsets.symmetric(horizontal: 8),
      decoration: BoxDecoration(
        color: c.cardAlt,
        borderRadius: BorderRadius.circular(9),
        border: Border.all(color: c.line),
      ),
      child: DropdownButtonHideUnderline(
        child: DropdownButton<int>(
          value: value.clamp(1, kMatrixMaxSize),
          isDense: true,
          icon: const Icon(Icons.expand_more_rounded, size: 18),
          items: [
            for (var size = 1; size <= kMatrixMaxSize; size++)
              DropdownMenuItem<int>(value: size, child: Text('$size')),
          ],
          onChanged: (next) {
            if (next != null) onChanged(next);
          },
        ),
      ),
    );
  }
}
