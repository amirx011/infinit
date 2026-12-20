import 'package:flutter/material.dart';

import '../../../shared/i18n/l10n.dart';
import '../../../shared/models/models.dart';
import '../../../shared/ui/design.dart';
import '../../../shared/ui/theme.dart';
import '../../../shared/widgets/widgets.dart';
import 'tool_trace_chip.dart';

enum AssistantRole { user, assistant }

class AssistantChatMessage {
  AssistantChatMessage({
    required this.role,
    required this.text,
    this.thought = '',
    this.traces = const [],
    this.errorCode,
  });

  final AssistantRole role;
  String text;
  String thought;
  List<AssistantToolTrace> traces;
  String? errorCode;
}

/// One conversation bubble. Assistant text renders inline/display LaTeX the
/// same way result cards do, so formulas stay readable.
class AssistantMessageTile extends StatelessWidget {
  const AssistantMessageTile({
    super.key,
    required this.message,
    required this.l10n,
    this.streaming = false,
  });

  final AssistantChatMessage message;
  final L10n l10n;
  final bool streaming;

  /// A successful exact-core solve carries the same SolveResult contract as
  /// a workbench, so the chat can reuse the native ResultView card.
  static Map<String, dynamic>? _renderableResult(Map<String, dynamic>? core) {
    if (core == null || core['ok'] != true) return null;
    final mode = core['mode'];
    if (mode is! String || mode.isEmpty) return null;
    return core;
  }

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final theme = Theme.of(context).textTheme;
    final isUser = message.role == AssistantRole.user;
    final accent = isUser ? c.accent : c.accentAlt;
    final roleLabel = l10n.t(
      isUser ? 'assistant.role_you' : 'assistant.role_assistant',
    );
    return Align(
      alignment: isUser
          ? AlignmentDirectional.centerEnd
          : AlignmentDirectional.centerStart,
      child: ConstrainedBox(
        constraints: const BoxConstraints(maxWidth: 760),
        child: SoftCard(
          padding: const EdgeInsets.fromLTRB(16, 12, 16, 14),
          color: isUser ? c.accentSoft.withValues(alpha: 0.55) : c.card,
          borderColor: accent.withValues(alpha: 0.25),
          elevated: false,
          child: Column(
            crossAxisAlignment: CrossAxisAlignment.start,
            children: [
              Text(
                roleLabel,
                style: theme.labelSmall?.copyWith(
                  color: accent,
                  fontWeight: FontWeight.w700,
                ),
              ),
              if (message.traces.isNotEmpty) ...[
                const SizedBox(height: OdeSpace.sm),
                Wrap(
                  spacing: OdeSpace.sm,
                  runSpacing: OdeSpace.xs,
                  children: [
                    for (final trace in message.traces)
                      ToolTraceChip(trace: trace, l10n: l10n),
                  ],
                ),
                for (final trace in message.traces)
                  if (_renderableResult(trace.coreResult) case final core?)
                    Padding(
                      padding: const EdgeInsets.only(top: OdeSpace.sm),
                      child: ResultView(
                        result: SolveResult.fromJson(core),
                        l10n: l10n,
                      ),
                    ),
              ],
              if (!isUser && message.thought.trim().isNotEmpty) ...[
                const SizedBox(height: OdeSpace.sm),
                Theme(
                  data: Theme.of(context)
                      .copyWith(dividerColor: Colors.transparent),
                  child: ExpansionTile(
                    tilePadding: EdgeInsets.zero,
                    childrenPadding: const EdgeInsets.only(bottom: OdeSpace.sm),
                    initiallyExpanded: false,
                    title: Text(
                      l10n.t('assistant.reasoning'),
                      style: theme.labelMedium?.copyWith(
                        color: c.muted,
                        fontWeight: FontWeight.w600,
                      ),
                    ),
                    children: [
                      Align(
                        alignment: AlignmentDirectional.centerStart,
                        child: MathText(
                          message.thought.trim(),
                          style: theme.bodySmall?.copyWith(
                            color: c.muted,
                            height: 1.45,
                          ),
                        ),
                      ),
                    ],
                  ),
                ),
              ],
              const SizedBox(height: OdeSpace.sm),
              if (message.text.isNotEmpty)
                MathText(
                  message.text,
                  style: theme.bodyMedium?.copyWith(height: 1.55),
                )
              else if (streaming && !isUser)
                const LoadingSkeleton(lines: 2),
              if (streaming && !isUser && message.text.isNotEmpty)
                Padding(
                  padding: const EdgeInsets.only(top: 4),
                  child: Text(
                    '▍',
                    style: TextStyle(color: c.muted, fontSize: 12),
                  ),
                ),
              if (message.errorCode != null) ...[
                const SizedBox(height: OdeSpace.sm),
                Row(
                  crossAxisAlignment: CrossAxisAlignment.start,
                  children: [
                    Icon(
                      Icons.error_outline_rounded,
                      size: 16,
                      color: c.warning,
                    ),
                    const SizedBox(width: OdeSpace.xs),
                    Expanded(
                      child: Text(
                        l10n.t(message.errorCode!),
                        style: theme.bodySmall?.copyWith(color: c.warning),
                      ),
                    ),
                  ],
                ),
              ],
            ],
          ),
        ),
      ),
    );
  }
}
