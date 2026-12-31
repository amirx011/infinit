import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/shared/ui/design.dart';
import 'package:infinit/src/shared/ui/theme.dart';
import 'package:infinit/src/shared/widgets/widgets.dart';

Widget _host(Widget child, {double width = 420}) => MaterialApp(
  theme: buildOdeTheme(dark: false, palette: OdePalette.indigo),
  home: Scaffold(
    body: Center(
      child: SizedBox(
        width: width,
        child: SingleChildScrollView(
          padding: const EdgeInsets.all(OdeSpace.lg),
          child: child,
        ),
      ),
    ),
  ),
);

void main() {
  testWidgets('method badge shows the method, the type and the reason', (
    tester,
  ) async {
    await tester.pumpWidget(
      _host(
        const MethodBadge(
          label: 'Undetermined coefficients',
          typeLabel: 'Constant coefficients',
          detail: 'The forcing is a polynomial, so a polynomial guess works.',
        ),
      ),
    );
    expect(find.text('Undetermined coefficients'), findsOneWidget);
    expect(find.text('Constant coefficients'), findsOneWidget);
    expect(
      find.text('The forcing is a polynomial, so a polynomial guess works.'),
      findsOneWidget,
    );
    expect(tester.takeException(), isNull);
  });

  testWidgets('method badge shrinks a long label instead of overflowing', (
    tester,
  ) async {
    await tester.pumpWidget(
      _host(
        const MethodBadge(
          label: 'Variation of parameters for higher-order non-homogeneous '
              'equations with variable coefficients',
          typeLabel: 'Higher-order linear equation with variable coefficients',
        ),
        width: 240,
      ),
    );
    expect(tester.takeException(), isNull);
  });

  testWidgets('verified badge is readable on its own', (tester) async {
    await tester.pumpWidget(_host(const VerifiedBadge(label: 'Verified')));
    expect(find.text('Verified'), findsOneWidget);
    expect(find.byIcon(Icons.verified_rounded), findsOneWidget);
  });

  testWidgets('step card hides its body until the header is tapped', (
    tester,
  ) async {
    var expanded = false;
    await tester.pumpWidget(
      _host(
        StatefulBuilder(
          builder: (context, setState) => StepCard(
            index: 1,
            title: const Text('Separate the variables'),
            expanded: expanded,
            onToggle: () => setState(() => expanded = !expanded),
            child: const Text('BODY'),
          ),
        ),
      ),
    );
    expect(find.text('BODY'), findsNothing);
    final header = tester.getSize(
      find.descendant(of: find.byType(StepCard), matching: find.byType(InkWell)),
    );
    expect(header.height, greaterThanOrEqualTo(OdeTarget.min));

    await tester.tap(find.text('Separate the variables'));
    await tester.pumpAndSettle();
    expect(find.text('BODY'), findsOneWidget);
    expect(
      find.descendant(
        of: find.byType(StepCard),
        matching: find.byType(Positioned),
      ),
      findsNothing,
    );

    final semantics = tester.widget<Semantics>(
      find
          .descendant(
            of: find.byType(StepCard),
            matching: find.byType(Semantics),
          )
          .first,
    );
    expect(semantics.properties.expanded, isTrue);

    await tester.tap(find.text('Separate the variables'));
    await tester.pumpAndSettle();
    expect(find.text('BODY'), findsNothing);
  });

  testWidgets('empty state shows its action', (tester) async {
    var tapped = false;
    await tester.pumpWidget(
      _host(
        EmptyState(
          icon: Icons.functions_rounded,
          title: 'Nothing to show yet',
          message: 'Type a problem to begin.',
          action: FilledButton(
            onPressed: () => tapped = true,
            child: const Text('Start'),
          ),
        ),
      ),
    );
    expect(find.text('Nothing to show yet'), findsOneWidget);
    await tester.tap(find.text('Start'));
    expect(tapped, isTrue);
  });

  testWidgets('error banner explains and offers a retry', (tester) async {
    var retried = 0;
    await tester.pumpWidget(
      _host(
        ErrorBanner(
          title: 'The plot could not be drawn',
          message: 'Sampling exceeded ten seconds.',
          hint: 'Try a smaller interval.',
          onRetry: () => retried++,
          retryLabel: 'Try again',
        ),
      ),
    );
    expect(find.text('The plot could not be drawn'), findsOneWidget);
    expect(find.text('Try a smaller interval.'), findsOneWidget);
    await tester.tap(find.text('Try again'));
    expect(retried, 1);
  });

  testWidgets('loading skeleton announces itself to screen readers', (
    tester,
  ) async {
    final handle = tester.ensureSemantics();
    await tester.pumpWidget(
      _host(const LoadingSkeleton(lines: 4, label: 'Solving')),
    );
    expect(find.bySemanticsLabel('Solving'), findsOneWidget);
    handle.dispose();
  });

  testWidgets('the tokens are a 4 dp scale with the documented radii', (
    tester,
  ) async {
    expect(OdeSpace.xs, 4);
    expect(OdeSpace.sm, 8);
    expect(OdeSpace.md, 12);
    expect(OdeSpace.lg, 16);
    expect(OdeSpace.xl, 20);
    expect(OdeSpace.xxl, 24);
    expect(OdeSpace.xxxl, 32);
    expect(OdeRadius.control.topLeft.x, 14);
    expect(OdeRadius.card.topLeft.x, 20);
    expect(OdeTarget.min, 48);
  });
}
