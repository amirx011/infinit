import 'package:flutter/material.dart';

import '../../../shared/i18n/l10n.dart';
import '../../../shared/ui/design.dart';
import '../../../shared/ui/theme.dart';
import '../../../shared/widgets/widgets.dart';
import '../../../engine/native_engine.dart';
import '../controller/notebook_controller.dart';
import '../data/kernel_client.dart';
import '../model/notebook_document.dart';
import '../model/notebook_session.dart';
import '../widgets/notebook_cell_card.dart';

/// A Jupyter/Colab-style math notebook.
///
/// The page is a thin view over [NotebookController]: it renders cells and
/// sends intents.  The controller owns the document, the Dart-side session and
/// the execution order, so a cell never builds its environment from the cells
/// above it.
class NotebookPage extends StatefulWidget {
  const NotebookPage({
    super.key,
    required this.engine,
    required this.l10n,
    this.engineError,
    this.initial,
    this.document,
    this.client,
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

  @override
  State<NotebookPage> createState() => _NotebookPageState();
}

class _NotebookPageState extends State<NotebookPage> {
  late final NotebookController _controller;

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
    if (seed.isNotEmpty && document.cells.isNotEmpty) {
      WidgetsBinding.instance.addPostFrameCallback((_) {
        if (mounted) _controller.runCell(document.cells.first.id);
      });
    }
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

  /// A scan or a worked example arrives while the notebook is open.  It goes
  /// into a fresh cell instead of replacing the reader's work.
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

  @override
  void dispose() {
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
    await _controller.removeCell(cell.id);
    if (!mounted || !_controller.hasUndo) return;
    final messenger = ScaffoldMessenger.of(context);
    messenger.hideCurrentSnackBar();
    messenger.showSnackBar(
      SnackBar(
        content: Text(l.t('ui.notebook_definitions_removed')),
        action: SnackBarAction(
          label: l.t('ui.notebook_undo'),
          onPressed: _controller.undoRemove,
        ),
      ),
    );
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
              ],
            ),
            if (_controller.definitions.isNotEmpty) ...[
              const SizedBox(height: 12),
              _SessionStrip(l10n: l, definitions: _controller.definitions),
            ],
            const SizedBox(height: 14),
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
}

class _SessionStrip extends StatelessWidget {
  const _SessionStrip({required this.l10n, required this.definitions});

  final L10n l10n;
  final List<CommittedDefinition> definitions;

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
          Text(
            l10n.t('ui.notebook_session'),
            style: theme.textTheme.bodySmall?.copyWith(
              color: c.muted,
              fontWeight: FontWeight.w700,
              letterSpacing: 0.2,
            ),
          ),
          const SizedBox(height: 7),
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
