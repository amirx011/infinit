/// Filters streamed reasoning blocks and enforces a per-turn thinking budget.
///
/// Hybrid models (Qwen3 and similar) may stream a think block even when
/// thinking was disabled.  The filter hides that reasoning from the user,
/// reports a clean cutoff once [maxThinkTokens] is reached, and records the
/// hidden text through [takeThought] so the UI can show it separately in a
/// collapsed reasoning accordion.
class ThinkingBudget {
  const ThinkingBudget({
    required this.enabled,
    required this.maxThinkTokens,
    this.implicitThinking = false,
    this.stripReopenedThink = false,
  });

  final bool enabled;
  final int maxThinkTokens;

  /// For models that always think (`always_think`) and may start reasoning
  /// without emitting an opening tag.  The filter starts in the thinking
  /// state and only releases text after a closing tag.
  final bool implicitThinking;

  /// Answer-phase mode after a budget cutoff: accidental re-opened think
  /// blocks are swallowed silently and never surfaced as visible text.
  final bool stripReopenedThink;

  ThinkingBudgetFilter createFilter() => ThinkingBudgetFilter(
    enabled: enabled,
    maxThinkTokens: maxThinkTokens,
    implicitThinking: implicitThinking,
    stripReopenedThink: stripReopenedThink,
  );
}

class ThinkingBudgetFilter {
  ThinkingBudgetFilter({
    required this.enabled,
    required this.maxThinkTokens,
    this.implicitThinking = false,
    this.stripReopenedThink = false,
  }) : _state = implicitThinking ? _stateThink : _stateContent,
       _startedThinking = implicitThinking;

  final bool enabled;
  final int maxThinkTokens;
  final bool implicitThinking;
  final bool stripReopenedThink;

  /// Token chunks consumed inside a thinking block (excluding the tags).
  int get thinkTokens => _thinkTokens;

  /// True once the budget is reached; callers must stop the current
  /// generation and may run one answer phase with [closePromptDelta].
  bool get cutOff => _cutOff;

  bool get startedThinking => _startedThinking;
  bool get finishedThinking => _finishedThinking;

  /// Sent once as the prompt delta for the answer phase after a cutoff so the
  /// model closes its reasoning block and continues with the answer.
  static const closePromptDelta = '\n\u003c/think\u003e\n';

  static const _stateContent = 'content';
  static const _stateThink = 'think';
  static const _stateClosed = 'closed';

  static const _startTags = [
    '\u003cthink\u003e',
    '\u003cthinking\u003e',
    '\u003cthought\u003e',
    '\u003c|think|\u003e',
    '\u003c|thought|\u003e',
  ];
  static const _endTags = [
    '\u003c/think\u003e',
    '\u003c/thinking\u003e',
    '\u003c/thought\u003e',
    '\u003c|/think|\u003e',
    '\u003c|/thought|\u003e',
  ];

  int _thinkTokens = 0;
  bool _cutOff = false;
  bool _startedThinking = false;
  bool _finishedThinking = false;
  String _pending = '';
  String _state;
  final StringBuffer _output = StringBuffer();
  final StringBuffer _thought = StringBuffer();

  /// Returns and clears the thought text accumulated since the last call.
  String takeThought() {
    final value = _thought.toString();
    _thought.clear();
    return value;
  }

  /// Feeds one streamed token and returns the visible text that may be shown.
  String add(String token) {
    if (_cutOff || token.isEmpty) return '';
    _pending += token;
    _drain(flush: false);
    return _takeOutput();
  }

  /// Flushes at end of generation without exposing an unfinished think block.
  String finish() {
    if (_cutOff) return '';
    _drain(flush: true);
    if (_state == _stateThink) _pending = '';
    return _takeOutput();
  }

  String _takeOutput() {
    final value = _output.toString();
    _output.clear();
    return value;
  }

  void _recordThought(String thought) {
    if (thought.isEmpty) return;
    if (enabled && !stripReopenedThink) _thought.write(thought);
    // Hidden think blocks on always-think models still consume the reasoning
    // budget; without counting them a runaway block can fill the answer
    // window and leave no room for the visible response.
    if (!enabled && maxThinkTokens <= 0) return;
    _thinkTokens += 1;
    if (maxThinkTokens <= 0 || _thinkTokens >= maxThinkTokens) {
      _cutOff = true;
    }
  }

  void _drain({required bool flush}) {
    while (_pending.isNotEmpty && !_cutOff) {
      if (_state == _stateThink) {
        final index = _earliest(_pending, _endTags);
        if (index >= 0) {
          final tag = _matchAt(_pending, index, _endTags);
          _recordThought(_pending.substring(0, index));
          if (_cutOff) {
            _pending = '';
            return;
          }
          _pending = _pending.substring(index + tag.length);
          _state = _stateClosed;
          _finishedThinking = true;
          continue;
        }
        final keep = flush ? 0 : _partialSuffixLength(_pending, _endTags);
        final thought = _pending.substring(0, _pending.length - keep);
        _pending = _pending.substring(_pending.length - keep);
        if (thought.isNotEmpty) {
          _recordThought(thought);
          if (_cutOff) {
            _pending = '';
            return;
          }
        }
        break;
      }

      // Content before the first open tag, or after the closing tag.  Stray
      // close tags are stripped so raw protocol markers never reach the UI.
      final startIndex = _earliest(_pending, _startTags);
      final strayEndIndex = _earliest(_pending, _endTags);
      if (strayEndIndex >= 0 &&
          (startIndex < 0 || strayEndIndex < startIndex)) {
        _output.write(_pending.substring(0, strayEndIndex));
        final stray = _matchAt(_pending, strayEndIndex, _endTags);
        _pending = _pending.substring(strayEndIndex + stray.length);
        _finishedThinking = true;
        continue;
      }
      if (startIndex >= 0) {
        _output.write(_pending.substring(0, startIndex));
        final tag = _matchAt(_pending, startIndex, _startTags);
        _pending = _pending.substring(startIndex + tag.length);
        _state = _stateThink;
        _startedThinking = true;
        _finishedThinking = false;
        continue;
      }
      final keep = flush
          ? 0
          : _max(
              _partialSuffixLength(_pending, _startTags),
              _partialSuffixLength(_pending, _endTags),
            );
      final emit = _pending.substring(0, _pending.length - keep);
      _output.write(emit);
      _pending = _pending.substring(_pending.length - keep);
      break;
    }
  }

  static int _max(int a, int b) => a > b ? a : b;

  static int _earliest(String text, List<String> tags) {
    var best = -1;
    for (final tag in tags) {
      final index = text.indexOf(tag);
      if (index >= 0 && (best < 0 || index < best)) best = index;
    }
    return best;
  }

  static String _matchAt(String text, int index, List<String> tags) {
    for (final tag in tags) {
      if (text.startsWith(tag, index)) return tag;
    }
    return '';
  }

  static int _partialSuffixLength(String text, List<String> tags) {
    var longest = 0;
    for (final tag in tags) {
      final max = tag.length - 1;
      final limit = text.length < max ? text.length : max;
      for (var len = limit; len > 0; len--) {
        if (len <= longest) break;
        if (tag.startsWith(text.substring(text.length - len))) {
          longest = len;
          break;
        }
      }
    }
    return longest;
  }
}
