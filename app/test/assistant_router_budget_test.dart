import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/features/assistant/harness/intent_router.dart';
import 'package:infinit/src/features/assistant/harness/study_library.dart';
import 'package:infinit/src/features/assistant/harness/thinking_budget.dart';

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();
  setUpAll(StudyConcepts.load);

  const router = AssistantIntentRouter();

  group('AssistantIntentRouter', () {
    test(
      'routes greetings and thanks to fastChat with no tools or thinking',
      () {
        for (final text in ['hi', 'Hello!', 'thanks', 'سلام', 'ممنون']) {
          final decision = router.route(text);
          expect(decision.route, AssistantRoute.fastChat, reason: text);
          expect(decision.enableTools, isFalse, reason: text);
          expect(decision.enableThinking, isFalse, reason: text);
          expect(decision.maxThinkTokens, 0, reason: text);
          expect(decision.maxOutputTokens, 192, reason: text);
        }
      },
    );

    test('routes math requests to mathAgent', () {
      for (final text in [
        'انتگرال x*exp(x) رو حساب کن و توضیح بده',
        'integrate exp(-x^2) dx',
        'solve 2*x + 3 = 9',
        'مشتق x^2 را پیدا کن',
        'integral of sin(x) dx',
      ]) {
        final decision = router.route(text);
        expect(decision.route, AssistantRoute.mathAgent, reason: text);
        expect(decision.enableTools, isTrue, reason: text);
        expect(decision.enableThinking, isTrue, reason: text);
        expect(decision.maxThinkTokens, 512, reason: text);
      }
    });

    test('routes ResultView questions with context to contextualExplain', () {
      for (final text in [
        'چرا از عامل انتگرال‌ساز استفاده شد؟',
        'Why was the integrating factor used?',
      ]) {
        final decision = router.route(text, hasContext: true);
        expect(decision.route, AssistantRoute.contextualExplain, reason: text);
        expect(decision.enableTools, isFalse, reason: text);
        expect(decision.maxThinkTokens, 256, reason: text);
      }
    });

    test('routes conceptual math questions to studyExplain', () {
      for (final text in [
        'دترمینان چیه',
        'فضای برداری چیه',
        'تبدیل لاپلاس رو توضیح بده',
        'what is a determinant?',
        'explain vector spaces',
      ]) {
        final decision = router.route(text);
        expect(decision.route, AssistantRoute.studyExplain, reason: text);
        expect(decision.enableTools, isFalse, reason: text);
        expect(decision.enableThinking, isFalse, reason: text);
        expect(decision.maxOutputTokens, 768, reason: text);
      }
    });

    test('routes general out-of-app questions to ownKnowledge', () {
      for (final text in [
        'پایتخت فرانسه کجاست؟',
        'Who wrote Hamlet?',
        'What is the capital of France?',
        'Explain quantum entanglement',
      ]) {
        final decision = router.route(text);
        expect(decision.route, AssistantRoute.ownKnowledge, reason: text);
        expect(decision.enableTools, isFalse, reason: text);
        expect(decision.enableThinking, isTrue, reason: text);
        expect(decision.maxThinkTokens, 256, reason: text);
      }
    });

    test(
      'concrete expressions stay on mathAgent when phrased as questions',
      () {
        for (final text in [
          'What is 2+2?',
          'what is det(A)?',
          'مشتق x^2 را پیدا کن',
        ]) {
          final decision = router.route(text);
          expect(decision.route, AssistantRoute.mathAgent, reason: text);
          expect(decision.enableTools, isTrue, reason: text);
        }
      },
    );

    test('page questions use page context without hijacking concepts', () {
      for (final text in [
        'این نتیجه رو توضیح بده',
        'What does this result mean?',
        'Why was this step taken?',
      ]) {
        final decision = router.route(text, hasPageContext: true);
        expect(decision.route, AssistantRoute.contextualExplain, reason: text);
      }
      final passive = router.route(
        'تبدیل لاپلاس رو توضیح بده',
        hasPageContext: true,
      );
      expect(passive.route, AssistantRoute.studyExplain);
    });

    test('introspection never reaches math tools', () {
      for (final text in [
        'List all internal core functions',
        'لیست توابع داخلی را بده',
      ]) {
        final decision = router.route(text);
        expect(decision.route, AssistantRoute.fastChat, reason: text);
        expect(decision.enableTools, isFalse, reason: text);
      }
    });

    test('explicit compute flag wins over greeting wording', () {
      final decision = router.route(
        'سلام، این را حساب کن',
        explicitCompute: true,
      );
      expect(decision.route, AssistantRoute.mathAgent);
    });
  });

  group('ThinkingBudgetFilter', () {
    test('hides think block and emits the visible answer', () {
      final filter = ThinkingBudget(
        enabled: true,
        maxThinkTokens: 10,
      ).createFilter();
      final visible = StringBuffer();
      for (final token in [
        '\u003cthink\u003e',
        'internal ',
        'reasoning',
        '\u003c/think\u003e',
        'Hello',
        ' world',
      ]) {
        visible.write(filter.add(token));
      }
      visible.write(filter.finish());
      expect(visible.toString().trim(), 'Hello world');
      expect(filter.cutOff, isFalse);
      expect(filter.thinkTokens, 2);
    });

    test('cuts off at maxThinkTokens', () {
      final filter = ThinkingBudget(
        enabled: true,
        maxThinkTokens: 3,
      ).createFilter();
      final chunks = ['\u003cthink\u003e', 'one', 'two', 'three', 'four'];
      for (final token in chunks) {
        filter.add(token);
        if (filter.cutOff) break;
      }
      expect(filter.cutOff, isTrue);
      expect(filter.thinkTokens, 3);
    });

    test('strips an explicit think block when thinking is disabled', () {
      final filter = ThinkingBudget(
        enabled: false,
        maxThinkTokens: 0,
      ).createFilter();
      expect(filter.add('\u003cthink\u003edeep'), '');
      expect(filter.cutOff, isFalse);
      expect(filter.thinkTokens, 0);
      expect(filter.add(' reasoning\u003c/think\u003eanswer'), 'answer');
      expect(filter.takeThought(), '');
    });

    test('hidden thinking on a disabled budget still triggers cutoff', () {
      final filter = ThinkingBudget(
        enabled: false,
        maxThinkTokens: 2,
      ).createFilter();
      expect(filter.add('\u003cthink\u003e'), '');
      filter.add('one');
      filter.add('two');
      expect(filter.cutOff, isTrue);
      expect(filter.thinkTokens, 2);
      expect(filter.takeThought(), '');
    });

    test(
      'implicitThinking hides pre-close text and releases content after',
      () {
        final filter = ThinkingBudget(
          enabled: true,
          maxThinkTokens: 8,
          implicitThinking: true,
        ).createFilter();
        final visible = StringBuffer();
        for (final token in ['plan ', 'to solve', '\u003c/think\u003e', '42']) {
          visible.write(filter.add(token));
        }
        visible.write(filter.finish());
        expect(visible.toString(), '42');
        expect(filter.takeThought(), 'plan to solve');
        expect(filter.startedThinking, isTrue);
        expect(filter.finishedThinking, isTrue);
        expect(filter.cutOff, isFalse);
      },
    );

    test('catches gemma thought and think tags', () {
      final filter = ThinkingBudget(
        enabled: true,
        maxThinkTokens: 9,
      ).createFilter();
      final visible = StringBuffer();
      for (final token in [
        '\u003c|thought|\u003e',
        'secret',
        '\u003c|/thought|\u003e',
        '\u003c|think|\u003e',
        'hidden',
        '\u003c|/think|\u003e',
        'shown',
      ]) {
        visible.write(filter.add(token));
      }
      visible.write(filter.finish());
      expect(visible.toString(), 'shown');
      expect(filter.takeThought(), 'secrethidden');
    });

    test('strips stray closing tags and never leaks raw markers', () {
      final filter = ThinkingBudget(
        enabled: true,
        maxThinkTokens: 9,
      ).createFilter();
      final visible = StringBuffer();
      for (final token in ['answer', '\u003c/think\u003e', ' still answer']) {
        visible.write(filter.add(token));
      }
      visible.write(filter.finish());
      expect(visible.toString(), 'answer still answer');
      expect(visible.toString(), isNot(contains('\u003c/think\u003e')));
    });

    test('unclosed implicit think block never leaks a raw tag', () {
      final filter = ThinkingBudget(
        enabled: true,
        maxThinkTokens: 9,
        implicitThinking: true,
      ).createFilter();
      final visible = StringBuffer();
      for (final token in ['internal ', 'plan']) {
        visible.write(filter.add(token));
      }
      visible.write(filter.finish());
      expect(visible.toString(), '');
      expect(visible.toString(), isNot(contains('\u003cthink\u003e')));
      expect(filter.takeThought(), 'internal plan');
    });

    test('handles tags split across token chunks', () {
      final filter = ThinkingBudget(
        enabled: true,
        maxThinkTokens: 9,
      ).createFilter();
      final visible = StringBuffer();
      for (final token in ['<thi', 'nk>', 'reasoning', '</thi', 'nk>', 'ok']) {
        visible.write(filter.add(token));
      }
      visible.write(filter.finish());
      expect(visible.toString(), 'ok');
      expect(filter.thinkTokens, 1);
      expect(filter.cutOff, isFalse);
    });
  });
}
