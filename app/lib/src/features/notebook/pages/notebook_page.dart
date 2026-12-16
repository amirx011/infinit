import 'dart:async';
import 'dart:convert';
import 'dart:typed_data';

import 'package:file_selector/file_selector.dart';
import 'package:flutter/material.dart';

import '../../../shared/i18n/l10n.dart';
import '../../../shared/ui/design.dart';
import '../../../shared/ui/theme.dart';
import '../../../shared/widgets/widgets.dart';
import '../../../engine/native_engine.dart';
import '../controller/notebook_controller.dart';
import '../data/kernel_client.dart';
import '../data/notebook_export.dart';
import '../data/notebook_store.dart';
import '../model/notebook_document.dart';
import '../model/notebook_session.dart';
import '../widgets/notebook_cell_card.dart';

/// A Jupyter/Colab-style math notebook.
///
/// The page is a thin view over [NotebookController]: it renders cells and
/// sends intents.  The controller owns the document, the Dart-side session and
/// the execution order, so a cell never builds its environment from the cells
/// above it.  Persistence is a separate [NotebookStore].
class NotebookPage extends StatefulWidget {
  const NotebookPage({
    super.key,
    required this.engine,
    required this.l10n,
    this.engineError,
    this.initial,
    this.document,
    this.client,
    this.store,
  });

  final NativeEngine? engine;
  final L10n l10n;
  final String? engineError;

  /// Optional seed from a scanned expression or a worked example.  The first
  /// cell receives it and runs once.
  final String? initial;

  /// Test and future save/open hook.
  final NotebookDocument? document;
  final KernelClient? client;

  /// Where the working document and the saved list live.  Null in tests and
  /// for an embedded notebook; the real app passes the shared store.
  final NotebookStore? store;

  @override
  State<NotebookPage> createState() => _NotebookPageState();
}

enum _NotebookAction {
  save,
  saveAs,
  open,
  newNotebook,
  import,
  export,
  exportHtml,
}

class _NotebookPageState extends State<NotebookPage> {
  late final NotebookController _controller;
  String? _savedId;
  String? _savedName;
  Timer? _autosave;
  String? _lastSnapshot;
  bool _storeReady = false;

  @override
  void initState() {
    super.initState();
    final document = widget.document ?? NotebookDocument.empty();
    final seed = widget.initial?.trim() ?? '';
    if (seed.isNotEmpty && document.cells.isNotEmpty) {
      document.setSource(document.cells.first, seed);
    }
    _controller = NotebookController(
      document: document,
      l10n: widget.l10n,
      client:
          widget.client ??
          (widget.engine == null ? null : NativeKernelClient(widget.engine!)),
      engineError: widget.engineError,
    );
    _controller.addListener(_scheduleAutosave);
    if (widget.store != null) {
      unawaited(_loadStore(widget.store!));
    } else {
      _storeReady = true;
    }
    if (seed.isNotEmpty && document.cells.isNotEmpty) {
      WidgetsBinding.instance.addPostFrameCallback((_) {
        if (mounted) _controller.runCell(document.cells.first.id);
      });
    }
  }

  Future<void> _loadStore(NotebookStore store) async {
    await store.load();
    if (!mounted) return;
    final autosave = store.autosaveDocument;
    final seed = widget.initial?.trim() ?? '';
    final blank =
        widget.document == null &&
        seed.isEmpty &&
        !_controller.cells.any((cell) => cell.source.trim().isNotEmpty);
    if (autosave != null && blank) {
      _controller.replaceDocument(autosave);
      _savedId = store.autosaveId;
      _savedName = store.autosaveName;
    }
    _lastSnapshot = jsonEncode(_controller.document.toJson());
    _storeReady = true;
    if (mounted) setState(() {});
  }

