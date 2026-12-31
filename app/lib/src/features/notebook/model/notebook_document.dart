// The notebook document: cells, sources, outputs and the revision that makes
// editing visible.  It is deliberately free of Flutter controllers so it can
// be tested, serialized and later exported without a widget tree.
import 'kernel_result.dart';
import 'notebook_session.dart';

enum NotebookCellKind { code, markdown }

enum NotebookCellState { idle, queued, running, ok, error, stale, edited }

enum NotebookOutputKind { result, definition, error, note }

class NotebookOutput {
  const NotebookOutput._({
    required this.kind,
    this.result,
    this.text = '',
    this.code = '',
    this.name = '',
    this.params = const [],
    this.stamp,
  });

  final NotebookOutputKind kind;
  final KernelResult? result;
  final String text;
  final String code;
  final String name;
  final List<String> params;
  final EnvironmentStamp? stamp;

  factory NotebookOutput.result(
    KernelResult result, {
    EnvironmentStamp? stamp,
  }) => NotebookOutput._(
    kind: NotebookOutputKind.result,
    result: result,
    stamp: stamp,
  );

  factory NotebookOutput.definition({
    required String name,
    required List<String> params,
    required String text,
    EnvironmentStamp? stamp,
  }) => NotebookOutput._(
    kind: NotebookOutputKind.definition,
    name: name,
    params: params,
    text: text,
    stamp: stamp,
  );

  factory NotebookOutput.error(String text, {String code = ''}) =>
      NotebookOutput._(kind: NotebookOutputKind.error, text: text, code: code);

  factory NotebookOutput.note(String text) =>
      NotebookOutput._(kind: NotebookOutputKind.note, text: text);

  Map<String, dynamic> toJson() => {
    'output_type': kind.name,
    if (result != null) 'result': result!.toJson(),
    if (text.isNotEmpty) 'text': text,
    if (code.isNotEmpty) 'code': code,
    if (name.isNotEmpty) 'name': name,
    if (params.isNotEmpty) 'params': params,
    if (stamp != null)
      'stamp': {'version': stamp!.version, 'digest': stamp!.digest},
  };

  factory NotebookOutput.fromJson(Map<String, dynamic> json) {
    final kind = NotebookOutputKind.values.firstWhere(
      (value) => value.name == json['output_type'],
      orElse: () => NotebookOutputKind.note,
    );
    final rawResult = json['result'];
    final rawStamp = json['stamp'];
    final stampVersion = rawStamp is Map ? rawStamp['version'] : null;
    return NotebookOutput._(
      kind: kind,
      result: rawResult is Map
          ? KernelResult.fromJson({
              for (final entry in rawResult.entries)
                entry.key.toString(): entry.value,
            })
          : null,
      text: (json['text'] ?? '').toString(),
      code: (json['code'] ?? json['ename'] ?? '').toString(),
      name: (json['name'] ?? '').toString(),
      params: json['params'] is List
          ? [for (final item in json['params'] as List) item.toString()]
          : const [],
      stamp: rawStamp is Map
          ? EnvironmentStamp(
              version: stampVersion is num ? stampVersion.toInt() : 0,
              digest: (rawStamp['digest'] ?? '').toString(),
            )
          : null,
    );
  }
}

class NotebookCell {
  NotebookCell({
    required this.id,
    this.kind = NotebookCellKind.code,
    this.source = '',
    this.sourceRevision = 0,
    this.executionCount,
    this.outputs = const [],
    this.state = NotebookCellState.idle,
    this.producedUnder,
    this.dependencies,
    this.outDependencies,
  });

  final String id;
  NotebookCellKind kind;
  String source;
  int sourceRevision;
  int? executionCount;
  List<NotebookOutput> outputs;
  NotebookCellState state;
  EnvironmentStamp? producedUnder;

  /// Names this cell read, mapped to the definition fingerprint it saw.  A
  /// null map means the cell predates precise tracking; the environment stamp
  /// is then the conservative fallback.  An empty map means the cell read no
  /// session name and cannot go stale.
  Map<String, String>? dependencies;

