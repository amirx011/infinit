// The scan affordance every expression field shares. It opens the source
// sheet, and writes the confirmed reading straight into the field.
//
// An unlabelled icon was easy to miss between the clear and paste icons, so the
// button carries its own word and the accent colour of the active palette. It
// stays an IconButton so the input decoration keeps one semantics node.
import 'package:flutter/material.dart';

import '../../../shared/i18n/l10n.dart';
import '../../../shared/ui/theme.dart';
import 'scan_flow.dart';
import '../../../shared/ui/design.dart';
import 'package:infinit/src/shared/i18n/i18n_keys.g.dart';

class ScanFieldButton extends StatelessWidget {
  const ScanFieldButton({
    super.key,
    required this.controller,
    this.onFilled,
    this.iconSize = 20,
  });

  final TextEditingController controller;

  /// Called after the text is written, so a page can refresh its preview.
  final void Function(ScanOutcome outcome)? onFilled;
  final double iconSize;

  @override
  Widget build(BuildContext context) {
    final l10n = L10n(Localizations.localeOf(context));
    final c = context.colors;
    return IconButton(
      tooltip: l10n.t(I18nKeys.scan_button_tooltip),
      iconSize: iconSize,
      style: IconButton.styleFrom(
        foregroundColor: c.accent,
        backgroundColor: c.accentSoft,
        side: BorderSide(color: c.accent.withValues(alpha: 0.45)),
        padding: const EdgeInsets.symmetric(horizontal: 9),
        minimumSize: const Size(0, 34),
        tapTargetSize: MaterialTapTargetSize.shrinkWrap,
        visualDensity: VisualDensity.compact,
        shape: RoundedRectangleBorder(borderRadius: BorderRadius.circular(10)),
      ),
      icon: LayoutBuilder(
        builder: (context, constraints) {
          const style = TextStyle(
            fontSize: OdeType.caption,
            fontWeight: FontWeight.w600,
          );
          final label = l10n.t(I18nKeys.scan_button_label);
          // A field's suffix slot is narrower than the word in several
          // languages ("Сканировать" on a 390 dp phone). Measure the label
          // and drop it instead of letting the row paint past its box; the
          // tooltip still names the action for the icon-only form.
          final painter = TextPainter(
            text: TextSpan(text: label, style: style),
            textScaler: MediaQuery.textScalerOf(context),
            textDirection: TextDirection.ltr,
          )..layout();
          final labelWidth = painter.width;
          painter.dispose();
          final fits =
              !constraints.maxWidth.isFinite ||
              constraints.maxWidth >= iconSize + 5 + labelWidth + 1;
          return Row(
            mainAxisSize: MainAxisSize.min,
            children: [
              Icon(Icons.document_scanner_outlined, size: iconSize),
              if (fits) ...[
                const SizedBox(width: 5),
                Flexible(
                  child: Text(
                    label,
                    maxLines: 1,
                    overflow: TextOverflow.ellipsis,
                    style: style,
                  ),
                ),
              ],
            ],
          );
        },
      ),
      onPressed: () => _scan(context),
    );
  }

  Future<void> _scan(BuildContext context) async {
    final outcome = await scanExpression(context);
    if (outcome == null || !context.mounted) return;
    controller.text = outcome.text;
    controller.selection = TextSelection.collapsed(
      offset: controller.text.length,
    );
    onFilled?.call(outcome);
  }
}
