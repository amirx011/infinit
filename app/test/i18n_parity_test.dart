import 'dart:io';

import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/i18n/catalog.dart';

const _allLanguages = [
  'en',
  'fa',
  'ar',
  'de',
  'es',
  'fr',
  'hi',
  'ja',
  'pt',
  'ru',
  'tr',
  'zh',
];

/// Keys in `en.json`, the source catalogue.
Map<String, String> _english() {
  final catalog = I18n.instance;
  // I18n does not expose the raw map, so recover the keys from the file on
  // disk: this test is about the shipped assets, not a fixture.
  final raw = File('assets/i18n/en.json').readAsStringSync();
  final keys = RegExp(
    r'^\s*"([^"]+)"\s*:',
    multiLine: true,
  ).allMatches(raw).map((m) => m.group(1)!).toList();
  return {for (final key in keys) key: catalog.value('en', key) ?? ''};
}

/// Every catalogue must share the English key set, or every gap must be
/// written down in `reports/i18n_gaps.md`; nothing may be silently missing.
void main() {
  TestWidgetsFlutterBinding.ensureInitialized();
  setUpAll(() async => I18n.instance = await I18n.load());

  test('all twelve catalogues load', () {
    expect(I18n.instance.languages.toSet(), _allLanguages.toSet());
  });

  test('Persian has every English key', () {
    final missing = <String>[
      for (final key in _english().keys)
        if (I18n.instance.value('fa', key) == null) key,
    ];
    expect(missing, isEmpty, reason: missing.join('\n'));
  });

  test('every missing key is listed in reports/i18n_gaps.md', () {
    final english = _english().keys.toSet();
    // Only the machine-readable list at the end is authoritative; the prose
    // above it may mention keys that are already translated.
    final gaps = File('../reports/i18n_gaps.md').readAsStringSync();
    final list = gaps.contains('## Complete list')
        ? gaps.substring(gaps.indexOf('## Complete list'))
        : gaps;
    final documented = RegExp(r'`([a-z][a-z0-9_.]+)`')
        .allMatches(list)
        .map((m) => m.group(1)!)
        .where(english.contains)
        .toSet();

    final missingByLanguage = <String, Set<String>>{};
    for (final language in _allLanguages) {
      if (language == 'en' || language == 'fa') continue;
      missingByLanguage[language] = {
        for (final key in english)
          if (I18n.instance.value(language, key) == null) key,
      };
    }
    final missingAnywhere = missingByLanguage.values
        .expand((keys) => keys)
        .toSet();

    final undocumented = missingAnywhere.difference(documented);
    expect(
      undocumented,
      isEmpty,
      reason:
          'Add these keys to reports/i18n_gaps.md:\n'
          '${undocumented.join('\n')}',
    );
    final stale = documented.difference(missingAnywhere);
    expect(
      stale,
      isEmpty,
      reason:
          'These keys are documented as gaps but now exist:\n'
          '${stale.join('\n')}',
    );

    // The ten non-base catalogues lag by exactly the same set.
    final reference = missingByLanguage['ar']!;
    for (final entry in missingByLanguage.entries) {
      expect(entry.value, reference, reason: '${entry.key} does not match ar');
    }
    expect(reference.length, documented.length);
  });

  test('no Persian or Arabic text leaks into Dart sources', () {
    final allowlist = <String, int>{};
    final listFile = File('../i18n_leak_allowlist.txt');
    if (listFile.existsSync()) {
      for (final line in listFile.readAsLinesSync()) {
        if (line.trim().isEmpty || line.startsWith('#')) continue;
        final parts = line.split('\t');
        if (parts.length == 2) {
          // The Python guard stores repository-relative paths; this test walks
          // `lib/`, so accept both spellings.
          var path = parts[0].trim();
          if (path.startsWith('app/lib/')) {
            path = path.substring('app/lib/'.length);
          }
          allowlist[path] = int.tryParse(parts[1].trim()) ?? 0;
        }
      }
    }

    final letters = RegExp(r'[\u0600-\u06FF\u200C]');
    final violations = <String>[];
    for (final entity in Directory('lib').listSync(recursive: true)) {
      if (entity is! File || !entity.path.endsWith('.dart')) continue;
      final path = entity.path.replaceFirst(RegExp(r'^lib/'), '');
      var count = 0;
      for (final line in entity.readAsLinesSync()) {
        if (letters.hasMatch(line)) count++;
      }
      final allowed = allowlist[path] ?? 0;
      if (count > allowed) {
        violations.add('$path: $count lines (allowed $allowed)');
      }
    }
    expect(violations, isEmpty, reason: violations.join('\n'));
  });
}
