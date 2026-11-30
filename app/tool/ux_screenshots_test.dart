// Captures the "before" screenshots of the UI audit.
//
// This file lives outside test/ on purpose: a normal `flutter test` must not
// write into reports/. Run it explicitly after a design change:
//
//   cd app && flutter test tool/ux_screenshots_test.dart
//
// Every image is a PNG of the real widget tree at a fixed surface size, so the
// audit can compare layouts instead of describing them from memory.
import 'dart:io';
import 'dart:ui' as ui;

import 'package:flutter/material.dart';
import 'package:flutter/rendering.dart';
import 'package:flutter/services.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/main.dart';
import 'package:infinit/src/app_state.dart';
import 'package:infinit/src/i18n/catalog.dart';
import 'package:infinit/src/l10n.dart';
import 'package:infinit/src/pages/model_manager_page.dart';
import 'package:infinit/src/recognition/model_repository.dart';
import 'package:infinit/src/settings_store.dart';
import 'package:infinit/src/theme.dart';
import 'package:infinit/src/widgets.dart';

const _shotKey = ValueKey('ux-shot');

Future<AppSettings> _settings({
  required Locale locale,
  bool dark = false,
  double textScale = 1,
  int startPage = 0,
  bool onboarding = false,
}) async {
  final settings = AppSettings(
    persistence: MemorySettingsPersistence(
      onboarding ? {'onboarding_seen': 'false'} : null,
    ),
  );
  await settings.load();
  await settings.setLocale(locale);
  await settings.setThemeMode(dark ? ThemeMode.dark : ThemeMode.light);
  await settings.setTextScale(textScale);
  await settings.setStartPage(startPage);
  return settings;
}

Future<void> _capture(WidgetTester tester, String name) async {
  final boundary = tester.renderObject<RenderRepaintBoundary>(
    find.byKey(_shotKey),
  );
  await tester.runAsync(() async {
    final image = await boundary.toImage(pixelRatio: 1);
    final bytes = await image.toByteData(format: ui.ImageByteFormat.png);
    final file = File('$name.png');
    await file.parent.create(recursive: true);
    await file.writeAsBytes(bytes!.buffer.asUint8List());
    image.dispose();
  });
}

void _logLayoutErrors() {
  final previous = FlutterError.onError;
  final failures = <String>[];
  FlutterError.onError = (details) {
    failures.add(details.exceptionAsString());
    debugPrint('LAYOUTERROR ${details.exceptionAsString()}');
    debugPrint(details.toString());
    // Keep the harness alive: the screenshot still records what the user sees,
    // and the teardown below fails the run so the defect cannot be ignored.
  };
  addTearDown(() {
    FlutterError.onError = previous;
    if (failures.isNotEmpty) {
      fail(
        'The harness captured a broken layout: ${failures.first}'
        '${failures.length > 1 ? ' (and ${failures.length - 1} more)' : ''}',
      );
    }
  });
}

Future<void> _pumpApp(
  WidgetTester tester,
  AppSettings settings,
  Size size,
) async {
  // setSurfaceSize changes the render surface but not the MediaQuery size in
  // this Flutter version; the view size is what the shell reads.
  tester.view.devicePixelRatio = 1;
  tester.view.physicalSize = size;
  addTearDown(tester.view.resetPhysicalSize);
  addTearDown(tester.view.resetDevicePixelRatio);
  await tester.pumpWidget(
    RepaintBoundary(
      key: _shotKey,
      child: InfinitApp(settings: settings),
    ),
  );
  await tester.pump(const Duration(milliseconds: 400));
}

Future<void> _awaitEngine(WidgetTester tester, Finder done) async {
  for (var attempt = 0; attempt < 60; attempt++) {
    await tester.runAsync(
      () => Future<void>.delayed(const Duration(milliseconds: 100)),
    );
    await tester.pump();
    if (done.evaluate().isNotEmpty) return;
  }
  fail('The native engine did not finish within six seconds.');
}

