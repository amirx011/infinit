import 'dart:async';

import 'package:flutter/foundation.dart';
import 'package:flutter/material.dart';
import 'package:flutter/services.dart';
import 'package:flutter_localizations/flutter_localizations.dart';

import 'app/shell/app_state.dart';
import 'src/shared/ui/brand.dart';
import 'src/features/study/data/curriculum_articles.dart';
import 'src/shared/ui/breakpoints.dart';
import 'src/shared/ui/design.dart';
import 'src/shared/i18n/catalog.dart';
import 'src/shared/i18n/l10n.dart';
import 'src/shared/models/library.dart';
import 'src/shared/models/result.dart';
import 'src/features/notebook/data/kernel_client.dart';
import 'src/shared/editor/math_editor_controller.dart';
import 'src/shared/editor/math_editor_view.dart';
import 'src/shared/ux/math_input.dart';
import 'src/shared/ux/math_keyboard.dart';
import 'src/engine/native_engine.dart';
import 'src/features/assistant/data/assistant_engine_controller.dart';
import 'src/features/assistant/data/model_memory_lifecycle.dart';
import 'src/features/assistant/data/model_downloader.dart';
import 'src/features/assistant/pages/assistant_page.dart';
import 'src/features/assistant/widgets/global_assistant_host.dart';
import 'app/shell/navigation/page_ids.dart';
import 'src/features/scanner/capture/desktop_import.dart';
import 'src/features/scanner/flow/scan_flow.dart';
import 'src/domains/calculus/pages/behaviour_page.dart';
import 'src/features/about/pages/about_page.dart';
import 'src/shared/workbenches/coming_soon_page.dart';
import 'src/domains/calculus/pages/continuity_page.dart';
import 'src/features/study/pages/curriculum_article_page.dart';
import 'src/domains/calculus/pages/optimize_page.dart';
import 'src/domains/calculus/pages/related_rates_page.dart';
import 'src/domains/calculus/pages/tangent_page.dart';
import 'src/domains/calculus/pages/theorems_page.dart';
import 'src/shared/workbenches/topic_workbench_page.dart';
import 'src/shared/catalog/topic_catalog.dart';
import 'src/domains/calculus/pages/derivative_page.dart';
import 'src/domains/calculus/pages/domain_range_page.dart';
import 'src/domains/calculus/pages/envelope_page.dart';
import 'src/features/saved/pages/saved_page.dart';
import 'src/domains/calculus/pages/integral_page.dart';
import 'src/domains/calculus/pages/limit_page.dart';
import 'src/domains/linear_algebra/pages/linear_algebra_page.dart';
import 'src/features/notebook/controller/notebook_workspace.dart';
import 'src/features/notebook/data/notebook_store.dart';
import 'src/features/notebook/pages/notebook_page.dart';
import 'src/domains/differential_equations/pages/ode_page.dart';
import 'src/features/settings/pages/settings_page.dart';
import 'src/features/study/pages/study_browser_page.dart';
import 'src/domains/differential_equations/pages/wronskian_page.dart';
import 'src/domains/calculus/pages/taylor_page.dart';
import 'src/domains/calculus/pages/integral_apps_page.dart';
import 'src/domains/geometry/pages/implicit_surface_page.dart';
import 'src/domains/geometry/pages/curve3d_page.dart';
import 'src/domains/geometry/pages/param_surface_page.dart';
import 'src/domains/calculus/pages/partial_page.dart';
import 'src/domains/calculus/pages/series_page.dart';
import 'src/features/study/study_site.dart';
import 'src/shared/ui/desktop_chrome.dart';
import 'src/shared/ui/theme.dart';
import 'src/shared/ux/solve_journal.dart';
import 'src/shared/widgets/widgets.dart';
import 'package:infinit/src/shared/i18n/i18n_keys.g.dart';

export 'app/shell/navigation/page_ids.dart';

part 'app/shell/status_bar.dart';
part 'app/shell/navigation/navigation.dart';
part 'app/shell/command_palette.dart';
part 'app/shell/header.dart';
part 'app/shell/home.dart';
part 'app/shell/infinit_app.dart';
part 'app/shell/home_screen.dart';
part 'app/shell/page_factory.dart';
part 'app/shell/shortcuts_dialog.dart';
part 'app/shell/assistant_scanner_wiring.dart';

/// Reading pages for curriculum slots that are explained but not interactive.
final Map<int, CurriculumArticle> _curriculumArticles = {
  for (final article in kCurriculumArticles) article.index: article,
};

/// The app's own licence must appear in the licence page; Flutter only
/// registers package licences by default.
void registerAppLicence() {
  LicenseRegistry.addLicense(() async* {
    final text = await rootBundle.loadString('assets/legal/LICENSE');
    yield LicenseEntryWithLineBreaks(['infinit'], text);
  });
  LicenseRegistry.addLicense(() async* {
    final text = await rootBundle.loadString('assets/legal/OFL-1.1.txt');
    yield LicenseEntryWithLineBreaks(['Vazirmatn', 'Space Grotesk'], text);
  });
}

Future<void> main() async {
  WidgetsFlutterBinding.ensureInitialized();
  registerAppLicence();
  I18n.instance = await I18n.load();
  final settings = AppSettings();
  await settings.load();
  runApp(
    InfinitApp(settings: settings, notebookStore: NotebookStore.platform()),
  );
}
