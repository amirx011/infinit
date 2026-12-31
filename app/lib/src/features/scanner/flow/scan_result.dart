part of 'scan_flow.dart';

class _ResultView extends StatelessWidget {
  const _ResultView({
    required this.l10n,
    required this.result,
    required this.editor,
    required this.busy,
    required this.edited,
    required this.onEdited,
    required this.previewLatex,
    required this.onPickAlternative,
    required this.lineOrder,
    required this.selectedLines,
    required this.onLineToggle,
    required this.onLineMove,
    required this.onLineUse,
    required this.parseError,
    required this.validating,
  });

  final L10n l10n;
  final ScanResult result;
  final TextEditingController editor;
  final bool busy;
  final bool edited;
  final VoidCallback onEdited;
  final String previewLatex;
  final void Function(ScanReading alternative) onPickAlternative;
  final List<int> lineOrder;
  final Set<int> selectedLines;
  final void Function(int index, bool selected) onLineToggle;
  final void Function(int index, int delta) onLineMove;
  final void Function(int index) onLineUse;
  final String? parseError;
  final bool validating;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final valid = result.confidence >= 0.80 && !edited;
    final failed = result.expression.isEmpty;
    final status = failed
        ? l10n.t(I18nKeys.scan_result_failed)
        : valid
        ? l10n.t(I18nKeys.scan_result_valid)
        : l10n.t(I18nKeys.scan_result_review);
    final tone = failed
        ? c.warning
        : valid
        ? c.success
        : c.accentAlt;
    final multiLine =
        result.kind == 'expression' && result.lineDetails.length > 1;
    // Wide windows (tablet, desktop, phone landscape) get the two-pane layout
    // the plan asks for: the source image stays visible while the reading is
    // edited. Narrow windows keep the single scrolling column.
    return LayoutBuilder(
      builder: (context, constraints) {
        final wide = constraints.maxWidth >= 900;
        final source = Column(
          crossAxisAlignment: CrossAxisAlignment.stretch,
          children: [
            _statusRow(context, status, tone, busy),
            const SizedBox(height: 8),
            if (wide)
              Expanded(child: _imageBlock(context))
            else
              _imageBlock(context),
          ],
        );
        if (!wide) {
          return SingleChildScrollView(
            padding: const EdgeInsets.fromLTRB(16, 8, 16, 8),
            child: Column(
              crossAxisAlignment: CrossAxisAlignment.stretch,
              children: [source, ..._details(context, multiLine)],
            ),
          );
        }
        return Row(
          crossAxisAlignment: CrossAxisAlignment.stretch,
          children: [
            Expanded(
              flex: 3,
              child: Padding(
                padding: const EdgeInsets.fromLTRB(16, 8, 8, 8),
                child: source,
              ),
            ),
            VerticalDivider(width: 1, color: c.line),
            Expanded(
              flex: 2,
              child: SingleChildScrollView(
                padding: const EdgeInsets.fromLTRB(8, 8, 16, 8),
                child: Column(
                  crossAxisAlignment: CrossAxisAlignment.stretch,
                  children: _details(context, multiLine),
                ),
              ),
            ),
          ],
        );
      },
    );
  }

  Widget _statusRow(
    BuildContext context,
    String status,
    Color tone,
    bool busy,
  ) {
    return Row(
      children: [
        _StatusChip(text: status, tone: tone),
        const Spacer(),
        if (busy)
          const SizedBox(
            width: 18,
            height: 18,
            child: CircularProgressIndicator(strokeWidth: 2),
          ),
      ],
    );
  }

  /// The cropped source, fitted to whatever box the layout gives it.
  Widget _imageBlock(BuildContext context) {
    final c = context.colors;
    final image = _ResultImageScope.of(context);
    if (image == null) return const SizedBox.shrink();
    return LayoutBuilder(
      builder: (context, constraints) {
        final aspect = result.width > 0 && result.height > 0
            ? result.width / result.height
            : 1.0;
        var width = constraints.maxWidth;
        var height = width / aspect;
        final maxHeight = MediaQuery.sizeOf(context).height * 0.32;
        if (height > maxHeight) {
          height = maxHeight;
          width = height * aspect;
        }
        return Center(
          child: SizedBox(
            width: width,
            height: height,
            child: Container(
              decoration: BoxDecoration(
                borderRadius: BorderRadius.circular(OdeRadius.md),
                border: Border.all(color: c.line, width: OdeBorder.hairline),
              ),
              child: ClipRRect(
                borderRadius: BorderRadius.circular(OdeRadius.md),
                child: RawImage(image: image, fit: BoxFit.fill),
              ),
            ),
          ),
        );
      },
    );
  }

  /// Everything below the source image: rendered math, the editor, the
  /// per-line cards and the alternative readings.
  List<Widget> _details(BuildContext context, bool multiLine) {
    final c = context.colors;
    return [
      const SizedBox(height: 14),
      if (!multiLine && previewLatex.isNotEmpty)
        Container(
          width: double.infinity,
          padding: const EdgeInsets.symmetric(horizontal: 14, vertical: 12),
          decoration: BoxDecoration(
            color: c.cardAlt,
            borderRadius: BorderRadius.circular(OdeRadius.md),
            border: Border.all(color: c.line, width: OdeBorder.hairline),
          ),
          child: Directionality(
            textDirection: TextDirection.ltr,
            child: SingleChildScrollView(
              scrollDirection: Axis.horizontal,
              child: Math.tex(
                safeMath(previewLatex),
                textStyle: TextStyle(
                  fontSize: OdeType.titleLarge,
                  color: c.text,
                ),
                onErrorFallback: (_) => Text(
                  result.expression,
                  style: const TextStyle(
                    fontFamily: 'DejaVu Sans Mono',
                    fontFamilyFallback: ['monospace', 'Vazirmatn'],
                    fontSize: OdeType.title,
                  ),
                ),
              ),
            ),
          ),
        ),
      const SizedBox(height: 10),
      Row(
        children: [
          Icon(Icons.grid_on_rounded, size: 15, color: c.muted),
          const SizedBox(width: 6),
          Expanded(
            child: Text(
              l10n.t(I18nKeys.scan_read_by_neural),
              style: Theme.of(context).textTheme.bodySmall
                  ?.copyWith(color: c.muted),
            ),
          ),
          if (previewLatex.isNotEmpty)
            TextButton.icon(
              onPressed: () => _copyLatex(context),
              icon: const Icon(Icons.code_rounded, size: 16),
              label: Text(l10n.t(I18nKeys.ui_copy_latex)),
              style: TextButton.styleFrom(
                minimumSize: const Size(0, 32),
                padding: const EdgeInsets.symmetric(horizontal: 8),
                textStyle: const TextStyle(fontSize: OdeType.caption),
              ),
            ),
        ],
      ),
      if (multiLine) ...[
        Text(
          l10n.t(I18nKeys.scan_result_lines),
          style: Theme.of(context).textTheme.titleSmall,
        ),
        const SizedBox(height: 8),
        for (final index in lineOrder) _lineCard(context, index),
      ],
      if (result.alternatives.isNotEmpty) ...[
        const SizedBox(height: 8),
        Text(
          l10n.t(I18nKeys.scan_result_other_readings),
          style: Theme.of(context).textTheme.bodyMedium
              ?.copyWith(color: c.accent),
        ),
        const SizedBox(height: 6),
        // The alternatives are a swipeable strip: a long list of readings would
        // push the editor and the Use button off the screen otherwise.
        SizedBox(
          height: 52,
          child: ListView.separated(
            scrollDirection: Axis.horizontal,
            itemCount: result.alternatives.length,
            separatorBuilder: (_, _) => const SizedBox(width: 8),
            itemBuilder: (context, index) {
              final alternative = result.alternatives[index];
              return Center(
                child: ConstrainedBox(
                  constraints: const BoxConstraints(maxWidth: 220),
                  child: OutlinedButton.icon(
                    onPressed: alternative.expression.isEmpty
                        ? null
                        : () => onPickAlternative(alternative),
                    icon: alternative.valid
                        ? Icon(
                            Icons.check_circle_outline_rounded,
                            size: 17,
                            color: c.success,
                          )
                        : const Icon(Icons.help_outline_rounded, size: 17),
                    label: Row(
                      mainAxisSize: MainAxisSize.min,
                      children: [
                        Flexible(
                          child: Directionality(
                            textDirection: TextDirection.ltr,
                            child: Text(
                              alternative.expression.isNotEmpty
                                  ? alternative.expression
                                  : alternative.latex,
                              maxLines: 1,
                              overflow: TextOverflow.ellipsis,
                              style: const TextStyle(
                                fontFamily: 'DejaVu Sans Mono',
                                fontFamilyFallback: ['monospace', 'Vazirmatn'],
                                fontSize: OdeType.body,
                              ),
                            ),
                          ),
                        ),
                        const SizedBox(width: 6),
                        Text(
                          // The native cost is 1 - confidence.
                          '${((1 - alternative.cost).clamp(0.0, 1.0) * 100).round()}%',
                          style: TextStyle(
                            fontSize: OdeType.micro,
                            color: c.muted,
                            fontFeatures: const [FontFeature.tabularFigures()],
                          ),
                        ),
                      ],
                    ),
                  ),
                ),
              );
            },
          ),
        ),
      ],
      const SizedBox(height: 12),
      TextField(
        controller: editor,
        textDirection: TextDirection.ltr,
        textAlign: TextAlign.left,
        minLines: 1,
        maxLines: 3,
        onChanged: (_) => onEdited(),
        style: const TextStyle(
          fontFamily: 'DejaVu Sans Mono',
          fontFamilyFallback: ['monospace', 'Vazirmatn'],
          fontSize: OdeType.title,
        ),
        decoration: InputDecoration(
          labelText: l10n.t(I18nKeys.ui_expression),
          hintText: l10n.t(I18nKeys.scan_result_editor_hint),
          prefixIcon: Icon(Icons.edit_outlined, size: 20, color: c.muted),
        ),
      ),
      if (validating)
        Padding(
          padding: const EdgeInsets.only(top: 6),
          child: Text(
            l10n.t(I18nKeys.scan_stage_check),
            style: Theme.of(context).textTheme.bodySmall
                ?.copyWith(color: c.muted),
          ),
        )
      else if (parseError != null)
        Padding(
          padding: const EdgeInsets.only(top: 6),
          child: Text(
            l10n.t(I18nKeys.scan_line_invalid),
            style: Theme.of(context).textTheme.bodySmall
                ?.copyWith(color: c.warning),
          ),
        ),
      // Once the user edits or picks another reading, the untouched partial
      // result no longer describes what the editor holds.
      if (result.status == 'partial' && !edited)
        Padding(
          padding: const EdgeInsets.only(top: 6),
          child: Row(
            crossAxisAlignment: CrossAxisAlignment.start,
            children: [
              Icon(Icons.error_outline_rounded, size: 15, color: c.warning),
              const SizedBox(width: 6),
              Expanded(
                child: Text(
                  l10n.t(I18nKeys.scan_result_partial),
                  style: Theme.of(context).textTheme.bodySmall
                      ?.copyWith(color: c.warning),
                ),
              ),
            ],
          ),
        ),
      const SizedBox(height: 8),
      Row(
        children: [
          Icon(Icons.info_outline_rounded, size: 15, color: c.muted),
          const SizedBox(width: 6),
          Expanded(
            child: Text(
              l10n.t(I18nKeys.scan_result_warning),
              style: Theme.of(context).textTheme.bodySmall
                  ?.copyWith(color: c.muted),
            ),
          ),
        ],
      ),
      if (result.kind == 'matrix') ...[
        const SizedBox(height: 8),
        Text(
          l10n.t(I18nKeys.scan_result_matrix_shape, {
            'rows': '${result.rows}',
            'columns': '${result.columns}',
          }),
          style: Theme.of(context).textTheme.bodySmall
              ?.copyWith(color: c.muted),
        ),
      ],
    ];
  }

  /// A partial reading has no expression to edit, so the LaTeX is the only
  /// faithful artifact the user can take away.
  Future<void> _copyLatex(BuildContext context) async {
    await Clipboard.setData(ClipboardData(text: previewLatex));
    if (!context.mounted) return;
    ScaffoldMessenger.of(context)
        .showSnackBar(SnackBar(content: Text(l10n.t(I18nKeys.ui_copied))));
  }

  Widget _lineCard(BuildContext context, int index) {
    final c = context.colors;
    final line = result.lineDetails[index];
    final selected = selectedLines.contains(index);
    final invalid = line.parseValid == false;
    return Container(
      margin: const EdgeInsets.only(bottom: 8),
      padding: const EdgeInsets.fromLTRB(6, 4, 6, 10),
      decoration: BoxDecoration(
        color: c.cardAlt,
        borderRadius: BorderRadius.circular(OdeRadius.md),
        border: Border.all(
          color: invalid ? c.warning.withValues(alpha: 0.7) : c.line,
          width: invalid ? OdeBorder.focusRing : OdeBorder.hairline,
        ),
      ),
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.stretch,
        children: [
          Row(
            children: [
              Checkbox(
                value: selected,
                onChanged: (value) => onLineToggle(index, value ?? false),
              ),
              Text(
                l10n.t(I18nKeys.scan_line_card, {'n': '${index + 1}'}),
                style: Theme.of(context).textTheme.labelLarge,
              ),
              if (invalid) ...[
                const SizedBox(width: 6),
                Icon(Icons.error_outline_rounded, size: 16, color: c.warning),
              ],
              const Spacer(),
              IconButton(
                tooltip: l10n.t(I18nKeys.scan_line_up),
                visualDensity: VisualDensity.compact,
                icon: const Icon(Icons.arrow_upward_rounded, size: 18),
                onPressed: () => onLineMove(index, -1),
              ),
              IconButton(
                tooltip: l10n.t(I18nKeys.scan_line_down),
                visualDensity: VisualDensity.compact,
                icon: const Icon(Icons.arrow_downward_rounded, size: 18),
                onPressed: () => onLineMove(index, 1),
              ),
              IconButton(
                tooltip: l10n.t(I18nKeys.scan_line_use),
                visualDensity: VisualDensity.compact,
                icon: const Icon(Icons.edit_outlined, size: 18),
                onPressed: () => onLineUse(index),
              ),
              IconButton(
                tooltip: l10n.t(I18nKeys.scan_line_delete),
                visualDensity: VisualDensity.compact,
                icon: const Icon(Icons.close_rounded, size: 18),
                onPressed: () => onLineToggle(index, false),
              ),
            ],
          ),
          Padding(
            padding: const EdgeInsets.symmetric(horizontal: 8),
            child: Directionality(
              textDirection: TextDirection.ltr,
              child: line.latex.isEmpty
                  ? Text(
                      line.expression,
                      style: const TextStyle(
                        fontFamily: 'DejaVu Sans Mono',
                        fontFamilyFallback: ['monospace', 'Vazirmatn'],
                        fontSize: OdeType.title,
                      ),
                    )
                  : Math.tex(
                      safeMath(line.latex),
                      textStyle: TextStyle(
                        fontSize: OdeType.titleLarge,
                        color: c.text,
                      ),
                      onErrorFallback: (_) => Text(line.expression),
                    ),
            ),
          ),
          if (invalid) ...[
            const SizedBox(height: 4),
            Padding(
              padding: const EdgeInsets.symmetric(horizontal: 8),
              child: Text(
                l10n.t(I18nKeys.scan_line_invalid),
                style: Theme.of(context).textTheme.bodySmall
                    ?.copyWith(color: c.warning),
              ),
            ),
          ],
        ],
      ),
    );
  }
}

