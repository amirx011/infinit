import 'dart:async';

import 'package:flutter/material.dart';
import 'package:flutter/services.dart';

import '../../../shared/i18n/l10n.dart';
import '../../../shared/ui/design.dart';
import '../../../shared/ui/theme.dart';
import '../../../shared/widgets/widgets.dart';
import '../contracts/assistant_response.dart';
import '../contracts/source_citation.dart';
import '../contracts/verification_result.dart';
import '../guards/confidence_policy.dart';
import '../data/assistant_chat_message.dart';
import 'package:infinit/src/shared/i18n/i18n_keys.g.dart';

export '../data/assistant_chat_message.dart';

/// One conversation turn.
///
/// User turns are subtle tonal cards aligned to the end of the stream; assistant
/// turns are full-width editorial replies. Each response status, exact-core
/// card, verification state, confidence label and real source citation is
/// rendered independently so provisional model prose can never hide or
/// override the exact core result.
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
    AssistantStatus.success => I18nKeys.assistant_status_success,
    AssistantStatus.partial => I18nKeys.assistant_status_partial,
    AssistantStatus.unverified => I18nKeys.assistant_status_unverified,
    AssistantStatus.rejected => I18nKeys.assistant_status_rejected,
    AssistantStatus.needsClarification =>
      I18nKeys.assistant_status_needs_clarification,
    AssistantStatus.error => I18nKeys.assistant_status_error,
  };

  static String _verificationKey(VerificationStatus status) => switch (status) {
    VerificationStatus.verified => I18nKeys.assistant_verification_verified,
    VerificationStatus.mismatch => I18nKeys.assistant_verification_mismatch,
    VerificationStatus.unverified => I18nKeys.assistant_verification_unverified,
    VerificationStatus.invalidInput => I18nKeys.assistant_verification_invalid_input,
    VerificationStatus.coreError => I18nKeys.assistant_verification_core_error,
  };

  static String _confidenceKey(ConfidenceLabel label) => switch (label) {
    ConfidenceLabel.high => I18nKeys.assistant_confidence_high,
    ConfidenceLabel.medium => I18nKeys.assistant_confidence_medium,
    ConfidenceLabel.low => I18nKeys.assistant_confidence_low,
  };

  static String? _warningKey(String warning) {
    switch (warning.toUpperCase()) {
      case 'MODEL_UNAVAILABLE':
        return I18nKeys.assistant_warning_model_unavailable;
      case 'WEB_UNAVAILABLE':
        return I18nKeys.assistant_warning_web_unavailable;
      case 'EVIDENCE_INCOMPLETE':
        return I18nKeys.assistant_warning_evidence_incomplete;
      case 'CANCELLED':
        return I18nKeys.assistant_err_cancelled;
      case 'CORE_ERROR':
        return I18nKeys.assistant_err_core_unavailable;
      case 'CONTEXT_FULL':
      case 'CONTEXT_OVERFLOW':
      case 'ASSISTANT.ERR.CONTEXT_FULL':
        return I18nKeys.assistant_err_context_full;
      default:
        return null;
    }
  }

  @override
  Widget build(BuildContext context) {
    final isUser = message.role == AssistantRole.user;
    if (isUser) return _userBubble(context);
    return _assistantReply(context);
  }

  Widget _userBubble(BuildContext context) {
    final c = context.colors;
    final theme = Theme.of(context).textTheme;
    return Align(
      alignment: AlignmentDirectional.centerEnd,
      child: ConstrainedBox(
        constraints: const BoxConstraints(maxWidth: 620),
        child: Semantics(
          label: l10n.t(I18nKeys.assistant_role_you),
          child: Container(
            key: const ValueKey('assistant-user-message'),
            padding: const EdgeInsetsDirectional.fromSTEB(14, 9, 6, 9),
            decoration: BoxDecoration(
              color: c.accentSoft.withValues(alpha: 0.72),
              borderRadius: BorderRadiusDirectional.only(
                topStart: const Radius.circular(16),
                topEnd: const Radius.circular(16),
                bottomStart: const Radius.circular(16),
                bottomEnd: const Radius.circular(5),
              ),
              border: Border.all(
                color: c.accent.withValues(alpha: 0.18),
                width: OdeBorder.hairline,
              ),
            ),
            child: Row(
              mainAxisSize: MainAxisSize.min,
              children: [
                Flexible(
                  child: MathText(
                    message.text,
                    style: theme.bodyMedium?.copyWith(height: 1.5),
                  ),
                ),
                if (message.text.trim().isNotEmpty)
                  _CopyButton(
                    key: const ValueKey('assistant-user-copy'),
                    text: message.text,
                    l10n: l10n,
                  ),
              ],
            ),
          ),
        ),
      ),
    );
  }

  Widget _assistantReply(BuildContext context) {
    final c = context.colors;
    final theme = Theme.of(context).textTheme;
    final accent = c.accentAlt;
    final roleLabel = l10n.t(I18nKeys.assistant_role_assistant);
    final isStreaming = streaming || message.streaming;
    final warnings = [
      for (final warning in message.warnings)
        if (_warningKey(warning) case final key?)
          if (key != message.errorCode) (key, warning),
    ];
    final hasVerification =
        message.verification != null || message.confidence != null;
    return Container(
      key: const ValueKey('assistant-message'),
      width: double.infinity,
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.stretch,
        children: [
          Row(
            children: [
              Container(
                width: 24,
                height: 24,
                decoration: BoxDecoration(
                  color: c.accentAltSoft,
                  borderRadius: BorderRadius.circular(7),
                  border: Border.all(
                    color: accent.withValues(alpha: 0.28),
                    width: OdeBorder.hairline,
                  ),
                ),
                child: Icon(
                  Icons.auto_awesome_rounded,
                  size: 13,
                  color: accent,
                ),
              ),
              const SizedBox(width: OdeSpace.sm),
              Expanded(
                child: Text(
                  roleLabel,
                  maxLines: 1,
                  overflow: TextOverflow.ellipsis,
                  style: theme.labelSmall?.copyWith(
                    color: accent,
                    fontWeight: FontWeight.w700,
                  ),
                ),
              ),
              if (message.text.trim().isNotEmpty)
                _CopyButton(
                  key: const ValueKey('assistant-copy'),
                  text: message.text,
                  l10n: l10n,
                ),
            ],
          ),
          if (message.status != null || hasVerification) ...[
            const SizedBox(height: OdeSpace.sm),
            _StatusBadgeRow(
              l10n: l10n,
              badges: [
                if (message.status != null)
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
                    color: _verificationColor(c, message.verification!.status),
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
          if (message.coreCard != null) ...[
            const SizedBox(height: OdeSpace.sm),
            _coreCard(context),
          ],
          if (warnings.isNotEmpty) ...[
            const SizedBox(height: OdeSpace.xs),
            Column(
              crossAxisAlignment: CrossAxisAlignment.start,
              children: [
                for (final (key, warning) in warnings)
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
                            style: theme.bodySmall?.copyWith(color: c.warning),
                          ),
                        ),
                      ],
                    ),
                  ),
              ],
            ),
          ],
          if (message.thought.trim().isNotEmpty) ...[
            const SizedBox(height: OdeSpace.sm),
            Theme(
              data: Theme.of(context)
                  .copyWith(dividerColor: Colors.transparent),
              child: ExpansionTile(
                tilePadding: EdgeInsets.zero,
                childrenPadding: const EdgeInsets.only(bottom: OdeSpace.sm),
                initiallyExpanded: false,
                title: Text(
                  l10n.t(I18nKeys.assistant_reasoning),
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
          if (message.text.isNotEmpty) ...[
            const SizedBox(height: OdeSpace.sm),
            Text(
              l10n.t(
                message.verificationMismatch
                    ? I18nKeys.assistant_corrected_explanation
                    : I18nKeys.assistant_explanation,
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
              style: theme.bodyMedium?.copyWith(height: 1.58),
            ),
          ] else if (isStreaming) ...[
            const SizedBox(height: OdeSpace.md),
            const LoadingSkeleton(lines: 2),
          ],
          if (isStreaming && message.text.isNotEmpty)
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
                Icon(Icons.error_outline_rounded, size: 16, color: c.warning),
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
          if (message.citations.isNotEmpty) ...[
            const SizedBox(height: OdeSpace.sm),
            _CitationsSection(citations: message.citations, l10n: l10n),
          ],
        ],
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
      borderColor: (verified ? c.accent : c.warning).withValues(alpha: 0.28),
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
                  l10n.t(I18nKeys.assistant_core_card_title),
                  style: theme.labelMedium?.copyWith(
                    fontWeight: FontWeight.w700,
                  ),
                ),
              ),
              Text(
                l10n.t(
                  verified
                      ? I18nKeys.assistant_core_verified_badge
                      : I18nKeys.assistant_core_unverified_badge,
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
                    l10n.t(I18nKeys.assistant_core_method, {'method': method}),
                    style: theme.bodySmall?.copyWith(color: c.muted),
                  ),
                if (backend.isNotEmpty)
                  Text(
                    l10n.t(I18nKeys.assistant_core_backend, {'backend': backend}),
                    style: theme.bodySmall?.copyWith(color: c.muted),
                  ),
              ],
            ),
          ],
        ],
      ),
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

