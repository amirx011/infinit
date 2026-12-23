import 'dart:async';

import 'package:flutter/material.dart';
import 'package:flutter/services.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/shared/widgets/calc_widgets.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/shared/i18n/l10n.dart';
import 'package:infinit/src/shared/ui/theme.dart';
import 'package:infinit/src/features/scanner/matrix/matrix_input.dart';

/// Stands in for the platform clipboard during a widget test.
void _mockClipboard(WidgetTester tester, String text) {
  tester.binding.defaultBinaryMessenger.setMockMethodCallHandler(
    SystemChannels.platform,
    (call) async {
      if (call.method == 'Clipboard.getData') return {'text': text};
      return null;
    },
  );
  addTearDown(
    () => tester.binding.defaultBinaryMessenger.setMockMethodCallHandler(
      SystemChannels.platform,
      null,
    ),
  );
}

Future<void> _paste(WidgetTester tester) async {
  await tester.sendKeyDownEvent(LogicalKeyboardKey.controlLeft);
  await tester.sendKeyEvent(LogicalKeyboardKey.keyV);
  await tester.sendKeyUpEvent(LogicalKeyboardKey.controlLeft);
  await tester.pump();
  await tester.pump();
}

void main() {
  setUpAll(() async {
    I18n.instance = await I18n.load();
  });

  group('compact matrix text', () {
    test('parses rows and cells', () {
      expect(parseMatrixCells('2, 1; 1, -1'), [
        ['2', '1'],
        ['1', '-1'],
      ]);
      expect(parseMatrixCells('1; 2; 3'), [
        ['1'],
        ['2'],
        ['3'],
      ]);
      expect(parseMatrixCells(''), [
        ['', ''],
        ['', ''],
      ]);
    });

    test('pads ragged rows and accepts Arabic punctuation', () {
      expect(parseMatrixCells('1\u060C 2\u061B 3'), [
        ['1', '2'],
        ['3', ''],
      ]);
    });

    test('reads a pasted block with tabs, newlines and semicolons', () {
      expect(parsePastedMatrix('1\t2\n3\t4'), [
        ['1', '2'],
        ['3', '4'],
      ]);
      expect(parsePastedMatrix('5, 6; 7, 8'), [
        ['5', '6'],
        ['7', '8'],
      ]);
      expect(parsePastedMatrix('1; 2; 3'), [
        ['1'],
        ['2'],
        ['3'],
      ]);
    });

    test('joins back into the form the core parses', () {
      expect(
        joinMatrixCells([
          ['1', '2'],
          ['3', '4'],
        ]),
        '1, 2; 3, 4',
      );
      expect(
        joinMatrixCells(const [
          ['5'],
          ['1'],
        ]),
        '5; 1',
      );
    });
  });

  testWidgets('the grid edits flow back into the field value', (tester) async {
    final controller = TextEditingController(text: '1, 2; 3, 4');
    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false),
        home: Scaffold(
          body: SingleChildScrollView(
            child: MatrixInput(
              controller: controller,
              l10n: const L10n(Locale('en')),
            ),
          ),
        ),
      ),
    );
    await tester.pump();

    expect(find.byType(TextField), findsNWidgets(4));
    await tester.enterText(find.byType(TextField).first, '7');
    await tester.pump();
    expect(controller.text, '7, 2; 3, 4');
  });

  testWidgets('quick-fill buttons build identity, zero and transpose', (
    tester,
  ) async {
    final controller = TextEditingController(text: '1, 2; 3, 4; 5, 6');
    addTearDown(controller.dispose);
    const l10n = L10n(Locale('en'));
    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false),
        home: Scaffold(
          body: SingleChildScrollView(
            child: MatrixInput(controller: controller, l10n: l10n),
          ),
        ),
      ),
    );
    await tester.pump();

    await tester.tap(find.byTooltip(l10n.t('scan.matrix.identity')));
    await tester.pump();
    expect(controller.text, '1, 0; 0, 1; 0, 0');

    await tester.tap(find.byTooltip(l10n.t('scan.matrix.transpose')));
    await tester.pump();
    expect(controller.text, '1, 0, 0; 0, 1, 0');

    await tester.tap(find.byTooltip(l10n.t('scan.matrix.zero')));
    await tester.pump();
    expect(controller.text, '0, 0, 0; 0, 0, 0');
  });

  testWidgets('the grid stays left-to-right in a right-to-left layout', (
    tester,
  ) async {
    final controller = TextEditingController(text: '1, 2; 3, 4');
    addTearDown(controller.dispose);
    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false),
        home: Directionality(
          textDirection: TextDirection.rtl,
          child: Scaffold(
            body: SingleChildScrollView(
              child: MatrixInput(
                controller: controller,
                l10n: const L10n(Locale('fa')),
              ),
            ),
          ),
        ),
      ),
    );
    await tester.pump();

    // A matrix is written left-to-right in every language: cell 0 is the
    // top-left one even when the interface is Persian.
    final fields = find.byType(TextField);
    expect(
      tester.getCenter(fields.at(0)).dx,
      lessThan(tester.getCenter(fields.at(1)).dx),
    );
    expect(
      tester.getCenter(fields.at(2)).dx,
      lessThan(tester.getCenter(fields.at(3)).dx),
    );
  });

  testWidgets('a pasted block spreads across the grid', (tester) async {
    final controller = TextEditingController(text: '1, 2; 3, 4');
    addTearDown(controller.dispose);
    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false),
        home: Scaffold(
          body: SingleChildScrollView(
            child: MatrixInput(
              controller: controller,
              l10n: const L10n(Locale('en')),
            ),
          ),
        ),
      ),
    );
    await tester.pump();

    _mockClipboard(tester, '10\t20\n30\t40');
    await tester.tap(find.byType(TextField).first);
    await tester.pump();
    await _paste(tester);
    expect(controller.text, '10, 20; 30, 40');
    expect(find.byType(TextField), findsNWidgets(4));
  });

  testWidgets('paste at the edge grows the grid instead of truncating', (
    tester,
  ) async {
    final controller = TextEditingController(text: '1, 2; 3, 4');
    addTearDown(controller.dispose);
    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false),
        home: Scaffold(
          body: SingleChildScrollView(
            child: MatrixInput(
              controller: controller,
              l10n: const L10n(Locale('en')),
            ),
          ),
        ),
      ),
    );
    await tester.pump();

    // Paste into the second cell: the grid grows to 2×3.
    _mockClipboard(tester, '5\t6; 7\t8');
    await tester.tap(find.byType(TextField).at(1));
    await tester.pump();
    await _paste(tester);
    expect(controller.text, '1, 5, 6; 3, 7, 8');
    expect(find.byType(TextField), findsNWidgets(6));
  });

  testWidgets('a paste that resolves after unmount is ignored', (tester) async {
    final controller = TextEditingController(text: '1, 2; 3, 4');
    addTearDown(controller.dispose);
    final clipboard = Completer<Map<String, dynamic>?>();
    tester.binding.defaultBinaryMessenger.setMockMethodCallHandler(
      SystemChannels.platform,
      (call) async {
        if (call.method == 'Clipboard.getData') return clipboard.future;
        return null;
      },
    );
    addTearDown(
      () => tester.binding.defaultBinaryMessenger.setMockMethodCallHandler(
        SystemChannels.platform,
        null,
      ),
    );
    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false),
        home: Scaffold(
          body: SingleChildScrollView(
            child: MatrixInput(
              controller: controller,
              l10n: const L10n(Locale('en')),
            ),
          ),
        ),
      ),
    );
    await tester.pump();

    await tester.tap(
      find.byTooltip(const L10n(Locale('en')).t('scan.matrix.paste')),
    );
    await tester.pump();
    await tester.pumpWidget(const SizedBox.shrink());
    clipboard.complete({'text': '5\t6\n7\t8'});
    await tester.pump();
    await tester.pump();
    expect(tester.takeException(), isNull);
    expect(controller.text, '1, 2; 3, 4');
  });

  testWidgets('Tab and the arrow keys move between cells', (tester) async {
    final controller = TextEditingController(text: '1, 2; 3, 4');
    addTearDown(controller.dispose);
    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false),
        home: Scaffold(
          body: SingleChildScrollView(
            child: MatrixInput(
              controller: controller,
              l10n: const L10n(Locale('en')),
            ),
          ),
        ),
      ),
    );
    await tester.pump();

    final fields = tester
        .widgetList<TextField>(find.byType(TextField))
        .toList();
    await tester.tap(find.byType(TextField).first);
    await tester.pump();
    expect(fields[0].focusNode?.hasFocus, isTrue);

    await tester.sendKeyEvent(LogicalKeyboardKey.tab);
    await tester.pump();
    expect(fields[1].focusNode?.hasFocus, isTrue);

    await tester.sendKeyEvent(LogicalKeyboardKey.arrowDown);
    await tester.pump();
    expect(fields[3].focusNode?.hasFocus, isTrue);

    await tester.sendKeyEvent(LogicalKeyboardKey.arrowUp);
    await tester.pump();
    expect(fields[1].focusNode?.hasFocus, isTrue);
  });

  testWidgets('an external value reshapes the grid', (tester) async {
    final controller = TextEditingController(text: '1, 2; 3, 4');
    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false),
        home: Scaffold(
          body: SingleChildScrollView(
            child: MatrixInput(
              controller: controller,
              l10n: const L10n(Locale('en')),
            ),
          ),
        ),
      ),
    );
    await tester.pump();

    controller.text = '1, 2, 3; 4, 5, 6';
    await tester.pump();
    expect(find.byType(TextField), findsNWidgets(6));
  });

  testWidgets('resizing keeps the page focus node alive', (tester) async {
    final controller = TextEditingController(text: '1, 2; 3, 4');
    final focus = FocusNode();
    addTearDown(controller.dispose);
    addTearDown(focus.dispose);
    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false),
        home: Scaffold(
          body: SingleChildScrollView(
            child: MatrixInput(
              controller: controller,
              focusNode: focus,
              l10n: const L10n(Locale('en')),
            ),
          ),
        ),
      ),
    );
    await tester.pump();

    final rows = tester.widget<DropdownButton<int>>(
      find.byType(DropdownButton<int>).first,
    );
    rows.onChanged!(3);
    await tester.pump();
    expect(find.byType(TextField), findsNWidgets(6));

    // `_resize` used to dispose every FocusNode it held, including the page's
    // own node.  A disposed node throws as soon as it is used again.
    void listener() {}
    expect(() => focus.addListener(listener), returnsNormally);
    focus.removeListener(listener);
  });

  testWidgets('expression fields expose the scanner, numeric ones do not', (
    tester,
  ) async {
    final controller = TextEditingController(text: 'x');
    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false),
        home: Scaffold(
          body: Column(
            children: [
              ExpressionField(controller: controller, hint: 'hint'),
              LabelledField(controller: controller, label: 'a'),
            ],
          ),
        ),
      ),
    );
    await tester.pump();
    expect(find.byIcon(Icons.document_scanner_outlined), findsOneWidget);

    await tester.pumpWidget(
      MaterialApp(
        theme: buildOdeTheme(dark: false),
        home: Scaffold(
          body: LabelledField(controller: controller, label: 'a', scan: true),
        ),
      ),
    );
    await tester.pump();
    expect(find.byIcon(Icons.document_scanner_outlined), findsOneWidget);
  });
}
