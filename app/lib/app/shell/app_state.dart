import 'dart:convert';

import 'package:flutter/foundation.dart';
import 'package:flutter/material.dart';

import '../../src/shared/i18n/l10n.dart';
import '../../src/shared/models/library.dart';
import '../../src/shared/ui/theme.dart';
import '../../src/features/settings/settings_store.dart';
import 'navigation/page_ids.dart';

/// Text sizes offered by the settings page. Stored as a number so the list can
/// grow without another migration. The ceiling is 125%: larger steps broke
/// formula rows and card titles on phone widths.
const kTextScaleOptions = <double>[0.9, 1.0, 1.12, 1.25];

/// Page indices that belonged to the retired in-app study library. Older
/// installs persisted them as the start or resume page; they now point at the
/// standalone site, so loading one falls back to Home instead of a stale route.
const kRetiredStudyPages = <int>{
  19,
  61,
  62,
  63,
  64,
  116,
  117,
  118,
  119,
  120,
  121,
  122,
  123,
  124,
  125,
  157,
  158,
  159,
  160,
  161,
  162,
  207,
  208,
  209,
  210,
  211,
  212,
};

class AppSettings extends ChangeNotifier {
  AppSettings({SettingsPersistence? persistence})
    : _persistence = persistence ?? PlatformSettingsPersistence();

  static const _localeKey = 'locale';
  static const _textScaleKey = 'text_scale';
  static const _reduceMotionKey = 'reduce_motion';
  static const _paletteKey = 'palette';
  static const _highContrastKey = 'high_contrast';
  static const _compactKey = 'compact';
  static const _startPageKey = 'start_page';
  static const _showStepsKey = 'show_steps';
  static const _showChecksKey = 'show_checks';
  static const _showGraphsKey = 'show_graphs';
  static const _decimalPlacesKey = 'decimal_places';
  static const _restoreSessionKey = 'restore_session';
  static const _lastPageKey = 'last_page';
  static const _hapticsKey = 'haptics';
  static const _showTheoryKey = 'show_theory';
  static const _copyLatexKey = 'copy_latex';
  static const _desktopModeKey = 'desktop_mode';
  static const _persianDigitsKey = 'persian_digits';
  static const _inputModeKey = 'input_mode';
  static const _angleUnitKey = 'angle_unit';
  static const _favoritesKey = 'library_favorites';
  static const _moduleFavoritesKey = 'module_favorites';
  static const _activeModelIdKey = 'active_model_id';
  static const _llmThreadsKey = 'llm_threads';
  static const _llmMaxCtxKey = 'llm_max_ctx';
  static const _hfHostKey = 'hf_host';
  static const _hfTokenKey = 'hf_token';
  static const _assistantEnabledKey = 'assistant_enabled';
  static const _assistantFloatingButtonKey = 'assistant_floating_button';

  final SettingsPersistence _persistence;

  static bool get _mobilePlatform =>
      !kIsWeb &&
      (defaultTargetPlatform == TargetPlatform.android ||
          defaultTargetPlatform == TargetPlatform.iOS);

  /// Phones start at 90% because 100% overflowed dense cards on Android;
  /// desktop windows keep the 100% default.
  static double get _platformDefaultTextScale =>
      _mobilePlatform ? kTextScaleOptions.first : 1.0;

  Locale _locale = defaultLocale();
  double _textScale = _platformDefaultTextScale;
  bool _reduceMotion = false;
  String _palette = 'indigo';
  bool _highContrast = false;
  bool _compact = false;
  int _startPage = 0;
  bool _showSteps = true;
  bool _showChecks = true;
  bool _showGraphs = true;
  int _decimalPlaces = 0; // 0 means automatic precision
  bool _restoreSession = false;
  int _lastPage = 0;
  bool _haptics = true;
  bool _showTheory = true;
  bool _copyLatex = false;
  bool _desktopMode = false;
  bool _persianDigits = false;
  String? _inputMode;
  String _angleUnit = 'deg';
  final List<LibraryEntry> _favorites = [];
  final List<int> _moduleFavorites = [];
  String? _activeModelId;
  int _llmThreads = 0;
  int _llmMaxCtx = 4096;
  String _hfHost = 'huggingface.co';
  String _hfToken = '';
  bool _assistantEnabled = true;
  bool _assistantFloatingButton = true;
  bool _loaded = false;

