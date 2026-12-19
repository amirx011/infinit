import 'package:flutter/material.dart';

import '../../../shared/i18n/l10n.dart';
import '../../../shared/ui/theme.dart';

enum AssistantTraceStatus { running, done, warning, failed }

class AssistantToolTrace {
  const AssistantToolTrace({
    required this.tool,
    this.args = const {},
    this.status = AssistantTraceStatus.running,
    this.coreResult,
  });

  final String tool;
  final Map<String, dynamic> args;
  final AssistantTraceStatus status;
  final Map<String, dynamic>? coreResult;

  AssistantToolTrace copyWith({
    AssistantTraceStatus? status,
    Map<String, dynamic>? coreResult,
  }) => AssistantToolTrace(
    tool: tool,
    args: args,
    status: status ?? this.status,
    coreResult: coreResult ?? this.coreResult,
  );
}

/// Small badge showing which exact-core tool ran and whether it produced a
/// closed-form result.
class ToolTraceChip extends StatelessWidget {
  const ToolTraceChip({super.key, required this.trace, required this.l10n});

  final AssistantToolTrace trace;
  final L10n l10n;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final toolKey = switch (trace.tool) {
      'calc_eval' => 'assistant.tool.calc_eval',
      'core_solve' => 'assistant.tool.core_solve',
      _ => 'assistant.tool.unknown',
    };
    final (icon, color, statusKey) = switch (trace.status) {
      AssistantTraceStatus.running => (
        Icons.hourglass_top_rounded,
        c.muted,
        'assistant.tool.running',
      ),
      AssistantTraceStatus.done => (
        Icons.check_circle_outline_rounded,
        c.success,
        'assistant.tool.done',
      ),
      AssistantTraceStatus.warning => (
        Icons.info_outline_rounded,
        c.warning,
        'assistant.tool.closed_form_unavailable',
      ),
      AssistantTraceStatus.failed => (
        Icons.error_outline_rounded,
        c.warning,
        'assistant.tool.failed',
      ),
    };
    final toolLabel = l10n.t(toolKey);
    final statusLabel = l10n.t(statusKey);
    return Container(
      padding: const EdgeInsets.symmetric(horizontal: 10, vertical: 5),
      decoration: BoxDecoration(
        color: color.withValues(alpha: 0.08),
        borderRadius: BorderRadius.circular(100),
        border: Border.all(color: color.withValues(alpha: 0.32)),
      ),
      child: Row(
        mainAxisSize: MainAxisSize.min,
        children: [
          Icon(icon, size: 14, color: color),
          const SizedBox(width: 5),
          Flexible(
            child: Text(
              '$toolLabel · $statusLabel',
              maxLines: 1,
              overflow: TextOverflow.ellipsis,
              style: TextStyle(
                fontFamily: 'Vazirmatn',
                fontSize: 11.5,
                fontWeight: FontWeight.w600,
                color: color,
              ),
            ),
          ),
        ],
      ),
    );
  }
}
