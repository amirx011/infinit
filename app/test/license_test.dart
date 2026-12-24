import 'package:flutter/foundation.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/main.dart';

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();

  test('the app Apache licence is registered for the licence page', () async {
    registerAppLicence();
    final entry = await LicenseRegistry.licenses
        .expand((license) => license.packages.map((name) => (name, license)))
        .firstWhere((pair) => pair.$1 == 'infinit');
    final text = entry.$2.paragraphs
        .firstWhere((paragraph) => paragraph.text.contains('Apache License'))
        .text;
    expect(text, contains('Apache License'));
    expect(text, contains('Version 2.0'));
  });

  test('bundled fonts register the SIL Open Font License text', () async {
    registerAppLicence();
    final entries = await LicenseRegistry.licenses
        .expand((license) => license.packages.map((name) => (name, license)))
        .where((pair) => pair.$1 == 'Vazirmatn' || pair.$1 == 'Space Grotesk')
        .toList();
    expect(entries, isNotEmpty);
    final text = entries.first.$2.paragraphs
        .map((paragraph) => paragraph.text)
        .join('\n');
    expect(text, contains('SIL OPEN FONT LICENSE'));
    expect(text, contains('Version 1.1'));
  });
}
