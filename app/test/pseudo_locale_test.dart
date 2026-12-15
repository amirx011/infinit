import 'dart:convert';
import 'dart:io';

import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/main.dart';
import 'package:infinit/app/shell/app_state.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/features/settings/settings_store.dart';

/// Pseudo-localization: every English sentence is lengthened before it reaches
/// the widgets, the way German or Finnish would expand it. The screens must
/// wrap or scroll instead of throwing a layout overflow.
Map<String, String> _pseudoCatalogue() {
  final raw = jsonDecode(File('assets/i18n/en.json').readAsStringSync());
  final out = <String, String>{};
  for (final entry in (raw as Map).entries) {
    final key = entry.key.toString();
    final value = entry.value.toString();
    if (key.startsWith('__meta')) {
      out[key] = value;
      continue;
    }
    final words = value.split(' ').take(4).join(' ');
    out[key] = words.isEmpty ? '$value ⟦⟧' : '$value ⟦$words⟧';
  }
  return out;
}

Future<AppSettings> _settings(int startPage) async {
  final settings = AppSettings(persistence: MemorySettingsPersistence());
  await settings.load();
  await settings.setLocale(const Locale('en'));
  await settings.setStartPage(startPage);
  return settings;
}

void _phone(WidgetTester tester) {
  tester.view.physicalSize = const Size(390, 844);
  tester.view.devicePixelRatio = 1;
  addTearDown(tester.view.resetPhysicalSize);
  addTearDown(tester.view.resetDevicePixelRatio);
}

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();

  testWidgets('long pseudo strings fit the shell, directory and workbench', (
    tester,
  ) async {
    final source = I18n.instance;
    I18n.instance = I18n.fromMaps({'en': _pseudoCatalogue()});
    addTearDown(() => I18n.instance = source);

    for (final page in const [0, 1, 2, 22]) {
      _phone(tester);
      await tester.pumpWidget(InfinitApp(settings: await _settings(page)));
      await tester.pump(const Duration(milliseconds: 400));
      expect(tester.takeException(), isNull, reason: 'page $page');
      await tester.pumpWidget(const SizedBox.shrink());
    }
  });
}
