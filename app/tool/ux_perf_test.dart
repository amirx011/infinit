// Measures the numbers `reports/ux_perf.md` quotes.
//
// This lives outside test/ because it writes into reports/ and because timings
// on a shared machine are noisy: a normal test run must not fail on them. Run
// it by hand after a performance-relevant change:
//
//   cd app && flutter test tool/ux_perf_test.dart
//
// Everything here is measured on the widget side (build and layout, plus the
// real wall clock for the engine), not in the raster thread: `flutter test`
// has no GPU. The report says so.
import 'dart:convert';
import 'dart:io';

import 'package:flutter/material.dart';
import 'package:flutter/services.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/main.dart';
import 'package:infinit/app/shell/app_state.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/engine/native_engine.dart';
import 'package:infinit/src/features/settings/settings_store.dart';

Future<AppSettings> _settings() async {
  final settings = AppSettings(persistence: MemorySettingsPersistence());
  await settings.load();
  // The plot samples on a fake 60-second clock; it is not part of this
  // measurement and would keep `pumpAndSettle` spinning.
  await settings.setShowGraphs(false);
  return settings;
}

Future<void> _pumpApp(WidgetTester tester, AppSettings settings) async {
  tester.view.devicePixelRatio = 1;
  tester.view.physicalSize = const Size(1200, 900);
  addTearDown(tester.view.resetPhysicalSize);
  addTearDown(tester.view.resetDevicePixelRatio);
  await tester.pumpWidget(InfinitApp(settings: settings));
  await tester.pump();
}

Future<void> _awaitResult(WidgetTester tester, Finder done) async {
  for (var attempt = 0; attempt < 80; attempt++) {
    await tester.runAsync(
      () => Future<void>.delayed(const Duration(milliseconds: 100)),
    );
    await tester.pump();
    if (done.evaluate().isNotEmpty) return;
  }
  fail('The solve did not finish within eight seconds.');
}

Future<void> _openOde(WidgetTester tester) async {
  await tester.tap(find.byTooltip('Open menu'));
  await tester.pumpAndSettle();
  await tester.tap(
    find.descendant(
      of: find.byType(Drawer),
      matching: find.text('All modules'),
    ),
  );
  await tester.pumpAndSettle();
  await tester.enterText(find.byType(TextField).last, 'Solve an equation');
  await tester.pumpAndSettle();
  await tester.tap(find.widgetWithText(InkWell, 'Solve an equation').first);
  await tester.pumpAndSettle();
  // The fullscreen directory leaves a route above the page for one transition;
  // the extra pumps make sure its barrier is gone before touching the form.
  for (var i = 0; i < 20; i++) {
    await tester.pump(const Duration(milliseconds: 50));
  }
}

String _flutterVersion() {
  // Never shell out to `flutter --version`: the tool holds a lock while
  // `flutter test` runs, and waiting for it deadlocks the test.
  final roots = <Directory>[
    if (Platform.environment['FLUTTER_ROOT'] case final root?) Directory(root),
    // <sdk>/bin/cache/dart-sdk/bin/dart -> walk up to the SDK root.
    for (
      var dir = File(Platform.resolvedExecutable).parent;
      dir.path != dir.parent.path;
      dir = dir.parent
    )
      dir,
  ];
  for (final root in roots) {
    final file = File('${root.path}/bin/cache/flutter.version.json');
    if (!file.existsSync()) continue;
    final json = file.readAsStringSync();
    final match = RegExp(r'"frameworkVersion"\s*:\s*"([^"]+)"')
        .firstMatch(json);
    if (match != null) return 'Flutter ${match.group(1)}';
  }
  return 'unknown';
}

String _cpu() {
  try {
    final info = File('/proc/cpuinfo').readAsLinesSync();
    final model = info.firstWhere((line) => line.startsWith('model name'));
    return model.split(':').last.trim();
  } catch (_) {
    return Platform.operatingSystem;
  }
}

String _ms(Duration duration) =>
    (duration.inMicroseconds / 1000).toStringAsFixed(1);

