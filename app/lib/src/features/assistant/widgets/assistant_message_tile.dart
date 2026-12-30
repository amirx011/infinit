import 'package:flutter/material.dart';

import '../../../shared/i18n/l10n.dart';
import '../../../shared/ui/design.dart';
import '../../../shared/ui/theme.dart';
import '../../../shared/widgets/widgets.dart';
import '../contracts/assistant_response.dart';
import '../contracts/source_citation.dart';
import '../contracts/verification_result.dart';
import '../guards/confidence_policy.dart';
import '../data/assistant_chat_message.dart';

export '../data/assistant_chat_message.dart';

/// One conversation bubble.  Each response status, exact-core card,
/// verification state, confidence label and real source citations are rendered
/// independently so provisional model prose can never hide or override the
/// exact core result.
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

  static String _statusKey(AssistantStatus status) => switch (status) {
    AssistantStatus.success => 'assistant.status.success',
    AssistantStatus.partial => 'assistant.status.partial',
    AssistantStatus.unverified => 'assistant.status.unverified',
    AssistantStatus.rejected => 'assistant.status.rejected',
    AssistantStatus.needsClarification =>
      'assistant.status.needs_clarification',
    AssistantStatus.error => 'assistant.status.error',
  };

  static String _verificationKey(VerificationStatus status) => switch (status) {
    VerificationStatus.verified => 'assistant.verification.verified',
    VerificationStatus.mismatch => 'assistant.verification.mismatch',
    VerificationStatus.unverified => 'assistant.verification.unverified',
    VerificationStatus.invalidInput => 'assistant.verification.invalid_input',
    VerificationStatus.coreError => 'assistant.verification.core_error',
  };

  static String _confidenceKey(ConfidenceLabel label) => switch (label) {
    ConfidenceLabel.high => 'assistant.confidence.high',
    ConfidenceLabel.medium => 'assistant.confidence.medium',
    ConfidenceLabel.low => 'assistant.confidence.low',
  };

  static String? _warningKey(String warning) {
    switch (warning.toUpperCase()) {
      case 'MODEL_UNAVAILABLE':
        return 'assistant.warning.model_unavailable';
      case 'WEB_UNAVAILABLE':
        return 'assistant.warning.web_unavailable';
      case 'EVIDENCE_INCOMPLETE':
        return 'assistant.warning.evidence_incomplete';
      case 'CANCELLED':
        return 'assistant.err.cancelled';
      case 'CORE_ERROR':
        return 'assistant.err.core_unavailable';
      case 'CONTEXT_FULL':
      case 'CONTEXT_OVERFLOW':
      case 'ASSISTANT.ERR.CONTEXT_FULL':
        return 'assistant.err.context_full';
      default:
        return null;
    }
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
    final isStreaming = streaming || message.streaming;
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
              if (!isUser && message.status != null) ...[
                const SizedBox(height: OdeSpace.sm),
                _badge(
                  context,
                  key: ValueKey(
                    'assistant-status-${message.status!.wireName.toLowerCase()}',
                  ),
                  icon: _statusIcon(message.status!),
                  label: l10n.t(_statusKey(message.status!)),
                  token: message.status!.wireName,
                  color: _statusColor(c, message.status!),
                ),
              ],
              if (!isUser && message.coreCard != null) ...[
                const SizedBox(height: OdeSpace.sm),
                _coreCard(context),
              ],
              if (!isUser && message.citations.isNotEmpty) ...[
                const SizedBox(height: OdeSpace.sm),
                _citations(context),
              ],
              if (!isUser &&
                  (message.verification != null ||
                      message.confidence != null)) ...[
                const SizedBox(height: OdeSpace.sm),
                Wrap(
                  spacing: OdeSpace.sm,
                  runSpacing: OdeSpace.xs,
                  children: [
                    if (message.verification != null)
                      _badge(
                        context,
                        key: ValueKey(
                          'assistant-verification-'
                          '${message.verification!.status.wireName.toLowerCase()}',
                        ),
                        icon:
                            message.verification!.status ==
                                VerificationStatus.verified
                            ? Icons.verified_rounded
                            : message.verification!.status ==
                                  VerificationStatus.mismatch
                            ? Icons.report_problem_rounded
                            : Icons.help_outline_rounded,
                        label: l10n.t(
                          _verificationKey(message.verification!.status),
                        ),
                        token: message.verification!.status.wireName,
                        color: _verificationColor(
                          c,
                          message.verification!.status,
                        ),
                      ),
                    if (message.confidence != null)
                      _badge(
                        context,
                        key: ValueKey(
                          'assistant-confidence-'
                          '${message.confidence!.wireName.toLowerCase()}',
                        ),
                        icon: Icons.speed_rounded,
                        label: l10n.t(_confidenceKey(message.confidence!)),
                        token: message.confidence!.wireName,
                        color: c.muted,
                      ),
                  ],
                ),
              ],
              if (!isUser &&
                  message.warnings
                      .map(_warningKey)
                      .whereType<String>()
                      .where((key) => key != message.errorCode)
                      .isNotEmpty) ...[
                const SizedBox(height: OdeSpace.xs),
                Column(
                  crossAxisAlignment: CrossAxisAlignment.start,
                  children: [
                    for (final warning in message.warnings)
                      if (_warningKey(warning) case final key?)
                        if (key != message.errorCode)
                          Padding(
                            padding: const EdgeInsets.only(top: 2),
                            child: Row(
                              crossAxisAlignment: CrossAxisAlignment.start,
                              children: [
                                Icon(
                                  Icons.info_outline_rounded,
                                  size: 15,
                                  color: c.warning,
                                ),
                                const SizedBox(width: OdeSpace.xs),
                                Expanded(
                                  child: Text(
                                    l10n.t(key),
                                    key: ValueKey(
                                      'assistant-warning-${warning.toLowerCase()}',
                                    ),
                                    style: theme.bodySmall?.copyWith(
                                      color: c.warning,
                                    ),
                                  ),
                                ),
                              ],
                            ),
                          ),
                  ],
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
              if (!isUser && message.text.isNotEmpty)
                Column(
                  crossAxisAlignment: CrossAxisAlignment.stretch,
                  children: [
                    Text(
                      l10n.t(
                        message.verificationMismatch
                            ? 'assistant.corrected_explanation'
                            : 'assistant.explanation',
                      ),
                      style: theme.labelSmall?.copyWith(
                        color: c.muted,
                        fontWeight: FontWeight.w600,
                      ),
                    ),
                    const SizedBox(height: 4),
                    MathText(
                      message.text,
                      key: const ValueKey('assistant-explanation'),
                      style: theme.bodyMedium?.copyWith(height: 1.55),
                    ),
                  ],
                )
              else if (isStreaming && !isUser)
                const LoadingSkeleton(lines: 2)
              else if (isUser)
                MathText(
                  message.text,
                  style: theme.bodyMedium?.copyWith(height: 1.55),
                ),
              if (isStreaming && !isUser && message.text.isNotEmpty)
                Padding(
                  padding: const EdgeInsets.only(top: 4),
                  child: Text(
                    '▍',
                    style: TextStyle(color: c.muted, fontSize: OdeType.caption),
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

  Widget _badge(
    BuildContext context, {
    Key? key,
    required IconData icon,
    required String label,
    required String token,
    required Color color,
  }) {
    final c = context.colors;
    final theme = Theme.of(context).textTheme;
    return Container(
      key: key,
      padding: const EdgeInsets.symmetric(horizontal: 8, vertical: 4),
      decoration: BoxDecoration(
        color: color.withValues(alpha: 0.10),
        borderRadius: BorderRadius.circular(999),
        border: Border.all(color: color.withValues(alpha: 0.35)),
      ),
      child: Row(
        mainAxisSize: MainAxisSize.min,
        children: [
          Icon(icon, size: 14, color: color),
          const SizedBox(width: 5),
          Text(
            label,
            style: theme.labelSmall?.copyWith(
              color: c.text,
              fontWeight: FontWeight.w600,
            ),
          ),
          const SizedBox(width: 4),
          Text(
            token,
            style: theme.labelSmall?.copyWith(
              color: c.muted,
              fontSize: OdeType.micro,
              fontWeight: FontWeight.w600,
            ),
          ),
        ],
      ),
    );
  }

  Widget _coreCard(BuildContext context) {
    final c = context.colors;
    final theme = Theme.of(context).textTheme;
    final card = message.coreCard!;
    final verified = card['verified'] == true;
    final result = '${card['result'] ?? ''}'.trim();
    final method = '${card['method'] ?? ''}'.trim();
    final backend = '${card['backend'] ?? ''}'.trim();
    return SoftCard(
      key: const ValueKey('assistant-core-card'),
      color: c.cardAlt,
      padding: const EdgeInsets.fromLTRB(12, 10, 12, 10),
      elevated: false,
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          Row(
            children: [
              Icon(
                verified ? Icons.verified_rounded : Icons.error_outline_rounded,
                size: 16,
                color: verified ? c.accent : c.warning,
              ),
              const SizedBox(width: 6),
              Expanded(
                child: Text(
                  l10n.t('assistant.core.card_title'),
                  style: theme.labelMedium?.copyWith(
                    fontWeight: FontWeight.w700,
                  ),
                ),
              ),
              Text(
                l10n.t(
                  verified
                      ? 'assistant.core.verified_badge'
                      : 'assistant.core.unverified_badge',
                ),
                key: ValueKey(
                  verified
                      ? 'assistant-core-verified'
                      : 'assistant-core-unverified',
                ),
                style: theme.labelSmall?.copyWith(
                  color: verified ? c.accent : c.warning,
                  fontWeight: FontWeight.w600,
                ),
              ),
            ],
          ),
          if (result.isNotEmpty) ...[
            const SizedBox(height: 6),
            MathText(
              result,
              key: const ValueKey('assistant-core-result'),
              style: theme.bodyLarge?.copyWith(fontWeight: FontWeight.w600),
            ),
          ],
          if (method.isNotEmpty || backend.isNotEmpty) ...[
            const SizedBox(height: 6),
            Wrap(
              spacing: OdeSpace.sm,
              runSpacing: 2,
              children: [
                if (method.isNotEmpty)
                  Text(
                    l10n.t('assistant.core.method', {'method': method}),
                    style: theme.bodySmall?.copyWith(color: c.muted),
                  ),
                if (backend.isNotEmpty)
                  Text(
                    l10n.t('assistant.core.backend', {'backend': backend}),
                    style: theme.bodySmall?.copyWith(color: c.muted),
                  ),
              ],
            ),
          ],
        ],
      ),
    );
  }

  Widget _citations(BuildContext context) {
    final c = context.colors;
    final theme = Theme.of(context).textTheme;
    return Column(
      crossAxisAlignment: CrossAxisAlignment.start,
      children: [
        Text(
          l10n.t('assistant.sources.title'),
          style: theme.labelSmall?.copyWith(
            color: c.muted,
            fontWeight: FontWeight.w600,
          ),
        ),
        const SizedBox(height: 4),
        Wrap(
          spacing: OdeSpace.xs,
          runSpacing: OdeSpace.xs,
          children: [
            for (final citation in message.citations)
              _CitationChip(citation: citation, l10n: l10n),
          ],
        ),
      ],
    );
  }

  static IconData _statusIcon(AssistantStatus status) => switch (status) {
    AssistantStatus.success => Icons.check_circle_rounded,
    AssistantStatus.partial => Icons.timelapse_rounded,
    AssistantStatus.unverified => Icons.help_outline_rounded,
    AssistantStatus.rejected => Icons.block_rounded,
    AssistantStatus.needsClarification => Icons.help_center_rounded,
    AssistantStatus.error => Icons.error_outline_rounded,
  };

  static Color _statusColor(OdeColors c, AssistantStatus status) =>
      switch (status) {
        AssistantStatus.success => c.accent,
        AssistantStatus.partial => c.warning,
        AssistantStatus.unverified => c.muted,
        AssistantStatus.rejected => c.warning,
        AssistantStatus.needsClarification => c.warning,
        AssistantStatus.error => c.warning,
      };

  static Color _verificationColor(OdeColors c, VerificationStatus status) =>
      switch (status) {
        VerificationStatus.verified => c.accent,
        VerificationStatus.mismatch => c.warning,
        VerificationStatus.unverified => c.muted,
        VerificationStatus.invalidInput => c.warning,
        VerificationStatus.coreError => c.warning,
      };
}

class _CitationChip extends StatelessWidget {
  const _CitationChip({required this.citation, required this.l10n});

  final SourceCitation citation;
  final L10n l10n;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final label = citation.section.trim().isEmpty
        ? citation.title
        : '${citation.title} · ${citation.section.trim()}';
    return Tooltip(
      message: citation.excerpt.trim().isEmpty
          ? citation.sourceUri
          : '${citation.sourceUri}\n${citation.excerpt.trim()}',
      child: Chip(
        key: ValueKey('assistant-citation-${citation.chunkId}'),
        visualDensity: VisualDensity.compact,
        materialTapTargetSize: MaterialTapTargetSize.shrinkWrap,
        avatar: Icon(Icons.menu_book_rounded, size: 15, color: c.accent),
        label: Text(
          label,
          overflow: TextOverflow.ellipsis,
          style: Theme.of(context).textTheme.labelSmall,
        ),
        backgroundColor: c.accentSoft.withValues(alpha: 0.35),
        side: BorderSide(color: c.accent.withValues(alpha: 0.25)),
      ),
    );
  }
}