  Locale get locale => _locale;
  double get textScale => _textScale;
  bool get reduceMotion => _reduceMotion;
  String get palette => _palette;
  bool get highContrast => _highContrast;
  bool get compact => _compact;
  int get startPage => _startPage;
  bool get showSteps => _showSteps;
  bool get showChecks => _showChecks;
  bool get showGraphs => _showGraphs;
  int get decimalPlaces => _decimalPlaces;
  bool get restoreSession => _restoreSession;
  int get lastPage => _lastPage;
  bool get haptics => _haptics;
  bool get showTheory => _showTheory;
  bool get copyLatex => _copyLatex;
  bool get desktopMode => _desktopMode;

  /// Persian numerals for counts and labels (never for formulas).
  bool get persianDigits => _persianDigits;

  /// Persisted Quick Solve input mode: '2d', 'text' or null when the reader
  /// has not chosen yet (2D is the default everywhere; text stays opt-in).
  String? get inputMode => _inputMode;

  /// Resolves the input mode for the current layout tier. The 2D editor is
  /// the default on every screen size; readers can switch to text explicitly.
  String inputModeFor({required bool compact}) => _inputMode ?? '2d';

  /// Unit used to present angles: 'deg' (default) or 'rad'.
  String get angleUnit => _angleUnit;

  /// Problems the reader bookmarked, newest first.
  List<LibraryEntry> get favorites => List.unmodifiable(_favorites);

  /// Module page indices the reader bookmarked, newest first.
  List<int> get moduleFavorites => List.unmodifiable(_moduleFavorites);

  /// Installed GGUF model selected for the local reasoning assistant.
  String? get activeModelId => _activeModelId;

  /// Worker threads for local LLM inference; 0 lets the engine pick.
  int get llmThreads => _llmThreads;

  /// Context window size in tokens for local LLM inference.
  int get llmMaxCtx => _llmMaxCtx;

  /// Host used for Hugging Face downloads; users in restricted networks can
  /// point this at a mirror such as `hf-mirror.com`.
  String get hfHost => _hfHost;

  /// Optional Hugging Face access token for gated repositories.  Kept out of
  /// logs and URL query strings; it is only sent as a Bearer header.
  String get hfToken => _hfToken;

  /// Whether the local math assistant is enabled at all. On by default for
  /// always-reachable access; model weights still load only on request so
  /// launch pays no startup RAM penalty.
  bool get assistantEnabled => _assistantEnabled;

  /// Whether the shell shows the floating assistant button. Effective only
  /// while [assistantEnabled] is true.
  bool get assistantFloatingButton => _assistantFloatingButton;

  bool get showAssistantFloatingButton =>
      _assistantEnabled && _assistantFloatingButton;

  bool get loaded => _loaded;
  bool get isMobile => _mobilePlatform;

  /// Page opened at launch: the last visited one when the reader asked for it.
  int get resumePage => _restoreSession ? _lastPage : _startPage;
  bool get isPersian => _locale.languageCode == 'fa';
  bool get isDark => OdePalette.byId(_palette).isDark;