  @override
  void didUpdateWidget(covariant NotebookPage oldWidget) {
    super.didUpdateWidget(oldWidget);
    _controller.setL10n(widget.l10n);
    final oldSeed = oldWidget.initial?.trim() ?? '';
    final newSeed = widget.initial?.trim() ?? '';
    if (newSeed.isNotEmpty && newSeed != oldSeed && widget.document == null) {
      WidgetsBinding.instance.addPostFrameCallback((_) {
        if (mounted) _seed(newSeed);
      });
    }
  }

  void _seed(String source) {
    NotebookCell? empty;
    for (final cell in _controller.cells) {
      if (cell.source.trim().isEmpty) {
        empty = cell;
        break;
      }
    }
    final cell = empty ?? _controller.addCell();
    _controller.updateSource(cell.id, source);
    _controller.runCell(cell.id);
  }

  void _scheduleAutosave() {
    final store = widget.store;
    if (store == null || !_storeReady) return;
    // Keystrokes only reset the timer; the document is serialized once, when
    // the notebook has been quiet long enough to be worth writing.
    _autosave?.cancel();
    _autosave = Timer(const Duration(milliseconds: 900), () {
      final snapshot = jsonEncode(_controller.document.toJson());
      if (snapshot == _lastSnapshot) return;
      _lastSnapshot = snapshot;
      unawaited(
        store.autosave(
          _controller.document,
          savedId: _savedId,
          name: _savedName,
        ),
      );
    });
  }

  @override
  void dispose() {
    _controller.removeListener(_scheduleAutosave);
    _autosave?.cancel();
    final store = widget.store;
    if (store != null && _storeReady) {
      unawaited(
        store.autosave(
          _controller.document,
          savedId: _savedId,
          name: _savedName,
        ),
      );
    }
    _controller.dispose();
    super.dispose();
  }

  Future<void> _restart() async {
    final l = widget.l10n;
    final confirmed = await showDialog<bool>(
      context: context,
      builder: (context) => AlertDialog(
        title: Text(l.t('ui.notebook_restart')),
        content: Text(l.t('ui.notebook_restart_confirm')),
        actions: [
          TextButton(
            onPressed: () => Navigator.of(context).pop(false),
            child: Text(l.t('ui.cancel')),
          ),
          FilledButton(
            onPressed: () => Navigator.of(context).pop(true),
            child: Text(l.t('ui.notebook_restart')),
          ),
        ],
      ),
    );
    if (confirmed == true && mounted) _controller.restartSession();
  }

  Future<void> _delete(NotebookCell cell) async {
    final l = widget.l10n;
    final hadDefinitions = _controller.session
        .commitsForCell(cell.id)
        .isNotEmpty;
    await _controller.removeCell(cell.id);
    if (!mounted || !_controller.hasUndo) return;
    final messenger = ScaffoldMessenger.of(context);
    messenger.hideCurrentSnackBar();
    messenger.showSnackBar(
      SnackBar(
        content: Text(
          l.t(
            hadDefinitions
                ? 'ui.notebook_definitions_removed'
                : 'ui.notebook_cell_removed',
          ),
        ),
        action: SnackBarAction(
          label: l.t('ui.notebook_undo'),
          onPressed: _controller.undoRemove,
        ),
      ),
    );
  }

  bool get _hasContent =>
      _controller.cells.any((cell) => cell.source.trim().isNotEmpty);

  Future<bool> _confirmReplace() async {
    if (!_hasContent) return true;
    final l = widget.l10n;
    final confirmed = await showDialog<bool>(
      context: context,
      builder: (context) => AlertDialog(
        title: Text(l.t('ui.notebook_replace_title')),
        content: Text(l.t('ui.notebook_replace_body')),
        actions: [
          TextButton(
            onPressed: () => Navigator.of(context).pop(false),
            child: Text(l.t('ui.cancel')),
          ),
          FilledButton(
            onPressed: () => Navigator.of(context).pop(true),
            child: Text(l.t('ui.notebook_replace')),
          ),
        ],
      ),
    );
    return confirmed == true;
  }

  Future<void> _newNotebook() async {
    if (!await _confirmReplace() || !mounted) return;
    _controller.replaceDocument(NotebookDocument.empty());
    setState(() {
      _savedId = null;
      _savedName = null;
    });
    _lastSnapshot = jsonEncode(_controller.document.toJson());
  }

