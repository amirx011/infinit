import 'dart:convert';

import 'package:flutter/services.dart';

/// One locale entry from `assets/i18n/locales.json`.
class LocaleEntry {
  const LocaleEntry({
    required this.code,
    required this.englishName,
    required this.nativeName,
    required this.rtl,
    required this.order,
    required this.status,
  });

  final String code;
  final String englishName;
  final String nativeName;
  final bool rtl;
  final int order;
  final String status;

  bool get isShipping => status == 'shipping';
  bool get isDraft => status == 'draft';
}

/// The language manifest: the source of truth for which locales exist, their
/// direction, presentation order and shipping/draft state.
class LocaleManifest {
  const LocaleManifest({required this.defaultLanguage, required this.locales});

  final String defaultLanguage;
  final List<LocaleEntry> locales;

  /// Visible languages in presentation order. Draft entries never reach the
  /// UI, Settings or MaterialApp's supported locales.
  List<LocaleEntry> get shipping {
    final entries =
        [
          for (final entry in locales)
            if (entry.isShipping) entry,
        ]..sort((a, b) {
          final byOrder = a.order.compareTo(b.order);
          return byOrder != 0 ? byOrder : a.code.compareTo(b.code);
        });
    return entries;
  }

  List<LocaleEntry> get drafts => [
    for (final entry in locales)
      if (entry.isDraft) entry,
  ];

  /// Parses a manifest; throws [FormatException] on malformed input.
  factory LocaleManifest.fromJson(Object? decoded) {
    if (decoded is! Map) {
      throw const FormatException('locales.json must be a JSON object');
    }
    final defaultLanguage = decoded['default'];
    if (defaultLanguage is! String || defaultLanguage.isEmpty) {
      throw const FormatException('locales.json needs a default language');
    }
    final rawLocales = decoded['locales'];
    if (rawLocales is! List) {
      throw const FormatException('locales.json needs a locales list');
    }
    final locales = <LocaleEntry>[];
    final codes = <String>{};
    for (final item in rawLocales) {
      if (item is! Map) {
        throw const FormatException('locale entries must be objects');
      }
      final code = item['code'];
      final english = item['english'];
      final native = item['native'];
      final rtl = item['rtl'];
      final order = item['order'];
      final status = item['status'];
      if (code is! String || code.isEmpty) {
        throw const FormatException('locale entry needs a code');
      }
      if (!codes.add(code)) {
        throw FormatException('duplicate locale code: $code');
      }
      if (english is! String || native is! String) {
        throw FormatException('$code needs english and native names');
      }
      if (rtl is! bool) {
        throw FormatException('$code needs a boolean rtl flag');
      }
      if (order is! int) {
        throw FormatException('$code needs an integer order');
      }
      if (status != 'shipping' && status != 'draft') {
        throw FormatException('$code status must be shipping or draft');
      }
      locales.add(
        LocaleEntry(
          code: code,
          englishName: english,
          nativeName: native,
          rtl: rtl,
          order: order,
          status: status,
        ),
      );
    }
    if (!locales.any(
      (entry) => entry.code == defaultLanguage && entry.isShipping,
    )) {
      throw FormatException(
        'default locale $defaultLanguage must be a shipping entry',
      );
    }
    return LocaleManifest(
      defaultLanguage: defaultLanguage,
      locales: List.unmodifiable(locales),
    );
  }

  static const prefix = 'assets/i18n/';
  static const fileName = '${prefix}locales.json';

  /// Loads the manifest from [assets], or null when an older bundle has none.
  static Future<LocaleManifest?> load(AssetBundle assets) async {
    try {
      final source = await assets.loadString(fileName);
      return LocaleManifest.fromJson(jsonDecode(source));
    } catch (_) {
      return null;
    }
  }
}