  /// `Out[n]` references this cell expanded, mapped from the execution count
  /// to the cell that produced it.  When that cell runs again (or disappears)
  /// the answer here is stale even though the session environment did not
  /// change.
  Map<int, String>? outDependencies;

  /// View-side guard.  A response whose token no longer matches is dropped.
  int runToken = 0;

  bool get hasOutputs => outputs.isNotEmpty;

  bool get isMarkdown => kind == NotebookCellKind.markdown;

  Map<String, dynamic> toJson() => {
    'id': id,
    'cell_type': kind.name,
    'source': source,
    'source_revision': sourceRevision,
    'execution_count': executionCount,
    'outputs': [for (final output in outputs) output.toJson()],
    'state': state.name,
    if (producedUnder != null)
      'stamp': {
        'version': producedUnder!.version,
        'digest': producedUnder!.digest,
      },
    if (dependencies != null)
      'dependencies': Map<String, String>.from(dependencies!),
    if (outDependencies != null)
      'out_dependencies': {
        for (final entry in outDependencies!.entries)
          '${entry.key}': entry.value,
      },
  };

  factory NotebookCell.fromJson(Map<String, dynamic> json) {
    final rawOutputs = json['outputs'];
    final rawStamp = json['stamp'];
    final rawRevision = json['source_revision'];
    final rawExecutionCount = json['execution_count'];
    final stampVersion = rawStamp is Map ? rawStamp['version'] : null;
    final restoredState = NotebookCellState.values.firstWhere(
      (value) => value.name == json['state'],
      orElse: () => NotebookCellState.idle,
    );
    return NotebookCell(
      id: (json['id'] ?? '').toString(),
      kind: NotebookCellKind.values.firstWhere(
        (value) => value.name == json['cell_type'],
        orElse: () => NotebookCellKind.code,
      ),
      source: (json['source'] ?? '').toString(),
      sourceRevision: rawRevision is num ? rawRevision.toInt() : 0,
      executionCount: rawExecutionCount is num
          ? rawExecutionCount.toInt()
          : null,
      outputs: rawOutputs is List
          ? [
              for (final output in rawOutputs)
                if (output is Map)
                  NotebookOutput.fromJson({
                    for (final entry in output.entries)
                      entry.key.toString(): entry.value,
                  }),
            ]
          : const [],
      // A persisted document has no live execution behind it. Treating a
      // saved `running`/`queued` state as active would leave the restored
      // notebook permanently busy and block Run, Run all and Restart.
      state: restoredState == NotebookCellState.running ||
              restoredState == NotebookCellState.queued
          ? NotebookCellState.idle
          : restoredState,
      producedUnder: rawStamp is Map
          ? EnvironmentStamp(
              version: stampVersion is num ? stampVersion.toInt() : 0,
              digest: (rawStamp['digest'] ?? '').toString(),
            )
          : null,
      dependencies: json['dependencies'] is Map
          ? {
              for (final entry in (json['dependencies'] as Map).entries)
                entry.key.toString(): entry.value.toString(),
            }
          : null,
      outDependencies: json['out_dependencies'] is Map
          ? {
              for (final entry in (json['out_dependencies'] as Map).entries)
                if (int.tryParse(entry.key.toString()) != null)
                  int.parse(entry.key.toString()): entry.value.toString(),
            }
          : null,
    );
  }
}

class NotebookDocument {
  NotebookDocument({
    this.schema = 'infinit.notebook/1',
    List<NotebookCell>? cells,
    this.revision = 0,
    Map<String, Object?>? metadata,
  }) : cells = cells ?? [],
       metadata = metadata ?? {};

  static const schemaVersion = 'infinit.notebook/1';

  final String schema;
  final List<NotebookCell> cells;
  int revision;
  final Map<String, Object?> metadata;
  int _nextCellId = 1;

  factory NotebookDocument.empty() {
    final document = NotebookDocument();
    document.addCell();
    return document;
  }

  NotebookCell? byId(String id) {
    for (final cell in cells) {
      if (cell.id == id) return cell;
    }
    return null;
  }

  int indexOf(String id) {
    for (var i = 0; i < cells.length; i++) {
      if (cells[i].id == id) return i;
    }
    return -1;
  }