  Future<String?> _askName() async {
    final l = widget.l10n;
    final controller = TextEditingController(
      text: _savedName ?? l.t('ui.notebook_untitled'),
    );
    final name = await showDialog<String>(
      context: context,
      builder: (context) => AlertDialog(
        title: Text(l.t('ui.notebook_name')),
        content: TextField(
          controller: controller,
          autofocus: true,
          textInputAction: TextInputAction.done,
          decoration: InputDecoration(hintText: l.t('ui.notebook_name_hint')),
          onSubmitted: (value) => Navigator.of(context).pop(value.trim()),
        ),
        actions: [
          TextButton(
            onPressed: () => Navigator.of(context).pop(),
            child: Text(l.t('ui.cancel')),
          ),
          FilledButton(
            onPressed: () => Navigator.of(context).pop(controller.text.trim()),
            child: Text(l.t('ui.notebook_save')),
          ),
        ],
      ),
    );
    controller.dispose();
    if (name == null || name.isEmpty) return null;
    return name;
  }

  Future<void> _save({bool asNew = false}) async {
    final store = widget.store;
    if (store == null) return;
    final l = widget.l10n;
    var name = asNew ? null : _savedName;
    name ??= await _askName();
    if (name == null || !mounted) return;
    try {
      final saved = await store.save(
        id: asNew ? null : _savedId,
        name: name,
        document: _controller.document,
      );
      if (!mounted) return;
      setState(() {
        _savedId = saved.id;
        _savedName = saved.name;
      });
      _lastSnapshot = jsonEncode(_controller.document.toJson());
      ScaffoldMessenger.of(context).showSnackBar(
        SnackBar(content: Text(l.t('ui.notebook_saved', {'name': saved.name}))),
      );
    } catch (_) {
      if (!mounted) return;
      ScaffoldMessenger.of(
        context,
      ).showSnackBar(SnackBar(content: Text(l.t('ui.notebook_save_failed'))));
    }
  }

  Future<void> _openSaved() async {
    final store = widget.store;
    if (store == null) return;
    final l = widget.l10n;
    await store.load();
    if (!mounted) return;
    final selected = await showDialog<SavedNotebook>(
      context: context,
      builder: (context) => StatefulBuilder(
        builder: (context, setDialogState) {
          final saved = store.saved;
          return AlertDialog(
            title: Text(l.t('ui.notebook_saved_notebooks')),
            content: SizedBox(
              width: 460,
              child: saved.isEmpty
                  ? Text(l.t('ui.notebook_no_saved'))
                  : ConstrainedBox(
                      constraints: const BoxConstraints(maxHeight: 400),
                      child: ListView.builder(
                        shrinkWrap: true,
                        itemCount: saved.length,
                        itemBuilder: (context, index) {
                          final entry = saved[index];
                          return ListTile(
                            title: Text(entry.name),
                            subtitle: Text(
                              '${_dateLabel(entry.updatedAt)} · '
                              '${l.t('ui.notebook_cells', {'n': '${entry.document.cells.length}'})}',
                            ),
                            trailing: IconButton(
                              tooltip: l.t('ui.delete'),
                              icon: const Icon(Icons.delete_outline_rounded),
                              onPressed: () async {
                                if (entry.id == _savedId && mounted) {
                                  setState(() {
                                    _savedId = null;
                                    _savedName = null;
                                  });
                                }
                                await store.delete(entry.id);
                                setDialogState(() {});
                              },
                            ),
                            onTap: () => Navigator.of(context).pop(entry),
                          );
                        },
                      ),
                    ),
            ),
            actions: [
              TextButton(
                onPressed: () => Navigator.of(context).pop(),
                child: Text(l.t('ui.cancel')),
              ),
            ],
          );
        },
      ),
    );
    if (selected == null || !mounted) return;
    if (!await _confirmReplace() || !mounted) return;
    _controller.replaceDocument(selected.document);
    setState(() {
      _savedId = selected.id;
      _savedName = selected.name;
    });
    _lastSnapshot = jsonEncode(_controller.document.toJson());
  }

