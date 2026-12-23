import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/features/assistant/contracts/assistant_response.dart';
import 'package:infinit/src/features/assistant/contracts/source_citation.dart';
import 'package:infinit/src/features/assistant/contracts/verification_result.dart';
import 'package:infinit/src/features/assistant/guards/confidence_policy.dart';
import 'package:infinit/src/features/assistant/widgets/assistant_message_tile.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/shared/i18n/l10n.dart';
import 'package:infinit/src/shared/ui/theme.dart';

Widget _host(Widget child) => MaterialApp(
  theme: buildOdeTheme(dark: false, palette: OdePalette.indigo),
  home: Scaffold(body: SingleChildScrollView(child: child)),
);

AssistantChatMessage _assistant({String text = 'Answer body'}) =>
    AssistantChatMessage(role: AssistantRole.assistant, text: text);

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();
  setUpAll(() async => I18n.instance = await I18n.load());
  const l10n = L10n(Locale('en'));

  final statuses = <AssistantStatus, (String, String)>{
    AssistantStatus.success: ('Verified answer', 'verified answer'),
    AssistantStatus.partial: ('Partial answer', 'partial answer'),
    AssistantStatus.unverified: ('Unverified answer', 'unverified answer'),
    AssistantStatus.rejected: ('Request rejected', 'request rejected'),
    AssistantStatus.needsClarification: (
      'Needs clarification',
      'needs clarification',
    ),
    AssistantStatus.error: ('Assistant error', 'assistant error'),
  };

  for (final entry in statuses.entries) {
    testWidgets('renders ${entry.key.wireName} status state', (tester) async {
      final message = _assistant()..status = entry.key;
      await tester.pumpWidget(
        _host(AssistantMessageTile(message: message, l10n: l10n)),
      );
      await tester.pump();

      expect(
        find.byKey(
          ValueKey(
            'assistant-status-${entry.key.wireName.toLowerCase()}',
          ),
        ),
        findsOneWidget,
      );
      expect(find.text(entry.value.$1), findsOneWidget);
      expect(find.text(entry.key.wireName), findsOneWidget);
      expect(find.textContaining('Answer body'), findsOneWidget);
    });
  }

  testWidgets('shows the verified core card before any model explanation', (
    tester,
  ) async {
    final message = _assistant(text: '')
      ..streaming = true
      ..coreCard = const {
        'verified': true,
        'result': 'x = 3',
        'method': 'solve',
        'backend': 'exact',
      };
    Widget tree() =>
        _host(AssistantMessageTile(message: message, l10n: l10n));
    await tester.pumpWidget(tree());
    await tester.pump();

    expect(find.byKey(const ValueKey('assistant-core-card')), findsOneWidget);
    expect(
      find.byKey(const ValueKey('assistant-core-verified')),
      findsOneWidget,
    );
    expect(
      find.byKey(const ValueKey('assistant-core-unverified')),
      findsNothing,
    );
    expect(find.text('Exact core result'), findsOneWidget);
    expect(find.textContaining('x = 3'), findsOneWidget);
    expect(find.byKey(const ValueKey('assistant-explanation')), findsNothing);

    message
      ..text = 'Streamed explanation'
      ..streaming = false;
    await tester.pumpWidget(tree());
    await tester.pump();

    expect(find.byKey(const ValueKey('assistant-core-card')), findsOneWidget);
    expect(
      find.byKey(const ValueKey('assistant-explanation')),
      findsOneWidget,
    );
    expect(find.textContaining('Streamed explanation'), findsOneWidget);
  });

  testWidgets('renders final MISMATCH correction, confidence and warning', (
    tester,
  ) async {
    final message = _assistant(text: 'Corrected explanation text')
      ..status = AssistantStatus.partial
      ..verification = const VerificationResult(
        status: VerificationStatus.mismatch,
      )
      ..verificationMismatch = true
      ..confidence = ConfidenceLabel.low
      ..coreCard = const {
        'verified': true,
        'result': '3',
        'method': 'solve',
        'backend': 'exact',
      }
      ..warnings = const ['VERIFICATION_MISMATCH', 'MODEL_UNAVAILABLE'];
    await tester.pumpWidget(
      _host(AssistantMessageTile(message: message, l10n: l10n)),
    );
    await tester.pump();

    expect(
      find.byKey(const ValueKey('assistant-status-partial')),
      findsOneWidget,
    );
    expect(
      find.byKey(const ValueKey('assistant-verification-mismatch')),
      findsOneWidget,
    );
    expect(find.text('Mismatch'), findsOneWidget);
    expect(
      find.byKey(const ValueKey('assistant-confidence-low')),
      findsOneWidget,
    );
    expect(find.text('Low confidence'), findsOneWidget);
    expect(find.text('Corrected explanation'), findsOneWidget);
    expect(find.textContaining('Corrected explanation text'), findsOneWidget);
    expect(
      find.byKey(const ValueKey('assistant-warning-model_unavailable')),
      findsOneWidget,
    );
  });

  testWidgets('renders UNVERIFIED verification badge without a core result', (
    tester,
  ) async {
    final message = _assistant()
      ..status = AssistantStatus.unverified
      ..verification = const VerificationResult(
        status: VerificationStatus.unverified,
      )
      ..confidence = ConfidenceLabel.low
      ..coreCard = const {'verified': false, 'result': ''};
    await tester.pumpWidget(
      _host(AssistantMessageTile(message: message, l10n: l10n)),
    );
    await tester.pump();

    expect(
      find.byKey(const ValueKey('assistant-verification-unverified')),
      findsOneWidget,
    );
    expect(find.text('Unverified'), findsOneWidget);
    expect(
      find.byKey(const ValueKey('assistant-core-unverified')),
      findsOneWidget,
    );
    expect(find.text('Core could not verify'), findsOneWidget);
  });

  testWidgets('renders visible source citation chips from real citations', (
    tester,
  ) async {
    final message = _assistant()
      ..status = AssistantStatus.success
      ..citations = const [
        SourceCitation(
          documentId: 'doc-derivatives',
          title: 'Derivatives',
          section: 'Derivative rules',
          sourceUri: 'infinit://study/derivatives',
          chunkId: 'chunk-deriv-1',
          excerpt: 'The derivative of x^2 is 2*x.',
        ),
        SourceCitation(
          documentId: 'doc-integrals',
          title: 'Integrals',
          sourceUri: 'infinit://study/integrals',
          chunkId: 'chunk-int-2',
        ),
      ];
    await tester.pumpWidget(
      _host(AssistantMessageTile(message: message, l10n: l10n)),
    );
    await tester.pump();

    expect(find.text('Sources'), findsOneWidget);
    expect(
      find.byKey(const ValueKey('assistant-citation-chunk-deriv-1')),
      findsOneWidget,
    );
    expect(
      find.byKey(const ValueKey('assistant-citation-chunk-int-2')),
      findsOneWidget,
    );
    expect(find.text('Derivatives · Derivative rules'), findsOneWidget);
    expect(find.text('Integrals'), findsOneWidget);
  });
}
