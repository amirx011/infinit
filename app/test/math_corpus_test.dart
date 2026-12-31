import 'dart:convert';
import 'dart:io';

import 'package:flutter/material.dart';
import 'package:flutter_math_fork/flutter_math.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/domains/calculus/data/theorems.dart';
import 'package:infinit/src/shared/widgets/widgets.dart';
import 'support/locale_manifest.dart';

/// Every formula the app can show must typeset.
///
/// The catalogue fragments and the theorem statements are the fixed content a
/// reader can reach; the engine's own LaTeX is covered by the Python contract
/// corpus and the app tests that render real results. A parse error here is a
/// content defect, not a layout judgement, so this test renders each string in
/// both styles at the narrowest phone and the largest text size.
final _languages = shippingLocaleCodes();

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();

  testWidgets('every catalogue and theorem formula typesets', (tester) async {
    tester.view.devicePixelRatio = 1;
    tester.view.physicalSize = const Size(320, 568);
    addTearDown(tester.view.resetPhysicalSize);
    addTearDown(tester.view.resetDevicePixelRatio);

    final pattern = RegExp(r'\$\$([\s\S]+?)\$\$|\$([\s\S]+?)\$');
    final formulas = <String>{};
    for (final language in _languages) {
      final raw = File('assets/i18n/$language.json').readAsStringSync();
      final catalogue = jsonDecode(raw) as Map<String, dynamic>;
      for (final value in catalogue.values) {
        if (value is! String) continue;
        for (final match in pattern.allMatches(value)) {
          final tex = (match.group(1) ?? match.group(2) ?? '').trim();
          if (tex.isNotEmpty) formulas.add(tex);
        }
      }
    }
    for (final theorem in theoremCatalog) {
      if (theorem.latex.trim().isNotEmpty) formulas.add(theorem.latex.trim());
    }
    // Guard the extractor itself: an empty or truncated scan would otherwise
    // make this test pass without rendering anything. The retired study
    // library used to contribute most of these strings; the app catalogues
    // and theorem statements still carry 840 unique formulas.
    expect(formulas.length, greaterThan(700));

    final failures = <String>[];
    final list = formulas.toList();
    const chunk = 40;
    for (final style in const [MathStyle.text, MathStyle.display]) {
      for (var start = 0; start < list.length; start += chunk) {
        final slice = list.sublist(
          start,
          (start + chunk).clamp(0, list.length),
        );
        await tester.pumpWidget(
          MaterialApp(
            home: MediaQuery(
              data: const MediaQueryData(
                size: Size(320, 568),
                textScaler: TextScaler.linear(2),
              ),
              child: Directionality(
                textDirection: TextDirection.ltr,
                child: SingleChildScrollView(
                  child: SingleChildScrollView(
                    scrollDirection: Axis.horizontal,
                    child: Column(
                      crossAxisAlignment: CrossAxisAlignment.start,
                      children: [
                        for (final tex in slice)
                          Math.tex(
                            style == MathStyle.text
                                ? inlineSafeMath(tex)
                                : tex,
                            mathStyle: style,
                            textScaleFactor: 1,
                            onErrorFallback: (error) {
                              failures.add('$style $error :: $tex');
                              return const SizedBox.shrink();
                            },
                          ),
                      ],
                    ),
                  ),
                ),
              ),
            ),
          ),
        );
        final exception = tester.takeException();
        if (exception != null) failures.add('THREW $style $exception');
      }
    }
    expect(
      failures,
      isEmpty,
      reason: failures.take(12).join('\n'),
    );
  }, timeout: const Timeout(Duration(minutes: 5)));
}