  String _dateLabel(DateTime time) {
    String two(int value) => value.toString().padLeft(2, '0');
    return '${time.year}-${two(time.month)}-${two(time.day)} '
        '${two(time.hour)}:${two(time.minute)}';
  }

  Future<void> _exportJson() async {
    final store = widget.store;
    if (store == null) return;
    final l = widget.l10n;
    try {
      final name = (_savedName ?? l.t('ui.notebook_untitled')).trim();
      final location = await getSaveLocation(
        suggestedName: '$name.infinitnb',
        acceptedTypeGroups: const [
          XTypeGroup(
            label: 'Infinit notebook',
            extensions: ['infinitnb', 'json'],
          ),
        ],
      );
      if (location == null) return;
      final bytes = Uint8List.fromList(
        utf8.encode(store.export(_controller.document)),
      );
      final file = XFile.fromData(
        bytes,
        mimeType: 'application/json',
        name: '$name.infinitnb',
      );
      await file.saveTo(location.path);
      if (!mounted) return;
      ScaffoldMessenger.of(context)
          .showSnackBar(SnackBar(content: Text(l.t('ui.notebook_exported'))));
    } catch (_) {
      if (!mounted) return;
      ScaffoldMessenger.of(
        context,
      ).showSnackBar(SnackBar(content: Text(l.t('ui.notebook_export_failed'))));
    }
  }

  Future<void> _exportHtml() async {
    final l = widget.l10n;
    try {
      final name = (_savedName ?? l.t('ui.notebook_untitled')).trim();
      final location = await getSaveLocation(
        suggestedName: '$name.html',
        acceptedTypeGroups: const [
          XTypeGroup(label: 'HTML', extensions: ['html', 'htm']),
        ],
      );
      if (location == null) return;
      final html = notebookToHtml(
        _controller.document,
        title: name,
        language: l.code,
        rightToLeft: l.isRtl,
      );
      final bytes = Uint8List.fromList(utf8.encode(html));
      final file = XFile.fromData(
        bytes,
        mimeType: 'text/html',
        name: '$name.html',
      );
      await file.saveTo(location.path);
      if (!mounted) return;
      ScaffoldMessenger.of(
        context,
      ).showSnackBar(SnackBar(content: Text(l.t('ui.notebook_html_exported'))));
    } catch (_) {
      if (!mounted) return;
      ScaffoldMessenger.of(
        context,
      ).showSnackBar(SnackBar(content: Text(l.t('ui.notebook_export_failed'))));
    }
  }

  Future<void> _importJson() async {
    final store = widget.store;
    if (store == null) return;
    final l = widget.l10n;
    try {
      final file = await openFile(
        acceptedTypeGroups: const [
          XTypeGroup(
            label: 'Infinit notebook',
            extensions: ['infinitnb', 'json'],
          ),
        ],
      );
      if (file == null) return;
      final document = store.import(await file.readAsString());
      if (!mounted) return;
      if (!await _confirmReplace() || !mounted) return;
      _controller.replaceDocument(document);
      setState(() {
        _savedId = null;
        _savedName = _fileStem(file.name);
      });
      _lastSnapshot = jsonEncode(_controller.document.toJson());
    } catch (_) {
      if (!mounted) return;
      ScaffoldMessenger.of(
        context,
      ).showSnackBar(SnackBar(content: Text(l.t('ui.notebook_import_failed'))));
    }
  }

  static String _fileStem(String name) {
    final dot = name.lastIndexOf('.');
    return dot > 0 ? name.substring(0, dot) : name;
  }

