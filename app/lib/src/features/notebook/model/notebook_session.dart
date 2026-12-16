// The execution-time state of a notebook.
//
// The document is what the reader sees; the session is what the kernel would
// know.  Keeping them apart is the whole point of the design: an edited cell
// does not silently rewrite the environment, and Run all can start from a
// genuinely empty session.
import 'kernel_result.dart';

enum DefinitionKind { variable, function }

class FunctionDefinition {
  const FunctionDefinition({required this.parameters, required this.body});

  final List<String> parameters;
  final String body;

  Map<String, dynamic> toJson() => {'params': parameters, 'body': body};
}

/// One definition in execution order.  A re-run replaces the entry for its
/// cell; two cells may define the same name, and the last committed one wins.
class DefinitionCommit {
  const DefinitionCommit({
    required this.cellId,
    required this.name,
    required this.kind,
    required this.body,
    this.parameters = const [],
  });

  final String cellId;
  final String name;
  final DefinitionKind kind;
  final String body;
  final List<String> parameters;

  String get display {
    if (kind == DefinitionKind.function) {
      final names = parameters.isEmpty ? 'x' : parameters.join(', ');
      return '$name($names) := $body';
    }
    return '$name := $body';
  }
}

/// A committed name for the session strip.
class CommittedDefinition {
  const CommittedDefinition({
    required this.cellId,
    required this.name,
    required this.kind,
    required this.body,
    this.parameters = const [],
  });

  final String cellId;
  final String name;
  final DefinitionKind kind;
  final String body;
  final List<String> parameters;

  String get display {
    if (kind == DefinitionKind.function) {
      final names = parameters.isEmpty ? 'x' : parameters.join(', ');
      return '$name($names) = $body';
    }
    return '$name = $body';
  }
}

/// The exact `env` object the kernel accepts.
class SessionEnvironment {
  const SessionEnvironment({
    this.variables = const {},
    this.functions = const {},
  });

  static const empty = SessionEnvironment();

  final Map<String, String> variables;
  final Map<String, FunctionDefinition> functions;

  bool get isEmpty => variables.isEmpty && functions.isEmpty;

  Map<String, dynamic> toJson() => {
    'variables': Map<String, String>.from(variables),
    'functions': {
      for (final entry in functions.entries) entry.key: entry.value.toJson(),
    },
  };

  /// A stable fingerprint of the environment.  It is deliberately not a
  /// cryptographic hash: it only has to distinguish two session states.
  String get digest {
    final entries = <String>[
      for (final entry in variables.entries) 'v:${entry.key}=${entry.value}',
      for (final entry in functions.entries)
        'f:${entry.key}(${entry.value.parameters.join(',')})=${entry.value.body}',
    ]..sort();
    var hash = 0x811c9dc5;
    for (final entry in entries) {
      for (final code in entry.codeUnits) {
        hash ^= code;
        hash = (hash * 0x01000193) & 0xffffffff;
      }
      hash ^= 0x1f;
      hash = (hash * 0x01000193) & 0xffffffff;
    }
    return hash.toRadixString(16).padLeft(8, '0');
  }
}

class EnvironmentStamp {
  const EnvironmentStamp({required this.version, required this.digest});

  final int version;
  final String digest;

  static const empty = EnvironmentStamp(version: 0, digest: '0');

  @override
  bool operator ==(Object other) =>
      other is EnvironmentStamp &&
      other.version == version &&
      other.digest == digest;

  @override
  int get hashCode => Object.hash(version, digest);
}

class NotebookHistoryEntry {
  const NotebookHistoryEntry({
    required this.executionCount,
    required this.cellId,
    required this.source,
    this.result,
    this.error,
  });

  final int executionCount;
  final String cellId;
  final String source;
  final KernelResult? result;
  final String? error;
}

class NotebookSession {
  final List<DefinitionCommit> _commits = [];
  final List<NotebookHistoryEntry> _history = [];
  final Map<int, NotebookHistoryEntry> _historyByCount = {};
  int _version = 0;
  int _counter = 0;

  /// Oldest entries are evicted once this many outputs exist in a session.
  /// The cap keeps autosave and export payloads bounded on long notebooks.
  static const int maxHistory = 500;

