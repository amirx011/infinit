import 'dart:convert';
import 'dart:typed_data';

import 'package:file_selector/file_selector.dart';
import 'package:flutter/material.dart';

import '../../../../app/shell/app_state.dart';
import '../../../app_version.dart';
import '../../../shared/i18n/l10n.dart';
import '../../../shared/ui/breakpoints.dart';
import '../../../shared/ui/design.dart';
import '../../../shared/ui/theme.dart';
import '../../../shared/widgets/widgets.dart';
import '../../about/pages/about_page.dart';
import '../../about/pages/licenses_page.dart';
import '../../assistant/pages/model_manager_page.dart';
import '../../assistant/widgets/assistant_model_settings_sheet.dart';
import '../../notebook/data/notebook_export_saver.dart';
import '../../scanner/capture/capture_tile.dart';
import '../../../engine/native_engine.dart';
import 'package:infinit/src/shared/i18n/i18n_keys.g.dart';

/// One destination in the settings index.
class _SettingsDestination {
  const _SettingsDestination({
    required this.key,
    required this.icon,
    required this.label,
  });

  final GlobalKey key;
  final IconData icon;
  final String label;
}

class SettingsPage extends StatefulWidget {
  const SettingsPage({super.key, required this.settings, required this.l10n});

  final AppSettings settings;
  final L10n l10n;

  @override
  State<SettingsPage> createState() => _SettingsPageState();
}

class _SettingsPageState extends State<SettingsPage> {
  final _appearanceKey = GlobalKey();
  final _mathKey = GlobalKey();
  final _assistantKey = GlobalKey();
  final _dataKey = GlobalKey();
  int _active = 0;
  bool _busy = false;

  List<_SettingsDestination> get _destinations {
    final l = L10n(widget.settings.locale);
    return [
      _SettingsDestination(
        key: _appearanceKey,
        icon: Icons.palette_outlined,
        label: l.t(I18nKeys.ui_appearance_language),
      ),
      _SettingsDestination(
        key: _mathKey,
        icon: Icons.calculate_outlined,
        label: l.t(I18nKeys.ui_math_preferences),
      ),
      _SettingsDestination(
        key: _assistantKey,
        icon: Icons.psychology_alt_outlined,
        label: l.t(I18nKeys.ui_assistant),
      ),
      _SettingsDestination(
        key: _dataKey,
        icon: Icons.cleaning_services_outlined,
        label: l.t(I18nKeys.ui_data_about),
      ),
    ];
  }

  void _jumpTo(int index) {
    setState(() => _active = index);
    final context = _destinations[index].key.currentContext;
    if (context == null) return;
    Scrollable.ensureVisible(
      context,
      duration: widget.settings.reduceMotion
          ? Duration.zero
          : const Duration(milliseconds: 220),
      curve: Curves.easeOutCubic,
      alignment: 0.04,
    );
  }

  Future<void> _confirmReset(L10n l) async {
    final c = context.colors;
    final ok = await showDialog<bool>(
      context: context,
      builder: (context) => AlertDialog(
        title: Text(l.t(I18nKeys.ui_restore_defaults)),
        content: Text(
          l.t(I18nKeys.ui_theme_accent_language_text_size_and_workspace_pr),
        ),
        actions: [
          TextButton(
            onPressed: () => Navigator.of(context).pop(false),
            child: Text(l.t(I18nKeys.ui_cancel)),
          ),
          FilledButton(
            style: FilledButton.styleFrom(
              backgroundColor: c.warning,
              foregroundColor: c.card,
            ),
            onPressed: () => Navigator.of(context).pop(true),
            child: Text(l.t(I18nKeys.ui_restore)),
          ),
        ],
      ),
    );
    if (ok == true) {
      await widget.settings.resetDefaults();
      if (!mounted) return;
      final active = L10n(widget.settings.locale);
      setState(() => _active = 0);
      ScaffoldMessenger.of(context).showSnackBar(
        SnackBar(content: Text(active.t(I18nKeys.ui_default_preferences_restored))),
      );
    }
  }

  Future<void> _confirmClear(
    L10n l, {
    required String title,
    required Future<void> Function() clear,
    required String done,
  }) async {
    final ok = await showDialog<bool>(
      context: context,
      builder: (context) => AlertDialog(
        title: Text(title),
        content: Text(l.t(I18nKeys.ui_data_subtitle)),
        actions: [
          TextButton(
            onPressed: () => Navigator.of(context).pop(false),
            child: Text(l.t(I18nKeys.ui_cancel)),
          ),
          FilledButton(
            onPressed: () => Navigator.of(context).pop(true),
            child: Text(title),
          ),
        ],
      ),
    );
    if (ok != true) return;
    await clear();
    if (!mounted) return;
    ScaffoldMessenger.of(context).showSnackBar(SnackBar(content: Text(done)));
  }

