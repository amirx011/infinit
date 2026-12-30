import 'package:flutter/foundation.dart';

import 'edit_tree.dart';
import 'latex_to_edit_tree.dart';

/// A caret position: an insertion point inside one slot of the tree.
class EditorCursor {
  const EditorCursor(this.slot, this.index);

  final MathSlot slot;
  final int index;
}

/// Owns the editable tree, the caret and the editing commands.
///
/// Typing `/` turns the term before the caret into a fraction, `^` opens an
/// exponent slot, and the words `sqrt`, `pi`, `int`, `sum`, `lim` and the
/// function names become their structured nodes as soon as they are complete.
class MathEditorController extends ChangeNotifier {
  MathEditorController() : root = MathSlot() {
    _cursor = EditorCursor(root, 0);
  }

  final MathSlot root;
  late EditorCursor _cursor;

  EditorCursor get cursor => _cursor;
  String get canonicalText => root.toCanonical();
  String get latexText => root.toLatex();

  void setCursor(MathSlot slot, int index) {
    _cursor = EditorCursor(slot, index.clamp(0, slot.children.length));
    notifyListeners();
  }

  /// Inserts a character, applying the fraction and power shortcuts.
  void insertText(String ch) {
    // `h` after sin/cos/tan upgrades the operator to its hyperbolic form.
    if (ch == 'h' && _cursor.index > 0) {
      final prev = _cursor.slot.children[_cursor.index - 1];
      if (prev is OperatorNode &&
          const {'sin', 'cos', 'tan'}.contains(prev.name)) {
        _cursor.slot.children[_cursor.index - 1] = OperatorNode(
          '${prev.name}h',
        );
        notifyListeners();
        return;
      }
    }
    if (ch == '/') {
      insertFractionFromPreceding();
      return;
    }
    if (ch == '^') {
      insertPower();
      return;
    }
    if (ch == '√') {
      insertRoot();
      return;
    }

    _cursor.slot.children.insert(_cursor.index, GlyphNode(ch));
    _cursor = EditorCursor(_cursor.slot, _cursor.index + 1);
    _checkAutoCommands();
    notifyListeners();
  }

  /// Inserts `^` with an empty exponent slot.
  void insertPower() {
    final pow = PowerNode();
    _cursor.slot.children.insert(_cursor.index, pow);
    _cursor = EditorCursor(pow.exponent, 0);
    notifyListeners();
  }

  /// Inserts an empty stacked fraction with the caret in the numerator.
  void insertFraction() {
    final frac = FracNode();
    _cursor.slot.children.insert(_cursor.index, frac);
    _cursor = EditorCursor(frac.numerator, 0);
    notifyListeners();
  }

  /// Inserts a named function such as `sin` so the next operand becomes its
  /// argument (`sin(x)`).
  void insertFunction(String name) {
    _cursor.slot.children.insert(_cursor.index, OperatorNode(name));
    _cursor = EditorCursor(_cursor.slot, _cursor.index + 1);
    notifyListeners();
  }

  /// Inserts a square root with an empty radicand slot.
  void insertRoot() {
    final rootNode = RootNode();
    _cursor.slot.children.insert(_cursor.index, rootNode);
    _cursor = EditorCursor(rootNode.radicand, 0);
    notifyListeners();
  }

  /// Inserts one of the big operators (`integral`, `sum`, `limit`).
  void insertBigOp(String op) {
    final BigOpNode node;
    if (op == 'integral') {
      node = BigOpNode(
        'integral',
        lower: MathSlot(),
        upper: MathSlot(),
        diffVar: MathSlot([GlyphNode('x')]),
      );
    } else if (op == 'sum') {
      node = BigOpNode('sum', lower: MathSlot(), upper: MathSlot());
    } else {
      node = BigOpNode('limit', lower: MathSlot());
    }
    _cursor.slot.children.insert(_cursor.index, node);
    _cursor = EditorCursor(node.body, 0);
    notifyListeners();
  }

