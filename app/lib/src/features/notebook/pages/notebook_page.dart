import 'dart:async';
import 'dart:convert';
import 'dart:typed_data';

import 'package:file_selector/file_selector.dart';
import 'package:flutter/material.dart';

import '../../../shared/i18n/l10n.dart';
import '../../../shared/ui/breakpoints.dart';
import '../../../shared/ui/design.dart';
import '../../../shared/ui/theme.dart';
import '../../../shared/widgets/widgets.dart';
import '../../../engine/native_engine.dart';
import '../controller/notebook_controller.dart';
import '../controller/notebook_workspace.dart';
import '../data/kernel_client.dart';
import '../data/notebook_export.dart';
import '../data/notebook_export_saver.dart';
import '../data/notebook_store.dart';
import '../data/notebook_templates.dart';
import '../model/notebook_document.dart';
import '../model/notebook_session.dart';
import '../widgets/notebook_cell_card.dart';
import 'package:infinit/src/shared/i18n/i18n_keys.g.dart';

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
    this.workspace,
    this.scrollController,
    this.scrollKey,
    this.onScan,
    this.onHandwrite,
  });

  final NativeEngine? engine;
  final L10n l10n;
  final String? engineError;

  /// Optional seed from a scanned expression or a worked example.  With a
  /// store it is appended to the active notebook; a store-less standalone
  /// page keeps the original behavior of pre-filling its first cell.
  final String? initial;

  /// Test and future save/open hook.
  final NotebookDocument? document;
  final KernelClient? client;

  /// Where the working document and the saved list live.  Null in tests and
  /// for an embedded notebook; the real app passes the shared store.
  final NotebookStore? store;

  /// The shared active notebook owned by the shell.  When present the page
  /// renders this controller instead of creating a local one, so Home and the
  /// dedicated notebook page keep the same document and Dart session.
  final NotebookWorkspace? workspace;

  /// The shell's shared scroll controller, so opening another page can reset
  /// or restore the offset.  Standalone pages create their own.
  final ScrollController? scrollController;

  /// Optional key for the page's scroll view (the shell's tests target it).
  final Key? scrollKey;

  /// Opens the camera scanner and appends the confirmed reading as a cell.
  final VoidCallback? onScan;

  /// Opens the handwriting board and appends the confirmed reading as a cell.
  final VoidCallback? onHandwrite;

  @override
  State<NotebookPage> createState() => _NotebookPageState();
}

enum _NotebookAction {
  save,
  saveAs,
  open,
  newNotebook,
  templates,
  import,
  export,
  exportMarkdown,
  exportLatex,
  exportHtml,
  scan,
  handwrite,
  markdown,
  restart,
  undo,
  clearOutputs,
  history,
}

class _NotebookNameDialog extends StatefulWidget {
  const _NotebookNameDialog({required this.l10n, required this.initialName});

  final L10n l10n;
  final String initialName;

  @override
  State<_NotebookNameDialog> createState() => _NotebookNameDialogState();
}

class _NotebookNameDialogState extends State<_NotebookNameDialog> {
  late final TextEditingController _controller;

  @override
  void initState() {
    super.initState();
    _controller = TextEditingController(text: widget.initialName);
  }

  @override
  void dispose() {
    _controller.dispose();
    super.dispose();
  }

  @override
  Widget build(BuildContext context) {
    final l = widget.l10n;
    return AlertDialog(
      title: Text(l.t(I18nKeys.ui_notebook_name)),
      content: TextField(
        controller: _controller,
        autofocus: true,
        textInputAction: TextInputAction.done,
        decoration: InputDecoration(
          hintText: l.t(I18nKeys.ui_notebook_name_hint),
        ),
        onSubmitted: (value) => Navigator.of(context).pop(value.trim()),
      ),
      actions: [
        TextButton(
          onPressed: () => Navigator.of(context).pop(),
          child: Text(l.t(I18nKeys.ui_cancel)),
        ),
        FilledButton(
          onPressed: () => Navigator.of(context).pop(_controller.text.trim()),
          child: Text(l.t(I18nKeys.ui_notebook_save)),
        ),
      ],
    );
  }
}

class _NotebookPageState extends State<NotebookPage> {
  late final NotebookWorkspace _workspace;
  late final NotebookController _controller;
  late final bool _ownsWorkspace;
  late final ScrollController _internalScroll;
  bool _railOpen = false;
  Timer? _undoSnackBarTimer;

  ScrollController get _scroll => widget.scrollController ?? _internalScroll;

  @override
  void initState() {
    super.initState();
    _internalScroll = ScrollController();
    final shared = widget.workspace;
    if (shared != null) {
      _workspace = shared;
      _ownsWorkspace = false;
    } else {
      _ownsWorkspace = true;
      final document = widget.document ?? NotebookDocument.empty();
      final seed = widget.initial?.trim() ?? '';
      // With no store this page keeps the original self-contained behavior:
      // a seed pre-fills the first cell and runs after the first frame.  With
      // a store the workspace restores the autosave and appends the seed.
      if (widget.store == null &&
          seed.isNotEmpty &&
          document.cells.isNotEmpty) {
        document.setSource(document.cells.first, seed);
      }
      _workspace = NotebookWorkspace(
        document: document,
        l10n: widget.l10n,
        engine: widget.engine,
        engineError: widget.engineError,
        client: widget.client,
        store: widget.store,
      );
    }
    _controller = _workspace.controller;
    _workspace.setL10n(widget.l10n);
    final seed = widget.initial?.trim() ?? '';
    if (shared != null || widget.store != null) {
      if (seed.isNotEmpty) _seedSoon(seed);
      if (_workspace.store != null) {
        unawaited(_workspace.ensureLoaded());
      }
    } else if (seed.isNotEmpty && _controller.cells.isNotEmpty) {
      WidgetsBinding.instance.addPostFrameCallback((_) {
        if (mounted && _controller.cells.isNotEmpty) {
          _controller.runCell(_controller.cells.first.id);
        }
      });
    }
  }

  void _seedSoon(String source) {
    WidgetsBinding.instance.addPostFrameCallback((_) {
      if (mounted) unawaited(_workspace.appendSeed(source));
    });
  }

  @override
  void didUpdateWidget(covariant NotebookPage oldWidget) {
    super.didUpdateWidget(oldWidget);
    _workspace.setL10n(widget.l10n);
    final oldSeed = oldWidget.initial?.trim() ?? '';
    final newSeed = widget.initial?.trim() ?? '';
    if (newSeed.isNotEmpty && newSeed != oldSeed && widget.document == null) {
      _seedSoon(newSeed);
    }
  }

  @override
  void dispose() {
    _undoSnackBarTimer?.cancel();
    if (_ownsWorkspace) _workspace.dispose();
    _internalScroll.dispose();
    super.dispose();
  }