  Future<void> load() async {
    try {
      final values = await _persistence.load();
      final locale = values[_localeKey];
      _palette = _knownPalette(values[_paletteKey]);
      _locale = Locale(
        isSupportedLanguage(locale ?? '')
            ? locale!
            : defaultLocale().languageCode,
      );
      _textScale = _readTextScale(values[_textScaleKey]);
      _reduceMotion = values[_reduceMotionKey] == 'true';
      _highContrast = values[_highContrastKey] == 'true';
      _compact = values[_compactKey] == 'true';
      _startPage = _readPage(values[_startPageKey]);
      _showSteps = values[_showStepsKey] != 'false';
      _showChecks = values[_showChecksKey] != 'false';
      _showGraphs = values[_showGraphsKey] != 'false';
      _decimalPlaces = _readDecimalPlaces(values[_decimalPlacesKey]);
      _restoreSession = values[_restoreSessionKey] == 'true';
      _lastPage = _readPage(values[_lastPageKey]);
      _haptics = values[_hapticsKey] != 'false';
      _showTheory = values[_showTheoryKey] != 'false';
      _copyLatex = values[_copyLatexKey] == 'true';
      _desktopMode = values[_desktopModeKey] == 'true';
      _persianDigits = values[_persianDigitsKey] == 'true';
      _inputMode = _readInputMode(values[_inputModeKey]);
      _angleUnit = _readAngleUnit(values[_angleUnitKey]);
      _readLibrary(values[_favoritesKey], _favorites);
      _readModuleFavorites(values[_moduleFavoritesKey]);
      final model = values[_activeModelIdKey];
      _activeModelId = model == null || model.isEmpty ? null : model;
      _llmThreads = _readLlmThreads(values[_llmThreadsKey]);
      _llmMaxCtx = _readLlmMaxCtx(values[_llmMaxCtxKey]);
      _hfHost = _readHfHost(values[_hfHostKey]);
      _hfToken = (values[_hfTokenKey] ?? '').trim();
      _assistantEnabled = values[_assistantEnabledKey] != 'false';
      _assistantFloatingButton =
          values[_assistantFloatingButtonKey] != 'false';
    } catch (_) {
      _resetFields();
    }
    _loaded = true;
    notifyListeners();
  }

  static double _readTextScale(String? raw) {
    // Older builds wrote the words "normal" and "large".
    if (raw == 'large') return 1.12;
    if (raw == 'normal') return 1.0;
    final value = double.tryParse(raw ?? '');
    if (value == null || !value.isFinite) return _platformDefaultTextScale;
    final clamped = value.clamp(
      kTextScaleOptions.first,
      kTextScaleOptions.last,
    );
    return kTextScaleOptions.reduce(
      (best, option) =>
          (option - clamped).abs() < (best - clamped).abs() ? option : best,
    );
  }

  static String _readHfHost(String? raw) {
    final text = (raw ?? '').trim();
    if (text.isEmpty) return 'huggingface.co';
    final withoutScheme = text.contains('://')
        ? (Uri.tryParse(text)?.host ?? '')
        : text.split('/').first;
    final host = withoutScheme.trim().toLowerCase();
    return host.isEmpty ? 'huggingface.co' : host;
  }

  static String _knownPalette(String? raw) => OdePalette.normalizeId(raw);

  static int _readPage(String? raw) {
    final page = int.tryParse(raw ?? '') ?? 0;
    if (page < 0 || page > kLastPageIndex) return 0;
    if (kRetiredStudyPages.contains(page)) return 0;
    return page;
  }

  static String? _readInputMode(String? raw) =>
      raw == '2d' || raw == 'text' ? raw : null;

  static String _readAngleUnit(String? raw) =>
      raw == 'rad' || raw == 'deg' ? raw! : 'deg';

  static int _readDecimalPlaces(String? raw) {
    final value = int.tryParse(raw ?? '') ?? 0;
    return const [0, 2, 4, 6].contains(value) ? value : 0;
  }

  static int _readLlmThreads(String? raw) {
    final value = int.tryParse(raw ?? '') ?? 0;
    if (value <= 0) return 0;
    return value.clamp(1, 32);
  }

  static int _readLlmMaxCtx(String? raw) {
    final value = int.tryParse(raw ?? '') ?? 4096;
    return value.clamp(512, 32768);
  }

  Future<void> setLocale(Locale locale) async {
    final code = isSupportedLanguage(locale.languageCode)
        ? locale.languageCode
        : 'en';
    if (_locale.languageCode == code) return;
    _locale = Locale(code);
    notifyListeners();
    await _persist();
  }