  /// Converts the word just before the caret into its structured node.
  void _checkAutoCommands() {
    final list = _cursor.slot.children;
    final end = _cursor.index;
    var start = end;
    while (start > 0 && list[start - 1] is GlyphNode) {
      final text = (list[start - 1] as GlyphNode).text;
      if (text.length == 1 && RegExp(r'[a-zA-Z]').hasMatch(text)) {
        start--;
      } else {
        break;
      }
    }
    if (start == end) return;
    final word = [for (var i = start; i < end; i++) (list[i] as GlyphNode).text]
        .join();

    if (word == 'sqrt') {
      list.removeRange(start, end);
      final node = RootNode();
      list.insert(start, node);
      _cursor = EditorCursor(node.radicand, 0);
    } else if (word == 'pi' || word == 'inf') {
      list.removeRange(start, end);
      list.insert(start, GlyphNode(word == 'pi' ? 'π' : '∞'));
      _cursor = EditorCursor(_cursor.slot, start + 1);
    } else if (const {'sin', 'cos', 'tan', 'ln', 'log', 'exp'}.contains(word)) {
      list.removeRange(start, end);
      list.insert(start, OperatorNode(word));
      _cursor = EditorCursor(_cursor.slot, start + 1);
    } else if (word == 'int') {
      list.removeRange(start, end);
      final node = BigOpNode(
        'integral',
        lower: MathSlot(),
        upper: MathSlot(),
        diffVar: MathSlot([GlyphNode('x')]),
      );
      list.insert(start, node);
      _cursor = EditorCursor(node.body, 0);
    } else if (word == 'sum') {
      list.removeRange(start, end);
      final node = BigOpNode('sum', lower: MathSlot(), upper: MathSlot());
      list.insert(start, node);
      _cursor = EditorCursor(node.body, 0);
    } else if (word == 'lim') {
      list.removeRange(start, end);
      final node = BigOpNode('limit', lower: MathSlot());
      list.insert(start, node);
      _cursor = EditorCursor(node.body, 0);
    }
  }

  /// Makes the contiguous factor before the caret the numerator.
  void insertFractionFromPreceding() {
    final list = _cursor.slot.children;
    final end = _cursor.index;
    var start = end;
    var parenDepth = 0;
    while (start > 0) {
      final node = list[start - 1];
      if (node is GlyphNode) {
        if (node.text == ')') {
          parenDepth++;
        } else if (node.text == '(') {
          if (parenDepth == 0) break;
          parenDepth--;
        } else if (parenDepth == 0 &&
            const {
              '+',
              '-',
              '−',
              '=',
              '<',
              '>',
              '≤',
              '≥',
              ',',
              ';',
            }.contains(node.text)) {
          break;
        }
      }
      start--;
    }
    final numNodes = list.sublist(start, end);
    list.removeRange(start, end);
    final frac = FracNode(numerator: MathSlot(List.of(numNodes)));
    list.insert(start, frac);
    _cursor = EditorCursor(frac.denominator, 0);
    notifyListeners();
  }

  /// Backspace deletes to the left; at the start of a denominator it unwraps
  /// the fraction instead of leaving an empty slot behind.
  void backspace() {
    if (_cursor.index > 0) {
      _cursor.slot.children.removeAt(_cursor.index - 1);
      _cursor = EditorCursor(_cursor.slot, _cursor.index - 1);
      notifyListeners();
      return;
    }
    final parent = _findParentOf(_cursor.slot, root);
    if (parent == null) return;
    final (parentSlot, nodeIndex, node) = parent;

    if (node is FracNode && identical(_cursor.slot, node.denominator)) {
      parentSlot.children.removeAt(nodeIndex);
      final merged = [...node.numerator.children, ...node.denominator.children];
      parentSlot.children.insertAll(nodeIndex, merged);
      _cursor = EditorCursor(
        parentSlot,
        nodeIndex + node.numerator.children.length,
      );
      notifyListeners();
    } else if (node.slots.every((slot) => slot.isEmpty)) {
      parentSlot.children.removeAt(nodeIndex);
      _cursor = EditorCursor(parentSlot, nodeIndex);
      notifyListeners();
    }
  }

  /// Delete removes the node to the right; on a structured node it enters the
  /// node first, matching the caret behaviour of the other arrows.
  void deleteForward() {
    if (_cursor.index < _cursor.slot.children.length) {
      final next = _cursor.slot.children[_cursor.index];
      if (next.slots.isEmpty || next.slots.every((s) => s.isEmpty)) {
        _cursor.slot.children.removeAt(_cursor.index);
        notifyListeners();
      } else {
        _cursor = EditorCursor(next.slots.first, 0);
        notifyListeners();
      }
    }
  }

