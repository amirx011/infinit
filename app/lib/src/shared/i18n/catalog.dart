import 'dart:convert';

import 'package:flutter/foundation.dart';
import 'package:flutter/services.dart';

import 'package:infinit/src/shared/i18n/i18n_keys.g.dart';

import 'locale_manifest.dart';

/// Language-independent message catalogue.
///
/// Keys are stable ASCII dotted strings (`error.singular`), values live in
/// `assets/i18n/<language>.json`.  A missing key renders as the key itself so a
/// release build never crashes; the L1/L2 guard tests keep the files in parity
/// and catch keys that code uses but the catalogue lacks.
class I18n {
  I18n(this._catalogues, {this.defaultLanguage = 'en', this.manifest});

  final Map<String, Map<String, String>> _catalogues;
  final String defaultLanguage;
  final LocaleManifest? manifest;

  /// Replaced by [load] during startup and by tests that need a fixture.
  static I18n instance = I18n(const {});

  static const _prefix = LocaleManifest.prefix;
  static const _fallbackLanguages = ['fa', 'en'];

  static I18n fromMaps(
    Map<String, Map<String, String>> catalogues, {
    String defaultLanguage = 'en',
    LocaleManifest? manifest,
  }) => I18n(catalogues, defaultLanguage: defaultLanguage, manifest: manifest);

  static Future<I18n> load({AssetBundle? bundle}) async {
    final assets = bundle ?? rootBundle;
    final manifest = await LocaleManifest.load(assets);
    final catalogues = <String, Map<String, String>>{};
    if (manifest != null) {
      for (final entry in manifest.shipping) {
        final raw = await _read(assets, entry.code);
        if (raw != null) catalogues[entry.code] = raw;
      }
      return I18n(
        catalogues,
        defaultLanguage: manifest.defaultLanguage,
        manifest: manifest,
      );
    }
    // Older bundles without a manifest keep the legacy scan, but never treat
    // the manifest file itself as a locale catalogue.
    for (final language in await _languages(assets)) {
      final raw = await _read(assets, language);
      if (raw != null) catalogues[language] = raw;
    }
    return I18n(catalogues);
  }

  static Future<List<String>> _languages(AssetBundle assets) async {
    try {
      final manifest = await AssetManifest.loadFromAssetBundle(assets);
      final languages = <String>{};
      for (final path in manifest.listAssets()) {
        if (!path.startsWith(_prefix) || !path.endsWith('.json')) continue;
        final code = path.substring(_prefix.length, path.length - 5);
        if (code == 'locales') continue;
        languages.add(code);
      }
      if (languages.isNotEmpty) return languages.toList()..sort();
    } catch (_) {
      // Fall through: an older bundle still gets the two base languages.
    }
    return _fallbackLanguages;
  }

  static Future<Map<String, String>?> _read(
    AssetBundle assets,
    String language,
  ) async {
    try {
      final decoded = jsonDecode(
        await assets.loadString('$_prefix$language.json'),
      );
      if (decoded is! Map) return null;
      return decoded.map(
        (key, value) => MapEntry(key.toString(), value.toString()),
      );
    } catch (_) {
      return null;
    }
  }

  bool hasKey(String key) {
    for (final catalogue in _catalogues.values) {
      if (catalogue.containsKey(key)) return true;
    }
    return false;
  }

  /// Languages that have a loaded catalogue, in declaration order.
  Iterable<String> get languages => _catalogues.keys;

  /// Every key of the default catalogue (the reference set for parity).
  Iterable<String> get keys =>
      _catalogues[defaultLanguage]?.keys ?? const <String>[];

  /// A raw value for one language, without fallback.  Used by metadata
  /// lookups (display names, direction) and by the export tooling.
  String? value(String language, String key) => _catalogues[language]?[key];

  /// The English source of a key, used as the lookup key in the legacy Dart
  /// tables until every language has its own JSON catalogue.
  String? english(String key) => _catalogues['en']?[key];

  /// Looks up [key] for [language]; falls back to the default language, then to
  /// the key itself.  Only plain values (numbers, symbols) belong in [params];
  /// formulas travel as separate math widgets.
  String text(String language, String key, [Map<String, Object?>? params]) {
    final template =
        _catalogues[language]?[key] ?? _catalogues[defaultLanguage]?[key];
    if (template == null) {
      if (kDebugMode) debugPrint('i18n: missing "$key" for "$language"');
      return key;
    }
    return _fill(language, template, params);
  }