class _StatusChip extends StatelessWidget {
  const _StatusChip({required this.text, required this.tone});

  final String text;
  final Color tone;

  @override
  Widget build(BuildContext context) {
    return Container(
      padding: const EdgeInsets.symmetric(horizontal: 12, vertical: 6),
      decoration: BoxDecoration(
        color: tone.withValues(alpha: 0.12),
        borderRadius: BorderRadius.circular(OdeRadius.pill),
        border: Border.all(
          color: tone.withValues(alpha: 0.35),
          width: OdeBorder.hairline,
        ),
      ),
      child: Text(
        text,
        style: Theme.of(context).textTheme.labelMedium
            ?.copyWith(color: tone, fontWeight: FontWeight.w600),
      ),
    );
  }
}

/// The crop with the per-symbol boxes drawn on top, scaled the same way the
/// image is scaled. Tapping a box opens its alternatives.
class _ResultImageScope extends InheritedWidget {
  const _ResultImageScope({required this.image, required super.child});

  final ui.Image image;

  static ui.Image? of(BuildContext context) =>
      context.dependOnInheritedWidgetOfExactType<_ResultImageScope>()?.image;

  @override
  bool updateShouldNotify(_ResultImageScope oldWidget) =>
      oldWidget.image != image;
}

String scanAnnouncement(L10n l, ScanResult result) {
  if (result.expression.isNotEmpty) {
    return l.t(I18nKeys.scan_semantics_recognized, {'expression': result.expression});
  }
  return l.t(
    result.status == 'partial' ? I18nKeys.scan_result_partial : I18nKeys.scan_result_failed,
  );
}