  Future<void> _exportData(AppSettings s, L10n l) async {
    if (_busy) return;
    setState(() => _busy = true);
    try {
      final bytes = Uint8List.fromList(utf8.encode(s.exportPreferences()));
      final path = await saveNotebookExportFile(
        fileName: 'infinit-preferences.json',
        mimeType: 'application/json',
        bytes: bytes,
        typeGroup: kJsonExportType,
      );
      if (!mounted) return;
      ScaffoldMessenger.of(context).showSnackBar(
        SnackBar(
          content: Text(
            path == null
                ? l.t(I18nKeys.ui_preferences_export_cancelled)
                : l.t(I18nKeys.ui_preferences_exported, {'path': path}),
          ),
        ),
      );
    } catch (_) {
      if (!mounted) return;
      ScaffoldMessenger.of(context).showSnackBar(
        SnackBar(content: Text(l.t(I18nKeys.ui_preferences_export_failed))),
      );
    } finally {
      if (mounted) setState(() => _busy = false);
    }
  }

  Future<void> _importData(AppSettings s, L10n l) async {
    if (_busy) return;
    setState(() => _busy = true);
    try {
      final file = await openFile(acceptedTypeGroups: [kJsonExportType]);
      if (file == null) return;
      final raw = await file.readAsString();
      final ok = await s.importPreferences(raw);
      if (!mounted) return;
      final active = L10n(s.locale);
      ScaffoldMessenger.of(context).showSnackBar(
        SnackBar(
          content: Text(
            ok
                ? active.t(I18nKeys.ui_preferences_imported)
                : active.t(I18nKeys.ui_preferences_import_failed),
          ),
        ),
      );
    } catch (_) {
      if (!mounted) return;
      ScaffoldMessenger.of(context).showSnackBar(
        SnackBar(content: Text(l.t(I18nKeys.ui_preferences_import_failed))),
      );
    } finally {
      if (mounted) setState(() => _busy = false);
    }
  }

  void _clearCache(L10n l) {
    PaintingBinding.instance.imageCache
      ..clear()
      ..clearLiveImages();
    ScaffoldMessenger.of(context)
        .showSnackBar(SnackBar(content: Text(l.t(I18nKeys.ui_cache_cleared))));
  }

  @override
  Widget build(BuildContext context) {
    return ListenableBuilder(
      listenable: widget.settings,
      builder: (context, _) {
        final s = widget.settings;
        final l = L10n(s.locale);
        final c = context.colors;
        final compact = OdeBreakpoints.isCompact(
          MediaQuery.sizeOf(context).width,
        );
        return Column(
          crossAxisAlignment: CrossAxisAlignment.stretch,
          children: [
            if (!compact) ...[
              SoftCard(
                padding: const EdgeInsets.fromLTRB(24, 24, 24, 20),
                child: Column(
                  crossAxisAlignment: CrossAxisAlignment.start,
                  children: [
                    PageTitle(
                      tone: c.accentAlt,
                      icon: Icons.settings_rounded,
                      title: l.t(I18nKeys.ui_settings),
                      subtitle: l.t(
                        I18nKeys.ui_tune_how_infinit_looks_reads_and_starts_ever,
                      ),
                    ),
                    const SizedBox(height: 16),
                    Wrap(
                      spacing: 8,
                      runSpacing: 8,
                      children: [
                        TypeBadge(
                          l.t(I18nKeys.ui_local_preferences),
                          icon: Icons.lock_outline_rounded,
                        ),
                      ],
                    ),
                  ],
                ),
              ),
              const SizedBox(height: 16),
            ],
            LayoutBuilder(
              builder: (context, constraints) {
                final wide = constraints.maxWidth >= 880;
                final body = Column(
                  crossAxisAlignment: CrossAxisAlignment.stretch,
                  children: [
                    _section(
                      key: _appearanceKey,
                      icon: Icons.palette_outlined,
                      title: l.t(I18nKeys.ui_appearance_language),
                      subtitle: l.t(I18nKeys.ui_appearance_language_subtitle),
                      child: Column(
                        crossAxisAlignment: CrossAxisAlignment.start,
                        children: [
                          _paletteSwatches(context, s, l),
                          const SizedBox(height: 20),
                          _language(context, s, l),
                          const SizedBox(height: 20),
                          _typography(context, s, l),
                        ],
                      ),
                    ),
                    const SizedBox(height: 16),
                    _section(
                      key: _mathKey,
                      icon: Icons.calculate_outlined,
                      title: l.t(I18nKeys.ui_math_preferences),
                      subtitle: l.t(I18nKeys.ui_math_preferences_subtitle),
                      child: _mathPreferences(context, s, l),
                    ),
                    const SizedBox(height: 16),
                    _section(
                      key: _assistantKey,
                      icon: Icons.psychology_alt_outlined,
                      title: l.t(I18nKeys.ui_assistant),
                      subtitle: l.t(I18nKeys.ui_assistant_settings_subtitle),
                      child: _assistant(context, s, l),
                    ),
                    const SizedBox(height: 16),
                    _section(
                      key: _dataKey,
                      icon: Icons.cleaning_services_outlined,
                      title: l.t(I18nKeys.ui_data_about),
                      subtitle: l.t(I18nKeys.ui_data_about_subtitle),
                      child: _data(context, s, l),
                    ),
                  ],
                );
                if (!wide) {
                  return Column(
                    crossAxisAlignment: CrossAxisAlignment.stretch,
                    children: [
                      _SettingsIndex(
                        destinations: _destinations,
                        active: _active,
                        onSelected: _jumpTo,
                        horizontal: true,
                      ),
                      const SizedBox(height: 16),
                      body,
                    ],
                  );
                }
                return Row(
                  crossAxisAlignment: CrossAxisAlignment.start,
                  children: [
                    SizedBox(
                      width: 244,
                      child: _SettingsIndex(
                        destinations: _destinations,
                        active: _active,
                        onSelected: _jumpTo,
                        horizontal: false,
                      ),
                    ),
                    const SizedBox(width: 16),
                    Expanded(child: body),
                  ],
                );
              },
            ),
          ],
        );
      },
    );
  }