  static final _identifier = RegExp(r'[A-Za-z_][A-Za-z0-9_]*');
  static final _exactSelector = RegExp(r'^=[+-]?\d+$');
  static final _selectSelector = RegExp(r'^[A-Za-z0-9_.-]+$');
  static const _pluralSelectors = <String>{
    'zero',
    'one',
    'two',
    'few',
    'many',
    'other',
  };

  static bool _isSpace(int code) =>
      code == 0x20 || code == 0x09 || code == 0x0a || code == 0x0d;

  static int _skipWhitespace(String text, int index) {
    var i = index;
    while (i < text.length && _isSpace(text.codeUnitAt(i))) {
      i++;
    }
    return i;
  }

  static int _matchingBrace(String text, int open) {
    var depth = 0;
    var i = open;
    while (i < text.length) {
      final code = text.codeUnitAt(i);
      if (code == 0x5c) {
        i += 2;
        continue;
      }
      if (code == 0x7b) {
        depth++;
      } else if (code == 0x7d) {
        depth--;
        if (depth == 0) return i;
      }
      i++;
    }
    return -1;
  }

  static _ParsedExpression? _parseExpression(String template, int start) {
    var i = start + 1;
    final nameMatch = _identifier.matchAsPrefix(template, i);
    if (nameMatch == null) return null;
    final name = nameMatch.group(0)!;
    i = nameMatch.end;
    if (i < template.length && template.codeUnitAt(i) == 0x7d) {
      return _ParsedExpression(_MessageExpression.argument(name), i + 1);
    }
    var j = _skipWhitespace(template, i);
    if (j >= template.length || template.codeUnitAt(j) != 0x2c) return null;
    j = _skipWhitespace(template, j + 1);
    final kindMatch = _identifier.matchAsPrefix(template, j);
    if (kindMatch == null) return null;
    final kind = kindMatch.group(0)!;
    if (kind != 'plural' && kind != 'select') return null;
    j = _skipWhitespace(template, kindMatch.end);
    if (j >= template.length || template.codeUnitAt(j) != 0x2c) return null;
    j++;
    final forms = <_MessageForm>[];
    final seen = <String>{};
    while (true) {
      j = _skipWhitespace(template, j);
      if (j >= template.length) return null;
      if (template.codeUnitAt(j) == 0x7d) {
        if (forms.isEmpty || !seen.contains('other')) return null;
        return _ParsedExpression(
          _MessageExpression.complex(name, kind, forms),
          j + 1,
        );
      }
      final selectorStart = j;
      while (j < template.length) {
        final code = template.codeUnitAt(j);
        if (_isSpace(code) || code == 0x7b || code == 0x7d || code == 0x2c) {
          break;
        }
        j++;
      }
      if (j == selectorStart) return null;
      final selector = template.substring(selectorStart, j);
      if (kind == 'plural') {
        if (!_exactSelector.hasMatch(selector) &&
            !_pluralSelectors.contains(selector)) {
          return null;
        }
      } else if (!_selectSelector.hasMatch(selector)) {
        return null;
      }
      if (!seen.add(selector)) return null;
      j = _skipWhitespace(template, j);
      if (j >= template.length || template.codeUnitAt(j) != 0x7b) {
        return null;
      }
      final bodyEnd = _matchingBrace(template, j);
      if (bodyEnd < 0) return null;
      forms.add(_MessageForm(selector, template.substring(j + 1, bodyEnd)));
      j = bodyEnd + 1;
    }
  }

  String _fill(
    String language,
    String template,
    Map<String, Object?>? params, [
    int depth = 0,
  ]) {
    if (params == null || params.isEmpty) return template;
    final out = StringBuffer();
    var i = 0;
    while (i < template.length) {
      final open = template.indexOf('{', i);
      if (open < 0) {
        out.write(template.substring(i));
        break;
      }
      out.write(template.substring(i, open));
      final parsed = _parseExpression(template, open);
      if (parsed == null) {
        out.write('{');
        i = open + 1;
        continue;
      }
      final rendered = _renderExpression(
        language,
        parsed.expression,
        params,
        depth,
      );
      if (rendered == null) {
        out.write(template.substring(open, parsed.next));
      } else {
        out.write(rendered);
      }
      i = parsed.next;
    }
    return out.toString();
  }