/// Widget tests default to the Ahem box font. A screenshot is only useful if
/// the real typefaces are loaded, so register the app fonts and the KaTeX
/// fonts that flutter_math uses.
Future<void> _loadFonts() async {
  final appFonts = <String, List<String>>{
    'Vazirmatn': [
      'Vazirmatn-Light.ttf',
      'Vazirmatn-Regular.ttf',
      'Vazirmatn-Medium.ttf',
      'Vazirmatn-SemiBold.ttf',
      'Vazirmatn-Bold.ttf',
    ],
    'SpaceGrotesk': ['SpaceGrotesk.ttf'],
  };
  for (final entry in appFonts.entries) {
    final loader = FontLoader(entry.key);
    for (final file in entry.value) {
      loader.addFont(rootBundle.load('assets/fonts/$file'));
    }
    await loader.load();
  }

  // Expression fields ask for a monospace family. The test host has no such
  // family registered, so map it to the system Noto Sans Mono for the capture;
  // the real app resolves it from the platform.
  const monoPath = '/usr/share/fonts/google-noto/NotoSansMono-Regular.ttf';
  final mono = File(monoPath);
  if (mono.existsSync()) {
    for (final family in const ['DejaVu Sans Mono', 'monospace']) {
      final loader = FontLoader(family);
      loader.addFont(mono.readAsBytes().then(ByteData.sublistView));
      await loader.load();
    }
  }

  // Icons use the Material Icons font, which widget tests do not register.
  final flutterRoot = Platform.environment['FLUTTER_ROOT'];
  if (flutterRoot != null) {
    final iconFont = File(
      '$flutterRoot/bin/cache/artifacts/material_fonts/MaterialIcons-Regular.otf',
    );
    if (iconFont.existsSync()) {
      final loader = FontLoader('MaterialIcons');
      loader.addFont(iconFont.readAsBytes().then(ByteData.sublistView));
      await loader.load();
    }
  }

  final home = Platform.environment['HOME'];
  if (home == null) return;
  final cache = Directory('$home/.pub-cache/hosted/pub.dev');
  if (!cache.existsSync()) return;
  final package = cache
      .listSync()
      .whereType<Directory>()
      .where((dir) => dir.path.split('/').last.startsWith('flutter_math_fork-'))
      .toList();
  if (package.isEmpty) return;
  final fontDir = Directory('${package.first.path}/lib/katex_fonts/fonts');
  if (!fontDir.existsSync()) return;
  final byFamily = <String, FontLoader>{};
  for (final entity in fontDir.listSync().whereType<File>()) {
    final name = entity.path.split('/').last;
    if (!name.endsWith('.ttf')) continue;
    // flutter_math looks the fonts up as package assets, so the family name
    // must match its prefix exactly.
    final family = 'packages/flutter_math_fork/${name.split('-').first}';
    final loader = byFamily.putIfAbsent(family, () => FontLoader(family));
    loader.addFont(entity.readAsBytes().then(ByteData.sublistView));
  }
  for (final loader in byFamily.values) {
    await loader.load();
  }
}