  Future<void> _showVariables() async {
    final l = widget.l10n;
    final definitions = _controller.definitions;
    await showDialog<void>(
      context: context,
      builder: (context) => AlertDialog(
        title: Text(l.t('ui.notebook_variables')),
        content: SizedBox(
          width: 460,
          child: definitions.isEmpty
              ? Text(l.t('ui.notebook_no_variables'))
              : ConstrainedBox(
                  constraints: const BoxConstraints(maxHeight: 380),
                  child: ListView.builder(
                    shrinkWrap: true,
                    itemCount: definitions.length,
                    itemBuilder: (context, index) {
                      final definition = definitions[index];
                      final cell = _controller.byId(definition.cellId);
                      final count = cell?.executionCount;
                      return ListTile(
                        leading: Icon(
                          definition.kind == DefinitionKind.function
                              ? Icons.functions_rounded
                              : Icons.data_object_rounded,
                          size: 20,
                        ),
                        title: MathText(
                          definition.display,
                          interactive: false,
                          style: Theme.of(context).textTheme.bodyMedium,
                        ),
                        subtitle: Text(
                          count == null
                              ? l.t('ui.notebook_defined', {
                                  'definition': definition.display,
                                })
                              : l.t('ui.notebook_defined_in', {'n': '$count'}),
                        ),
                        onTap: () {
                          Navigator.of(context).pop();
                          _controller.requestFocus(definition.cellId);
                        },
                      );
                    },
                  ),
                ),
        ),
        actions: [
          TextButton(
            onPressed: () => Navigator.of(context).pop(),
            child: Text(l.t('ui.close')),
          ),
        ],
      ),
    );
  }

  Future<void> _showHistory() async {
    final l = widget.l10n;
    final history = _controller.session.history.reversed.toList();
    final number = await showDialog<int>(
      context: context,
      builder: (context) => AlertDialog(
        title: Text(l.t('ui.notebook_history')),
        content: SizedBox(
          width: 500,
          child: history.isEmpty
              ? Text(l.t('ui.notebook_history_empty'))
              : ConstrainedBox(
                  constraints: const BoxConstraints(maxHeight: 420),
                  child: ListView.builder(
                    shrinkWrap: true,
                    itemCount: history.length,
                    itemBuilder: (context, index) {
                      final entry = history[index];
                      final result = entry.result;
                      final answer = result == null
                          ? l.t('ui.notebook_defined', {
                              'definition': entry.source,
                            })
                          : (result.resultExpr.isNotEmpty
                                ? result.resultExpr
                                : result.finiteSolutions.join(', '));
                      final insertable =
                          result != null && result.actionExpression.isNotEmpty;
                      return ListTile(
                        dense: true,
                        leading: Text(
                          'Out[${entry.executionCount}]',
                          textDirection: TextDirection.ltr,
                          style: Theme.of(context).textTheme.bodySmall
                              ?.copyWith(
                                fontFamily: 'DejaVu Sans Mono',
                                fontFamilyFallback: const [
                                  'monospace',
                                  'Vazirmatn',
                                ],
                              ),
                        ),
                        title: Text(
                          entry.source,
                          maxLines: 2,
                          overflow: TextOverflow.ellipsis,
                          textDirection: TextDirection.ltr,
                          style: Theme.of(context).textTheme.bodySmall
                              ?.copyWith(
                                fontFamily: 'DejaVu Sans Mono',
                                fontFamilyFallback: const [
                                  'monospace',
                                  'Vazirmatn',
                                ],
                              ),
                        ),
                        subtitle: answer.isEmpty
                            ? null
                            : Text(
                                answer,
                                maxLines: 1,
                                overflow: TextOverflow.ellipsis,
                              ),
                        trailing: insertable
                            ? TextButton(
                                onPressed: () =>
                                    Navigator.of(context)
                                        .pop(entry.executionCount),
                                child: Text(l.t('ui.notebook_insert_out')),
                              )
                            : null,
                      );
                    },
                  ),
                ),
        ),
        actions: [
          TextButton(
            onPressed: () => Navigator.of(context).pop(),
            child: Text(l.t('ui.close')),
          ),
        ],
      ),
    );
    if (number == null || !mounted) return;
    _controller.addCell(source: 'Out[$number]');
  }

