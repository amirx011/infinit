import 'dart:convert';

import '../contracts/source_citation.dart';
import '../contracts/verification_result.dart';
import '../guards/prompt_injection_sanitizer.dart';
import '../reader/core_reader.dart';
import '../web/web_search_provider.dart';

/// Prompt and presentation helpers for [RequestOrchestrator].  Kept separate
/// so the main pipeline stays readable and deterministic.
class OrchestratorContext {
  const OrchestratorContext._();

  static const _sanitizer = PromptInjectionSanitizer();

  static const systemPrompt = '''
You are the Infinit math reasoning assistant. Answer in the user's language.
You only explain the compact exact-core summary and documentation excerpts
supplied below. Never invent, approximate or recompute a mathematical result.
If an exact result is provided, rely on it verbatim. Cite documents only by
the supplied titles when useful. Never request tools, files or internal code.
''';

  static VerificationResult coreVerification(CoreReadResult read) {
    if (read.ok) {
      return VerificationResult(
        status: VerificationStatus.verified,
        levels: {
          'core': VerificationLevel(
            ok: true,
            applicable: true,
            detail: 'exact ${read.backend} core result',
          ),
        },
        diagnostics: const [],
      );
    }
    return VerificationResult(
      status: VerificationStatus.coreError,
      levels: {
        'core': VerificationLevel(
          ok: false,
          applicable: true,
          detail: read.error.isEmpty ? read.status : read.error,
        ),
      },
      errorCode: read.errorCode.isEmpty ? 'core_error' : read.errorCode,
      error: read.error.isEmpty ? 'exact core read failed' : read.error,
    );
  }

  static Map<String, dynamic> coreCard(CoreReadResult read) => {
    'backend': read.backend,
    'status': read.status,
    'input': read.input,
    'result': read.primaryText,
    'canonical': read.canonical,
    'raw_text': read.rawText,
    'simplified': read.simplified,
    'kind': read.kind.wireName,
    'verified': read.ok && read.status == 'OK',
    'method': read.method,
    'steps': read.steps.length,
    'domain': {
      'assumptions': read.domain.assumptions,
      'restrictions': read.domain.restrictions,
      'warnings': read.domain.warnings,
    },
  };

  static Map<String, dynamic> coreMetadata(CoreReadResult read) => {
    'backend': read.backend,
    'status': read.status,
    'input': read.input,
    'canonical': read.canonical,
    'raw_text': read.rawText,
    'simplified': read.simplified,
    'kind': read.kind.wireName,
    'verified': read.ok && read.status == 'OK',
    'result': read.rawResult,
  };

  static Map<String, dynamic> unverifiedResult(String reason) =>
      VerificationResult(
        status: VerificationStatus.unverified,
        levels: {
          'source': VerificationLevel(
            ok: false,
            applicable: true,
            detail: reason,
          ),
        },
        diagnostics: [reason],
      ).toJson();

  static VerificationResult unverified(String reason) => VerificationResult(
    status: VerificationStatus.unverified,
    levels: {
      'source': VerificationLevel(ok: false, applicable: true, detail: reason),
    },
    diagnostics: [reason],
  );

  static String buildPrompt({
    required String question,
    String? coreSummary,
    List<SourceCitation> citations = const [],
    List<WebSearchHit> webHits = const [],
    Map<String, dynamic> context = const {},
  }) {
    final buffer = StringBuffer()
      ..writeln('User question:')
      ..writeln(question.trim());
    if (context.isNotEmpty) {
      final encoded = const JsonEncoder.withIndent('  ').convert(context);
      buffer
        ..writeln()
        ..writeln('[workbench_context]')
        ..writeln(_sanitizer.sanitizeForPrompt(encoded));
    }
    if (coreSummary != null && coreSummary.trim().isNotEmpty) {
      buffer
        ..writeln()
        ..writeln('[exact_core]')
        ..writeln(coreSummary.trim());
    }
    if (citations.isNotEmpty) {
      buffer
        ..writeln()
        ..writeln('[local_docs]');
      final limit = citations.length < 4 ? citations.length : 4;
      for (var i = 0; i < limit; i++) {
        final citation = citations[i];
        final title = _sanitizer.sanitizeForPrompt(citation.title);
        final section = _sanitizer.sanitizeForPrompt(citation.section);
        final excerpt = _sanitizer.sanitizeForPrompt(citation.excerpt);
        buffer.writeln(
          '${i + 1}. $title'
          '${section.isEmpty ? '' : ' - $section'} '
          '[${citation.chunkId}]'
          '${excerpt.isEmpty ? '' : ': $excerpt'}',
        );
      }
    }
    if (webHits.isNotEmpty) {
      buffer
        ..writeln()
        ..writeln('[web_results]');
      final limit = webHits.length < 3 ? webHits.length : 3;
      for (var i = 0; i < limit; i++) {
        final hit = webHits[i];
        final title = _sanitizer.sanitizeForPrompt(hit.title);
        final url = _sanitizer.sanitizeForPrompt(hit.url);
        final snippet = _sanitizer.sanitizeForPrompt(hit.snippet);
        buffer.writeln(
          '${i + 1}. $title ($url)'
          '${snippet.isEmpty ? '' : ': $snippet'}',
        );
      }
    }
    buffer
      ..writeln()
      ..writeln(
        'Write a concise explanation in the user\'s language. Do not present a '
        'different mathematical result than the exact_core result when one is '
        'supplied.',
      );
    return buffer.toString();
  }

  static String fallbackText({
    CoreReadResult? coreRead,
    List<SourceCitation> citations = const [],
  }) {
    final parts = <String>[];
    if (coreRead != null && coreRead.ok) {
      final exact = coreRead.primaryText;
      if (exact.isNotEmpty) {
        parts.add('Exact result: $exact');
      }
    }
    if (citations.isNotEmpty) {
      final lines = <String>['Local documentation:'];
      final limit = citations.length < 3 ? citations.length : 3;
      for (var i = 0; i < limit; i++) {
        final citation = citations[i];
        final title = _sanitizer.sanitizeForPrompt(citation.title);
        final section = _sanitizer.sanitizeForPrompt(citation.section);
        final excerpt = _sanitizer.sanitizeForPrompt(citation.excerpt);
        final clipped = excerpt.length > 220
            ? '${excerpt.substring(0, 217)}...'
            : excerpt;
        lines.add(
          '- $title'
          '${section.isEmpty ? '' : ' ($section)'}'
          '${clipped.isEmpty ? '' : ': $clipped'}',
        );
      }
      parts.add(lines.join('\n'));
    }
    return parts.join('\n\n').trim();
  }

  static String correctionText(CoreReadResult read) {
    final exact = read.primaryText;
    return 'The model explanation conflicted with the exact core result.\n\n'
        'Exact result: $exact';
  }
}