  NotebookCell addCell({
    String source = '',
    int? afterIndex,
    NotebookCellKind kind = NotebookCellKind.code,
  }) {
    final cell = NotebookCell(
      id: _freeId(),
      kind: kind,
      source: source,
      sourceRevision: revision,
    );
    final index = afterIndex == null
        ? cells.length
        : (afterIndex + 1).clamp(0, cells.length);
    cells.insert(index, cell);
    revision++;
    return cell;
  }

  void insertCell(NotebookCell cell, int index) {
    cells.insert(index.clamp(0, cells.length), cell);
    _remember(cell.id);
    revision++;
  }

  NotebookCell? removeCell(String id) {
    final index = indexOf(id);
    if (index < 0) return null;
    final removed = cells.removeAt(index);
    revision++;
    return removed;
  }

  /// Moves a cell by [delta] slots, clamped to the list bounds.  Returns true
  /// only when the order actually changed.
  bool moveCell(String id, int delta) {
    final from = indexOf(id);
    if (from < 0 || delta == 0 || cells.length < 2) return false;
    final to = (from + delta).clamp(0, cells.length - 1);
    if (to == from) return false;
    final cell = cells.removeAt(from);
    cells.insert(to, cell);
    revision++;
    return true;
  }

  /// Records a new source and returns true when the text actually changed.
  bool setSource(NotebookCell cell, String source) {
    if (cell.source == source) return false;
    cell.source = source;
    cell.sourceRevision = revision + 1;
    revision++;
    return true;
  }

  /// Switches a cell between code and markdown.  The caller is responsible for
  /// clearing outputs and removing definitions when this changes the meaning.
  bool setKind(NotebookCell cell, NotebookCellKind kind) {
    if (cell.kind == kind) return false;
    cell.kind = kind;
    revision++;
    return true;
  }

  String _freeId() {
    while (true) {
      final id = 'c${_nextCellId++}';
      if (byId(id) == null) return id;
    }
  }

  void _remember(String id) {
    final match = RegExp(r'^c(\d+)$').firstMatch(id);
    final number = int.tryParse(match?.group(1) ?? '');
    if (number != null && number >= _nextCellId) _nextCellId = number + 1;
  }

  Map<String, dynamic> toJson() => {
    'schema': schema,
    'revision': revision,
    'metadata': metadata,
    'cells': [for (final cell in cells) cell.toJson()],
  };

  factory NotebookDocument.fromJson(Map<String, dynamic> json) {
    final rawCells = json['cells'];
    final rawRevision = json['revision'];
    final rawList = <Map<String, dynamic>>[
      if (rawCells is List)
        for (final cell in rawCells)
          if (cell is Map)
            {
              for (final entry in cell.entries)
                entry.key.toString(): entry.value,
            },
    ];
    // Persisted or imported data must never produce two cells with the same
    // id (duplicate widgets and ambiguous edits) or an empty id.
    final usedIds = <String>{
      for (final cell in rawList)
        if (cell['id'] is String &&
            (cell['id'] as String).trim().isNotEmpty)
          cell['id'] as String,
    };
    final seenIds = <String>{};
    var nextId = 1;
    String freshId() {
      while (usedIds.contains('c$nextId')) {
        nextId++;
      }
      final id = 'c$nextId';
      usedIds.add(id);
      nextId++;
      return id;
    }

    final cells = <NotebookCell>[];
    for (final cell in rawList) {
      final rawId = cell['id'];
      if (rawId is! String ||
          rawId.trim().isEmpty ||
          !seenIds.add(rawId)) {
        final id = freshId();
        cell['id'] = id;
        seenIds.add(id);
      }
      cells.add(NotebookCell.fromJson(cell));
    }
    final document = NotebookDocument(
      schema: (json['schema'] ?? schemaVersion).toString(),
      revision: rawRevision is num ? rawRevision.toInt() : 0,
      cells: cells,
      metadata: json['metadata'] is Map
          ? {
              for (final entry in (json['metadata'] as Map).entries)
                entry.key.toString(): entry.value,
            }
          : {},
    );
    for (final cell in document.cells) {
      document._remember(cell.id);
    }
    return document;
  }
}