  Widget _section({
    required GlobalKey key,
    required IconData icon,
    required String title,
    required String subtitle,
    required Widget child,
  }) {
    return Container(
      key: key,
      child: SoftCard(
        padding: const EdgeInsets.fromLTRB(20, 18, 20, 20),
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.start,
          children: [
            _SectionHeader(icon: icon, title: title, subtitle: subtitle),
            const SizedBox(height: 18),
            child,
          ],
        ),
      ),
    );
  }

  Widget _fieldLabel(BuildContext context, String text) {
    final c = context.colors;
    return Text(
      text,
      style: Theme.of(context).textTheme.bodySmall
          ?.copyWith(fontWeight: FontWeight.w600, color: c.text),
    );
  }

  Widget _paletteSwatches(BuildContext context, AppSettings s, L10n l) {
    return Column(
      crossAxisAlignment: CrossAxisAlignment.start,
      children: [
        _fieldLabel(context, l.t(I18nKeys.ui_accent_palette)),
        const SizedBox(height: 10),
        LayoutBuilder(
          builder: (context, constraints) {
            // A full-screen desktop shows all eight themes in one row.  On
            // smaller windows the same eight form two complete rows of four,
            // and narrow panes step down to two columns.
            final columns = constraints.maxWidth >= 1200
                ? 8
                : constraints.maxWidth >= 640
                ? 4
                : 2;
            const gap = 10.0;
            final palettes = OdePalette.all;
            final rows = <Widget>[];
            for (var start = 0; start < palettes.length; start += columns) {
              if (rows.isNotEmpty) rows.add(const SizedBox(height: gap));
              rows.add(
                Row(
                  children: [
                    for (var column = 0; column < columns; column++) ...[
                      if (column > 0) const SizedBox(width: gap),
                      Expanded(
                        child: start + column < palettes.length
                            ? _PaletteSwatch(
                                key: ValueKey(
                                  'palette-option-${palettes[start + column].id}',
                                ),
                                palette: palettes[start + column],
                                label: l.t(palettes[start + column].labelKey),
                                modeLabel: l.t(
                                  palettes[start + column].isDark
                                      ? I18nKeys.ui_dark
                                      : I18nKeys.ui_light,
                                ),
                                selected:
                                    s.palette == palettes[start + column].id,
                                onTap: () =>
                                    s.setPalette(palettes[start + column].id),
                              )
                            : const SizedBox.shrink(),
                      ),
                    ],
                  ],
                ),
              );
            }
            return Column(children: rows);
          },
        ),
      ],
    );
  }

  Widget _language(BuildContext context, AppSettings s, L10n l) {
    final c = context.colors;
    final current = languageFor(s.locale.languageCode);
    return Column(
      crossAxisAlignment: CrossAxisAlignment.start,
      children: [
        _fieldLabel(context, l.t(I18nKeys.ui_language)),
        const SizedBox(height: 8),
        DropdownButtonFormField<String>(
          key: ValueKey('locale-${current.code}'),
          initialValue: current.code,
          isExpanded: true,
          decoration: InputDecoration(
            prefixIcon: Icon(Icons.translate_rounded, color: c.muted),
          ),
          items: [
            for (final language in appLanguages)
              DropdownMenuItem(
                value: language.code,
                child: Text(
                  '${language.nativeName}  ·  ${language.englishName}',
                  overflow: TextOverflow.ellipsis,
                ),
              ),
          ],
          onChanged: (code) {
            if (code != null) s.setLocale(Locale(code));
          },
        ),
        const SizedBox(height: 10),
        Row(
          children: [
            Icon(
              current.rtl
                  ? Icons.format_textdirection_r_to_l_rounded
                  : Icons.format_textdirection_l_to_r_rounded,
              size: 16,
              color: c.muted,
            ),
            const SizedBox(width: 7),
            Flexible(
              child: Text(
                current.rtl ? l.t(I18nKeys.ui_right_to_left) : l.t(I18nKeys.ui_left_to_right),
                style: Theme.of(context).textTheme.bodySmall,
              ),
            ),
          ],
        ),
        if (s.isPersian) ...[
          const SizedBox(height: 14),
          _SwitchRow(
            icon: Icons.pin_outlined,
            title: l.t(I18nKeys.ui_persian_digits),
            subtitle: l.t(I18nKeys.ui_persian_digits_subtitle),
            value: s.persianDigits,
            onChanged: s.setPersianDigits,
          ),
        ],
      ],
    );
  }

  Widget _typography(BuildContext context, AppSettings s, L10n l) {
    String labelFor(int index) => switch (index) {
      0 => l.t(I18nKeys.ui_small),
      1 => l.t(I18nKeys.ui_normal),
      2 => l.t(I18nKeys.ui_large),
      3 => l.t(I18nKeys.ui_extra_large),
      _ => l.n('${(kTextScaleOptions[index] * 100).round()}%'),
    };
    return Column(
      crossAxisAlignment: CrossAxisAlignment.start,
      children: [
        _fieldLabel(context, l.t(I18nKeys.ui_text_formula_scale)),
        const SizedBox(height: 8),
        _OptionGrid(
          children: [
            for (var i = 0; i < kTextScaleOptions.length; i++)
              _OptionTile(
                icon: Icons.format_size_rounded,
                label: labelFor(i),
                subtitle: l.n('${(kTextScaleOptions[i] * 100).round()}%'),
                selected: (s.textScale - kTextScaleOptions[i]).abs() < 0.005,
                onTap: () => s.setTextScale(kTextScaleOptions[i]),
              ),
          ],
        ),
        const SizedBox(height: 18),
        _SwitchRow(
          key: const ValueKey('settings-high-contrast'),
          icon: Icons.contrast_rounded,
          title: l.t(I18nKeys.ui_high_contrast),
          subtitle: l.t(I18nKeys.ui_high_contrast_subtitle),
          value: s.highContrast,
          onChanged: s.setHighContrast,
        ),
        const SizedBox(height: 10),
        _SwitchRow(
          key: const ValueKey('settings-reduce-motion'),
          icon: Icons.motion_photos_off_rounded,
          title: l.t(I18nKeys.ui_reduce_motion),
          subtitle: l.t(I18nKeys.ui_reduce_motion_subtitle),
          value: s.reduceMotion,
          onChanged: s.setReduceMotion,
        ),
      ],
    );
  }

  Widget _mathPreferences(BuildContext context, AppSettings s, L10n l) {
    final c = context.colors;
    final currentMode = s.inputModeFor(compact: false);
    final decimals = [
      (0, l.t(I18nKeys.ui_automatic)),
      (2, l.t(I18nKeys.ui_2_decimals)),
      (4, l.t(I18nKeys.ui_4_decimals)),
      (6, l.t(I18nKeys.ui_6_decimals)),
    ];
    return Column(
      crossAxisAlignment: CrossAxisAlignment.start,
      children: [
        _fieldLabel(context, l.t(I18nKeys.ui_input_mode)),
        const SizedBox(height: 8),
        _OptionGrid(
          children: [
            _OptionTile(
              key: const ValueKey('input-mode-2d'),
              icon: Icons.draw_outlined,
              label: l.t(I18nKeys.ui_editor_2d),
              selected: currentMode == '2d',
              onTap: () => s.setInputMode('2d'),
            ),
            _OptionTile(
              key: const ValueKey('input-mode-text'),
              icon: Icons.keyboard_outlined,
              label: l.t(I18nKeys.ui_editor_text),
              selected: currentMode == 'text',
              onTap: () => s.setInputMode('text'),
            ),
          ],
        ),
        const SizedBox(height: 18),
        _fieldLabel(context, l.t(I18nKeys.ui_angle_unit)),
        const SizedBox(height: 8),
        _OptionGrid(
          children: [
            _OptionTile(
              key: const ValueKey('angle-unit-deg'),
              icon: Icons.straighten_rounded,
              label: l.t(I18nKeys.ui_angle_degrees),
              selected: s.angleUnit == 'deg',
              onTap: () => s.setAngleUnit('deg'),
            ),
            _OptionTile(
              key: const ValueKey('angle-unit-rad'),
              icon: Icons.rotate_right_rounded,
              label: l.t(I18nKeys.ui_angle_radians),
              selected: s.angleUnit == 'rad',
              onTap: () => s.setAngleUnit('rad'),
            ),
          ],
        ),
        const SizedBox(height: 18),
        _fieldLabel(context, l.t(I18nKeys.ui_decimal_places)),
        const SizedBox(height: 8),
        _OptionGrid(
          children: [
            for (final (value, label) in decimals)
              _OptionTile(
                icon: Icons.straighten_rounded,
                label: label,
                subtitle: value == 0
                    ? l.t(I18nKeys.ui_keeps_full_precision)
                    : l.n(value.toStringAsFixed(value)),
                selected: s.decimalPlaces == value,
                onTap: () => s.setDecimalPlaces(value),
              ),
          ],
        ),
        const SizedBox(height: 18),
        _SwitchRow(
          key: const ValueKey('settings-copy-latex'),
          icon: Icons.functions_rounded,
          title: l.t(I18nKeys.ui_copy_as_latex),
          subtitle: l.t(I18nKeys.ui_copy_as_latex_subtitle),
          value: s.copyLatex,
          onChanged: s.setCopyLatex,
        ),
        const SizedBox(height: 10),
        Row(
          children: [
            Icon(Icons.info_outline_rounded, size: 15, color: c.muted),
            const SizedBox(width: 7),
            Expanded(
              child: Text(
                l.t(I18nKeys.ui_symbolic_answers_are_always_exact_this_only_chan),
                style: Theme.of(context).textTheme.bodySmall,
              ),
            ),
          ],
        ),
      ],
    );
  }

  Widget _assistant(BuildContext context, AppSettings s, L10n l) {
    return Column(
      crossAxisAlignment: CrossAxisAlignment.start,
      children: [
        _SwitchRow(
          key: const ValueKey('settings-assistant-enabled'),
          icon: Icons.psychology_alt_rounded,
          title: l.t(I18nKeys.ui_assistant_enable),
          subtitle: l.t(I18nKeys.ui_assistant_enable_subtitle),
          value: s.assistantEnabled,
          onChanged: s.setAssistantEnabled,
        ),
        const SizedBox(height: 10),
        _SwitchRow(
          key: const ValueKey('settings-assistant-floating'),
          icon: Icons.chat_bubble_outline_rounded,
          title: l.t(I18nKeys.ui_assistant_quick_access),
          subtitle: l.t(I18nKeys.ui_assistant_quick_access_subtitle),
          value: s.showAssistantFloatingButton,
          onChanged: s.assistantEnabled ? s.setAssistantFloatingButton : null,
        ),
        const SizedBox(height: 16),
        _fieldLabel(context, l.t(I18nKeys.ui_model_settings)),
        const SizedBox(height: 8),
        Wrap(
          spacing: 10,
          runSpacing: 10,
          children: [
            OutlinedButton.icon(
              key: const ValueKey('settings-assistant-model-settings'),
              onPressed: () => showAssistantModelSettingsSheet(
                context,
                settings: s,
                l10n: l,
              ),
              icon: const Icon(Icons.tune_rounded, size: 17),
              label: Text(l.t(I18nKeys.ui_model_settings)),
            ),
            OutlinedButton.icon(
              key: const ValueKey('settings-assistant-manage-models'),
              onPressed: () => showModelManagerPage(
                context,
                l10n: l,
                activeModelId: s.activeModelId,
                onActiveModelChanged: s.setActiveModelId,
                hfHost: s.hfHost,
                hfToken: s.hfToken,
                onHfHostChanged: s.setHfHost,
                onHfTokenChanged: s.setHfToken,
              ),
              icon: const Icon(Icons.settings_suggest_rounded, size: 17),
              label: Text(l.t(I18nKeys.assistant_models_manage)),
            ),
          ],
        ),
      ],
    );
  }

  void _openAbout(L10n l) {
    var engineVersion = '';
    try {
      engineVersion = NativeEngine.instance.version;
    } catch (_) {
      // The About page explains a missing native engine instead of hiding it.
    }
    Navigator.of(context).push(
      MaterialPageRoute<void>(
        builder: (context) => Scaffold(
          appBar: AppBar(title: Text(l.t(I18nKeys.ui_about))),
          body: Container(
            decoration: pageBackground(context.colors),
            child: SafeArea(
              child: Center(
                child: ConstrainedBox(
                  constraints: const BoxConstraints(maxWidth: 760),
                  child: ListView(
                    padding: const EdgeInsets.fromLTRB(20, 20, 20, 40),
                    children: [
                      AboutPage(
                        key: const ValueKey('about'),
                        l10n: l,
                        engineVersion: engineVersion,
                      ),
                    ],
                  ),
                ),
              ),
            ),
          ),
        ),
      ),
    );
  }

  Widget _data(BuildContext context, AppSettings s, L10n l) {
    final c = context.colors;
    final favorites = s.favorites.length + s.moduleFavorites.length;
    return Column(
      crossAxisAlignment: CrossAxisAlignment.start,
      children: [
        Wrap(
          spacing: 8,
          runSpacing: 8,
          children: [
            TypeBadge(
              l.t(I18nKeys.ui_favorite_count, {'count': l.n(favorites)}),
              icon: Icons.bookmark_rounded,
            ),
          ],
        ),
        const SizedBox(height: 14),
        Wrap(
          spacing: 10,
          runSpacing: 10,
          children: [
            OutlinedButton.icon(
              onPressed: favorites == 0
                  ? null
                  : () => _confirmClear(
                      l,
                      title: l.t(I18nKeys.ui_clear_favorites),
                      clear: () async {
                        await s.clearFavorites();
                        for (final page in List<int>.of(s.moduleFavorites)) {
                          await s.removeModuleFavorite(page);
                        }
                      },
                      done: l.t(I18nKeys.ui_favorites_cleared),
                    ),
              icon: const Icon(Icons.bookmark_remove_outlined, size: 17),
              label: Text(l.t(I18nKeys.ui_clear_favorites)),
            ),
            OutlinedButton.icon(
              onPressed: () => _clearCache(l),
              icon: const Icon(Icons.cleaning_services_outlined, size: 17),
              label: Text(l.t(I18nKeys.ui_clear_cache)),
            ),
          ],
        ),
        const SizedBox(height: 18),
        _fieldLabel(context, l.t(I18nKeys.ui_data)),
        const SizedBox(height: 8),
        Wrap(
          spacing: 10,
          runSpacing: 10,
          children: [
            OutlinedButton.icon(
              onPressed: _busy ? null : () => _exportData(s, l),
              icon: const Icon(Icons.file_download_outlined, size: 17),
              label: Text(l.t(I18nKeys.ui_export_data)),
            ),
            OutlinedButton.icon(
              onPressed: _busy ? null : () => _importData(s, l),
              icon: const Icon(Icons.file_upload_outlined, size: 17),
              label: Text(l.t(I18nKeys.ui_import_data)),
            ),
          ],
        ),
        const SizedBox(height: 18),
        CaptureTile(l10n: l),
        const SizedBox(height: 22),
        Divider(height: 1, color: c.line),
        const SizedBox(height: 16),
        _about(context, l),
      ],
    );
  }

  Widget _about(BuildContext context, L10n l) {
    final c = context.colors;
    return Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        Row(
          children: [
            Icon(Icons.info_outline_rounded, size: 19, color: c.muted),
            const SizedBox(width: 11),
            Expanded(
              child: Column(
                crossAxisAlignment: CrossAxisAlignment.start,
                children: [
                  Text(
                    'infinit',
                    style: Theme.of(context).textTheme.bodyMedium
                        ?.copyWith(fontWeight: FontWeight.w700),
                  ),
                  const SizedBox(height: 2),
                  Text(
                    l.t(I18nKeys.ui_version_value, {'version': kAppVersion}),
                    textDirection: TextDirection.ltr,
                    style: Theme.of(context).textTheme.bodySmall,
                  ),
                ],
              ),
            ),
          ],
        ),
        const SizedBox(height: 12),
        Wrap(
          spacing: 8,
          runSpacing: 8,
          children: [
            OutlinedButton.icon(
              key: const ValueKey('settings-about'),
              onPressed: () => _openAbout(l),
              icon: const Icon(Icons.info_outline_rounded, size: 17),
              label: Text(l.t(I18nKeys.ui_about)),
            ),
            OutlinedButton.icon(
              onPressed: () => Navigator.of(context).push(
                MaterialPageRoute<void>(builder: (_) => LicencesPage(l10n: l)),
              ),
              icon: const Icon(Icons.gavel_rounded, size: 17),
              label: Text(l.t(I18nKeys.ui_licences)),
            ),
            OutlinedButton.icon(
              onPressed: () => _confirmReset(l),
              style: OutlinedButton.styleFrom(
                foregroundColor: c.warning,
                side: BorderSide(color: c.warning.withValues(alpha: 0.5)),
              ),
              icon: const Icon(Icons.restart_alt_rounded, size: 17),
              label: Text(l.t(I18nKeys.ui_restore_defaults_2)),
            ),
          ],
        ),
      ],
    );
  }
}

