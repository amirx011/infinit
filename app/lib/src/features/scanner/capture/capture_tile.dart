// Settings block for the local handwriting corpus. Opt-in, local only, and
// small enough to read at a glance: a switch, how many samples are stored, and
// export/clear.
import 'package:flutter/material.dart';

import '../../../shared/i18n/l10n.dart';
import '../../../shared/ui/theme.dart';
import '../../../shared/widgets/widgets.dart';
import 'capture_store.dart';
import '../../../shared/ui/design.dart';
import 'package:infinit/src/shared/i18n/i18n_keys.g.dart';

class CaptureTile extends StatefulWidget {
  const CaptureTile({super.key, required this.l10n, this.store});

  final L10n l10n;
  final CaptureStore? store;

  @override
  State<CaptureTile> createState() => _CaptureTileState();
}

class _CaptureTileState extends State<CaptureTile> {
  CaptureStore get _store => widget.store ?? CaptureStore();
  bool? _enabled;
  int _count = 0;
  bool _busy = false;

  L10n get _l => widget.l10n;

  @override
  void initState() {
    super.initState();
    _load();
  }

  Future<void> _load() async {
    final enabled = await _store.isEnabled();
    final count = await _store.count();
    if (!mounted) return;
    setState(() {
      _enabled = enabled;
      _count = count;
    });
  }

  Future<void> _toggle(bool value) async {
    setState(() => _enabled = value);
    await _store.setEnabled(value);
    final count = value ? await _store.count() : 0;
    if (!mounted) return;
    setState(() => _count = count);
  }

  Future<void> _export() async {
    setState(() => _busy = true);
    final path = await _store.export();
    if (!mounted) return;
    setState(() => _busy = false);
    ScaffoldMessenger.of(context).showSnackBar(
      SnackBar(
        content: Text(
          path == null
              ? _l.t(I18nKeys.ui_capture_export_failed)
              : _l.t(I18nKeys.ui_capture_exported, {'path': path}),
        ),
      ),
    );
  }

  Future<void> _confirmClear() async {
    final ok = await showDialog<bool>(
      context: context,
      builder: (context) => AlertDialog(
        title: Text(_l.t(I18nKeys.ui_capture_clear)),
        content: Text(_l.t(I18nKeys.ui_capture_clear_confirm)),
        actions: [
          TextButton(
            onPressed: () => Navigator.of(context).pop(false),
            child: Text(_l.t(I18nKeys.ui_cancel)),
          ),
          FilledButton(
            onPressed: () => Navigator.of(context).pop(true),
            child: Text(_l.t(I18nKeys.ui_clear)),
          ),
        ],
      ),
    );
    if (ok != true) return;
    await _store.clear();
    if (!mounted) return;
    setState(() => _count = 0);
    ScaffoldMessenger.of(context)
        .showSnackBar(SnackBar(content: Text(_l.t(I18nKeys.ui_capture_cleared))));
  }

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final enabled = _enabled;
    if (enabled == null) return const SizedBox.shrink();
    final l = _l;
    return Column(
      crossAxisAlignment: CrossAxisAlignment.start,
      children: [
        Container(
          padding: const EdgeInsets.fromLTRB(14, 6, 8, 6),
          decoration: BoxDecoration(
            color: c.cardAlt,
            borderRadius: BorderRadius.circular(OdeRadius.md),
            border: Border.all(color: c.line, width: OdeBorder.hairline),
          ),
          child: Row(
            children: [
              Icon(
                Icons.history_edu_outlined,
                size: 18,
                color: enabled ? c.accent : c.muted,
              ),
              const SizedBox(width: 10),
              Expanded(
                child: Column(
                  crossAxisAlignment: CrossAxisAlignment.start,
                  mainAxisSize: MainAxisSize.min,
                  children: [
                    Text(
                      l.t(I18nKeys.ui_handwriting_corpus),
                      style: Theme.of(context).textTheme.bodyMedium
                          ?.copyWith(fontWeight: FontWeight.w600),
                    ),
                    Text(
                      l.t(I18nKeys.ui_handwriting_corpus_subtitle),
                      style: Theme.of(context).textTheme.bodySmall
                          ?.copyWith(fontSize: OdeType.caption),
                    ),
                  ],
                ),
              ),
              Switch(
                value: enabled,
                onChanged: _toggle,
                activeThumbColor: c.accent,
              ),
            ],
          ),
        ),
        if (enabled) ...[
          const SizedBox(height: 10),
          Wrap(
            spacing: 10,
            runSpacing: 10,
            crossAxisAlignment: WrapCrossAlignment.center,
            children: [
              TypeBadge(
                l.t(I18nKeys.ui_capture_count, {'count': l.n(_count)}),
                icon: Icons.inventory_2_outlined,
              ),
              OutlinedButton.icon(
                onPressed: _busy || _count == 0 ? null : _export,
                icon: const Icon(Icons.ios_share_rounded, size: 17),
                label: Text(l.t(I18nKeys.ui_capture_export)),
              ),
              OutlinedButton.icon(
                onPressed: _busy || _count == 0 ? null : _confirmClear,
                icon: const Icon(Icons.delete_outline_rounded, size: 17),
                label: Text(l.t(I18nKeys.ui_capture_clear)),
              ),
            ],
          ),
          if (_count >= CaptureStore.maxSamples) ...[
            const SizedBox(height: 8),
            Text(
              l.t(I18nKeys.ui_capture_full),
              style: Theme.of(context).textTheme.bodySmall
                  ?.copyWith(color: c.warning),
            ),
          ],
        ],
      ],
    );
  }
}
