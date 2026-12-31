import 'package:flutter/material.dart';

import '../../../../app/shell/app_state.dart';
import '../../../shared/i18n/l10n.dart';
import '../../../shared/ui/design.dart';
import '../../../shared/ui/theme.dart';
import '../../../shared/widgets/widgets.dart';
import '../pages/model_manager_page.dart';
import 'package:infinit/src/shared/i18n/i18n_keys.g.dart';

/// Opens the assistant model sheet: enable switches, the active model and the
/// technical runtime fields the reader rarely needs.
Future<void> showAssistantModelSettingsSheet(
  BuildContext context, {
  required AppSettings settings,
  required L10n l10n,
  Future<void> Function()? onManageModels,
}) {
  return showModalBottomSheet<void>(
    context: context,
    isScrollControlled: true,
    backgroundColor: Colors.transparent,
    builder: (context) => _AssistantModelSettingsSheet(
      settings: settings,
      l10n: l10n,
      onManageModels: onManageModels,
    ),
  );
}

class _AssistantModelSettingsSheet extends StatelessWidget {
  const _AssistantModelSettingsSheet({
    required this.settings,
    required this.l10n,
    this.onManageModels,
  });

  final AppSettings settings;
  final L10n l10n;
  final Future<void> Function()? onManageModels;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    return SafeArea(
      top: false,
      child: ConstrainedBox(
        constraints: BoxConstraints(
          maxHeight: MediaQuery.sizeOf(context).height * 0.86,
        ),
        child: Material(
          key: const ValueKey('assistant-model-settings-sheet'),
          color: c.card,
          borderRadius: const BorderRadius.vertical(top: Radius.circular(24)),
          clipBehavior: Clip.antiAlias,
          child: ListenableBuilder(
            listenable: settings,
            builder: (context, _) {
              final l = l10n;
              return Column(
                mainAxisSize: MainAxisSize.min,
                crossAxisAlignment: CrossAxisAlignment.stretch,
                children: [
                  Padding(
                    padding: const EdgeInsetsDirectional.fromSTEB(20, 14, 8, 8),
                    child: Row(
                      children: [
                        Icon(Icons.tune_rounded, color: c.accent),
                        const SizedBox(width: OdeSpace.sm),
                        Expanded(
                          child: Text(
                            l.t(I18nKeys.ui_model_settings),
                            style: Theme.of(context).textTheme.titleMedium
                                ?.copyWith(fontWeight: FontWeight.w700),
                          ),
                        ),
                        IconButton(
                          key: const ValueKey('assistant-model-settings-close'),
                          tooltip: l.t(I18nKeys.assistant_close),
                          onPressed: () => Navigator.of(context).pop(),
                          icon: const Icon(Icons.close_rounded),
                        ),
                      ],
                    ),
                  ),
                  Divider(height: 1, color: c.line),
                  Flexible(
                    child: SingleChildScrollView(
                      padding: const EdgeInsets.fromLTRB(20, 16, 20, 24),
                      child: Column(
                        crossAxisAlignment: CrossAxisAlignment.start,
                        children: [
                          _SheetSwitch(
                            key: const ValueKey('settings-assistant-enabled'),
                            icon: Icons.psychology_alt_rounded,
                            title: l.t(I18nKeys.assistant_enable_title),
                            subtitle: l.t(I18nKeys.assistant_enable_subtitle),
                            value: settings.assistantEnabled,
                            onChanged: settings.setAssistantEnabled,
                          ),
                          const SizedBox(height: 10),
                          _SheetSwitch(
                            key: const ValueKey('settings-assistant-floating'),
                            icon: Icons.chat_bubble_outline_rounded,
                            title: l.t(I18nKeys.assistant_floating_title),
                            subtitle: l.t(I18nKeys.assistant_floating_subtitle),
                            value: settings.showAssistantFloatingButton,
                            onChanged: settings.assistantEnabled
                                ? settings.setAssistantFloatingButton
                                : null,
                          ),
                          const SizedBox(height: 16),
                          Wrap(
                            spacing: 8,
                            runSpacing: 8,
                            crossAxisAlignment: WrapCrossAlignment.center,
                            children: [
                              TypeBadge(
                                l.t(I18nKeys.assistant_models_active),
                                icon: Icons.check_circle_outline_rounded,
                              ),
                              SelectableText(
                                settings.activeModelId ??
                                    l.t(I18nKeys.assistant_models_none_active),
                                style: Theme.of(context).textTheme.bodyMedium,
                              ),
                            ],
                          ),
                          const SizedBox(height: 12),
                          OutlinedButton.icon(
                            key: const ValueKey(
                              'assistant-manage-models-sheet',
                            ),
                            onPressed: () async {
                              final manage = onManageModels;
                              if (manage != null) {
                                Navigator.of(context).pop();
                                await manage();
                                return;
                              }
                              await showModelManagerPage(
                                context,
                                l10n: l,
                                activeModelId: settings.activeModelId,
                                onActiveModelChanged: settings.setActiveModelId,
                                hfHost: settings.hfHost,
                                hfToken: settings.hfToken,
                                onHfHostChanged: settings.setHfHost,
                                onHfTokenChanged: settings.setHfToken,
                              );
                            },
                            icon: const Icon(
                              Icons.settings_suggest_rounded,
                              size: 17,
                            ),
                            label: Text(l.t(I18nKeys.assistant_models_manage)),
                          ),
                          const SizedBox(height: 12),
                          Theme(
                            data: Theme.of(context)
                                .copyWith(dividerColor: Colors.transparent),
                            child: ExpansionTile(
                              key: const ValueKey('assistant-model-advanced'),
                              tilePadding: EdgeInsets.zero,
                              childrenPadding: const EdgeInsets.only(top: 4),
                              leading: Icon(
                                Icons.tune_rounded,
                                size: 18,
                                color: c.muted,
                              ),
                              title: Text(
                                l.t(I18nKeys.ui_advanced),
                                style: Theme.of(context).textTheme.bodyMedium
                                    ?.copyWith(fontWeight: FontWeight.w600),
                              ),
                              children: [_advanced(context)],
                            ),
                          ),
                          const SizedBox(height: 10),
                          Row(
                            crossAxisAlignment: CrossAxisAlignment.start,
                            children: [
                              Icon(
                                Icons.info_outline_rounded,
                                size: 15,
                                color: c.muted,
                              ),
                              const SizedBox(width: 7),
                              Expanded(
                                child: Text(
                                  l.t(I18nKeys.ui_llm_settings_note),
                                  style: Theme.of(context).textTheme.bodySmall,
                                ),
                              ),
                            ],
                          ),
                        ],
                      ),
                    ),
                  ),
                ],
              );
            },
          ),
        ),
      ),
    );
  }

  Widget _advanced(BuildContext context) {
    final c = context.colors;
    final l = l10n;
    final threads = settings.llmThreads;
    final ctx = settings.llmMaxCtx;
    final threadOptions = <(int, String)>[
      (0, l.t(I18nKeys.ui_llm_threads_auto)),
      (2, '2'),
      (4, '4'),
      (8, '8'),
    ];
    final ctxOptions = <int>[2048, 4096, 8192, 16384];
    final activeThread = threadOptions.any((option) => option.$1 == threads)
        ? threads
        : 0;
    final activeCtx = ctxOptions.contains(ctx) ? ctx : 4096;
    return Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        LayoutBuilder(
          builder: (context, constraints) {
            final wide = constraints.maxWidth >= 520;
            final threadField = DropdownButtonFormField<int>(
              key: ValueKey('llm-threads-$activeThread'),
              initialValue: activeThread,
              isExpanded: true,
              decoration: InputDecoration(
                labelText: l.t(I18nKeys.ui_llm_threads),
                prefixIcon: Icon(Icons.memory_rounded, color: c.muted),
              ),
              items: [
                for (final option in threadOptions)
                  DropdownMenuItem(value: option.$1, child: Text(option.$2)),
              ],
              onChanged: (value) {
                if (value != null) settings.setLlmThreads(value);
              },
            );
            final ctxField = DropdownButtonFormField<int>(
              key: ValueKey('llm-ctx-$activeCtx'),
              initialValue: activeCtx,
              isExpanded: true,
              decoration: InputDecoration(
                labelText: l.t(I18nKeys.ui_llm_max_ctx),
                prefixIcon: Icon(Icons.zoom_in_rounded, color: c.muted),
              ),
              items: [
                for (final option in ctxOptions)
                  DropdownMenuItem(value: option, child: Text(l.n('$option'))),
              ],
              onChanged: (value) {
                if (value != null) settings.setLlmMaxCtx(value);
              },
            );
            if (!wide) {
              return Column(
                crossAxisAlignment: CrossAxisAlignment.stretch,
                children: [threadField, const SizedBox(height: 12), ctxField],
              );
            }
            return Row(
              children: [
                Expanded(child: threadField),
                const SizedBox(width: 12),
                Expanded(child: ctxField),
              ],
            );
          },
        ),
        const SizedBox(height: 14),
        LayoutBuilder(
          builder: (context, constraints) => _HfFields(
            settings: settings,
            l10n: l,
            wide: constraints.maxWidth >= 520,
          ),
        ),
      ],
    );
  }
}