  void _onAction(_NotebookAction action) {
    switch (action) {
      case _NotebookAction.save:
        unawaited(_save());
      case _NotebookAction.saveAs:
        unawaited(_save(asNew: true));
      case _NotebookAction.open:
        unawaited(_openSaved());
      case _NotebookAction.newNotebook:
        unawaited(_newNotebook());
      case _NotebookAction.import:
        unawaited(_importJson());
      case _NotebookAction.export:
        unawaited(_exportJson());
      case _NotebookAction.exportHtml:
        unawaited(_exportHtml());
    }
  }

  @override
  Widget build(BuildContext context) {
    final l = widget.l10n;
    final theme = Theme.of(context);
    return AnimatedBuilder(
      animation: _controller,
      builder: (context, _) {
        return Column(
          mainAxisSize: MainAxisSize.min,
          crossAxisAlignment: CrossAxisAlignment.stretch,
          children: [
            PageTitle(
              icon: Icons.menu_book_outlined,
              title: l.t('ui.notebook'),
              subtitle: _savedName ?? l.t('ui.notebook_untitled'),
            ),
            const SizedBox(height: 10),
            Text(l.t('ui.notebook_hint'), style: theme.textTheme.bodyMedium),
            const SizedBox(height: 12),
            Wrap(
              spacing: 8,
              runSpacing: 8,
              crossAxisAlignment: WrapCrossAlignment.center,
              children: [
                FilledButton.tonalIcon(
                  onPressed: _controller.canRun ? _controller.runAll : null,
                  icon: const Icon(Icons.play_arrow_rounded, size: 18),
                  label: Text(l.t('ui.notebook_run_all')),
                ),
                OutlinedButton.icon(
                  onPressed: () => _controller.addCell(),
                  icon: const Icon(Icons.add_rounded, size: 18),
                  label: Text(l.t('ui.notebook_add_cell')),
                ),
                IconButton(
                  tooltip: l.t('ui.notebook_add_markdown'),
                  onPressed: () =>
                      _controller.addCell(kind: NotebookCellKind.markdown),
                  icon: const Icon(Icons.notes_rounded, size: 20),
                ),
                OutlinedButton.icon(
                  onPressed: _controller.busy ? null : _restart,
                  icon: const Icon(Icons.restart_alt_rounded, size: 18),
                  label: Text(l.t('ui.notebook_restart')),
                ),
                TextButton.icon(
                  onPressed: _controller.clearOutputs,
                  icon: const Icon(Icons.layers_clear_rounded, size: 18),
                  label: Text(l.t('ui.notebook_clear_outputs')),
                ),
                PopupMenuButton<_NotebookAction>(
                  tooltip: l.t('ui.notebook_file'),
                  onSelected: _onAction,
                  icon: const Icon(Icons.folder_outlined, size: 20),
                  itemBuilder: (context) => [
                    if (widget.store != null) ...[
                      PopupMenuItem(
                        value: _NotebookAction.save,
                        child: _menuRow(
                          Icons.save_outlined,
                          l.t('ui.notebook_save'),
                        ),
                      ),
                      PopupMenuItem(
                        value: _NotebookAction.saveAs,
                        child: _menuRow(
                          Icons.save_as_outlined,
                          l.t('ui.notebook_save_as'),
                        ),
                      ),
                      PopupMenuItem(
                        value: _NotebookAction.open,
                        child: _menuRow(
                          Icons.folder_open_rounded,
                          l.t('ui.notebook_open'),
                        ),
                      ),
                      PopupMenuItem(
                        value: _NotebookAction.newNotebook,
                        child: _menuRow(
                          Icons.note_add_outlined,
                          l.t('ui.notebook_new'),
                        ),
                      ),
                      const PopupMenuDivider(),
                      PopupMenuItem(
                        value: _NotebookAction.import,
                        child: _menuRow(
                          Icons.file_upload_outlined,
                          l.t('ui.notebook_import'),
                        ),
                      ),
                      PopupMenuItem(
                        value: _NotebookAction.export,
                        child: _menuRow(
                          Icons.file_download_outlined,
                          l.t('ui.notebook_export'),
                        ),
                      ),
                    ],
                    PopupMenuItem(
                      value: _NotebookAction.exportHtml,
                      child: _menuRow(
                        Icons.html_rounded,
                        l.t('ui.notebook_export_html'),
                      ),
                    ),
                  ],
                ),
              ],
            ),
            if (_controller.definitions.isNotEmpty) ...[
              const SizedBox(height: 12),
              _SessionStrip(
                l10n: l,
                definitions: _controller.definitions,
                onInspect: _showVariables,
              ),
            ],
            const SizedBox(height: 12),
            Wrap(
              spacing: 8,
              runSpacing: 4,
              children: [
                TextButton.icon(
                  onPressed: _showVariables,
                  icon: const Icon(Icons.data_object_rounded, size: 18),
                  label: Text(l.t('ui.notebook_variables')),
                ),
                TextButton.icon(
                  onPressed: _showHistory,
                  icon: const Icon(Icons.history_rounded, size: 18),
                  label: Text(l.t('ui.notebook_history')),
                ),
              ],
            ),
            const SizedBox(height: 2),
            for (final cell in _controller.cells) ...[
              NotebookCellCard(
                key: ValueKey(cell.id),
                controller: _controller,
                cell: cell,
                l10n: l,
                canDelete: _controller.cells.length > 1,
                onDelete: () => _delete(cell),
              ),
              const SizedBox(height: 12),
            ],
            OutlinedButton.icon(
              onPressed: () => _controller.addCell(),
              icon: const Icon(Icons.add_rounded),
              label: Text(l.t('ui.notebook_add_cell')),
            ),
          ],
        );
      },
    );
  }