  Future<void> setTextScale(double scale) async {
    if (!scale.isFinite) return;
    final normalised = scale.clamp(
      kTextScaleOptions.first,
      kTextScaleOptions.last,
    );
    if ((_textScale - normalised).abs() < 0.001) return;
    _textScale = normalised;
    notifyListeners();
    await _persist();
  }

  Future<void> setReduceMotion(bool value) async {
    if (_reduceMotion == value) return;
    _reduceMotion = value;
    notifyListeners();
    await _persist();
  }

  Future<void> setPalette(String value) async {
    final palette = OdePalette.byId(value);
    if (_palette == palette.id) return;
    _palette = palette.id;
    notifyListeners();
    await _persist();
  }

  Future<void> setHighContrast(bool value) async {
    if (_highContrast == value) return;
    _highContrast = value;
    notifyListeners();
    await _persist();
  }

  Future<void> setCompact(bool value) async {
    if (_compact == value) return;
    _compact = value;
    notifyListeners();
    await _persist();
  }

  Future<void> setStartPage(int index) async {
    if (_startPage == index) return;
    _startPage = index;
    notifyListeners();
    await _persist();
  }

  Future<void> setShowSteps(bool value) async {
    if (_showSteps == value) return;
    _showSteps = value;
    notifyListeners();
    await _persist();
  }

  Future<void> setShowChecks(bool value) async {
    if (_showChecks == value) return;
    _showChecks = value;
    notifyListeners();
    await _persist();
  }

  Future<void> setShowGraphs(bool value) async {
    if (_showGraphs == value) return;
    _showGraphs = value;
    notifyListeners();
    await _persist();
  }

  Future<void> setDecimalPlaces(int value) async {
    final next = const [0, 2, 4, 6].contains(value) ? value : 0;
    if (_decimalPlaces == next) return;
    _decimalPlaces = next;
    notifyListeners();
    await _persist();
  }

  Future<void> setRestoreSession(bool value) async {
    if (_restoreSession == value) return;
    _restoreSession = value;
    notifyListeners();
    await _persist();
  }

  Future<void> setHaptics(bool value) async {
    if (_haptics == value) return;
    _haptics = value;
    notifyListeners();
    await _persist();
  }

  Future<void> setShowTheory(bool value) async {
    if (_showTheory == value) return;
    _showTheory = value;
    notifyListeners();
    await _persist();
  }

  Future<void> setCopyLatex(bool value) async {
    if (_copyLatex == value) return;
    _copyLatex = value;
    notifyListeners();
    await _persist();
  }

  Future<void> setPersianDigits(bool value) async {
    if (_persianDigits == value) return;
    _persianDigits = value;
    notifyListeners();
    await _persist();
  }

  Future<void> setInputMode(String mode) async {
    final next = _readInputMode(mode);
    if (next == null || _inputMode == next) return;
    _inputMode = next;
    notifyListeners();
    await _persist();
  }

  Future<void> setAngleUnit(String value) async {
    final next = _readAngleUnit(value);
    if (_angleUnit == next) return;
    _angleUnit = next;
    notifyListeners();
    await _persist();
  }

  Future<void> setDesktopMode(bool value) async {
    if (_desktopMode == value) return;
    _desktopMode = value;
    notifyListeners();
    await _persist();
  }

  Future<void> setActiveModelId(String? id) async {
    final next = id == null || id.isEmpty ? null : id;
    if (_activeModelId == next) return;
    _activeModelId = next;
    notifyListeners();
    await _persist();
  }

  Future<void> setLlmThreads(int value) async {
    final next = value <= 0 ? 0 : value.clamp(1, 32);
    if (_llmThreads == next) return;
    _llmThreads = next;
    notifyListeners();
    await _persist();
  }

  Future<void> setLlmMaxCtx(int value) async {
    final next = value.clamp(512, 32768);
    if (_llmMaxCtx == next) return;
    _llmMaxCtx = next;
    notifyListeners();
    await _persist();
  }

  Future<void> setHfHost(String value) async {
    final next = _readHfHost(value);
    if (_hfHost == next) return;
    _hfHost = next;
    notifyListeners();
    await _persist();
  }

