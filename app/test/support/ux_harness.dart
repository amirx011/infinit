import 'dart:io';

import 'package:flutter/material.dart';
import 'package:flutter/rendering.dart';
import 'package:flutter/services.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/main.dart';
import 'package:infinit/app/shell/app_state.dart';
import 'package:infinit/src/features/settings/settings_store.dart';

/// Shared plumbing for the screenshot, golden and performance harnesses.
///
/// Widget tests default to the Ahem box font and no icons; a picture of the
/// interface is only meaningful with the real typefaces, so everything here
/// registers them once.

const shotKey = ValueKey('ux-shot');

const phoneSize = Size(390, 844);
const tabletSize = Size(834, 1112);
const desktopSize = Size(1440, 900);

Future<void> loadUxFonts() async {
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
  // family registered, so map it to the system Noto Sans Mono; the real app
  // resolves it from the platform.
  //
  // The package path differs per distribution (Fedora keeps it under
  // google-noto, Debian/Ubuntu under truetype/noto). Without a found file the
  // host picked its own fallback and the workbench goldens drifted by a whole
  // text line between a desktop and the CI runner.
  for (final path in const [
    '/usr/share/fonts/google-noto/NotoSansMono-Regular.ttf',
    '/usr/share/fonts/truetype/noto/NotoSansMono-Regular.ttf',
    '/usr/share/fonts/noto/NotoSansMono-Regular.ttf',
  ]) {
    final mono = File(path);
    if (!mono.existsSync()) continue;
    for (final family in const ['DejaVu Sans Mono', 'monospace']) {
      final loader = FontLoader(family);
      loader.addFont(mono.readAsBytes().then(ByteData.sublistView));
      await loader.load();
    }
    break;
  }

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

  // flutter_math reads KaTeX fonts from the pub cache under its package name.
  // Linux keeps the cache under $HOME/.pub-cache; Windows keeps it under
  // %LOCALAPPDATA%\Pub\Cache, and PUB_CACHE overrides both.
  final home =
      Platform.environment['HOME'] ?? Platform.environment['USERPROFILE'];
  final pubCacheRoots = <String>[
    if (Platform.environment['PUB_CACHE'] case final custom?)
      '$custom/hosted/pub.dev',
    if (home != null) '$home/.pub-cache/hosted/pub.dev',
    if (Platform.environment['LOCALAPPDATA'] case final local?)
      '$local/Pub/Cache/hosted/pub.dev',
  ];
  Directory? cache;
  for (final root in pubCacheRoots) {
    final candidate = Directory(root);
    if (candidate.existsSync()) {
      cache = candidate;
      break;
    }
  }
  if (cache == null) return;
  final packages = cache
      .listSync()
      .whereType<Directory>()
      .where(
        (dir) =>
            dir.path
                .split(Platform.pathSeparator)
                .last
                .startsWith('flutter_math_fork-') ||
            dir.path.split('/').last.startsWith('flutter_math_fork-'),
      )
      .toList();
  if (packages.isEmpty) return;
  final fontDir = Directory('${packages.first.path}/lib/katex_fonts/fonts');
  if (!fontDir.existsSync()) return;
  final byFamily = <String, FontLoader>{};
  for (final entity in fontDir.listSync().whereType<File>()) {
    final name = entity.uri.pathSegments.last;
    if (!name.endsWith('.ttf')) continue;
    final family = 'packages/flutter_math_fork/${name.split('-').first}';
    final loader = byFamily.putIfAbsent(family, () => FontLoader(family));
    loader.addFont(entity.readAsBytes().then(ByteData.sublistView));
  }
  for (final loader in byFamily.values) {
    await loader.load();
  }
}

Future<AppSettings> uxSettings({
  Locale locale = const Locale('en'),
  bool dark = false,
  double textScale = 1,
  int startPage = 0,
}) async {
  final settings = AppSettings(persistence: MemorySettingsPersistence());
  await settings.load();
  await settings.setLocale(locale);
  await settings.setPalette(dark ? 'indigo' : 'frost');
  await settings.setTextScale(textScale);
  await settings.setStartPage(startPage);
  return settings;
}

/// Fails the test if any frame threw a layout error. A golden would happily
/// record an overflow's yellow stripes, so this runs beside the comparison.
void guardLayoutErrors() {
  final previous = FlutterError.onError;
  final failures = <String>[];
  FlutterError.onError = (details) {
    failures.add(details.exceptionAsString());
    debugPrint('LAYOUTERROR ${details.exceptionAsString()}');
    debugPrint(details.toString());
  };
  addTearDown(() {
    FlutterError.onError = previous;
    if (failures.isNotEmpty) {
      fail(
        'The screen has a broken layout: ${failures.first}'
        '${failures.length > 1 ? ' (and ${failures.length - 1} more)' : ''}',
      );
    }
  });
}

Future<void> pumpApp(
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
      key: shotKey,
      child: InfinitApp(settings: settings),
    ),
  );
  // Asset images decode asynchronously, so the first golden of a run captured
  // an empty slot where the brand mark should be. Pre-cache the mark once on
  // the real clock, then pump so every screenshot starts from the same state.
  await tester.runAsync(
    () => precacheImage(
      const AssetImage('assets/branding/infinit-mark.png'),
      tester.element(find.byType(InfinitApp)),
    ),
  );
  await tester.pump(const Duration(milliseconds: 400));
}

Future<RenderRepaintBoundary> shotBoundary(WidgetTester tester) async =>
    tester.renderObject<RenderRepaintBoundary>(find.byKey(shotKey));

/// Pumps real time until [done] appears. The app's engine runs in an isolate,
/// so a fixed number of pumps is a race, not a wait.
Future<void> awaitUntil(WidgetTester tester, Finder done) async {
  for (var attempt = 0; attempt < 80; attempt++) {
    await tester.runAsync(
      () => Future<void>.delayed(const Duration(milliseconds: 100)),
    );
    await tester.pump();
    if (done.evaluate().isNotEmpty) return;
  }
  fail('The condition did not become true within eight seconds.');
}
