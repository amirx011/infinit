part of '../../main.dart';

extension _MainShortcutsDialog on HomeScreenState {
  Future<void> _showShortcuts() {
    final l10n = L10n(widget.settings.locale);
    return showDialog<void>(
      context: context,
      builder: (context) => AlertDialog(
        title: Row(
          children: [
            const Icon(Icons.keyboard_alt_outlined, size: 20),
            const SizedBox(width: 9),
            Expanded(child: Text(l10n.t('ui.keyboard_shortcuts'))),
          ],
        ),
        content: SizedBox(
          width: 380,
          child: SingleChildScrollView(
            child: Column(
              mainAxisSize: MainAxisSize.min,
              crossAxisAlignment: CrossAxisAlignment.start,
              children: [
                Text(
                  l10n.t('ui.shortcuts_helper'),
                  style: Theme.of(context).textTheme.bodySmall,
                ),
                const SizedBox(height: 16),
                _ShortcutLine(
                  keys: const ['Ctrl', 'K'],
                  label: l10n.t('ui.search_modules'),
                ),
                const SizedBox(height: 10),
                _ShortcutLine(
                  keys: const ['Ctrl', ','],
                  label: l10n.t('ui.open_settings'),
                ),
                const SizedBox(height: 10),
                _ShortcutLine(
                  keys: const ['Ctrl', 'B'],
                  label: l10n.t('ui.toggle_sidebar_shortcut'),
                ),
                const SizedBox(height: 10),
                _ShortcutLine(
                  keys: const ['Ctrl', 'Enter'],
                  label: l10n.t('ui.solve_shortcut'),
                ),
                const SizedBox(height: 10),
                _ShortcutLine(
                  keys: const ['Ctrl', 'E'],
                  label: l10n.t('ui.focus_input_shortcut'),
                ),
                const SizedBox(height: 10),
                _ShortcutLine(
                  keys: const ['Ctrl', 'L'],
                  label: l10n.t('ui.focus_input_shortcut'),
                ),
                const SizedBox(height: 10),
                _ShortcutLine(
                  keys: const ['Ctrl', 'Shift', '⌫'],
                  label: l10n.t('ui.clear_input_shortcut'),
                ),
                const SizedBox(height: 16),
                Text(
                  l10n.t('ui.notebook'),
                  style: Theme.of(context).textTheme.bodySmall
                      ?.copyWith(fontWeight: FontWeight.w700),
                ),
                const SizedBox(height: 10),
                _ShortcutLine(
                  keys: const ['Ctrl', 'Enter'],
                  label: l10n.t('ui.run_cell_shortcut'),
                ),
                const SizedBox(height: 10),
                _ShortcutLine(
                  keys: const ['Shift', 'Enter'],
                  label: l10n.t('ui.run_cell_and_advance_shortcut'),
                ),
                const SizedBox(height: 16),
                _ShortcutLine(
                  keys: const ['Esc'],
                  label: l10n.t('ui.close_dialog'),
                ),
                const SizedBox(height: 10),
                _ShortcutLine(
                  keys: const ['F1'],
                  label: l10n.t('ui.open_this_sheet'),
                ),
              ],
            ),
          ),
        ),
        actions: [
          TextButton(
            onPressed: () => Navigator.of(context).pop(),
            child: Text(l10n.t('ui.close')),
          ),
        ],
      ),
    );
  }
}