  static Widget _menuRow(IconData icon, String label) {
    return Row(
      children: [Icon(icon, size: 18), const SizedBox(width: 10), Text(label)],
    );
  }
}

class _SessionStrip extends StatelessWidget {
  const _SessionStrip({
    required this.l10n,
    required this.definitions,
    required this.onInspect,
  });

  final L10n l10n;
  final List<CommittedDefinition> definitions;
  final VoidCallback onInspect;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final theme = Theme.of(context);
    return Container(
      padding: const EdgeInsets.all(OdeSpace.md),
      decoration: BoxDecoration(
        color: c.cardAlt,
        borderRadius: BorderRadius.circular(OdeRadius.md),
        border: Border.all(color: c.line),
      ),
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          Row(
            children: [
              Expanded(
                child: Text(
                  l10n.t('ui.notebook_session'),
                  style: theme.textTheme.bodySmall?.copyWith(
                    color: c.muted,
                    fontWeight: FontWeight.w700,
                    letterSpacing: 0.2,
                  ),
                ),
              ),
              TextButton(
                onPressed: onInspect,
                style: TextButton.styleFrom(
                  visualDensity: VisualDensity.compact,
                ),
                child: Text(l10n.t('ui.notebook_inspect')),
              ),
            ],
          ),
          const SizedBox(height: 4),
          Wrap(
            spacing: 6,
            runSpacing: 6,
            children: [
              for (final definition in definitions)
                Tooltip(
                  message: definition.cellId,
                  child: Container(
                    padding: const EdgeInsets.symmetric(
                      horizontal: 8,
                      vertical: 4,
                    ),
                    decoration: BoxDecoration(
                      color: c.card,
                      borderRadius: BorderRadius.circular(OdeRadius.xs),
                      border: Border.all(color: c.line),
                    ),
                    child: MathText(
                      definition.display,
                      style: theme.textTheme.bodySmall?.copyWith(
                        fontFamily: 'DejaVu Sans Mono',
                        fontFamilyFallback: const ['monospace', 'Vazirmatn'],
                      ),
                    ),
                  ),
                ),
            ],
          ),
        ],
      ),
    );
  }
}