  Future<void> _restart() async {
    final l = widget.l10n;
    final confirmed = await showDialog<bool>(
      context: context,
      builder: (context) => AlertDialog(
        title: Text(l.t(I18nKeys.ui_notebook_restart)),
        content: Text(l.t(I18nKeys.ui_notebook_restart_confirm)),
        actions: [
          TextButton(
            onPressed: () => Navigator.of(context).pop(false),
            child: Text(l.t(I18nKeys.ui_cancel)),
          ),
          FilledButton(
            onPressed: () => Navigator.of(context).pop(true),
            child: Text(l.t(I18nKeys.ui_notebook_restart)),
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
    final shown = messenger.showSnackBar(
      SnackBar(
        duration: const Duration(seconds: 5),
        content: Text(
          l.t(
            hadDefinitions
                ? I18nKeys.ui_notebook_definitions_removed
                : I18nKeys.ui_notebook_cell_removed,
          ),
        ),
        action: SnackBarAction(
          label: l.t(I18nKeys.ui_notebook_undo),
          onPressed: _controller.undoRemove,
        ),
      ),
    );
    // A SnackBar with an action never times out while TalkBack/VoiceOver is
    // active, so close it on a fixed timer instead of relying on duration.
    _undoSnackBarTimer?.cancel();
    _undoSnackBarTimer = Timer(const Duration(seconds: 5), shown.close);
  }

  bool get _hasContent =>
      _controller.cells.any((cell) => cell.source.trim().isNotEmpty);

  Future<bool> _confirmReplace() async {
    if (!_hasContent) return true;
    final l = widget.l10n;
    final confirmed = await showDialog<bool>(
      context: context,
      builder: (context) => AlertDialog(
        title: Text(l.t(I18nKeys.ui_notebook_replace_title)),
        content: Text(l.t(I18nKeys.ui_notebook_replace_body)),
        actions: [
          TextButton(
            onPressed: () => Navigator.of(context).pop(false),
            child: Text(l.t(I18nKeys.ui_cancel)),
          ),
          FilledButton(
            onPressed: () => Navigator.of(context).pop(true),
            child: Text(l.t(I18nKeys.ui_notebook_replace)),
          ),
        ],
      ),
    );
    return confirmed == true;
  }

  Future<void> _newNotebook() async {
    if (!await _confirmReplace() || !mounted) return;
    _workspace.replaceDocument(NotebookDocument.empty(), changeSaved: true);
  }

  Future<void> _showTemplates() async {
    final l = widget.l10n;
    final selected = await showDialog<NotebookTemplate>(
      context: context,
      builder: (context) {
        return AlertDialog(
          title: Text(l.t(I18nKeys.ui_notebook_templates)),
          content: SizedBox(
            width: 440,
            child: SingleChildScrollView(
              child: Column(
                mainAxisSize: MainAxisSize.min,
                children: [
                  for (final template in NotebookTemplate.values)
                    Padding(
                      padding: const EdgeInsets.only(bottom: 8),
                      child: _pickRow(
                        context,
                        key: ValueKey('notebook-template-${template.name}'),
                        icon: switch (template) {
                          NotebookTemplate.blank => Icons.note_add_outlined,
                          NotebookTemplate.calculus => Icons.functions_rounded,
                          NotebookTemplate.ode => Icons.timeline_rounded,
                          NotebookTemplate.linalg => Icons.grid_on_rounded,
                          NotebookTemplate.probability => Icons.percent_rounded,
                        },
                        title: l.t(notebookTemplateTitleKey(template)),
                        onTap: () => Navigator.of(context).pop(template),
                      ),
                    ),
                ],
              ),
            ),
          ),
          actions: [
            TextButton(
              onPressed: () => Navigator.of(context).pop(),
              child: Text(l.t(I18nKeys.ui_cancel)),
            ),
          ],
        );
      },
    );
    if (selected == null || !mounted) return;
    if (!await _confirmReplace() || !mounted) return;
    _workspace.replaceDocument(
      buildNotebookTemplate(widget.l10n, selected),
      changeSaved: true,
    );
  }

  Future<String?> _askName() async {
    final l = widget.l10n;
    final name = await showDialog<String>(
      context: context,
      builder: (context) => _NotebookNameDialog(
        l10n: l,
        initialName: l.localizedPlaceholder(
          _workspace.savedName,
          I18nKeys.ui_notebook_untitled,
        ),
      ),
    );
    if (name == null || name.isEmpty) return null;
    return name;
  }

  Future<void> _save({bool asNew = false}) async {
    final store = _workspace.store;
    if (store == null) return;
    final l = widget.l10n;
    var name = asNew ? null : _workspace.savedName;
    name ??= await _askName();
    if (name == null || !mounted) return;
    try {
      final nameKey = I18nKeys.ui_notebook_untitled;
      final epoch = _workspace.documentEpoch;
      final saved = await store.save(
        id: asNew ? null : _workspace.savedId,
        name: l.isLocalizedPlaceholder(name, nameKey) ? '' : name.trim(),
        document: _controller.document,
      );
      _workspace.markSaved(saved, epoch: epoch);
      if (!mounted) return;
      ScaffoldMessenger.of(context).showSnackBar(
        SnackBar(
          content: Text(
            l.t(I18nKeys.ui_notebook_saved, {
              'name': l.localizedPlaceholder(saved.name, nameKey),
            }),
          ),
        ),
      );
    } catch (_) {
      if (!mounted) return;
      ScaffoldMessenger.of(
        context,
      ).showSnackBar(SnackBar(content: Text(l.t(I18nKeys.ui_notebook_save_failed))));
    }
  }

  Future<void> _openSaved() async {
    final store = _workspace.store;
    if (store == null) return;
    final l = widget.l10n;
    await _workspace.ensureLoaded();
    if (!mounted) return;
    final selected = await showDialog<SavedNotebook>(
      context: context,
      builder: (context) => StatefulBuilder(
        builder: (context, setDialogState) {
          final saved = store.saved;
          return AlertDialog(
            title: Text(l.t(I18nKeys.ui_notebook_saved_notebooks)),
            content: SizedBox(
              width: 460,
              child: saved.isEmpty
                  ? Text(l.t(I18nKeys.ui_notebook_no_saved))
                  : ConstrainedBox(
                      constraints: const BoxConstraints(maxHeight: 400),
                      child: ListView.builder(
                        shrinkWrap: true,
                        itemCount: saved.length,
                        itemBuilder: (context, index) {
                          final entry = saved[index];
                          return Padding(
                            padding: const EdgeInsets.only(bottom: 8),
                            child: _pickRow(
                              context,
                              key: ValueKey('notebook-saved-${entry.id}'),
                              icon: Icons.menu_book_outlined,
                              title: l.localizedPlaceholder(
                                entry.name,
                                I18nKeys.ui_notebook_untitled,
                              ),
                              subtitle:
                                  '${_dateLabel(entry.updatedAt)} · '
                                  '${l.t(I18nKeys.ui_notebook_cells, {'n': '${entry.document.cells.length}'})}',
                              onTap: () => Navigator.of(context).pop(entry),
                              trailing: IconButton(
                                tooltip: l.t(I18nKeys.ui_delete),
                                icon: const Icon(
                                  Icons.delete_outline_rounded,
                                  size: 19,
                                ),
                                onPressed: () async {
                                  _workspace.clearSavedReference(entry.id);
                                  await store.delete(entry.id);
                                  if (!mounted || !context.mounted) return;
                                  setDialogState(() {});
                                },
                              ),
                            ),
                          );
                        },
                      ),
                    ),
            ),
            actions: [
              TextButton(
                onPressed: () => Navigator.of(context).pop(),
                child: Text(l.t(I18nKeys.ui_cancel)),
              ),
            ],
          );
        },
      ),
    );
    if (selected == null || !mounted) return;
    if (!await _confirmReplace() || !mounted) return;
    _workspace.replaceDocument(
      selected.document,
      changeSaved: true,
      savedId: selected.id,
      savedName: selected.name,
    );
  }

  String _dateLabel(DateTime time) {
    String two(int value) => value.toString().padLeft(2, '0');
    return '${time.year}-${two(time.month)}-${two(time.day)} '
        '${two(time.hour)}:${two(time.minute)}';
  }

  String _exportName() {
    final raw = widget.l10n
        .localizedPlaceholder(_workspace.savedName, I18nKeys.ui_notebook_untitled)
        .trim();
    final cleaned = raw.replaceAll(RegExp(r'[\\/:*?"<>|]'), '_').trim();
    return cleaned.isEmpty ? 'notebook' : cleaned;
  }

  Future<String?> _saveExport({
    required String fileName,
    required String mimeType,
    required Uint8List bytes,
    required XTypeGroup typeGroup,
  }) => saveNotebookExportFile(
    fileName: fileName,
    mimeType: mimeType,
    bytes: bytes,
    typeGroup: typeGroup,
  );

  void _showExported(String message, String path) {
    if (!mounted) return;
    ScaffoldMessenger.of(context)
        .showSnackBar(SnackBar(content: Text('$message\n$path')));
  }

  void _showExportFailed() {
    if (!mounted) return;
    ScaffoldMessenger.of(context).showSnackBar(
      SnackBar(content: Text(widget.l10n.t(I18nKeys.ui_notebook_export_failed))),
    );
  }

  Future<void> _exportJson() async {
    final store = _workspace.store;
    if (store == null) return;
    final l = widget.l10n;
    try {
      final name = _exportName();
      final bytes = Uint8List.fromList(
        utf8.encode(store.export(_controller.document)),
      );
      final saved = await _saveExport(
        fileName: '$name.json',
        mimeType: 'application/json',
        bytes: bytes,
        typeGroup: const XTypeGroup(
          label: 'Infinit notebook',
          extensions: ['json', 'infinitnb'],
        ),
      );
      if (saved == null) return;
      _showExported(l.t(I18nKeys.ui_notebook_exported), saved);
    } catch (_) {
      _showExportFailed();
    }
  }

  Future<void> _exportMarkdown() async {
    final l = widget.l10n;
    try {
      final name = _exportName();
      final markdown = notebookToMarkdown(_controller.document, title: name);
      final bytes = Uint8List.fromList(utf8.encode(markdown));
      final saved = await _saveExport(
        fileName: '$name.md',
        mimeType: 'text/markdown',
        bytes: bytes,
        typeGroup: const XTypeGroup(
          label: 'Markdown',
          extensions: ['md', 'markdown'],
        ),
      );
      if (saved == null) return;
      _showExported(l.t(I18nKeys.ui_notebook_exported), saved);
    } catch (_) {
      _showExportFailed();
    }
  }

  Future<void> _exportLatex() async {
    final l = widget.l10n;
    try {
      final name = _exportName();
      final latex = notebookToLatex(
        _controller.document,
        title: name,
        rightToLeft: l.isRtl,
      );
      final bytes = Uint8List.fromList(utf8.encode(latex));
      final saved = await _saveExport(
        fileName: '$name.tex',
        mimeType: 'application/x-tex',
        bytes: bytes,
        typeGroup: const XTypeGroup(label: 'LaTeX', extensions: ['tex']),
      );
      if (saved == null) return;
      _showExported(l.t(I18nKeys.ui_notebook_exported), saved);
    } catch (_) {
      _showExportFailed();
    }
  }

  Future<void> _exportHtml() async {
    final l = widget.l10n;
    try {
      final name = _exportName();
      final html = notebookToHtml(
        _controller.document,
        title: name,
        language: l.code,
        rightToLeft: l.isRtl,
      );
      final bytes = Uint8List.fromList(utf8.encode(html));
      final saved = await _saveExport(
        fileName: '$name.html',
        mimeType: 'text/html',
        bytes: bytes,
        typeGroup: const XTypeGroup(label: 'HTML', extensions: ['html', 'htm']),
      );
      if (saved == null) return;
      _showExported(l.t(I18nKeys.ui_notebook_html_exported), saved);
    } catch (_) {
      _showExportFailed();
    }
  }

  Future<void> _importJson() async {
    final store = _workspace.store;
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
      _workspace.replaceDocument(
        document,
        changeSaved: true,
        savedName: _fileStem(file.name),
      );
    } catch (_) {
      if (!mounted) return;
      ScaffoldMessenger.of(
        context,
      ).showSnackBar(SnackBar(content: Text(l.t(I18nKeys.ui_notebook_import_failed))));
    }
  }

  static String _fileStem(String name) {
    final dot = name.lastIndexOf('.');
    return dot > 0 ? name.substring(0, dot) : name;
  }

  void _toggleInspector() {
    if (MediaQuery.sizeOf(context).width >= 1040) {
      setState(() => _railOpen = !_railOpen);
      return;
    }
    unawaited(_showVariables());
  }

  Future<void> _showVariables() async {
    final l = widget.l10n;
    final definitions = _controller.definitions;
    await showDialog<void>(
      context: context,
      builder: (context) => AlertDialog(
        title: Text(l.t(I18nKeys.ui_notebook_variables)),
        content: SizedBox(
          width: 460,
          child: definitions.isEmpty
              ? Text(l.t(I18nKeys.ui_notebook_no_variables))
              : ConstrainedBox(
                  constraints: const BoxConstraints(maxHeight: 380),
                  child: ListView.builder(
                    shrinkWrap: true,
                    itemCount: definitions.length,
                    itemBuilder: (context, index) {
                      final definition = definitions[index];
                      final cell = _controller.byId(definition.cellId);
                      final count = cell?.executionCount;
                      return Padding(
                        padding: const EdgeInsets.only(bottom: 8),
                        child: _pickRow(
                          context,
                          key: ValueKey('notebook-variable-$index'),
                          icon: definition.kind == DefinitionKind.function
                              ? Icons.functions_rounded
                              : Icons.data_object_rounded,
                          titleWidget: MathText(
                            definition.display,
                            interactive: false,
                            style: Theme.of(context).textTheme.bodyMedium
                                ?.copyWith(fontWeight: FontWeight.w600),
                          ),
                          subtitle: count == null
                              ? l.t(I18nKeys.ui_notebook_defined, {
                                  'definition': definition.display,
                                })
                              : l.t(I18nKeys.ui_notebook_defined_in, {'n': '$count'}),
                          onTap: () {
                            Navigator.of(context).pop();
                            _controller.requestFocus(definition.cellId);
                          },
                        ),
                      );
                    },
                  ),
                ),
        ),
        actions: [
          TextButton(
            onPressed: () => Navigator.of(context).pop(),
            child: Text(l.t(I18nKeys.ui_close)),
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
      builder: (context) {
        final c = context.colors;
        return AlertDialog(
          title: Text(l.t(I18nKeys.ui_notebook_history)),
          content: SizedBox(
            width: 500,
            child: history.isEmpty
                ? Text(l.t(I18nKeys.ui_notebook_history_empty))
                : ConstrainedBox(
                    constraints: const BoxConstraints(maxHeight: 420),
                    child: ListView.builder(
                      shrinkWrap: true,
                      itemCount: history.length,
                      itemBuilder: (context, index) {
                        final entry = history[index];
                        final result = entry.result;
                        final answer = result == null
                            ? l.t(I18nKeys.ui_notebook_defined, {
                                'definition': entry.source,
                              })
                            : (result.resultExpr.isNotEmpty
                                  ? result.resultExpr
                                  : result.finiteSolutions.join(', '));
                        final insertable =
                            result != null &&
                            result.actionExpression.isNotEmpty;
                        final mono = Theme.of(context).textTheme.bodySmall
                            ?.copyWith(
                              fontFamily: 'DejaVu Sans Mono',
                              fontFamilyFallback: const [
                                'monospace',
                                'Vazirmatn',
                              ],
                            );
                        return Padding(
                          padding: const EdgeInsets.only(bottom: 8),
                          child: _pickRow(
                            context,
                            key: ValueKey(
                              'notebook-history-${entry.executionCount}',
                            ),
                            icon: Icons.history_rounded,
                            titleWidget: Column(
                              crossAxisAlignment: CrossAxisAlignment.start,
                              children: [
                                Row(
                                  children: [
                                    _outputBadge(
                                      context,
                                      'Out[${entry.executionCount}]',
                                    ),
                                    const Spacer(),
                                    if (insertable)
                                      TextButton(
                                        onPressed: () =>
                                            Navigator.of(context)
                                                .pop(entry.executionCount),
                                        style: TextButton.styleFrom(
                                          minimumSize: const Size(0, 32),
                                          padding: const EdgeInsets.symmetric(
                                            horizontal: 10,
                                          ),
                                          tapTargetSize:
                                              MaterialTapTargetSize.shrinkWrap,
                                        ),
                                        child: Text(
                                          l.t(I18nKeys.ui_notebook_insert_out),
                                        ),
                                      ),
                                  ],
                                ),
                                const SizedBox(height: 4),
                                Text(
                                  entry.source,
                                  maxLines: 2,
                                  overflow: TextOverflow.ellipsis,
                                  textDirection: TextDirection.ltr,
                                  style: mono,
                                ),
                                if (answer.isNotEmpty) ...[
                                  const SizedBox(height: 2),
                                  Text(
                                    answer,
                                    maxLines: 1,
                                    overflow: TextOverflow.ellipsis,
                                    style: Theme.of(context).textTheme.bodySmall
                                        ?.copyWith(color: c.muted),
                                  ),
                                ],
                              ],
                            ),
                            onTap: insertable
                                ? () =>
                                      Navigator.of(context)
                                          .pop(entry.executionCount)
                                : null,
                          ),
                        );
                      },
                    ),
                  ),
          ),
          actions: [
            TextButton(
              onPressed: () => Navigator.of(context).pop(),
              child: Text(l.t(I18nKeys.ui_close)),
            ),
          ],
        );
      },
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
      case _NotebookAction.templates:
        unawaited(_showTemplates());
      case _NotebookAction.import:
        unawaited(_importJson());
      case _NotebookAction.export:
        unawaited(_exportJson());
      case _NotebookAction.exportMarkdown:
        unawaited(_exportMarkdown());
      case _NotebookAction.exportLatex:
        unawaited(_exportLatex());
      case _NotebookAction.exportHtml:
        unawaited(_exportHtml());
      case _NotebookAction.scan:
        widget.onScan?.call();
      case _NotebookAction.handwrite:
        widget.onHandwrite?.call();
      case _NotebookAction.markdown:
        _controller.addCell(kind: NotebookCellKind.markdown);
      case _NotebookAction.restart:
        if (!_controller.busy) unawaited(_restart());
      case _NotebookAction.undo:
        if (_controller.hasUndo) _controller.undo();
      case _NotebookAction.clearOutputs:
        _controller.clearOutputs();
      case _NotebookAction.history:
        unawaited(_showHistory());
    }
  }

  @override
  Widget build(BuildContext context) {
    final l = widget.l10n;
    return AnimatedBuilder(
      animation: _workspace,
      builder: (context, _) {
        final width = MediaQuery.sizeOf(context).width;
        final gutter = OdeBreakpoints.horizontalGutter(width);
        final narrow = width < 560;
        final wide = width >= 1040;
        final textScale = MediaQuery.textScalerOf(context).scale(1);
        final toolbarHeight = 56 + (textScale - 1).clamp(0.0, 1.0) * 28;
        final cells = _controller.cells;
        return CustomScrollView(
          key: widget.scrollKey,
          controller: _scroll,
          keyboardDismissBehavior: ScrollViewKeyboardDismissBehavior.onDrag,
          slivers: [
            SliverPadding(
              padding: EdgeInsetsDirectional.fromSTEB(gutter, 20, gutter, 0),
              sliver: SliverToBoxAdapter(
                child: PageTitle(
                  icon: Icons.menu_book_outlined,
                  title: l.t(I18nKeys.ui_notebook),
                  subtitle: l.localizedPlaceholder(
                    _workspace.savedName,
                    I18nKeys.ui_notebook_untitled,
                  ),
                  compactSubtitle: true,
                ),
              ),
            ),
            SliverPersistentHeader(
              pinned: true,
              delegate: _NotebookToolbarHeader(
                height: toolbarHeight,
                horizontalPadding: gutter,
                child: _toolbar(l, narrow),
              ),
            ),
            if (_controller.definitions.isNotEmpty)
              SliverPadding(
                padding: EdgeInsetsDirectional.fromSTEB(gutter, 4, gutter, 0),
                sliver: SliverToBoxAdapter(
                  child: _SessionStrip(
                    l10n: l,
                    definitions: _controller.definitions,
                    onInspect: _toggleInspector,
                  ),
                ),
              ),
            const SliverToBoxAdapter(child: SizedBox(height: 2)),
            if (wide && _railOpen)
              SliverPadding(
                padding: EdgeInsetsDirectional.fromSTEB(gutter, 0, gutter, 0),
                sliver: SliverToBoxAdapter(
                  child: Row(
                    crossAxisAlignment: CrossAxisAlignment.start,
                    children: [
                      Expanded(child: _cellsColumn(l)),
                      const SizedBox(width: 16),
                      SizedBox(
                        width: OdeBreakpoints.inspectorWidth(width),
                        child: _InspectorRail(
                          l10n: l,
                          controller: _controller,
                          onClose: () => setState(() => _railOpen = false),
                        ),
                      ),
                    ],
                  ),
                ),
              )
            else
              SliverPadding(
                padding: EdgeInsetsDirectional.fromSTEB(gutter, 0, gutter, 0),
                sliver: SliverList(
                  delegate: SliverChildBuilderDelegate(
                    (context, index) {
                      if (index == cells.length) {
                        return Align(
                          alignment: AlignmentDirectional.centerStart,
                          child: OutlinedButton.icon(
                            onPressed: () => _controller.addCell(),
                            style: _compactOutlined,
                            icon: const Icon(Icons.add_rounded, size: 17),
                            label: Text(l.t(I18nKeys.ui_notebook_add_cell)),
                          ),
                        );
                      }
                      final cell = cells[index];
                      return Padding(
                        key: ValueKey(cell.id),
                        padding: const EdgeInsets.only(bottom: 12),
                        child: NotebookCellCard(
                          controller: _controller,
                          cell: cell,
                          l10n: l,
                          canDelete: cells.length > 1,
                          onDelete: () => _delete(cell),
                        ),
                      );
                    },
                    findChildIndexCallback: (key) {
                      if (key is! ValueKey<String>) return null;
                      final index = cells.indexWhere(
                        (cell) => cell.id == key.value,
                      );
                      return index < 0 ? null : index;
                    },
                    childCount: cells.length + 1,
                  ),
                ),
              ),
            const SliverToBoxAdapter(child: SizedBox(height: 48)),
          ],
        );
      },
    );
  }

  Widget _toolbar(L10n l, bool narrow) {
    final count = _controller.definitions.length;
    final c = context.colors;
    return Row(
      mainAxisSize: MainAxisSize.min,
      children: [
        FilledButton.icon(
          key: const ValueKey('notebook-run-all'),
          onPressed: _controller.canRun ? _controller.runAll : null,
          style: _compactFilled,
          icon: const Icon(Icons.play_arrow_rounded, size: 17),
          label: Text(l.t(I18nKeys.ui_notebook_run_all)),
        ),
        if (_controller.hasStaleCells)
          if (narrow)
            _toolIcon(
              Icons.update_rounded,
              l.t(I18nKeys.ui_notebook_run_stale_cells),
              _controller.canRun
                  ? () => unawaited(_controller.runStaleCells())
                  : null,
            )
          else
            TextButton.icon(
              onPressed: _controller.canRun
                  ? () => unawaited(_controller.runStaleCells())
                  : null,
              style: _compactText,
              icon: const Icon(Icons.update_rounded, size: 17),
              label: Text(l.t(I18nKeys.ui_notebook_run_stale_cells)),
            ),
        const SizedBox(width: 4),
        if (narrow) ...[
          _toolIcon(
            Icons.add_rounded,
            l.t(I18nKeys.ui_notebook_add_cell),
            () => _controller.addCell(),
          ),
          _toolIcon(
            Icons.notes_rounded,
            l.t(I18nKeys.ui_notebook_add_markdown),
            () => _controller.addCell(kind: NotebookCellKind.markdown),
          ),
        ] else
          Container(
            decoration: BoxDecoration(
              color: c.cardAlt,
              borderRadius: BorderRadius.circular(OdeRadius.md),
              border: Border.all(color: c.line, width: OdeBorder.hairline),
            ),
            clipBehavior: Clip.antiAlias,
            child: Row(
              mainAxisSize: MainAxisSize.min,
              children: [
                _toolbarAddButton(
                  key: const ValueKey('notebook-add-math'),
                  icon: Icons.add_rounded,
                  label: l.t(I18nKeys.ui_notebook_math),
                  onTap: () => _controller.addCell(),
                ),
                Container(width: 1, height: 22, color: c.line),
                _toolbarAddButton(
                  key: const ValueKey('notebook-add-note'),
                  icon: Icons.notes_rounded,
                  label: l.t(I18nKeys.ui_notebook_note),
                  onTap: () =>
                      _controller.addCell(kind: NotebookCellKind.markdown),
                ),
              ],
            ),
          ),
        const SizedBox(width: 6),
        _variablesPill(context, l, narrow: narrow, count: count),
        if (_workspace.store != null)
          _toolIcon(
            Icons.folder_open_rounded,
            l.t(I18nKeys.ui_notebook_open),
            () => unawaited(_openSaved()),
            key: const ValueKey('notebook-open'),
          ),
        PopupMenuButton<_NotebookAction>(
          tooltip: l.t(I18nKeys.ui_notebook_file),
          onSelected: _onAction,
          icon: const Icon(Icons.folder_outlined, size: 20),
          padding: const EdgeInsets.all(12),
          itemBuilder: (context) => [
            if (_workspace.store != null) ...[
              PopupMenuItem(
                value: _NotebookAction.save,
                child: _menuRow(Icons.save_outlined, l.t(I18nKeys.ui_notebook_save)),
              ),
              PopupMenuItem(
                value: _NotebookAction.saveAs,
                child: _menuRow(
                  Icons.save_as_outlined,
                  l.t(I18nKeys.ui_notebook_save_as),
                ),
              ),
              PopupMenuItem(
                value: _NotebookAction.open,
                child: _menuRow(
                  Icons.folder_open_rounded,
                  l.t(I18nKeys.ui_notebook_open),
                ),
              ),
              PopupMenuItem(
                value: _NotebookAction.newNotebook,
                child: _menuRow(
                  Icons.note_add_outlined,
                  l.t(I18nKeys.ui_notebook_new),
                ),
              ),
              const PopupMenuDivider(),
              PopupMenuItem(
                value: _NotebookAction.import,
                child: _menuRow(
                  Icons.file_upload_outlined,
                  l.t(I18nKeys.ui_notebook_import),
                ),
              ),
              PopupMenuItem(
                value: _NotebookAction.export,
                child: _menuRow(
                  Icons.file_download_outlined,
                  l.t(I18nKeys.ui_notebook_export),
                ),
              ),
            ],
            PopupMenuItem(
              value: _NotebookAction.templates,
              child: _menuRow(
                Icons.dashboard_customize_outlined,
                l.t(I18nKeys.ui_notebook_templates),
              ),
            ),
            PopupMenuItem(
              value: _NotebookAction.exportMarkdown,
              child: _menuRow(
                Icons.description_outlined,
                l.t(I18nKeys.ui_notebook_export_markdown),
              ),
            ),
            PopupMenuItem(
              value: _NotebookAction.exportLatex,
              child: _menuRow(
                Icons.code_rounded,
                l.t(I18nKeys.ui_notebook_export_latex),
              ),
            ),
            PopupMenuItem(
              value: _NotebookAction.exportHtml,
              child: _menuRow(
                Icons.html_rounded,
                l.t(I18nKeys.ui_notebook_export_html),
              ),
            ),
          ],
        ),
        PopupMenuButton<_NotebookAction>(
          key: const ValueKey('notebook-overflow'),
          tooltip: l.t(I18nKeys.ui_notebook_more),
          onSelected: _onAction,
          icon: const Icon(Icons.more_horiz_rounded, size: 21),
          padding: const EdgeInsets.all(12),
          itemBuilder: (context) => [
            if (widget.onScan != null)
              PopupMenuItem(
                value: _NotebookAction.scan,
                child: _menuRow(
                  Icons.document_scanner_outlined,
                  l.t(I18nKeys.ui_action_scan),
                ),
              ),
            if (widget.onHandwrite != null)
              PopupMenuItem(
                value: _NotebookAction.handwrite,
                child: _menuRow(
                  Icons.draw_outlined,
                  l.t(I18nKeys.ui_action_handwrite),
                ),
              ),
            if (widget.onScan != null || widget.onHandwrite != null)
              const PopupMenuDivider(),
            PopupMenuItem(
              value: _NotebookAction.markdown,
              child: _menuRow(
                Icons.notes_rounded,
                l.t(I18nKeys.ui_notebook_add_markdown),
              ),
            ),
            PopupMenuItem(
              value: _NotebookAction.restart,
              enabled: !_controller.busy,
              child: _menuRow(
                Icons.restart_alt_rounded,
                l.t(I18nKeys.ui_notebook_restart),
              ),
            ),
            PopupMenuItem(
              value: _NotebookAction.undo,
              enabled: _controller.hasUndo,
              child: _menuRow(Icons.undo_rounded, l.t(I18nKeys.ui_notebook_undo)),
            ),
            const PopupMenuDivider(),
            PopupMenuItem(
              value: _NotebookAction.clearOutputs,
              child: _menuRow(
                Icons.layers_clear_outlined,
                l.t(I18nKeys.ui_notebook_clear_outputs),
              ),
            ),
            PopupMenuItem(
              value: _NotebookAction.history,
              child: _menuRow(
                Icons.history_rounded,
                l.t(I18nKeys.ui_notebook_history),
              ),
            ),
          ],
        ),
      ],
    );
  }

  Widget _toolbarAddButton({
    required Key key,
    required IconData icon,
    required String label,
    required VoidCallback onTap,
  }) {
    return OdeTapSurface(
      tapKey: key,
      onTap: onTap,
      borderRadius: BorderRadius.circular(OdeRadius.sm),
      hoverColor: context.colors.accent.withValues(alpha: 0.08),
      childBuilder: (context, hovered, focused) {
        final c = context.colors;
        final active = hovered || focused;
        return Container(
          constraints: const BoxConstraints(minHeight: 36),
          padding: const EdgeInsets.symmetric(horizontal: 10),
          child: Row(
            mainAxisSize: MainAxisSize.min,
            children: [
              Icon(icon, size: 17, color: active ? c.accent : c.muted),
              const SizedBox(width: 4),
              Text(
                label,
                style: TextStyle(
                  fontFamily: 'Vazirmatn',
                  fontSize: OdeType.label,
                  fontWeight: FontWeight.w600,
                  color: active ? c.accent : c.text,
                ),
              ),
            ],
          ),
        );
      },
    );
  }

  Widget _variablesPill(
    BuildContext context,
    L10n l, {
    required bool narrow,
    required int count,
  }) {
    final c = context.colors;
    if (narrow) {
      return IconButton(
        key: const ValueKey('notebook-variables'),
        tooltip: l.t(I18nKeys.ui_notebook_variables),
        onPressed: _toggleInspector,
        constraints: const BoxConstraints.tightFor(width: 48, height: 48),
        padding: EdgeInsets.zero,
        icon: Stack(
          clipBehavior: Clip.none,
          children: [
            const Icon(Icons.data_object_rounded, size: 19),
            if (count > 0)
              PositionedDirectional(
                top: -5,
                end: -8,
                child: Container(
                  constraints: const BoxConstraints(minWidth: 15),
                  padding: const EdgeInsets.symmetric(horizontal: 4, vertical: 1),
                  decoration: BoxDecoration(
                    color: c.accentSoft,
                    borderRadius: BorderRadius.circular(OdeRadius.pill),
                    border: Border.all(color: c.line, width: OdeBorder.hairline),
                  ),
                  child: Text(
                    l.n(count),
                    textAlign: TextAlign.center,
                    style: TextStyle(
                      fontFamily: 'Vazirmatn',
                      fontSize: OdeType.micro,
                      fontWeight: FontWeight.w700,
                      color: c.accent,
                      height: 1.1,
                    ),
                  ),
                ),
              ),
          ],
        ),
      );
    }
    return Tooltip(
      message: l.t(I18nKeys.ui_notebook_variables),
      child: OdeTapSurface(
        tapKey: const ValueKey('notebook-variables'),
        onTap: _toggleInspector,
        borderRadius: BorderRadius.circular(OdeRadius.pill),
        hoverColor: c.accent.withValues(alpha: 0.08),
        color: c.cardAlt,
        childBuilder: (context, hovered, focused) {
          final active = hovered || focused;
          return Container(
            constraints: BoxConstraints(
              minHeight: narrow ? 40 : 36,
              minWidth: narrow ? 40 : 0,
            ),
            padding: EdgeInsets.symmetric(
              horizontal: narrow ? 8 : 11,
              vertical: 6,
            ),
            decoration: BoxDecoration(
              borderRadius: BorderRadius.circular(OdeRadius.pill),
              border: Border.all(
                color: active ? c.accent.withValues(alpha: 0.5) : c.line,
                width: OdeBorder.hairline,
              ),
            ),
            child: Row(
              mainAxisSize: MainAxisSize.min,
              children: [
                Icon(
                  Icons.data_object_rounded,
                  size: 17,
                  color: active ? c.accent : c.muted,
                ),
                if (!narrow) ...[
                  const SizedBox(width: 6),
                  Text(
                    l.t(I18nKeys.ui_notebook_variables),
                    style: TextStyle(
                      fontFamily: 'Vazirmatn',
                      fontSize: OdeType.label,
                      fontWeight: FontWeight.w600,
                      color: active ? c.accent : c.text,
                    ),
                  ),
                ],
                if (count > 0) ...[
                  const SizedBox(width: 6),
                  Container(
                    constraints: const BoxConstraints(minWidth: 18),
                    padding: const EdgeInsets.symmetric(
                      horizontal: 5,
                      vertical: 1,
                    ),
                    decoration: BoxDecoration(
                      color: active ? c.accent : c.accentSoft,
                      borderRadius: BorderRadius.circular(OdeRadius.pill),
                    ),
                    child: Text(
                      l.n(count),
                      textAlign: TextAlign.center,
                      style: TextStyle(
                        fontFamily: 'Vazirmatn',
                        fontSize: OdeType.micro,
                        fontWeight: FontWeight.w700,
                        color: active ? c.background : c.accent,
                      ),
                    ),
                  ),
                ],
              ],
            ),
          );
        },
      ),
    );
  }

  /// Non-virtualized cells inside the wide inspector rail fallback.
  Widget _cellsColumn(L10n l) {
    return Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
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
        Align(
          alignment: AlignmentDirectional.centerStart,
          child: OutlinedButton.icon(
            onPressed: () => _controller.addCell(),
            style: _compactOutlined,
            icon: const Icon(Icons.add_rounded, size: 17),
            label: Text(l.t(I18nKeys.ui_notebook_add_cell)),
          ),
        ),
      ],
    );
  }

  static final ButtonStyle _compactFilled = FilledButton.styleFrom(
    minimumSize: const Size(0, 36),
    padding: const EdgeInsets.symmetric(horizontal: 12),
    tapTargetSize: MaterialTapTargetSize.padded,
    textStyle: const TextStyle(
      fontFamily: 'Vazirmatn',
      fontSize: OdeType.label,
      fontWeight: FontWeight.w700,
    ),
  );

  static final ButtonStyle _compactOutlined = OutlinedButton.styleFrom(
    minimumSize: const Size(0, 36),
    padding: const EdgeInsets.symmetric(horizontal: 12),
    tapTargetSize: MaterialTapTargetSize.padded,
    textStyle: const TextStyle(
      fontFamily: 'Vazirmatn',
      fontSize: OdeType.label,
      fontWeight: FontWeight.w600,
    ),
  );

  static final ButtonStyle _compactText = TextButton.styleFrom(
    minimumSize: const Size(0, 36),
    padding: const EdgeInsets.symmetric(horizontal: 4),
    tapTargetSize: MaterialTapTargetSize.padded,
    textStyle: const TextStyle(
      fontFamily: 'Vazirmatn',
      fontSize: OdeType.caption,
      fontWeight: FontWeight.w600,
    ),
  );

  static Widget _toolIcon(
    IconData icon,
    String tooltip,
    VoidCallback? onTap, {
    Key? key,
  }) {
    return IconButton(
      key: key,
      tooltip: tooltip,
      onPressed: onTap,
      icon: Icon(icon, size: 19),
      constraints: const BoxConstraints.tightFor(width: 48, height: 48),
      padding: EdgeInsets.zero,
    );
  }

  static Widget _menuRow(IconData icon, String label) {
    return Row(
      mainAxisSize: MainAxisSize.min,
      children: [
        Icon(icon, size: 18),
        const SizedBox(width: 10),
        Flexible(child: Text(label)),
      ],
    );
  }

  /// A polished dialog row: tonal surface, tinted icon badge and optional
  /// trailing control. The whole row is one keyboard/touch target.
  static Widget _pickRow(
    BuildContext context, {
    Key? key,
    required IconData icon,
    String? title,
    Widget? titleWidget,
    String? subtitle,
    VoidCallback? onTap,
    Widget? trailing,
  }) {
    final c = context.colors;
    final theme = Theme.of(context).textTheme;
    return OdeTapSurface(
      key: key,
      onTap: onTap,
      borderRadius: BorderRadius.circular(OdeRadius.md),
      color: c.cardAlt,
      hoverColor: c.accent.withValues(alpha: 0.06),
      childBuilder: (context, hovered, focused) {
        final active = hovered || focused;
        return Container(
          padding: const EdgeInsetsDirectional.fromSTEB(10, 10, 8, 10),
          decoration: BoxDecoration(
            borderRadius: BorderRadius.circular(OdeRadius.md),
            border: Border.all(
              color: active ? c.accent.withValues(alpha: 0.45) : c.line,
              width: OdeBorder.hairline,
            ),
          ),
          child: Row(
            children: [
              Container(
                width: 34,
                height: 34,
                decoration: BoxDecoration(
                  color: active ? c.accentSoft : c.card,
                  borderRadius: BorderRadius.circular(10),
                  border: Border.all(color: c.line),
                ),
                child: Icon(icon, size: 18, color: c.accent),
              ),
              const SizedBox(width: 11),
              Expanded(
                child: Column(
                  crossAxisAlignment: CrossAxisAlignment.start,
                  mainAxisSize: MainAxisSize.min,
                  children: [
                    if (titleWidget != null)
                      titleWidget
                    else
                      Text(
                        title ?? '',
                        style: theme.bodyMedium?.copyWith(
                          fontWeight: FontWeight.w600,
                        ),
                      ),
                    if (subtitle != null && subtitle.isNotEmpty) ...[
                      const SizedBox(height: 2),
                      Text(
                        subtitle,
                        maxLines: 2,
                        overflow: TextOverflow.ellipsis,
                        style: theme.bodySmall?.copyWith(color: c.muted),
                      ),
                    ],
                  ],
                ),
              ),
              if (trailing != null)
                trailing
              else
                Icon(
                  Icons.chevron_right_rounded,
                  size: 18,
                  color: active ? c.accent : c.muted,
                ),
            ],
          ),
        );
      },
    );
  }

  static Widget _outputBadge(BuildContext context, String text) {
    final c = context.colors;
    return Container(
      padding: const EdgeInsets.symmetric(horizontal: 8, vertical: 3),
      decoration: BoxDecoration(
        color: c.card,
        borderRadius: BorderRadius.circular(6),
        border: Border.all(color: c.line),
      ),
      child: Text(
        text,
        textDirection: TextDirection.ltr,
        style: const TextStyle(
          fontFamily: 'DejaVu Sans Mono',
          fontFamilyFallback: ['monospace', 'Vazirmatn'],
          fontSize: OdeType.caption,
          fontWeight: FontWeight.w600,
        ),
      ),
    );
  }
}

class _NotebookToolbarHeader extends SliverPersistentHeaderDelegate {
  const _NotebookToolbarHeader({
    required this.height,
    required this.horizontalPadding,
    required this.child,
  });

  final double height;
  final double horizontalPadding;
  final Widget child;

  @override
  double get minExtent => height;

  @override
  double get maxExtent => height;

  @override
  Widget build(
    BuildContext context,
    double shrinkOffset,
    bool overlapsContent,
  ) {
    final c = context.colors;
    return DecoratedBox(
      decoration: BoxDecoration(
        color: c.backgroundAlt,
        border: Border(
          bottom: BorderSide(color: c.line, width: OdeBorder.hairline),
        ),
      ),
      child: SizedBox(
        height: height,
        child: Align(
          alignment: AlignmentDirectional.centerStart,
          child: SingleChildScrollView(
            scrollDirection: Axis.horizontal,
            padding: EdgeInsets.symmetric(horizontal: horizontalPadding),
            child: Center(child: child),
          ),
        ),
      ),
    );
  }

  @override
  bool shouldRebuild(covariant _NotebookToolbarHeader oldDelegate) => true;
}

class _InspectorRail extends StatelessWidget {
  const _InspectorRail({
    required this.l10n,
    required this.controller,
    required this.onClose,
  });

  final L10n l10n;
  final NotebookController controller;
  final VoidCallback onClose;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final theme = Theme.of(context);
    final definitions = controller.definitions;
    final history = controller.session.history.reversed.toList();
    final mono = theme.textTheme.bodySmall?.copyWith(
      fontFamily: 'DejaVu Sans Mono',
      fontFamilyFallback: const ['monospace', 'Vazirmatn'],
    );
    return Container(
      decoration: BoxDecoration(
        color: c.cardAlt,
        borderRadius: BorderRadius.circular(OdeRadius.md),
        border: Border.all(color: c.line, width: OdeBorder.hairline),
      ),
      clipBehavior: Clip.antiAlias,
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.stretch,
        children: [
          Padding(
            padding: const EdgeInsetsDirectional.fromSTEB(12, 8, 4, 8),
            child: Row(
              children: [
                Container(
                  width: 30,
                  height: 30,
                  decoration: BoxDecoration(
                    color: c.accentSoft,
                    borderRadius: BorderRadius.circular(9),
                  ),
                  child: Icon(
                    Icons.data_object_rounded,
                    size: 16,
                    color: c.accent,
                  ),
                ),
                const SizedBox(width: 9),
                Expanded(
                  child: Text(
                    l10n.t(I18nKeys.ui_notebook_variables),
                    style: theme.textTheme.titleSmall?.copyWith(
                      fontWeight: FontWeight.w700,
                    ),
                  ),
                ),
                if (definitions.isNotEmpty)
                  Container(
                    padding: const EdgeInsets.symmetric(
                      horizontal: 7,
                      vertical: 2,
                    ),
                    decoration: BoxDecoration(
                      color: c.accentSoft,
                      borderRadius: BorderRadius.circular(OdeRadius.pill),
                    ),
                    child: Text(
                      l10n.n(definitions.length),
                      style: theme.textTheme.bodySmall?.copyWith(
                        fontSize: OdeType.micro,
                        fontWeight: FontWeight.w700,
                        color: c.accent,
                      ),
                    ),
                  ),
                IconButton(
                  tooltip: l10n.t(I18nKeys.ui_close),
                  onPressed: onClose,
                  icon: const Icon(Icons.close_rounded, size: 18),
                  constraints: const BoxConstraints.tightFor(
                    width: 44,
                    height: 44,
                  ),
                  padding: EdgeInsets.zero,
                ),
              ],
            ),
          ),
          Divider(height: 1, color: c.line),
          if (definitions.isEmpty)
            Padding(
              padding: const EdgeInsets.all(12),
              child: Text(
                l10n.t(I18nKeys.ui_notebook_no_variables),
                style: theme.textTheme.bodySmall?.copyWith(color: c.muted),
              ),
            )
          else
            for (final definition in definitions)
              OdeTapSurface(
                onTap: () => controller.requestFocus(definition.cellId),
                borderRadius: BorderRadius.circular(OdeRadius.sm),
                hoverColor: c.accent.withValues(alpha: 0.06),
                childBuilder: (context, hovered, focused) {
                  final active = hovered || focused;
                  return Padding(
                    padding: const EdgeInsets.symmetric(
                      horizontal: 12,
                      vertical: 7,
                    ),
                    child: Row(
                      children: [
                        Icon(
                          definition.kind == DefinitionKind.function
                              ? Icons.functions_rounded
                              : Icons.data_object_rounded,
                          size: 17,
                          color: active ? c.accent : c.muted,
                        ),
                        const SizedBox(width: 8),
                        Expanded(
                          child: MathText(
                            definition.display,
                            interactive: false,
                            style: theme.textTheme.bodySmall?.copyWith(
                              fontWeight: FontWeight.w600,
                              color: active ? c.accent : c.text,
                            ),
                          ),
                        ),
                        Icon(
                          Icons.chevron_right_rounded,
                          size: 16,
                          color: c.muted,
                        ),
                      ],
                    ),
                  );
                },
              ),
          Divider(height: 1, color: c.line),
          Padding(
            padding: const EdgeInsets.fromLTRB(12, 10, 12, 4),
            child: Row(
              children: [
                Icon(Icons.history_rounded, size: 16, color: c.accent),
                const SizedBox(width: 8),
                Expanded(
                  child: Text(
                    l10n.t(I18nKeys.ui_notebook_history),
                    style: theme.textTheme.titleSmall?.copyWith(
                      fontWeight: FontWeight.w700,
                    ),
                  ),
                ),
              ],
            ),
          ),
          if (history.isEmpty)
            Padding(
              padding: const EdgeInsets.fromLTRB(12, 0, 12, 12),
              child: Text(
                l10n.t(I18nKeys.ui_notebook_history_empty),
                style: theme.textTheme.bodySmall?.copyWith(color: c.muted),
              ),
            )
          else
            for (final entry in history.take(20))
              Padding(
                padding: const EdgeInsets.symmetric(
                  horizontal: 12,
                  vertical: 4,
                ),
                child: Row(
                  children: [
                    Text(
                      'Out[${entry.executionCount}]',
                      textDirection: TextDirection.ltr,
                      style: mono,
                    ),
                    const SizedBox(width: 8),
                    Expanded(
                      child: Text(
                        entry.source,
                        maxLines: 1,
                        overflow: TextOverflow.ellipsis,
                        textDirection: TextDirection.ltr,
                        style: mono,
                      ),
                    ),
                    if (entry.result != null &&
                        entry.result!.actionExpression.isNotEmpty)
                      TextButton(
                        onPressed: () => controller.addCell(
                          source: 'Out[${entry.executionCount}]',
                        ),
                        style: TextButton.styleFrom(
                          minimumSize: const Size(0, 32),
                          padding: const EdgeInsets.symmetric(horizontal: 8),
                          tapTargetSize: MaterialTapTargetSize.padded,
                        ),
                        child: Text(l10n.t(I18nKeys.ui_notebook_insert_out)),
                      ),
                  ],
                ),
              ),
          const SizedBox(height: 8),
        ],
      ),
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
      padding: const EdgeInsetsDirectional.fromSTEB(12, 8, 8, 9),
      decoration: BoxDecoration(
        color: c.cardAlt,
        borderRadius: BorderRadius.circular(OdeRadius.md),
        border: Border.all(color: c.line, width: OdeBorder.hairline),
      ),
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          Row(
            children: [
              Icon(Icons.memory_rounded, size: 15, color: c.accent),
              const SizedBox(width: 7),
              Text(
                l10n.t(I18nKeys.ui_notebook_session),
                style: theme.textTheme.bodySmall?.copyWith(
                  color: c.muted,
                  fontWeight: FontWeight.w700,
                  letterSpacing: 0.2,
                ),
              ),
              const SizedBox(width: 6),
              Container(
                padding: const EdgeInsets.symmetric(horizontal: 6, vertical: 1),
                decoration: BoxDecoration(
                  color: c.accentSoft,
                  borderRadius: BorderRadius.circular(OdeRadius.pill),
                ),
                child: Text(
                  l10n.n(definitions.length),
                  style: theme.textTheme.bodySmall?.copyWith(
                    fontSize: OdeType.micro,
                    fontWeight: FontWeight.w700,
                    color: c.accent,
                  ),
                ),
              ),
              const Spacer(),
              TextButton(
                onPressed: onInspect,
                style: TextButton.styleFrom(
                  visualDensity: VisualDensity.compact,
                  minimumSize: const Size(0, 32),
                  padding: const EdgeInsets.symmetric(horizontal: 8),
                ),
                child: Text(l10n.t(I18nKeys.ui_notebook_inspect)),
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