  Future<void> setHfToken(String value) async {
    final next = value.trim();
    if (_hfToken == next) return;
    _hfToken = next;
    notifyListeners();
    await _persist();
  }

  Future<void> setAssistantEnabled(bool value) async {
    if (_assistantEnabled == value) return;
    _assistantEnabled = value;
    notifyListeners();
    await _persist();
  }

  Future<void> setAssistantFloatingButton(bool value) async {
    if (_assistantFloatingButton == value) return;
    _assistantFloatingButton = value;
    notifyListeners();
    await _persist();
  }

  /// Records the page the reader is on so the next launch can resume it.
  Future<void> notePage(int index) async {
    if (_lastPage == index) return;
    _lastPage = index;
    await _persist();
  }

  bool isFavorite(LibraryEntry entry) =>
      _favorites.any((item) => item.key == entry.key);

  /// Adds or removes a bookmark.  The stored copy keeps the answer so a
  /// favourite still shows what it solved after the workbench is closed.
  Future<void> toggleFavorite(LibraryEntry entry) async {
    final index = _favorites.indexWhere((item) => item.key == entry.key);
    if (index >= 0) {
      _favorites.removeAt(index);
    } else {
      _favorites.insert(0, entry);
    }
    notifyListeners();
    await _persist();
  }

  /// Removes one bookmark; the caller keeps the entry so Undo can restore it.
  Future<void> removeFavorite(LibraryEntry entry) async {
    final before = _favorites.length;
    _favorites.removeWhere((item) => item.key == entry.key);
    if (_favorites.length == before) return;
    notifyListeners();
    await _persist();
  }

  /// Puts a bookmark back where it was.  Favourites are ordered by the time
  /// they were saved, newest first, so Undo does not quietly move the row.
  Future<void> restoreFavorite(LibraryEntry entry) async {
    if (isFavorite(entry)) return;
    final index = _favorites.indexWhere((item) => item.at <= entry.at);
    if (index < 0) {
      _favorites.add(entry);
    } else {
      _favorites.insert(index, entry);
    }
    notifyListeners();
    await _persist();
  }

  Future<void> clearFavorites() async {
    if (_favorites.isEmpty) return;
    _favorites.clear();
    notifyListeners();
    await _persist();
  }

  bool isModuleFavorite(int page) => _moduleFavorites.contains(page);

  /// Adds or removes a whole module from the favorites list.  Newest first,
  /// same as a solved problem.
  Future<void> toggleModuleFavorite(int page) async {
    if (_moduleFavorites.remove(page)) {
      notifyListeners();
      await _persist();
      return;
    }
    _moduleFavorites.insert(0, page);
    notifyListeners();
    await _persist();
  }

  Future<void> removeModuleFavorite(int page) async {
    if (!_moduleFavorites.remove(page)) return;
    notifyListeners();
    await _persist();
  }

  Future<void> restoreModuleFavorite(int page) async {
    if (isModuleFavorite(page)) return;
    _moduleFavorites.insert(0, page);
    notifyListeners();
    await _persist();
  }

  void _readModuleFavorites(String? raw) {
    _moduleFavorites.clear();
    if (raw == null || raw.isEmpty) return;
    try {
      final decoded = jsonDecode(raw);
      if (decoded is! List) return;
      for (final row in decoded) {
        if (row is! num) continue;
        final page = row.toInt();
        // Bookmarks of the retired study pages would open the fallback Home,
        // so they are dropped instead of presented as dead destinations.
        if (page < 0 || page > kLastPageIndex) continue;
        if (kRetiredStudyPages.contains(page)) continue;
        if (_moduleFavorites.contains(page)) continue;
        _moduleFavorites.add(page);
      }
    } catch (_) {
      _moduleFavorites.clear();
    }
  }