  int get version => _version;
  int get executionCounter => _counter;
  List<NotebookHistoryEntry> get history => List.unmodifiable(_history);
  int get commitCount => _commits.length;

  /// Constant-time `Out[n]` lookup for the session's retained history.
  NotebookHistoryEntry? entryFor(int executionCount) =>
      _historyByCount[executionCount];

  SessionEnvironment snapshot() {
    final variables = <String, String>{};
    final functions = <String, FunctionDefinition>{};
    for (final commit in _commits) {
      if (commit.kind == DefinitionKind.variable) {
        variables[commit.name] = commit.body;
        // A later variable definition replaces a function of the same name,
        // and the kernel would ignore a variable that shadows a function.
        functions.remove(commit.name);
      } else {
        functions[commit.name] = FunctionDefinition(
          parameters: commit.parameters.isEmpty
              ? const ['x']
              : commit.parameters,
          body: commit.body,
        );
        variables.remove(commit.name);
      }
    }
    return SessionEnvironment(variables: variables, functions: functions);
  }

  /// The current value of one name, or null when the name is not defined.
  /// The form distinguishes a variable from a function so a cell that read
  /// `a` notices when `a` becomes `a(x)`.
  String? fingerprint(String name) {
    for (var i = _commits.length - 1; i >= 0; i--) {
      final commit = _commits[i];
      if (commit.name != name) continue;
      if (commit.kind == DefinitionKind.variable) return 'v:${commit.body}';
      final parameters = commit.parameters.isEmpty
          ? 'x'
          : commit.parameters.join(',');
      return 'f:$parameters:${commit.body}';
    }
    return null;
  }

  /// Numeric definitions the sampling endpoint can substitute, for plots.
  Map<String, double> numericVariables() {
    final out = <String, double>{};
    for (final entry in snapshot().variables.entries) {
      final value = double.tryParse(entry.value.trim());
      if (value != null && value.isFinite) out[entry.key] = value;
    }
    return out;
  }

  EnvironmentStamp stamp() =>
      EnvironmentStamp(version: _version, digest: snapshot().digest);

  List<CommittedDefinition> get definitions {
    final byName = <String, CommittedDefinition>{};
    for (final commit in _commits) {
      byName.remove(commit.name);
      byName[commit.name] = CommittedDefinition(
        cellId: commit.cellId,
        name: commit.name,
        kind: commit.kind,
        body: commit.body,
        parameters: commit.parameters,
      );
    }
    return byName.values.toList();
  }

  void commit(DefinitionCommit commit) {
    _commits.removeWhere((entry) => entry.cellId == commit.cellId);
    _commits.add(commit);
    _version++;
  }

  List<DefinitionCommit> commitsForCell(String cellId) => [
    for (final commit in _commits)
      if (commit.cellId == cellId) commit,
  ];

  int commitIndexForCell(String cellId) {
    for (var i = 0; i < _commits.length; i++) {
      if (_commits[i].cellId == cellId) return i;
    }
    return _commits.length;
  }

  List<DefinitionCommit> removeCell(String cellId) {
    final removed = commitsForCell(cellId);
    if (removed.isEmpty) return const [];
    _commits.removeWhere((commit) => commit.cellId == cellId);
    _version++;
    return removed;
  }

  /// Puts an undone cell's definitions back where they were, so a later
  /// definition still wins exactly as it did before the delete.
  void restoreCell(List<DefinitionCommit> commits, {int index = 0}) {
    if (commits.isEmpty) return;
    final at = index.clamp(0, _commits.length);
    _commits.insertAll(at, commits);
    _version++;
  }

  int allocateExecutionCount() => ++_counter;

  void record(NotebookHistoryEntry entry) {
    _history.add(entry);
    _historyByCount[entry.executionCount] = entry;
    while (_history.length > maxHistory) {
      final evicted = _history.removeAt(0);
      if (identical(_historyByCount[evicted.executionCount], evicted)) {
        _historyByCount.remove(evicted.executionCount);
      }
    }
  }

  void reset() {
    _commits.clear();
    _history.clear();
    _historyByCount.clear();
    _version++;
    _counter = 0;
  }
}