class _CopyButton extends StatefulWidget {
  const _CopyButton({super.key, required this.text, required this.l10n});

  final String text;
  final L10n l10n;

  @override
  State<_CopyButton> createState() => _CopyButtonState();
}

class _CopyButtonState extends State<_CopyButton> {
  Timer? _timer;
  bool _copied = false;

  Future<void> _copy() async {
    try {
      await Clipboard.setData(ClipboardData(text: widget.text));
    } catch (_) {
      return;
    }
    if (!mounted) return;
    setState(() => _copied = true);
    _timer?.cancel();
    _timer = Timer(const Duration(seconds: 2), () {
      if (mounted) setState(() => _copied = false);
    });
  }

  @override
  void dispose() {
    _timer?.cancel();
    super.dispose();
  }

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    return IconButton(
      tooltip: widget.l10n.t(_copied ? I18nKeys.ui_copied : I18nKeys.ui_copy),
      onPressed: _copy,
      visualDensity: VisualDensity.compact,
      constraints: const BoxConstraints(minWidth: 44, minHeight: 44),
      padding: EdgeInsets.zero,
      icon: Icon(
        _copied ? Icons.check_rounded : Icons.copy_rounded,
        size: 16,
        color: _copied ? c.success : c.muted,
      ),
    );
  }
}