class _SectionHeader extends StatelessWidget {
  const _SectionHeader({
    required this.icon,
    required this.title,
    required this.subtitle,
  });

  final IconData icon;
  final String title;
  final String subtitle;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    return Row(
      crossAxisAlignment: CrossAxisAlignment.start,
      children: [
        Container(
          width: 34,
          height: 34,
          decoration: BoxDecoration(
            color: c.accentSoft,
            borderRadius: BorderRadius.circular(10),
            border: Border.all(color: c.accent.withValues(alpha: 0.22)),
          ),
          child: Icon(icon, size: 18, color: c.accent),
        ),
        const SizedBox(width: 11),
        Expanded(
          child: Column(
            crossAxisAlignment: CrossAxisAlignment.start,
            children: [
              Text(
                title,
                style: Theme.of(context).textTheme.titleMedium
                    ?.copyWith(fontWeight: FontWeight.w700),
              ),
              const SizedBox(height: 1),
              Text(subtitle, style: Theme.of(context).textTheme.bodySmall),
            ],
          ),
        ),
      ],
    );
  }
}

class _SettingsIndex extends StatelessWidget {
  const _SettingsIndex({
    required this.destinations,
    required this.active,
    required this.onSelected,
    required this.horizontal,
  });

  final List<_SettingsDestination> destinations;
  final int active;
  final ValueChanged<int> onSelected;
  final bool horizontal;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final items = [
      for (var i = 0; i < destinations.length; i++)
        _SettingsIndexItem(
          icon: destinations[i].icon,
          label: destinations[i].label,
          selected: active == i,
          onTap: () => onSelected(i),
        ),
    ];
    if (horizontal) {
      return SingleChildScrollView(
        scrollDirection: Axis.horizontal,
        child: Row(
          children: [
            for (var i = 0; i < items.length; i++) ...[
              if (i > 0) const SizedBox(width: 8),
              items[i],
            ],
          ],
        ),
      );
    }
    return Container(
      padding: const EdgeInsets.all(8),
      decoration: BoxDecoration(
        color: c.card,
        borderRadius: BorderRadius.circular(18),
        border: Border.all(color: c.line),
      ),
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.stretch,
        children: [
          for (var i = 0; i < items.length; i++) ...[
            if (i > 0) const SizedBox(height: 2),
            items[i],
          ],
        ],
      ),
    );
  }
}

