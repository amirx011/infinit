import 'dart:async';

import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/features/assistant/contracts/assistant_error.dart';
import 'package:infinit/src/features/assistant/web/web_search_provider.dart';

void main() {
  group('WebQueryMinimizer', () {
    const minimizer = WebQueryMinimizer();

    test('removes history, paths, personal data and URLs', () {
      const raw = '''
history: earlier we talked about my password
user: my name is Alice and my email is alice@example.com
solve 2*x+3=9
see /home/alice/Desktop/secret.txt and https://example.com/private
call me at +1 555 123 4567
''';
      final query = minimizer.minimize(raw);
      expect(query, contains('solve 2*x+3=9'));
      expect(query, isNot(contains('history')));
      expect(query, isNot(contains('password')));
      expect(query, isNot(contains('Alice')));
      expect(query, isNot(contains('alice@example.com')));
      expect(query, isNot(contains('/home/alice')));
      expect(query, isNot(contains('https://')));
      expect(query, isNot(contains('555')));
    });

    test('keeps math expressions and clamps length', () {
      expect(
        minimizer.minimize('differentiate x^2 + sin(x)'),
        'differentiate x^2 + sin(x)',
      );
      final long = minimizer.minimize(
        List<String>.filled(100, 'derivative').join(' '),
      );
      expect(long.length, lessThanOrEqualTo(240));
      expect(long.split(' ').length, greaterThan(1));
    });

    test('removes bracketed history blocks and control characters', () {
      const raw =
          '[history]my private chat[/history]\nintegrate x^2\u0007 please';
      final query = minimizer.minimize(raw);
      expect(query, isNot(contains('private')));
      expect(query, contains('integrate x^2'));
      expect(query.contains('\u0007'), isFalse);
    });
  });

  group('WebSearchProvider', () {
    test('disabled provider reports WEB_UNAVAILABLE and performs no work', () async {
      final provider = OptInWebSearchProvider(
        backend: (query, token) async => throw StateError('must not run'),
      );
      expect(provider.enabled, isFalse);
      final result = await provider.search('solve x+1=2');
      expect(result.available, isFalse);
      expect(result.error?.code, AssistantErrorCode.webUnavailable);
      expect(result.hits, isEmpty);

      const disabled = DisabledWebSearchProvider();
      expect(disabled.enabled, isFalse);
      final defaultResult = await disabled.search('solve x+1=2');
      expect(defaultResult.available, isFalse);
      expect(defaultResult.error?.code, AssistantErrorCode.webUnavailable);
    });

    test('opt-in provider minimizes query before backend call', () async {
      final seen = <String>[];
      final provider = OptInWebSearchProvider(
        enabled: true,
        backend: (query, token) async {
          seen.add(query);
          return const [
            WebSearchHit(title: 'Derivative rules', url: 'https://x.test/d'),
          ];
        },
      );
      final result = await provider.search(
        'history: my name is Bob\nwhat is derivative /home/bob/a.txt',
      );
      expect(result.available, isTrue);
      expect(seen.single, result.queryUsed);
      expect(seen.single, isNot(contains('Bob')));
      expect(seen.single, isNot(contains('/home/bob')));
      expect(result.hits.single.title, 'Derivative rules');
    });

    test('empty minimized query returns explicit invalid input', () async {
      final provider = OptInWebSearchProvider(
        enabled: true,
        backend: (query, token) async => const [],
      );
      final result = await provider.search(
        'history: my name is Alice\n/home/alice/file.txt',
      );
      expect(result.available, isTrue);
      expect(result.hits, isEmpty);
      expect(result.error?.code, AssistantErrorCode.invalidInput);
    });

    test('backend failures and cancellations map to WEB_UNAVAILABLE', () async {
      final failing = OptInWebSearchProvider(
        enabled: true,
        backend: (query, token) async => throw StateError('offline'),
      );
      final failed = await failing.search('derivative');
      expect(failed.available, isFalse);
      expect(failed.error?.code, AssistantErrorCode.webUnavailable);
      expect(failed.error?.message, contains('offline'));

      final gate = Completer<List<WebSearchHit>>();
      final cancelling = OptInWebSearchProvider(
        enabled: true,
        backend: (query, token) {
          token.addListener(() {
            if (!gate.isCompleted) {
              gate.completeError(StateError('cancelled'));
            }
          });
          return gate.future;
        },
      );
      final future = cancelling.search('derivative');
      await Future<void>.delayed(const Duration(milliseconds: 5));
      await cancelling.cancel();
      final cancelled = await future;
      expect(cancelling.cancelCount, 1);
      expect(cancelled.available, isFalse);
      expect(cancelled.error?.code, AssistantErrorCode.webUnavailable);
      expect(cancelled.error?.message, contains('cancelled'));
    });
  });
}