class _CitationsSection extends StatefulWidget {
  const _CitationsSection({required this.citations, required this.l10n});

  final List<SourceCitation> citations;
  final L10n l10n;

  @override
  State<_CitationsSection> createState() => _CitationsSectionState();
}

class _CitationsSectionState extends State<_CitationsSection> {
  bool _expanded = true;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final theme = Theme.of(context).textTheme;
    return Column(
      crossAxisAlignment: CrossAxisAlignment.start,
      children: [
        OdeTapSurface(
          tapKey: const ValueKey('assistant-citations-toggle'),
          onTap: () => setState(() => _expanded = !_expanded),
          borderRadius: BorderRadius.circular(OdeRadius.xs),
          childBuilder: (context, hovered, focused) => Padding(
            padding: const EdgeInsets.symmetric(vertical: 6),
            child: Row(
              mainAxisSize: MainAxisSize.min,
              children: [
                Icon(Icons.menu_book_rounded, size: 14, color: c.muted),
                const SizedBox(width: OdeSpace.xs),
                Text(
                  widget.l10n.t(I18nKeys.assistant_sources_title),
                  style: theme.labelSmall?.copyWith(
                    color: c.muted,
                    fontWeight: FontWeight.w600,
                  ),
                ),
                const SizedBox(width: 4),
                Text(
                  '${widget.citations.length}',
                  style: theme.labelSmall?.copyWith(
                    color: c.muted,
                    fontSize: OdeType.micro,
                  ),
                ),
                const SizedBox(width: 2),
                Icon(
                  _expanded
                      ? Icons.expand_less_rounded
                      : Icons.expand_more_rounded,
                  size: 16,
                  color: c.muted,
                ),
              ],
            ),
          ),
        ),
        AnimatedCrossFade(
          duration: OdeMotion.of(context, OdeMotion.fast),
          crossFadeState: _expanded
              ? CrossFadeState.showFirst
              : CrossFadeState.showSecond,
          firstChild: Padding(
            padding: const EdgeInsets.only(top: 2),
            child: Wrap(
              spacing: OdeSpace.xs,
              runSpacing: OdeSpace.xs,
              children: [
                for (final citation in widget.citations)
                  _CitationChip(citation: citation, l10n: widget.l10n),
              ],
            ),
          ),
          secondChild: const SizedBox(width: double.infinity),
        ),
      ],
    );
  }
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

/// Collapsible row for status, verification and confidence badges.
///
/// It starts expanded so the exact-core verification state is never hidden on
/// first read, while keeping long answers compact once the reader has seen it.
class _StatusBadgeRow extends StatefulWidget {
  const _StatusBadgeRow({required this.l10n, required this.badges});

  final L10n l10n;
  final List<Widget> badges;

  @override
  State<_StatusBadgeRow> createState() => _StatusBadgeRowState();
}

class _StatusBadgeRowState extends State<_StatusBadgeRow> {
  bool _expanded = true;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    return Row(
      crossAxisAlignment: CrossAxisAlignment.start,
      children: [
        Expanded(
          child: _expanded
              ? Wrap(
                  spacing: OdeSpace.sm,
                  runSpacing: OdeSpace.xs,
                  children: widget.badges,
                )
              : const SizedBox.shrink(),
        ),
        const SizedBox(width: OdeSpace.xs),
        IconButton(
          key: const ValueKey('assistant-badges-toggle'),
          tooltip: widget.l10n.t(
            _expanded ? I18nKeys.assistant_collapse : I18nKeys.assistant_expand,
          ),
          onPressed: () => setState(() => _expanded = !_expanded),
          padding: EdgeInsets.zero,
          visualDensity: VisualDensity.compact,
          constraints: const BoxConstraints(minWidth: 32, minHeight: 32),
          icon: Icon(
            _expanded ? Icons.expand_less_rounded : Icons.expand_more_rounded,
            size: 18,
            color: c.muted,
          ),
        ),
      ],
    );
  }
}