String? _commandLine(String executable, List<String> arguments) {
  try {
    final result = Process.runSync(
      executable,
      arguments,
      stdoutEncoding: utf8,
      stderrEncoding: utf8,
    );
    if (result.exitCode != 0) return null;
    final text = (result.stdout as String).trim();
    if (text.isEmpty) return null;
    return text.split('\n').first.trim();
  } catch (_) {
    return null;
  }
}

String? _gitCommit() => _commandLine('git', ['-C', '..', 'rev-parse', 'HEAD']);

bool? _gitDirty() {
  try {
    final result = Process.runSync(
      'git',
      ['-C', '..', 'status', '--porcelain'],
      stdoutEncoding: utf8,
      stderrEncoding: utf8,
    );
    if (result.exitCode != 0) return null;
    return (result.stdout as String).trim().isNotEmpty;
  } catch (_) {
    return null;
  }
}

String? _compiler() =>
    _commandLine('c++', ['--version']) ??
    _commandLine('clang++', ['--version']) ??
    _commandLine('g++', ['--version']);

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();

  // Asset loading needs the real event loop; inside `testWidgets` the fake
  // clock owns it and `rootBundle` would wait forever.
  setUpAll(() async => I18n.instance = await I18n.load());

  testWidgets('measure start, solve and scroll', (tester) async {
    // Opening the native library is a one-time cost; the home screen pays it
    // while building, so measure it on its own first.
    final engineWatch = Stopwatch()..start();
    final version = NativeEngine.instance.version;
    engineWatch.stop();

    final cold = Stopwatch()..start();
    await _pumpApp(tester, await _settings());
    cold.stop();
    final coldFrame = cold.elapsed;

    await tester.pumpWidget(const SizedBox.shrink());

    final warm = Stopwatch()..start();
    await _pumpApp(tester, await _settings());
    warm.stop();
    final warmFrame = warm.elapsed;

    // A solve is the only operation whose duration the reader notices.
    await _openOde(tester);
    await tester.enterText(
      find.byType(TextField).first,
      "y'' - 3y' + 2y = exp(x)",
    );

    await tester.ensureVisible(find.text('Solve equation'));
    await tester.pump();
    // Ctrl+Enter is the documented shortcut and does not depend on the button
    // being inside the scrolled viewport.
    final solve = Stopwatch()..start();
    await tester.sendKeyDownEvent(LogicalKeyboardKey.controlLeft);
    await tester.sendKeyEvent(LogicalKeyboardKey.enter);
    await tester.sendKeyUpEvent(LogicalKeyboardKey.controlLeft);
    await _awaitResult(tester, find.text('Undetermined coefficients'));
    solve.stop();
    final solveTime = solve.elapsed;

    await tester.ensureVisible(find.text('Expand all'));
    await tester.tap(find.text('Expand all'));
    for (var i = 0; i < 10; i++) {
      await tester.pump(const Duration(milliseconds: 50));
    }

    // Walk the expanded answer the way a reader scrolls it, one frame at a
    // time, and time the build and layout of each frame.
    final frames = <int>[];
    final scrollable = find
        .byWidgetPredicate(
          (widget) =>
              widget is Scrollable &&
              widget.axisDirection == AxisDirection.down,
        )
        .last;
    for (var i = 0; i < 40; i++) {
      await tester.drag(scrollable, const Offset(0, -30));
      final frame = Stopwatch()..start();
      await tester.pump(const Duration(milliseconds: 16));
      frame.stop();
      frames.add(frame.elapsedMicroseconds);
    }
    frames.sort();
    final total = frames.fold<int>(0, (sum, value) => sum + value);
    final mean = total / frames.length / 1000;
    final p95 = frames[(frames.length * 0.95).floor()] / 1000;
    final worst = frames.last / 1000;
    final overBudget = frames.where((value) => value > 16000).length;

    final report = StringBuffer()
      ..writeln('# UI performance')
      ..writeln()
      ..writeln('Measured by `app/tool/ux_perf_test.dart` with `flutter test`')
      ..writeln('(debug build, JIT, no GPU raster thread). These numbers say')
      ..writeln('whether the widget tree is expensive to build and whether the')
      ..writeln(
        'engine blocks the interface; they are not release-frame stats.',
      )
      ..writeln()
      ..writeln('| Item | Value |')
      ..writeln('| --- | --- |')
      ..writeln('| Host | ${_cpu()} |')
      ..writeln('| Dart | ${Platform.version} |')
      ..writeln('| Flutter | ${_flutterVersion()} |')
      ..writeln('| Native engine version | $version |')
      ..writeln(
        '| First frame, cold process (engine load included) | '
        '${_ms(coldFrame)} ms |',
      )
      ..writeln('| Next launch, engine already loaded | ${_ms(warmFrame)} ms |')
      ..writeln(
        '| Solve, Ctrl+Enter to rendered answer | ${_ms(solveTime)} ms |',
      )
      ..writeln(
        '| Scroll frame, mean build + layout | ${mean.toStringAsFixed(2)} ms |',
      )
      ..writeln('| Scroll frame, p95 | ${p95.toStringAsFixed(2)} ms |')
      ..writeln('| Scroll frame, worst | ${worst.toStringAsFixed(2)} ms |')
      ..writeln(
        '| Frames over the 16 ms budget | $overBudget / ${frames.length} |',
      )
      ..writeln()
      ..writeln('## What the numbers mean')
      ..writeln()
      ..writeln(
        'The engine runs in an isolate, so a solve never blocks the frame '
        'loop: the interface keeps pumping while it works and the status bar '
        'offers Cancel throughout. The cost measured above is the wait for the '
        'answer, not frozen time. The solve is started with the documented '
        'Ctrl+Enter shortcut.',
      )
      ..writeln()
      ..writeln(
        'A frame in this run only pays build and layout; a release build also '
        'paints and rasterises on the GPU, which this harness cannot measure. '
        'The debug JIT is the pessimist here, so a release frame is not '
        'slower than these numbers unless the scene is fill-rate bound.',
      );

    // Drop the focus (its caret blink is a repeating timer) and let the
    // debounce and status timers fire before the binding checks for leaks.
    FocusManager.instance.primaryFocus?.unfocus();
    await tester.pumpWidget(const SizedBox.shrink());
    for (var i = 0; i < 8; i++) {
      await tester.pump(const Duration(seconds: 10));
    }

    Directory('../reports').createSync(recursive: true);
    File('../reports/ux_perf.md').writeAsStringSync(report.toString());
    final jsonReport = const JsonEncoder.withIndent('  ').convert({
      'schema_version': '1.0',
      'generator': 'app/tool/ux_perf_test.dart',
      'env': {
        'commit': _gitCommit(),
        'dirty_worktree': _gitDirty(),
        'compiler': _compiler(),
        'build_type': 'debug',
        'cpu': _cpu(),
        'os': Platform.operatingSystem,
        'os_version': Platform.operatingSystemVersion,
        'dart': Platform.version,
        'flutter': _flutterVersion(),
      },
      'measurements': {
        'native_engine_version': version,
        'first_frame_cold_ms':
            double.parse((coldFrame.inMicroseconds / 1000).toStringAsFixed(3)),
        'next_launch_warm_ms':
            double.parse((warmFrame.inMicroseconds / 1000).toStringAsFixed(3)),
        'solve_ms':
            double.parse((solveTime.inMicroseconds / 1000).toStringAsFixed(3)),
        'scroll_frame_mean_ms': double.parse(mean.toStringAsFixed(3)),
        'scroll_frame_p95_ms': double.parse(p95.toStringAsFixed(3)),
        'scroll_frame_worst_ms': double.parse(worst.toStringAsFixed(3)),
        'scroll_frames': frames.length,
        'frames_over_16ms_budget': overBudget,
        'scroll_frames_us': frames,
      },
    });
    File('../reports/ux_perf.json').writeAsStringSync('$jsonReport\n');
    // Keep the run visible in the test log too.
    stdout.write(report);
  });
}
