// The active notebook's controller and persistence state live here.
//
// Home and the dedicated notebook page share one workspace, so navigating
// between modules keeps the Dart session (definitions and Out history) and
// the autosaved document alive instead of rebuilding or overwriting them.
import 'dart:async';
import 'dart:convert';

import 'package:flutter/foundation.dart';

import '../../../engine/native_engine.dart';
import '../../../shared/i18n/l10n.dart';
import '../data/kernel_client.dart';
import '../data/notebook_store.dart';
import '../model/notebook_document.dart';
import 'notebook_controller.dart';

class NotebookWorkspace extends ChangeNotifier {
  NotebookWorkspace({
    required L10n l10n,
    this.store,
    NativeEngine? engine,
    String? engineError,
    KernelClient? client,
    NotebookDocument? document,
  }) : controller = NotebookController(
         document: document ?? NotebookDocument.empty(),
         l10n: l10n,
         client: client ?? (engine == null ? null : NativeKernelClient(engine)),
         engineError: engineError,
       ) {
    controller.addListener(_onControllerChanged);
    controller.contentRevision.addListener(_onContentChanged);
  }

  final NotebookStore? store;
  final NotebookController controller;

  String? _savedId;
  String? _savedName;
  Timer? _autosave;
  String? _lastSnapshot;
  Future<void>? _loading;
  bool _ready = false;
  bool _replacing = false;
  bool _touched = false;
  bool _disposed = false;
  int _documentEpoch = 0;

  String? get savedId => _savedId;
  String? get savedName => _savedName;
  bool get ready => _ready;

  /// Bumped whenever the whole document is replaced for New, Open or Import.
  /// An explicit save captures this before awaiting storage so a replacement
  /// while the write is in flight cannot inherit the old notebook identity.
  int get documentEpoch => _documentEpoch;

  /// Loads the persisted store once and restores the autosaved document when
  /// the workspace is still blank.  A seed appended after this call therefore
  /// lands beside the reader's existing cells instead of replacing them.
  Future<void> ensureLoaded() {
    final target = store;
    if (target == null) {
      if (!_ready) {
        _ready = true;
        _lastSnapshot ??= jsonEncode(controller.document.toJson());
      }
      return Future<void>.value();
    }
    return _loading ??= _load(target);
  }

  Future<void> _load(NotebookStore store) async {
    try {
      await store.load();
    } catch (_) {
      // An unreadable store leaves the workspace editable instead of blocking
      // the notebook or wiping the in-memory document.
    }
    if (_disposed) return;
    final autosave = store.autosaveDocument;
    final hasContent = controller.cells.any(
      (cell) => cell.source.trim().isNotEmpty,
    );
    var needsAutosave = false;
    if (autosave != null && !hasContent && !_touched) {
      _replacing = true;
      controller.replaceDocument(autosave);
      _replacing = false;
      _savedId = store.autosaveId;
      _savedName = store.autosaveName;
      _lastSnapshot = jsonEncode(controller.document.toJson());
    } else if (_touched || hasContent) {
      // The reader edited or replaced the document while storage was loading.
      // Keep it instead of restoring over their work; edits still need an
      // autosave once loading is complete.
      needsAutosave = _lastSnapshot == null;
    } else {
      _lastSnapshot = jsonEncode(controller.document.toJson());
    }
    _ready = true;
    notifyListeners();
    if (needsAutosave) _scheduleAutosave();
  }

  void _onControllerChanged() {
    if (_disposed || _replacing) return;
    if (!_ready) _touched = true;
    notifyListeners();
    if (_ready) _scheduleAutosave();
  }

  /// Source edits skip the page notification so typing only rebuilds one
  /// cell, but the autosave snapshot still has to follow every keystroke.
  void _onContentChanged() {
    if (_disposed || _replacing) return;
    if (!_ready) _touched = true;
    if (_ready) _scheduleAutosave();
  }

  void setL10n(L10n value) {
    if (controller.l10n.code == value.code) return;
    controller.setL10n(value);
  }

