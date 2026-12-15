import 'dart:async';

import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/main.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/shared/i18n/l10n.dart';
import 'package:infinit/src/engine/native_engine.dart';
import 'package:infinit/src/shared/ui/theme.dart';

NativeEngine _engine() => NativeEngine.instance;

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();
  setUpAll(() async => I18n.instance = await I18n.load());

  test('a failure maps to one sentence, with cancel staying silent', () {
    final en = L10n(const Locale('en'));
    expect(engineFailureMessage(EngineCancelled(), en), isNull);
    expect(
      engineFailureMessage(EngineTimeout('slow'), en),
      contains('${NativeEngine.timeout.inSeconds} seconds'),
    );
    expect(
      engineFailureMessage(EngineUnavailable('boom'), en),
      en.t('ui.engine_error'),
    );
  });

  test('the guard reports one running computation and clears it', () async {
    final engine = _engine();
    final seen = <int>[];
    void listener() => seen.add(NativeEngine.running.value);
    NativeEngine.running.addListener(listener);
    addTearDown(() => NativeEngine.running.removeListener(listener));

    final result = await engine.guardForTesting(
      Future<int>.value(7),
      limit: const Duration(seconds: 5),
    );

    expect(result, 7);
    expect(seen.first, 1);
    expect(NativeEngine.running.value, 0);
    expect(seen.last, 0);
  });

  test('cancel stops the wait without waiting for the isolate', () async {
    final engine = _engine();
    // A future that never completes stands in for a slow native call.
    final stuck = Completer<int>().future;
    final waiting = engine.guardForTesting(
      stuck,
      limit: const Duration(seconds: 5),
    );

    NativeEngine.cancelAll();

    await expectLater(waiting, throwsA(isA<EngineCancelled>()));
    expect(NativeEngine.running.value, 0);
  });

  test('a timeout is distinguishable from a generic failure', () async {
    final engine = _engine();
    final stuck = Completer<int>().future;
    await expectLater(
      engine.guardForTesting(stuck, limit: const Duration(milliseconds: 30)),
      throwsA(isA<EngineTimeout>()),
    );
    expect(NativeEngine.running.value, 0);
  });

  testWidgets('a chart may start a guarded computation during build', (
    tester,
  ) async {
    late Future<int> pending;
    await tester.pumpWidget(
      MaterialApp(
        home: Builder(
          builder: (context) {
            // This is what a plot's initState does: start sampling before the
            // frame is finished. Marking the progress bar dirty then throws.
            pending = _engine().guardForTesting(
              Future<int>.value(3),
              limit: const Duration(seconds: 5),
            );
            return const SizedBox.shrink();
          },
        ),
      ),
    );
    await expectLater(pending, completion(3));
  });

  testWidgets('the status bar offers one cancel for any running solve', (
    tester,
  ) async {
    final running = ValueNotifier<int>(0);
    addTearDown(running.dispose);

    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false, palette: OdePalette.indigo),
        home: Scaffold(
          body: SolveStatusBar(
            l10n: const L10n(Locale('en')),
            running: running,
          ),
        ),
      ),
    );
    expect(find.textContaining('Solving'), findsNothing);

    running.value = 1;
    await tester.pump();
    expect(find.textContaining('Solving'), findsOneWidget);
    expect(find.text('Cancel'), findsOneWidget);

    await tester.tap(find.text('Cancel'));
    await tester.pump();
    // No computation is registered in this test, so cancelling is a no-op.
    expect(tester.takeException(), isNull);

    running.value = 0;
    await tester.pump();
    expect(find.textContaining('Solving'), findsNothing);
  });
}
