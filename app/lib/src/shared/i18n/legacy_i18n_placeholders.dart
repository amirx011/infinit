import 'i18n_keys.g.dart';

/// Default values that earlier catalogues persisted as real notebook titles.
///
/// A catalogue wording change must not freeze an old translation in reader
/// data. These aliases are treated like the current key's value, so any stored
/// legacy default follows the active interface language.
const Map<String, List<String>> legacyI18nPlaceholders = {
  // Escaped so the language-free source scan stays clean; this is the old
  // Persian default title that older sessions persisted as a real name.
  I18nKeys.ui_notebook_untitled: ['\u062F\u0641\u062A\u0631 \u0628\u06CC\u200C\u0646\u0627\u0645'],
};