/// Where the captures go. `UX_OUT=after` keeps the audit baseline in
/// `reports/ux/before/` and writes the current interface beside it.
final String _out = Platform.environment['UX_OUT'] ?? 'before';

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();

  setUpAll(() async {
    await _loadFonts();
    I18n.instance = await I18n.load();
    Directory('../reports/ux/$_out').createSync(recursive: true);
  });

  setUp(_logLayoutErrors);

  const phone = Size(390, 844);
  const tablet = Size(834, 1112);
  const desktop = Size(1440, 900);

  testWidgets('home screens', (tester) async {
    for (final entry in const [
      ('en', false, 1.0, 'home-phone-en-light'),
      ('en', true, 1.0, 'home-phone-en-dark'),
      ('fa', false, 1.0, 'home-phone-fa-light'),
      ('ar', false, 1.0, 'home-phone-ar-light'),
      ('de', false, 1.0, 'home-phone-de-light'),
      ('en', false, 1.5, 'home-phone-en-1.5x'),
    ]) {
      final settings = await _settings(
        locale: Locale(entry.$1),
        dark: entry.$2,
        textScale: entry.$3,
      );
      await _pumpApp(tester, settings, phone);
      await _capture(tester, '../reports/ux/$_out/${entry.$4}');
      await tester.pumpWidget(const SizedBox.shrink());
    }
  });

  testWidgets('tablet and desktop home', (tester) async {
    for (final entry in const [
      (tablet, false, 'home-tablet-en-light'),
      (desktop, true, 'home-desktop-en-dark'),
    ]) {
      final settings = await _settings(
        locale: const Locale('en'),
        dark: entry.$2,
      );
      await _pumpApp(tester, settings, entry.$1);
      await _capture(tester, '../reports/ux/$_out/${entry.$3}');
      await tester.pumpWidget(const SizedBox.shrink());
    }
  });

  testWidgets('module directory', (tester) async {
    final settings = await _settings(locale: const Locale('en'));
    await _pumpApp(tester, settings, phone);
    await tester.tap(find.text('Modules'));
    await tester.pumpAndSettle();
    await _capture(tester, '../reports/ux/$_out/modules-phone-en');
    await tester.pumpWidget(const SizedBox.shrink());
  });

  testWidgets('settings', (tester) async {
    for (final entry in const [
      ('en', false, 'settings-phone-en-light'),
      ('fa', true, 'settings-phone-fa-dark'),
    ]) {
      final settings = await _settings(
        locale: Locale(entry.$1),
        dark: entry.$2,
        startPage: 22,
      );
      await _pumpApp(tester, settings, phone);
      await _capture(tester, '../reports/ux/$_out/${entry.$3}');
      await tester.pumpWidget(const SizedBox.shrink());
    }
  });

  testWidgets('the first-run cards', (tester) async {
    for (final entry in const [
      ('en', false, 'onboarding-phone-en'),
      ('fa', true, 'onboarding-phone-fa-dark'),
    ]) {
      final settings = await _settings(
        locale: Locale(entry.$1),
        dark: entry.$2,
        onboarding: true,
      );
      await _pumpApp(tester, settings, phone);
      await tester.pumpAndSettle();
      await _capture(tester, '../reports/ux/$_out/${entry.$3}');
      await tester.pumpWidget(const SizedBox.shrink());
    }
  });

  testWidgets('an ODE workbench', (tester) async {
    final settings = await _settings(locale: const Locale('en'), startPage: 2);
    await _pumpApp(tester, settings, phone);
    await _capture(tester, '../reports/ux/$_out/ode-phone-en');
    await tester.pumpWidget(const SizedBox.shrink());
  });

  testWidgets('a solved ODE result', (tester) async {
    for (final entry in const [
      ('en', false, 'result-phone-en'),
      ('fa', true, 'result-phone-fa-dark'),
    ]) {
      final settings = await _settings(
        locale: Locale(entry.$1),
        dark: entry.$2,
        startPage: 2,
      );
      await _pumpApp(tester, settings, phone);
      final field = find.byType(TextField).first;
      await tester.enterText(field, "y'' - 3y' + 2y = exp(x)");
      await tester.pump(const Duration(milliseconds: 400));
      final solve = find.text(
        entry.$1 == 'fa' ? 'حل معادله' : 'Solve equation',
      );
      await tester.ensureVisible(solve);
      await tester.pumpAndSettle();
      await tester.tap(solve);
      await _awaitEngine(tester, find.byType(StepCard));
      await tester.pump(const Duration(milliseconds: 400));
      await tester.ensureVisible(find.byType(MethodBadge).first);
      await tester.pump(const Duration(milliseconds: 400));
      await _capture(tester, '../reports/ux/$_out/${entry.$3}');
      await tester.pumpWidget(const SizedBox.shrink());
    }
  });

  testWidgets('a solved ODE on a wide window', (tester) async {
    final settings = await _settings(locale: const Locale('en'), startPage: 2);
    await _pumpApp(tester, settings, desktop);
    final field = find.byType(TextField).first;
    await tester.enterText(field, "y'' - 3y' + 2y = exp(x)");
    await tester.pump(const Duration(milliseconds: 400));
    final solve = find.text('Solve equation');
    await tester.ensureVisible(solve);
    await tester.pumpAndSettle();
    await tester.tap(solve);
    await _awaitEngine(tester, find.byType(MethodBadge));
    // The plot samples the solution on its own isolate; wait for it so the
    // capture does not show a spinner where the curve belongs.
    for (var attempt = 0; attempt < 60; attempt++) {
      await tester.runAsync(
        () => Future<void>.delayed(const Duration(milliseconds: 100)),
      );
      await tester.pump();
      if (find.byType(CircularProgressIndicator).evaluate().isEmpty) break;
    }
    await tester.ensureVisible(find.text('Differential equation').first);
    await tester.pump(const Duration(milliseconds: 400));
    await _capture(tester, '../reports/ux/$_out/ode-desktop-split-en');
  });

  testWidgets('the model manager preview', (tester) async {
    for (final entry in const [
      (Locale('en'), desktop, 'model-manager-desktop-en'),
      (Locale('fa'), phone, 'model-manager-phone-fa'),
    ]) {
      tester.view.devicePixelRatio = 1;
      tester.view.physicalSize = entry.$2;
      addTearDown(tester.view.resetPhysicalSize);
      addTearDown(tester.view.resetDevicePixelRatio);
      await tester.pumpWidget(
        RepaintBoundary(
          key: _shotKey,
          child: MaterialApp(
            debugShowCheckedModeBanner: false,
            theme: buildOdeTheme(dark: false, palette: OdePalette.indigo),
            home: ModelManagerPage(
              l10n: L10n(entry.$1),
              repository: FakeModelRepository(delay: Duration.zero),
            ),
          ),
        ),
      );
      await tester.pumpAndSettle();
      await _capture(tester, '../reports/ux/$_out/${entry.$3}');
      await tester.pumpWidget(const SizedBox.shrink());
    }
  });

  testWidgets('an integral result', (tester) async {
    final settings = await _settings(
      locale: const Locale('en'),
      startPage: 6,
      dark: true,
    );
    await _pumpApp(tester, settings, desktop);
    final field = find.byType(TextField).first;
    await tester.enterText(field, 'x*exp(x)');
    await tester.pump(const Duration(milliseconds: 400));
    final solve = find.text('Compute integral');
    await tester.ensureVisible(solve);
    await tester.pumpAndSettle();
    await tester.tap(solve);
    await _awaitEngine(tester, find.byTooltip('Copy'));
    // The plot samples on its own isolate. Give the real event loop time to
    // deliver both curves, but never call pumpAndSettle here: its fake clock
    // would race the plot's 60-second timeout and fail the sample.
    for (var attempt = 0; attempt < 20; attempt++) {
      await tester.runAsync(
        () => Future<void>.delayed(const Duration(milliseconds: 80)),
      );
      await tester.pump(const Duration(milliseconds: 20));
      if (find.text('The plot could not be drawn.').evaluate().isEmpty) {
        break;
      }
    }
    await tester.pump(const Duration(milliseconds: 600));
    await tester.ensureVisible(find.byTooltip('Copy').first);
    await tester.pump(const Duration(milliseconds: 400));
    await _capture(tester, '../reports/ux/$_out/integral-desktop-en-dark');
    await tester.pumpWidget(const SizedBox.shrink());
  });
}