class _SettingsIndexItem extends StatelessWidget {
  const _SettingsIndexItem({
    required this.icon,
    required this.label,
    required this.selected,
    required this.onTap,
  });

  final IconData icon;
  final String label;
  final bool selected;
  final VoidCallback onTap;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final radius = BorderRadius.circular(11);
    return OdeTapSurface(
      onTap: onTap,
      borderRadius: radius,
      hoverColor: c.accent.withValues(alpha: 0.05),
      childBuilder: (context, hovered, focused) {
        final active = selected || hovered || focused;
        return AnimatedContainer(
          duration: OdeMotion.of(context, const Duration(milliseconds: 160)),
          padding: const EdgeInsets.symmetric(horizontal: 11, vertical: 10),
          decoration: BoxDecoration(
            color: selected
                ? c.accent.withValues(alpha: 0.10)
                : active
                ? c.accent.withValues(alpha: 0.05)
                : Colors.transparent,
            borderRadius: radius,
            border: Border.all(
              color: selected
                  ? c.accent.withValues(alpha: 0.4)
                  : Colors.transparent,
              width: OdeBorder.hairline,
            ),
          ),
          child: Row(
            mainAxisSize: MainAxisSize.min,
            children: [
              Icon(icon, size: 17, color: active ? c.accent : c.muted),
              const SizedBox(width: 8),
              Flexible(
                child: Text(
                  label,
                  maxLines: 1,
                  overflow: TextOverflow.ellipsis,
                  style: TextStyle(
                    fontFamily: 'Vazirmatn',
                    fontSize: OdeType.caption,
                    fontWeight: selected ? FontWeight.w700 : FontWeight.w500,
                    color: c.text,
                  ),
                ),
              ),
            ],
          ),
        );
      },
    );
  }
}