  /// Appends a confirmed expression to the active notebook.  An existing
  /// blank cell is reused; otherwise a new cell is added, so a scan never
  /// overwrites the working document.
  Future<void> appendSeed(String source, {bool run = true}) async {
    final trimmed = source.trim();
    if (trimmed.isEmpty || _disposed) return;
    if (store != null) await ensureLoaded();
    if (_disposed) return;
    NotebookCell? empty;
    for (final cell in controller.cells) {
      if (cell.source.trim().isEmpty) {
        empty = cell;
        break;
      }
    }
    final cell = empty ?? controller.addCell();
    controller.updateSource(cell.id, trimmed);
    if (run) await controller.runCell(cell.id);
  }

  /// Replaces the whole document for New, Open and Import.  Persistence
  /// metadata and the autosave snapshot change together so a pending timer
  /// cannot write the old document under the new notebook's identity.
  void replaceDocument(
    NotebookDocument next, {
    bool changeSaved = false,
    String? savedId,
    String? savedName,
  }) {
    if (_disposed) return;
    _touched = true;
    _documentEpoch++;
    _autosave?.cancel();
    _autosave = null;
    _replacing = true;
    controller.replaceDocument(next);
    _replacing = false;
    if (changeSaved) {
      _savedId = savedId;
      _savedName = savedName;
    }
    _lastSnapshot = jsonEncode(controller.document.toJson());
    notifyListeners();
  }

  /// Records the result of an explicit save.
  ///
  /// [epoch] is the [documentEpoch] captured when the save started. If the
  /// document was replaced while the write was in flight, the new document
  /// keeps its own identity and snapshot. Otherwise [_lastSnapshot] becomes
  /// the snapshot that was actually written; edits typed during the save stay
  /// dirty and schedule another autosave instead of being marked as saved.
  void markSaved(SavedNotebook saved, {int? epoch}) {
    if (_disposed) return;
    if (epoch != null && epoch != _documentEpoch) return;
    _savedId = saved.id;
    _savedName = saved.name;
    final savedSnapshot = jsonEncode(saved.document.toJson());
    final currentSnapshot = jsonEncode(controller.document.toJson());
    _lastSnapshot = savedSnapshot;
    if (currentSnapshot == savedSnapshot) {
      _autosave?.cancel();
      _autosave = null;
    } else {
      _scheduleAutosave();
    }
    notifyListeners();
  }

  void clearSavedReference(String id) {
    if (_disposed || _savedId != id) return;
    _savedId = null;
    _savedName = null;
    notifyListeners();
  }

  void _scheduleAutosave() {
    final target = store;
    if (target == null || !_ready || _disposed) return;
    _autosave?.cancel();
    _autosave = Timer(const Duration(milliseconds: 900), () {
      _autosave = null;
      if (_disposed) return;
      final snapshot = jsonEncode(controller.document.toJson());
      if (snapshot == _lastSnapshot) return;
      final savedId = _savedId;
      final savedName = _savedName;
      unawaited(
        () async {
          try {
            await target.autosave(
              controller.document,
              savedId: savedId,
              name: savedName,
            );
            // Only claim the snapshot is persisted once the write succeeded;
            // a failed write stays dirty so the next edit retries it.
            _lastSnapshot = snapshot;
          } catch (_) {
            // Autosave is best-effort; the next edit or explicit save retries.
          }
        }(),
      );
    });
  }

  @override
  void dispose() {
    if (_disposed) return;
    _disposed = true;
    _autosave?.cancel();
    _autosave = null;
    controller.removeListener(_onControllerChanged);
    controller.contentRevision.removeListener(_onContentChanged);
    final target = store;
    if (target != null && _ready) {
      _lastSnapshot = jsonEncode(controller.document.toJson());
      final savedId = _savedId;
      final savedName = _savedName;
      unawaited(
        target
            .autosave(controller.document, savedId: savedId, name: savedName)
            .catchError((Object _) {
              // Best-effort flush on dispose; never surface an async error.
            }),
      );
    }
    controller.dispose();
    super.dispose();
  }
}