  static void _readLibrary(String? raw, List<LibraryEntry> target) {
    target.clear();
    if (raw == null || raw.isEmpty) return;
    try {
      final decoded = jsonDecode(raw);
      if (decoded is! List) return;
      for (final row in decoded) {
        final entry = LibraryEntry.fromJson(row);
        if (entry == null) continue;
        if (entry.page < 0 || entry.page > kLastPageIndex) continue;
        if (kRetiredStudyPages.contains(entry.page)) continue;
        if (target.any((item) => item.key == entry.key)) continue;
        target.add(entry);
      }
    } catch (_) {
      // A damaged row is dropped; the rest of the preferences still load.
    }
  }

  Future<void> resetDefaults() async {
    _resetFields();
    notifyListeners();
    await _persist();
  }

  void _resetFields() {
    _locale = defaultLocale();
    _textScale = _platformDefaultTextScale;
    _reduceMotion = false;
    _palette = 'indigo';
    _highContrast = false;
    _compact = false;
    _startPage = 0;
    _showSteps = true;
    _showChecks = true;
    _showGraphs = true;
    _decimalPlaces = 0;
    _restoreSession = false;
    _lastPage = 0;
    _haptics = true;
    _showTheory = true;
    _copyLatex = false;
    _desktopMode = false;
    _persianDigits = false;
    _inputMode = null;
    _angleUnit = 'deg';
    _favorites.clear();
    _moduleFavorites.clear();
    _activeModelId = null;
    _llmThreads = 0;
    _llmMaxCtx = 4096;
    _hfHost = 'huggingface.co';
    _hfToken = '';
    _assistantEnabled = true;
    _assistantFloatingButton = true;
  }

  /// Serializes preference writes.
  ///
  /// Rapid note/record calls each start a write; without a queue their
  /// completion order is not guaranteed and an older map can land last.
  Future<void> _persistChain = Future<void>.value();

  Map<String, String> _snapshot() => <String, String>{
    _localeKey: _locale.languageCode,
    _textScaleKey: _textScale.toStringAsFixed(2),
    _reduceMotionKey: _reduceMotion ? 'true' : 'false',
    _paletteKey: _palette,
    _highContrastKey: _highContrast ? 'true' : 'false',
    _compactKey: _compact ? 'true' : 'false',
    _startPageKey: '$_startPage',
    _showStepsKey: _showSteps ? 'true' : 'false',
    _showChecksKey: _showChecks ? 'true' : 'false',
    _showGraphsKey: _showGraphs ? 'true' : 'false',
    _decimalPlacesKey: '$_decimalPlaces',
    _restoreSessionKey: _restoreSession ? 'true' : 'false',
    _lastPageKey: '$_lastPage',
    _hapticsKey: _haptics ? 'true' : 'false',
    _showTheoryKey: _showTheory ? 'true' : 'false',
    _copyLatexKey: _copyLatex ? 'true' : 'false',
    _desktopModeKey: _desktopMode ? 'true' : 'false',
    _persianDigitsKey: _persianDigits ? 'true' : 'false',
    _inputModeKey: _inputMode ?? '',
    _angleUnitKey: _angleUnit,
    _favoritesKey: jsonEncode([for (final entry in _favorites) entry.toJson()]),
    _moduleFavoritesKey: jsonEncode(_moduleFavorites),
    _activeModelIdKey: _activeModelId ?? '',
    _llmThreadsKey: '$_llmThreads',
    _llmMaxCtxKey: '$_llmMaxCtx',
    _hfHostKey: _hfHost,
    _hfTokenKey: _hfToken,
    _assistantEnabledKey: _assistantEnabled ? 'true' : 'false',
    _assistantFloatingButtonKey: _assistantFloatingButton ? 'true' : 'false',
  };

  /// Preferences as a JSON document for the Settings export button.
  String exportPreferences() =>
      const JsonEncoder.withIndent('  ').convert(_snapshot());