class _OptionGrid extends StatelessWidget {
  const _OptionGrid({required this.children});

  final List<Widget> children;

  @override
  Widget build(BuildContext context) {
    return LayoutBuilder(
      builder: (context, constraints) {
        final available = constraints.maxWidth;
        final count = available >= 640 ? children.length : 2;
        final safeCount = count < 1 ? 1 : count;
        const gap = 10.0;
        final width = (available - gap * (safeCount - 1)) / safeCount;
        return Wrap(
          spacing: gap,
          runSpacing: gap,
          children: [
            for (final child in children)
              SizedBox(width: width < 150 ? available : width, child: child),
          ],
        );
      },
    );
  }
}

class _OptionTile extends StatelessWidget {
  const _OptionTile({
    super.key,
    required this.icon,
    required this.label,
    required this.selected,
    required this.onTap,
    this.subtitle,
  });

  final IconData icon;
  final String label;
  final String? subtitle;
  final bool selected;
  final VoidCallback onTap;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final radius = BorderRadius.circular(OdeRadius.md);
    return Semantics(
      button: true,
      selected: selected,
      child: OdeTapSurface(
        onTap: onTap,
        borderRadius: radius,
        hoverColor: c.accent.withValues(alpha: 0.06),
        childBuilder: (context, hovered, focused) {
          final active = selected || hovered || focused;
          return AnimatedContainer(
            duration: OdeMotion.of(context, const Duration(milliseconds: 170)),
            padding: const EdgeInsets.symmetric(horizontal: 12, vertical: 12),
            decoration: BoxDecoration(
              color: selected ? c.accent.withValues(alpha: 0.08) : c.cardAlt,
              borderRadius: radius,
              border: Border.all(
                color: selected
                    ? c.accent.withValues(alpha: 0.6)
                    : active
                    ? c.accent.withValues(alpha: 0.35)
                    : c.line,
                width: OdeBorder.hairline,
              ),
            ),
            child: Row(
              children: [
                Icon(icon, size: 18, color: active ? c.accent : c.muted),
                const SizedBox(width: 9),
                Expanded(
                  child: Column(
                    crossAxisAlignment: CrossAxisAlignment.start,
                    mainAxisSize: MainAxisSize.min,
                    children: [
                      Text(
                        label,
                        maxLines: 1,
                        overflow: TextOverflow.ellipsis,
                        style: TextStyle(
                          fontFamily: 'Vazirmatn',
                          fontSize: OdeType.label,
                          fontWeight: FontWeight.w600,
                          color: c.text,
                        ),
                      ),
                      if (subtitle != null)
                        Text(
                          subtitle!,
                          maxLines: 1,
                          overflow: TextOverflow.ellipsis,
                          style: TextStyle(
                            fontFamily: 'Vazirmatn',
                            fontSize: OdeType.micro,
                            color: c.muted,
                          ),
                        ),
                    ],
                  ),
                ),
                if (selected) ...[
                  const SizedBox(width: 6),
                  Icon(Icons.check_circle_rounded, size: 16, color: c.accent),
                ],
              ],
            ),
          );
        },
      ),
    );
  }
}

