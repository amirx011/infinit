import 'dart:io';

import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';

List<String> _shippingLanguages() {
  final manifest = I18n.instance.manifest;
  if (manifest == null) {
    throw StateError('locales.json did not load');
  }
  return [for (final entry in manifest.shipping) entry.code];
}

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

/// Every shipping catalogue must share the English key set; nothing may be
/// missing or empty.
void main() {
  TestWidgetsFlutterBinding.ensureInitialized();
  setUpAll(() async => I18n.instance = await I18n.load());

  test('every shipping catalogue loads and drafts do not', () {
    expect(
      I18n.instance.languages.toSet(),
      _shippingLanguages().toSet(),
    );
  });

  test('Persian has every English key', () {
    final missing = <String>[
      for (final key in _english().keys)
        if (I18n.instance.value('fa', key) == null) key,
    ];
    expect(missing, isEmpty, reason: missing.join('\n'));
  });

  test('every shipping catalogue has every English key', () {
    final english = _english().keys.toSet();
    for (final language in _shippingLanguages()) {
      final missing = [
        for (final key in english)
          if (I18n.instance.value(language, key) == null) key,
      ];
      expect(missing, isEmpty, reason: '$language:\n${missing.join('\n')}');
    }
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
