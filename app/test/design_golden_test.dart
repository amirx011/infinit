import 'dart:io';

import 'package:flutter/material.dart';
import 'package:flutter/services.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/shared/ui/design.dart';
import 'package:infinit/src/shared/models/models.dart';
import 'package:infinit/src/shared/ui/theme.dart';
import 'package:infinit/src/shared/widgets/widgets.dart';

/// One golden for the shared component set.
///
/// Goldens are pixel comparisons, so they only run where the golden file was
/// generated: Linux with the bundled fonts. A failure here means a component
/// changed appearance; review the diff, then regenerate with
/// `flutter test --update-goldens test/design_golden_test.dart`.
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

  final flutterRoot = Platform.environment['FLUTTER_ROOT'];
  if (flutterRoot != null) {
    final icons = File(
      '$flutterRoot/bin/cache/artifacts/material_fonts/MaterialIcons-Regular.otf',
    );
    if (icons.existsSync()) {
      final loader = FontLoader('MaterialIcons');
      loader.addFont(icons.readAsBytes().then(ByteData.sublistView));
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
    final family = 'packages/flutter_math_fork/${name.split('-').first}';
    byFamily.putIfAbsent(family, () => FontLoader(family)).addFont(
      entity.readAsBytes().then(ByteData.sublistView),
    );
  }
  for (final loader in byFamily.values) {
    await loader.load();
  }
}

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();
  setUpAll(_loadFonts);

  testWidgets('design system gallery', (tester) async {
    tester.view.devicePixelRatio = 1;
    tester.view.physicalSize = const Size(460, 1000);
    addTearDown(tester.view.resetPhysicalSize);
    addTearDown(tester.view.resetDevicePixelRatio);

    final math = ExView(
      plain: 'x^2 + 2x + 1',
      pretty: 'x² + 2x + 1',
      latex: 'x^2 + 2x + 1',
    );

    await tester.pumpWidget(
      MaterialApp(
        debugShowCheckedModeBanner: false,
        theme: buildOdeTheme(dark: false, palette: OdePalette.indigo),
        home: RepaintBoundary(
          key: const ValueKey('gallery'),
          child: Scaffold(
            body: Container(
              color: OdeColors.light.background,
              padding: const EdgeInsets.all(OdeSpace.xl),
              child: Column(
                crossAxisAlignment: CrossAxisAlignment.stretch,
                children: [
                  const MethodBadge(
                    label: 'Undetermined coefficients',
                    typeLabel: 'Constant coefficients',
                    detail:
                        'The forcing is a polynomial, so a polynomial guess '
                        'covers every term.',
                  ),
                  const SizedBox(height: OdeSpace.lg),
                  const Align(
                    alignment: AlignmentDirectional.centerStart,
                    child: VerifiedBadge(label: 'Verified'),
                  ),
                  const SizedBox(height: OdeSpace.lg),
                  StepCard(
                    index: 2,
                    title: const Text('Match the coefficients'),
                    expanded: true,
                    onToggle: () {},
                    child: Column(
                      crossAxisAlignment: CrossAxisAlignment.start,
                      children: [
                        MathBlock(math: math, size: OdeType.titleLarge),
                        const SizedBox(height: OdeSpace.sm),
                        const Text(
                          'Equating the coefficients of x gives the particular '
                          'solution.',
                        ),
                      ],
                    ),
                  ),
                  StepCard(
                    index: 3,
                    title: const Text('Check by substitution'),
                    expanded: false,
                    subtitle: const Text('Tap to open this step.'),
                    onToggle: () {},
                    child: const SizedBox.shrink(),
                  ),
                  const SizedBox(height: OdeSpace.sm),
                  const LoadingSkeleton(lines: 3),
                  const SizedBox(height: OdeSpace.lg),
                  ErrorBanner(
                    title: 'The plot could not be drawn',
                    message: 'Sampling took longer than ten seconds.',
                    hint: 'Try a smaller interval.',
                    onRetry: () {},
                    retryLabel: 'Try again',
                  ),
                  const SizedBox(height: OdeSpace.lg),
                  const EmptyState(
                    icon: Icons.functions_rounded,
                    title: 'The answer appears here',
                    message: 'Type an equation and press Solve.',
                  ),
                ],
              ),
            ),
          ),
        ),
      ),
    );
    await tester.pumpAndSettle();
    await expectLater(
      find.byKey(const ValueKey('gallery')),
      matchesGoldenFile('goldens/design_system.png'),
    );
  }, skip: !Platform.isLinux);
}