class _PaletteSwatch extends StatelessWidget {
  const _PaletteSwatch({
    super.key,
    required this.palette,
    required this.label,
    required this.modeLabel,
    required this.selected,
    required this.onTap,
  });

  final OdePalette palette;
  final String label;
  final String modeLabel;
  final bool selected;
  final VoidCallback onTap;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final surfaces = palette.nativeSurfaces!;
    final accent = palette.isDark ? palette.darkAccent : palette.lightAccent;
    final alt = palette.isDark ? palette.darkAlt : palette.lightAlt;
    final radius = BorderRadius.circular(OdeRadius.md);
    return Semantics(
      button: true,
      selected: selected,
      child: OdeTapSurface(
        onTap: onTap,
        borderRadius: radius,
        hoverColor: c.accent.withValues(alpha: 0.06),
        childBuilder: (context, hovered, focused) {
          final active = selected || hovered || focused;
          return AnimatedContainer(
            duration: OdeMotion.of(context, const Duration(milliseconds: 160)),
            padding: const EdgeInsets.symmetric(horizontal: 10, vertical: 10),
            decoration: BoxDecoration(
              color: selected ? c.accent.withValues(alpha: 0.08) : c.cardAlt,
              borderRadius: radius,
              border: Border.all(
                color: selected
                    ? c.accent.withValues(alpha: 0.7)
                    : active
                    ? c.accent.withValues(alpha: 0.4)
                    : c.line,
                width: OdeBorder.hairline,
              ),
            ),
            child: Row(
              children: [
                Container(
                  width: 26,
                  height: 26,
                  alignment: Alignment.center,
                  decoration: BoxDecoration(
                    shape: BoxShape.circle,
                    color: surfaces.background,
                    border: Border.all(
                      color: c.line,
                      width: OdeBorder.hairline,
                    ),
                  ),
                  child: Container(
                    width: 12,
                    height: 12,
                    decoration: BoxDecoration(
                      shape: BoxShape.circle,
                      gradient: LinearGradient(
                        begin: Alignment.topLeft,
                        end: Alignment.bottomRight,
                        colors: [accent, alt],
                      ),
                    ),
                  ),
                ),
                const SizedBox(width: 8),
                Expanded(
                  child: Column(
                    crossAxisAlignment: CrossAxisAlignment.start,
                    mainAxisSize: MainAxisSize.min,
                    children: [
                      Text(
                        label,
                        maxLines: 1,
                        overflow: TextOverflow.ellipsis,
                        style: const TextStyle(
                          fontFamily: 'Vazirmatn',
                          fontSize: OdeType.caption,
                          fontWeight: FontWeight.w600,
                        ),
                      ),
                      Text(
                        modeLabel,
                        maxLines: 1,
                        style: TextStyle(
                          fontFamily: 'Vazirmatn',
                          fontSize: OdeType.micro,
                          color: c.muted,
                        ),
                      ),
                    ],
                  ),
                ),
                if (selected)
                  Icon(Icons.check_circle_rounded, size: 16, color: c.accent),
              ],
            ),
          );
        },
      ),
    );
  }
}

class _SwitchRow extends StatelessWidget {
  const _SwitchRow({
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
