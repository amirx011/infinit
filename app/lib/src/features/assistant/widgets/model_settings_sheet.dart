import 'package:flutter/material.dart';

import '../../../shared/i18n/l10n.dart';
import '../../../shared/ui/design.dart';
import '../../../shared/ui/theme.dart';
import '../data/model_registry.dart';
import 'package:infinit/src/shared/i18n/i18n_keys.g.dart';

const _templateKeys = <String, String>{
  'auto_from_gguf': I18nKeys.assistant_models_template_auto,
  'chatml': I18nKeys.assistant_models_template_chatml,
  'llama3': I18nKeys.assistant_models_template_llama3,
  'gemma': I18nKeys.assistant_models_template_gemma,
};

const _nCtxOptions = <int>[2048, 4096, 8192, 16384];

/// Opens the per-model safety profile sheet.  Returns null on cancel.
Future<ModelOverrides?> showModelSettingsSheet(
  BuildContext context, {
  required L10n l10n,
  required String modelName,
  required ModelOverrides initial,
}) {
  final c = context.colors;
  return showModalBottomSheet<ModelOverrides>(
    context: context,
    isScrollControlled: true,
    backgroundColor: c.card,
    shape: const RoundedRectangleBorder(
      borderRadius: BorderRadius.vertical(top: Radius.circular(22)),
    ),
    builder: (context) => Center(
      child: ConstrainedBox(
        constraints: const BoxConstraints(maxWidth: 640),
        child: _ModelSettingsSheet(
          l10n: l10n,
          modelName: modelName,
          initial: initial,
        ),
      ),
    ),
  );
}

class _ModelSettingsSheet extends StatefulWidget {
  const _ModelSettingsSheet({
    required this.l10n,
    required this.modelName,
    required this.initial,
  });

  final L10n l10n;
  final String modelName;
  final ModelOverrides initial;

  @override
  State<_ModelSettingsSheet> createState() => _ModelSettingsSheetState();
}

class _ModelSettingsSheetState extends State<_ModelSettingsSheet> {
  late String _mode;
  late bool _toolCalling;
  late bool _thinking;
  late int _nCtx;

  @override
  void initState() {
    super.initState();
    _mode = kChatTemplateModes.contains(widget.initial.chatTemplateMode)
        ? widget.initial.chatTemplateMode
        : 'auto_from_gguf';
    _toolCalling = widget.initial.enableToolCalling;
    _thinking = widget.initial.enableThinking;
    _nCtx = widget.initial.nCtx.clamp(256, 32768);
  }

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final theme = Theme.of(context).textTheme;
    final l = widget.l10n;
    final options = <int>{
      ..._nCtxOptions,
      if (!_nCtxOptions.contains(_nCtx)) _nCtx,
    }.toList()..sort();
    return SafeArea(
      top: false,
      child: SingleChildScrollView(
        padding: EdgeInsets.fromLTRB(
          20,
          18,
          20,
          24 + MediaQuery.viewInsetsOf(context).bottom,
        ),
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.stretch,
          children: [
            Row(
              children: [
                Icon(Icons.tune_rounded, color: c.accent),
                const SizedBox(width: OdeSpace.sm),
                Expanded(
                  child: Column(
                    crossAxisAlignment: CrossAxisAlignment.start,
                    children: [
                      Text(
                        l.t(I18nKeys.assistant_models_per_model_settings),
                        style: theme.titleMedium?.copyWith(
                          fontWeight: FontWeight.w700,
                        ),
                      ),
                      const SizedBox(height: 2),
                      Text(
                        widget.modelName,
                        style: theme.bodySmall,
                        overflow: TextOverflow.ellipsis,
                      ),
                    ],
                  ),
                ),
              ],
            ),
            const SizedBox(height: OdeSpace.lg),
            DropdownButtonFormField<String>(
              key: const ValueKey('model-template-mode'),
              initialValue: _mode,
              isExpanded: true,
              decoration: InputDecoration(
                labelText: l.t(I18nKeys.assistant_models_chat_template),
                prefixIcon: Icon(
                  Icons.chat_bubble_outline_rounded,
                  color: c.muted,
                ),
              ),
              items: [
                for (final entry in _templateKeys.entries)
                  DropdownMenuItem(
                    value: entry.key,
                    child: Text(l.t(entry.value)),
                  ),
              ],
              onChanged: (value) {
                if (value != null) setState(() => _mode = value);
              },
            ),
            const SizedBox(height: 12),
            SwitchListTile(
              key: const ValueKey('model-tool-calling'),
              contentPadding: EdgeInsets.zero,
              title: Text(l.t(I18nKeys.assistant_models_tool_calling)),
              subtitle: Text(l.t(I18nKeys.assistant_models_tool_calling_hint)),
              value: _toolCalling,
              onChanged: (value) => setState(() => _toolCalling = value),
            ),
            SwitchListTile(
              key: const ValueKey('model-thinking'),
              contentPadding: EdgeInsets.zero,
              title: Text(l.t(I18nKeys.assistant_models_thinking_toggle)),
              subtitle: Text(l.t(I18nKeys.assistant_models_thinking_hint)),
              value: _thinking,
              onChanged: (value) => setState(() => _thinking = value),
            ),
            const SizedBox(height: 8),
            DropdownButtonFormField<int>(
              key: ValueKey('model-nctx-$_nCtx'),
              initialValue: _nCtx,
              isExpanded: true,
              decoration: InputDecoration(
                labelText: l.t(I18nKeys.assistant_models_n_ctx),
                prefixIcon: Icon(Icons.zoom_in_rounded, color: c.muted),
              ),
              items: [
                for (final value in options)
                  DropdownMenuItem(value: value, child: Text(l.n('$value'))),
              ],
              onChanged: (value) {
                if (value != null) setState(() => _nCtx = value);
              },
            ),
            const SizedBox(height: OdeSpace.lg),
            Row(
              mainAxisAlignment: MainAxisAlignment.end,
              children: [
                TextButton(
                  onPressed: () => Navigator.of(context).pop(),
                  child: Text(l.t(I18nKeys.assistant_models_cancel)),
                ),
                const SizedBox(width: OdeSpace.sm),
                FilledButton.icon(
                  key: const ValueKey('model-settings-save'),
                  onPressed: () => Navigator.of(context).pop(
                    ModelOverrides(
                      chatTemplateMode: _mode,
                      enableToolCalling: _toolCalling,
                      enableThinking: _thinking,
                      nCtx: _nCtx,
                    ),
                  ),
                  icon: const Icon(Icons.check_rounded, size: 18),
                  label: Text(l.t(I18nKeys.assistant_models_save)),
                ),
              ],
            ),
          ],
        ),
      ),
    );
  }
}