  /// Restores a JSON document written by [exportPreferences].
  ///
  /// Unknown keys are ignored and malformed fields keep their current value,
  /// so an old backup never breaks the app.
  Future<bool> importPreferences(String raw) async {
    Object? decoded;
    try {
      decoded = jsonDecode(raw);
    } catch (_) {
      return false;
    }
    if (decoded is! Map) return false;
    final values = <String, String>{
      for (final entry in decoded.entries)
        if (entry.value != null) '${entry.key}': '${entry.value}',
    };
    try {
      final locale = values[_localeKey];
      if (locale != null && isSupportedLanguage(locale)) {
        _locale = Locale(locale);
      }
      if (values[_paletteKey] != null) {
        _palette = _knownPalette(values[_paletteKey]);
      }
      if (values[_textScaleKey] != null) {
        _textScale = _readTextScale(values[_textScaleKey]);
      }
      _reduceMotion = values[_reduceMotionKey] == 'true';
      _highContrast = values[_highContrastKey] == 'true';
      _compact = values[_compactKey] == 'true';
      if (values[_startPageKey] != null) {
        _startPage = _readPage(values[_startPageKey]);
      }
      _showSteps = values[_showStepsKey] != 'false';
      _showChecks = values[_showChecksKey] != 'false';
      _showGraphs = values[_showGraphsKey] != 'false';
      if (values[_decimalPlacesKey] != null) {
        _decimalPlaces = _readDecimalPlaces(values[_decimalPlacesKey]);
      }
      _restoreSession = values[_restoreSessionKey] == 'true';
      if (values[_lastPageKey] != null) {
        _lastPage = _readPage(values[_lastPageKey]);
      }
      _haptics = values[_hapticsKey] != 'false';
      _showTheory = values[_showTheoryKey] != 'false';
      _copyLatex = values[_copyLatexKey] == 'true';
      _desktopMode = values[_desktopModeKey] == 'true';
      _persianDigits = values[_persianDigitsKey] == 'true';
      if (values.containsKey(_inputModeKey)) {
        _inputMode = _readInputMode(values[_inputModeKey]);
      }
      if (values[_angleUnitKey] != null) {
        _angleUnit = _readAngleUnit(values[_angleUnitKey]);
      }
      if (values[_favoritesKey] != null) {
        _readLibrary(values[_favoritesKey], _favorites);
      }
      if (values[_moduleFavoritesKey] != null) {
        _readModuleFavorites(values[_moduleFavoritesKey]);
      }
      if (values[_activeModelIdKey] != null) {
        final model = values[_activeModelIdKey]!.trim();
        _activeModelId = model.isEmpty ? null : model;
      }
      if (values[_llmThreadsKey] != null) {
        _llmThreads = _readLlmThreads(values[_llmThreadsKey]);
      }
      if (values[_llmMaxCtxKey] != null) {
        _llmMaxCtx = _readLlmMaxCtx(values[_llmMaxCtxKey]);
      }
      if (values[_hfHostKey] != null) {
        _hfHost = _readHfHost(values[_hfHostKey]);
      }
      if (values[_hfTokenKey] != null) {
        _hfToken = values[_hfTokenKey]!.trim();
      }
      _assistantEnabled = values[_assistantEnabledKey] != 'false';
      _assistantFloatingButton =
          values[_assistantFloatingButtonKey] != 'false';
    } catch (_) {
      return false;
    }
    notifyListeners();
    await _persist();
    return true;
  }

  Future<void> _persist() {
    final snapshot = _snapshot();
    _persistChain = _persistChain.then((_) async {
      try {
        await _persistence.save(snapshot);
      } catch (_) {
        // Preferences are best-effort only.
      }
    });
    return _persistChain;
  }
}

/// Makes the live preferences available to every page and result card without
/// threading [AppSettings] through every widget constructor.
class SettingsScope extends InheritedNotifier<AppSettings> {
  const SettingsScope({
    super.key,
    required AppSettings settings,
    required super.child,
  }) : super(notifier: settings);

  static AppSettings? maybeOf(BuildContext context) =>
      context.dependOnInheritedWidgetOfExactType<SettingsScope>()?.notifier;

  static AppSettings of(BuildContext context) {
    final settings = maybeOf(context);
    assert(settings != null, 'SettingsScope is missing above this widget.');
    return settings!;
  }
}
