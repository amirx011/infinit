import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/engine/native_engine.dart';
import 'package:infinit/src/features/assistant/core/core_bridge.dart';
import 'package:infinit/src/features/assistant/reader/core_reader.dart';
import 'package:infinit/src/features/assistant/summarizer/context_summarizer.dart';
import 'package:infinit/src/features/assistant/verification/verification_engine.dart';

void main() {
  final libraryPath = NativeEngine.instance.libraryPath;

  group('ContextSummarizer', () {
    late CoreBridge bridge;
    late CoreReader reader;

    setUp(() {
      bridge = CoreBridge(libraryPath: libraryPath);
      reader = CoreReader(bridge: bridge);
    });

    tearDown(() async {
      await bridge.dispose();
    });

    test('puts result, verification, domain/method, steps and AST in priority order', () async {
      final read = await reader.readOde("y' = y");
      final result = await VerificationEngine(bridge: bridge)
          .verifyOde(equation: "y' = y", candidate: read.canonical);
      final summary = const ContextSummarizer().summarize(
        read,
        verification: result,
      );
      final resultIndex = summary.indexOf('result:');
      final statusIndex = summary.indexOf('verification:');
      final methodIndex = summary.indexOf('method:');
      final stepsIndex = summary.indexOf('steps:');
      final astIndex = summary.indexOf('ast:');
      expect(statusIndex, greaterThanOrEqualTo(0));
      expect(resultIndex, greaterThanOrEqualTo(0));
      expect(statusIndex, lessThan(resultIndex));
      expect(resultIndex, lessThan(methodIndex));
      expect(methodIndex, lessThan(stepsIndex));
      expect(stepsIndex, lessThan(astIndex));
      expect(summary, contains('verification: VERIFIED'));
      expect(summary, contains(read.canonical));
    });

    test(
      'truncates only lower-priority sections with explicit markers',
      () async {
        final read = await reader.readOde("y' = y");
        final summary = const ContextSummarizer(maxChars: 100).summarize(read);
        expect(summary.length, lessThanOrEqualTo(100));
        expect(summary, contains('verification:'));
        expect(summary, contains('result:'));
        expect(summary, contains('method:'));
        expect(summary, contains('truncated'));
      },
    );

    test('enforces a token cap deterministically', () async {
      final read = await reader.readExpression('x^2-5x+6=0');
      const summarizer = ContextSummarizer(maxChars: 4000, maxTokens: 60);
      final summary = summarizer.summarize(read);
      expect(ContextSummarizer.estimateTokens(summary), lessThanOrEqualTo(60));
      expect(summary.length, lessThanOrEqualTo(60 * 4));
      expect(summary, contains('result: {2, 3}'));
    });

    test('truncates a compact AST with an explicit marker', () async {
      final read = await reader.readExpression('(x+1)*(x+2)*(x+3)');
      const summarizer = ContextSummarizer(maxAstDepth: 1, maxAstNodes: 4);
      final summary = summarizer.summarize(read);
      expect(summary, contains('ast:'));
      expect(summary, contains('[ast truncated]'));
    });

    test('reports errors and solution sets clearly', () async {
      final bad = await reader.readExpression('1+');
      final badSummary = const ContextSummarizer().summarize(bad);
      expect(badSummary, contains('verification: INVALID_INPUT'));
      expect(badSummary, contains('error:'));

      final roots = await reader.readExpression('x^2-5x+6=0');
      final rootsSummary = const ContextSummarizer().summarize(roots);
      expect(rootsSummary, contains('result: {2, 3}'));
    });

    test(
      'honors domain assumptions and method in the compact context',
      () async {
        final read = CoreResultNormalizer.normalize({
          'version': 1,
          'ok': true,
          'status': 'OK',
          'backend': 'ode',
          'input': "y' = y",
          'verified': true,
          'canonical_result': 'C*exp(x)',
          'raw_result': {
            'assumptions': ['x real', 'y != 0'],
            'warnings': ['lost solution y = 0'],
          },
          'method': 'separable',
          'category': 'separable',
          'assumptions': ['x real', 'y != 0'],
          'warnings': ['lost solution y = 0'],
          'steps': [
            {
              'title': 'Separate variables',
              'math': {'plain': "y'/y = 1"},
            },
          ],
          'ast': {
            'root': {
              'type': 'multiply',
              'children': [
                {'type': 'symbol', 'name': 'C'},
                {
                  'type': 'function',
                  'name': 'exp',
                  'arguments': [
                    {'type': 'symbol', 'name': 'x'},
                  ],
                },
              ],
            },
            'truncated': false,
          },
        });
        final summary = const ContextSummarizer().summarize(read);
        expect(summary, contains('method: separable'));
        expect(summary, contains('assumptions: x real; y != 0'));
        expect(summary, contains('warnings: lost solution y = 0'));
        expect(summary, contains('1. Separate variables: y\'/y = 1'));
        expect(summary, contains('ast: (* C (exp x))'));
      },
    );
  });
}
