import 'dart:io';
import 'dart:ui' as ui;

import 'package:flutter/material.dart';
import 'package:flutter/rendering.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:integration_test/integration_test.dart';
import 'package:infinit/main.dart';
import 'package:infinit/app/shell/app_state.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/features/settings/settings_store.dart';
import 'package:infinit/src/features/notebook/data/notebook_store.dart';

void main() {
  IntegrationTestWidgetsFlutterBinding.ensureInitialized();
  testWidgets('probe', (tester) async {
    I18n.instance = await I18n.load();
    final settings = AppSettings(persistence: MemorySettingsPersistence());
    await settings.load();
    final key = GlobalKey();
    await tester.pumpWidget(RepaintBoundary(
      key: key,
      child: InfinitApp(settings: settings, notebookStore: NotebookStore.memory()),
    ));
    await tester.pump(const Duration(milliseconds: 400));
    final boundary = key.currentContext!.findRenderObject() as RenderRepaintBoundary;
    final image = await boundary.toImage(pixelRatio: 1.0);
    final data = await image.toByteData(format: ui.ImageByteFormat.png);
    final dir = Directory.systemTemp.createTempSync('probe-shots');
    final file = File('${dir.path}/probe.png')..writeAsBytesSync(data!.buffer.asUint8List());
    print('PROBE_SHOT:${file.path}:${file.lengthSync()}');
    expect(find.byType(InfinitApp), findsOneWidget);
  });
}