  String? _renderExpression(
    String language,
    _MessageExpression expression,
    Map<String, Object?> params,
    int depth,
  ) {
    final value = params[expression.name];
    if (value == null) return null;
    if (expression.kind == 'arg') {
      return _renderValue(language, value, params, depth);
    }
    if (expression.kind == 'select') {
      final key = value.toString();
      _MessageForm? selected;
      for (final form in expression.forms) {
        if (form.selector == key) {
          selected = form;
          break;
        }
      }
      selected ??= _formFor(expression, 'other');
      if (selected == null) return null;
      if (depth >= 8) return selected.body;
      return _fill(language, selected.body, params, depth + 1);
    }
    final count = _parseCount(value);
    _MessageForm? selected;
    if (count != null) {
      for (final form in expression.forms) {
        if (!form.selector.startsWith('=')) continue;
        final exact = num.tryParse(form.selector.substring(1));
        if (exact != null && exact == count) {
          selected = form;
          break;
        }
      }
    }
    if (selected == null) {
      final category = count == null
          ? 'other'
          : _pluralCategory(language, count);
      selected = _formFor(expression, category);
    }
    selected ??= _formFor(expression, 'other');
    if (selected == null) return null;
    if (depth >= 8) return selected.body;
    return _fill(language, selected.body, params, depth + 1);
  }

  static _MessageForm? _formFor(
    _MessageExpression expression,
    String selector,
  ) {
    for (final form in expression.forms) {
      if (form.selector == selector) return form;
    }
    return null;
  }

  String _renderValue(
    String language,
    Object? value,
    Map<String, Object?> params,
    int depth,
  ) {
    if (value is List) {
      final separator =
          _catalogues[language]?[I18nKeys.ui_list_separator] ??
          _catalogues[defaultLanguage]?[I18nKeys.ui_list_separator] ??
          ', ';
      return value
          .map((item) => _resolveItem(language, item, params, depth))
          .join(separator);
    }
    return _resolveItem(language, value, params, depth);
  }

  String _resolveItem(
    String language,
    Object? item,
    Map<String, Object?> params,
    int depth,
  ) {
    final text = item.toString();
    // A value of the form `@key` is another catalogue key (for example a
    // translated method name); resolve it instead of showing the id.
    if (!text.startsWith('@') || depth >= 8) return text;
    final key = text.substring(1);
    final nested =
        _catalogues[language]?[key] ?? _catalogues[defaultLanguage]?[key];
    if (nested == null) return text;
    return _fill(language, nested, params, depth + 1);
  }

  static num? _parseCount(Object? value) {
    if (value is num) return value;
    final buffer = StringBuffer();
    for (final rune in value.toString().trim().runes) {
      if (rune >= 0x06f0 && rune <= 0x06f9) {
        buffer.write(rune - 0x06f0);
      } else if (rune >= 0x0660 && rune <= 0x0669) {
        buffer.write(rune - 0x0660);
      } else if (rune == 0x066c ||
          rune == 0x2c ||
          rune == 0x20 ||
          rune == 0xa0 ||
          rune == 0x202f) {
        continue;
      } else {
        buffer.writeCharCode(rune);
      }
    }
    return num.tryParse(buffer.toString());
  }

  static String _pluralCategory(String language, num value) {
    final code = language.toLowerCase().split(RegExp(r'[-_]')).first;
    final n = value.abs();
    final isInteger = n is int || n == n.roundToDouble();
    final i = n.floor();
    if (code == 'ru') {
      if (isInteger) {
        final mod10 = i % 10;
        final mod100 = i % 100;
        if (mod10 == 1 && mod100 != 11) return 'one';
        if (mod10 >= 2 && mod10 <= 4 && !(mod100 >= 12 && mod100 <= 14)) {
          return 'few';
        }
        if (mod10 == 0 ||
            (mod10 >= 5 && mod10 <= 9) ||
            (mod100 >= 11 && mod100 <= 14)) {
          return 'many';
        }
      }
      return 'other';
    }
    if (code == 'fa') {
      if ((isInteger && i == 0) || n == 1) return 'one';
      return 'other';
    }
    if (code == 'fr') {
      if (i == 0 || i == 1) return 'one';
      return 'other';
    }
    if (n == 1) return 'one';
    return 'other';
  }
}

class _MessageForm {
  const _MessageForm(this.selector, this.body);

  final String selector;
  final String body;
}

class _MessageExpression {
  const _MessageExpression.argument(this.name)
    : kind = 'arg',
      forms = const <_MessageForm>[];

  const _MessageExpression.complex(this.name, this.kind, this.forms);

  final String name;
  final String kind;
  final List<_MessageForm> forms;
}

class _ParsedExpression {
  const _ParsedExpression(this.expression, this.next);

  final _MessageExpression expression;
  final int next;
}