  /// ArrowUp moves from a denominator to its numerator and from a big
  /// operator's body or lower bound to its upper bound.
  void moveUp() {
    final parent = _findParentOf(_cursor.slot, root);
    if (parent == null) return;
    final (_, _, node) = parent;
    if (node is FracNode && identical(_cursor.slot, node.denominator)) {
      setCursor(node.numerator, node.numerator.children.length);
    } else if (node is BigOpNode) {
      if (identical(_cursor.slot, node.lower) && node.upper != null) {
        setCursor(node.upper!, node.upper!.children.length);
      } else if (identical(_cursor.slot, node.body) && node.upper != null) {
        setCursor(node.upper!, node.upper!.children.length);
      }
    }
  }

  /// ArrowDown moves from a numerator to its denominator and from an upper
  /// bound to the body of a big operator.
  void moveDown() {
    final parent = _findParentOf(_cursor.slot, root);
    if (parent == null) return;
    final (_, _, node) = parent;
    if (node is FracNode && identical(_cursor.slot, node.numerator)) {
      setCursor(node.denominator, node.denominator.children.length);
    } else if (node is BigOpNode) {
      if (identical(_cursor.slot, node.upper) && node.lower != null) {
        setCursor(node.lower!, node.lower!.children.length);
      } else if (identical(_cursor.slot, node.body) && node.lower != null) {
        setCursor(node.lower!, node.lower!.children.length);
      }
    }
  }

  /// Moves one position to the right, entering a slot when possible.
  void moveRight() {
    if (_cursor.index < _cursor.slot.children.length) {
      final next = _cursor.slot.children[_cursor.index];
      if (next.slots.isNotEmpty) {
        _cursor = EditorCursor(next.slots.first, 0);
      } else {
        _cursor = EditorCursor(_cursor.slot, _cursor.index + 1);
      }
      notifyListeners();
      return;
    }
    final parent = _findParentOf(_cursor.slot, root);
    if (parent == null) return;
    final (parentSlot, nodeIndex, node) = parent;
    final slotIndex = node.slots.indexOf(_cursor.slot);
    if (slotIndex >= 0 && slotIndex + 1 < node.slots.length) {
      _cursor = EditorCursor(node.slots[slotIndex + 1], 0);
    } else {
      _cursor = EditorCursor(parentSlot, nodeIndex + 1);
    }
    notifyListeners();
  }

  /// Moves one position to the left, leaving a slot when needed.
  void moveLeft() {
    if (_cursor.index > 0) {
      final previous = _cursor.slot.children[_cursor.index - 1];
      if (previous.slots.isNotEmpty) {
        final lastSlot = previous.slots.last;
        _cursor = EditorCursor(lastSlot, lastSlot.children.length);
      } else {
        _cursor = EditorCursor(_cursor.slot, _cursor.index - 1);
      }
      notifyListeners();
      return;
    }
    final parent = _findParentOf(_cursor.slot, root);
    if (parent == null) return;
    final (parentSlot, nodeIndex, node) = parent;
    final slotIndex = node.slots.indexOf(_cursor.slot);
    if (slotIndex > 0) {
      final previousSlot = node.slots[slotIndex - 1];
      _cursor = EditorCursor(previousSlot, previousSlot.children.length);
    } else {
      _cursor = EditorCursor(parentSlot, nodeIndex);
    }
    notifyListeners();
  }

  /// Replaces the tree with the reading of [latex] and parks the caret at the
  /// end.  Used by the scanner and by the built-in examples.
  void loadFromLatex(String latex) {
    final parsed = parseLatexToSlot(latex);
    root.children
      ..clear()
      ..addAll(parsed.children);
    _cursor = EditorCursor(root, root.children.length);
    notifyListeners();
  }

  /// Replaces the tree with canonical text.  A linear reading such as
  /// `integral(x^2, x, 0, 1)` becomes a real fraction/integral tree instead of
  /// being handed to the LaTeX loader as-is.
  void loadFromCanonical(String text) {
    final parsed = parseCanonicalToSlot(text);
    root.children
      ..clear()
      ..addAll(parsed.children);
    _cursor = EditorCursor(root, root.children.length);
    notifyListeners();
  }

  (MathSlot, int, EditNode)? _findParentOf(MathSlot target, MathSlot current) {
    for (var i = 0; i < current.children.length; i++) {
      final node = current.children[i];
      for (final slot in node.slots) {
        if (identical(slot, target)) return (current, i, node);
        final found = _findParentOf(target, slot);
        if (found != null) return found;
      }
    }
    return null;
  }

  void clear() {
    root.children.clear();
    _cursor = EditorCursor(root, 0);
    notifyListeners();
  }
}