class _SheetSwitch extends StatelessWidget {
  const _SheetSwitch({
    super.key,
    required this.icon,
    required this.title,
    required this.subtitle,
    required this.value,
    required this.onChanged,
  });

  final IconData icon;
  final String title;
  final String subtitle;
  final bool value;
  final ValueChanged<bool>? onChanged;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    return Container(
      padding: const EdgeInsetsDirectional.fromSTEB(14, 6, 8, 6),
      decoration: BoxDecoration(
        color: c.cardAlt,
        borderRadius: BorderRadius.circular(14),
        border: Border.all(color: c.line),
      ),
      child: Row(
        children: [
          Icon(icon, size: 18, color: value ? c.accent : c.muted),
          const SizedBox(width: 10),
          Expanded(
            child: Column(
              crossAxisAlignment: CrossAxisAlignment.start,
              mainAxisSize: MainAxisSize.min,
              children: [
                Text(
                  title,
                  style: Theme.of(context).textTheme.bodyMedium
                      ?.copyWith(fontWeight: FontWeight.w600),
                ),
                Text(
                  subtitle,
                  style: Theme.of(context).textTheme.bodySmall
                      ?.copyWith(fontSize: OdeType.caption),
                ),
              ],
            ),
          ),
          Semantics(
            label: title,
            child: Switch(
              value: value,
              onChanged: onChanged,
              activeThumbColor: c.accent,
            ),
          ),
        ],
      ),
    );
  }
}

