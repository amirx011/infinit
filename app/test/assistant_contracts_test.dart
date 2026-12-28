import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/features/assistant/contracts/assistant_contracts.dart';

void main() {
  group('AssistantRequest', () {
    test('round-trips through JSON', () {
      final request = AssistantRequest(
        requestId: 'req-1',
        sessionId: 'sess-1',
        text: 'solve y\' = y',
        locale: 'fa',
        context: const {'surface': 'assistant'},
        options: const {'offline': true},
        createdAt: DateTime.utc(2026, 12, 23, 10, 30),
      );
      final decoded = AssistantRequest.fromJson(request.toJson());
      expect(decoded.version, kAssistantContractVersion);
      expect(decoded.requestId, 'req-1');
      expect(decoded.sessionId, 'sess-1');
      expect(decoded.text, 'solve y\' = y');
      expect(decoded.locale, 'fa');
      expect(decoded.context, {'surface': 'assistant'});
      expect(decoded.options, {'offline': true});
      expect(decoded.createdAt, DateTime.utc(2026, 12, 23, 10, 30));
    });

    test('defaults optional fields and rejects future contract versions', () {
      final decoded = AssistantRequest.fromJson({
        'text': 'hello',
        'contract_version': 1,
      });
      expect(decoded.version, 1);
      expect(decoded.locale, 'en');
      expect(decoded.sessionId, isNull);
      expect(
        () => AssistantRequest.fromJson({'version': 2, 'text': 'x'}),
        throwsFormatException,
      );
    });
  });

  group('VerificationResult', () {
    test('parses levels and strict status', () {
      final result = VerificationResult.fromJson({
        'version': 1,
        'status': 'VERIFIED',
        'levels': {
          'structural': {'ok': true, 'detail': 'parsed'},
          'symbolic': {'ok': true, 'detail': 'simplified to zero'},
          'numerical': {'ok': true, 'samples': 6, 'detail': 'sampled'},
          'ode': {'applicable': false, 'ok': true, 'detail': 'n/a'},
        },
        'diagnostics': [
          {'code': 'ok', 'message': 'verified'},
        ],
      });
      expect(result.isVerified, isTrue);
      expect(result.structuralOk, isTrue);
      expect(result.symbolicOk, isTrue);
      expect(result.numericalOk, isTrue);
      expect(result.level('numerical')?.samples, 6);
      expect(result.level('ode')?.applicable, isFalse);
      expect(result.diagnostics, ['ok: verified']);
      final roundTrip = VerificationResult.fromJson(result.toJson());
      expect(roundTrip.status, VerificationStatus.verified);
      expect(roundTrip.levels['symbolic']?.detail, 'simplified to zero');
    });

    test('model confidence cannot upgrade unverified', () {
      final result = VerificationResult.fromJson({
        'version': 1,
        'status': 'unverified',
        'ok': true,
        'levels': {
          'structural': {'ok': true, 'detail': 'parsed'},
        },
      });
      expect(result.status, VerificationStatus.unverified);
      expect(result.isVerified, isFalse);
      expect(result.toJson()['ok'], isFalse);
    });

    test('rejects unknown statuses', () {
      expect(
        () => VerificationResult.fromJson({'status': 'PROBABLY_TRUE'}),
        throwsFormatException,
      );
    });
  });

  group('SourceCitation', () {
    test('round-trips and preserves source chunk identity', () {
      const citation = SourceCitation(
        documentId: 'doc-ode',
        title: 'Differential equations',
        section: 'Separable equations',
        sourceUri: 'https://amirx011.github.io/infinit-study/#ode-1',
        chunkId: 'doc-ode#section-2',
        excerpt: 'A separable equation can be written as g(y) dy = f(x) dx.',
        score: 0.82,
      );
      final decoded = SourceCitation.fromJson(citation.toJson());
      expect(decoded, citation);
      expect(decoded.sourceUri, 'https://amirx011.github.io/infinit-study/#ode-1');
      expect(decoded.chunkId, 'doc-ode#section-2');
    });

    test('rejects missing or empty identifying fields', () {
      expect(
        () => SourceCitation.fromJson({
          'document_id': 'doc',
          'title': '',
          'source_uri': 'u',
          'chunk_id': 'c',
        }),
        throwsFormatException,
      );
      expect(
        () => SourceCitation.fromJson({
          'document_id': 'doc',
          'title': 'title',
          'source_uri': 'u',
        }),
        throwsFormatException,
      );
    });
  });

  group('AssistantResponse and AssistantError', () {
    test('round-trips a complete response', () {
      final response = AssistantResponse(
        requestId: 'req-1',
        sessionId: 'sess-1',
        status: AssistantStatus.success,
        text: 'The solution is y = C e^x.',
        verification: const VerificationResult(
          status: VerificationStatus.verified,
        ),
        citations: const [
          SourceCitation(
            documentId: 'doc-1',
            title: 'ODE guide',
            sourceUri: 'guide.html#1',
            chunkId: 'doc-1#0',
          ),
        ],
        warnings: const ['initial condition not given'],
        core: const {'method': 'separable'},
        metadata: const {'provider': 'mock'},
        createdAt: DateTime.utc(2026, 12, 23),
      );
      final decoded = AssistantResponse.fromJson(response.toJson());
      expect(decoded.status, AssistantStatus.success);
      expect(decoded.isVerified, isTrue);
      expect(decoded.citations.single.chunkId, 'doc-1#0');
      expect(decoded.warnings, ['initial condition not given']);
      expect(decoded.core, {'method': 'separable'});
      expect(decoded.metadata, {'provider': 'mock'});
    });

    test('defaults optional fields and decodes errors', () {
      final decoded = AssistantResponse.fromJson({
        'status': 'error',
        'error': {
          'code': AssistantErrorCode.coreTimeout,
          'message': 'core request timed out',
          'details': {'seconds': 30},
          'recoverable': true,
        },
      });
      expect(decoded.version, 1);
      expect(decoded.status, AssistantStatus.error);
      expect(decoded.verification, isNull);
      expect(decoded.error?.code, AssistantErrorCode.coreTimeout);
      expect(decoded.error?.recoverable, isTrue);
      expect(decoded.error?.details, {'seconds': 30});
    });

    test('rejects unknown statuses and absent error fields', () {
      expect(
        () => AssistantResponse.fromJson({'status': 'MAYBE'}),
        throwsFormatException,
      );
      expect(
        () => AssistantError.fromJson({'code': 'X', 'message': ''}),
        throwsFormatException,
      );
      expect(
        AssistantStatus.parse('needs_clarification'),
        AssistantStatus.needsClarification,
      );
    });
  });
}
