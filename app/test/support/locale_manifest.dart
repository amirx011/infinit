import 'dart:convert';
import 'dart:io';

import 'package:infinit/src/shared/i18n/locale_manifest.dart';

/// Reads the checked-in manifest with the production parser so tests never
/// duplicate the language list.
LocaleManifest testLocaleManifest() => LocaleManifest.fromJson(
  jsonDecode(File('assets/i18n/locales.json').readAsStringSync()),
);

List<String> shippingLocaleCodes() => [
  for (final entry in testLocaleManifest().shipping) entry.code,
];