/// Mirror-host and token fields that commit on blur as well as Enter.
class _HfFields extends StatefulWidget {
  const _HfFields({
    required this.settings,
    required this.l10n,
    required this.wide,
  });

  final AppSettings settings;
  final L10n l10n;
  final bool wide;

  @override
  State<_HfFields> createState() => _HfFieldsState();
}

class _HfFieldsState extends State<_HfFields> {
  late final TextEditingController _hostController = TextEditingController(
    text: widget.settings.hfHost,
  );
  late final TextEditingController _tokenController = TextEditingController(
    text: widget.settings.hfToken,
  );
  final _hostFocus = FocusNode();
  final _tokenFocus = FocusNode();

  @override
  void initState() {
    super.initState();
    _hostFocus.addListener(_onHostFocusChanged);
    _tokenFocus.addListener(_onTokenFocusChanged);
  }

  @override
  void didUpdateWidget(covariant _HfFields oldWidget) {
    super.didUpdateWidget(oldWidget);
    if (!_hostFocus.hasFocus &&
        _hostController.text != widget.settings.hfHost) {
      _hostController.text = widget.settings.hfHost;
    }
    if (!_tokenFocus.hasFocus &&
        _tokenController.text != widget.settings.hfToken) {
      _tokenController.text = widget.settings.hfToken;
    }
  }

  @override
  void dispose() {
    _hostFocus
      ..removeListener(_onHostFocusChanged)
      ..dispose();
    _tokenFocus
      ..removeListener(_onTokenFocusChanged)
      ..dispose();
    _hostController.dispose();
    _tokenController.dispose();
    super.dispose();
  }

  void _onHostFocusChanged() {
    if (!_hostFocus.hasFocus) {
      _commitHost();
    }
  }

  void _onTokenFocusChanged() {
    if (!_tokenFocus.hasFocus) {
      _commitToken();
    }
  }

  Future<void> _commitHost() async {
    await widget.settings.setHfHost(_hostController.text);
    if (!mounted || _hostFocus.hasFocus) return;
    final canonical = widget.settings.hfHost;
    if (_hostController.text != canonical) {
      _hostController.text = canonical;
    }
  }

  Future<void> _commitToken() async {
    await widget.settings.setHfToken(_tokenController.text);
    if (!mounted || _tokenFocus.hasFocus) return;
    final canonical = widget.settings.hfToken;
    if (_tokenController.text != canonical) {
      _tokenController.text = canonical;
    }
  }

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final l = widget.l10n;
    final hostField = TextFormField(
      key: const ValueKey('settings-hf-host'),
      controller: _hostController,
      focusNode: _hostFocus,
      onTapOutside: (_) => FocusScope.of(context).unfocus(),
      onFieldSubmitted: (_) => _commitHost(),
      decoration: InputDecoration(
        labelText: l.t(I18nKeys.assistant_hf_host),
        hintText: l.t(I18nKeys.assistant_hf_host_hint),
        prefixIcon: Icon(Icons.public_rounded, color: c.muted),
      ),
    );
    final tokenField = TextFormField(
      key: const ValueKey('settings-hf-token'),
      controller: _tokenController,
      focusNode: _tokenFocus,
      obscureText: true,
      onTapOutside: (_) => FocusScope.of(context).unfocus(),
      onFieldSubmitted: (_) => _commitToken(),
      decoration: InputDecoration(
        labelText: l.t(I18nKeys.assistant_hf_token),
        hintText: l.t(I18nKeys.assistant_hf_token_hint),
        prefixIcon: Icon(Icons.key_rounded, color: c.muted),
      ),
    );
    if (!widget.wide) {
      return Column(
        crossAxisAlignment: CrossAxisAlignment.stretch,
        children: [hostField, const SizedBox(height: 12), tokenField],
      );
    }
    return Row(
      children: [
        Expanded(child: hostField),
        const SizedBox(width: 12),
        Expanded(child: tokenField),
      ],
    );
  }
}
