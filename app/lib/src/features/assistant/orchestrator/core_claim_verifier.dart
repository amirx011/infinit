import '../contracts/verification_result.dart';
import '../core/core_cancel_token.dart';
import '../reader/core_reader.dart';
import '../verification/verification_engine.dart';

/// Verifies a model-generated claim against the exact result of a [CoreReadResult].
///
/// The verification target is the core output, not the original input:
/// an antiderivative or a factored form is not equivalent to its input, while
/// a solve result is a finite solution set compared literally.
class CoreClaimVerifier {
  const CoreClaimVerifier();

  Future<VerificationResult> verify(
    VerificationEngine engine,
    CoreReadResult read,
    String claim, {
    CoreCancelToken? cancelToken,
  }) async {
    final trimmed = claim.trim();
    if (trimmed.isEmpty) {
      return OrchestratorUnverified.result('model produced no claim');
    }
    final raw = read.rawResult;
    final action = '${raw['action'] ?? ''}';
    final kind = '${raw['kind'] ?? ''}';
    if (action == 'solve' || kind == 'solve') {
      return _verifySolutionSet(read, trimmed);
    }
    if (read.backend == 'ode') {
      final candidate = trimmed.contains('=')
          ? trimmed
          : 'y = $trimmed';
      return engine.verifyReadResult(
        read,
        candidate: candidate,
        cancelToken: cancelToken,
      );
    }
    final resultExpr = '${raw['result_expr'] ?? ''}'.trim();
    if (resultExpr.isNotEmpty) {
      return engine.verifyExpression(
        input: resultExpr,
        candidate: trimmed,
        cancelToken: cancelToken,
      );
    }
    return engine.verifyReadResult(
      read,
      candidate: trimmed,
      cancelToken: cancelToken,
    );
  }

  VerificationResult _verifySolutionSet(CoreReadResult read, String claim) {
    final raw = read.rawResult;
    final expectedRaw = raw['finite_solutions'];
    final expected = <String>[
      if (expectedRaw is List)
        for (final item in expectedRaw)
          if ('$item'.trim().isNotEmpty) _normalize('$item'),
    ]..sort();
    final actual = _extractSolutionSet(claim)..sort();
    final matches = _listEquals(expected, actual);
    final detail = matches
        ? 'model claim matches the exact core solution set'
        : 'model claim differs from the exact core solution set '
              '(${expected.join(', ')} vs ${actual.join(', ')})';
    return VerificationResult(
      status: matches
          ? VerificationStatus.verified
          : (actual.isEmpty
                ? VerificationStatus.unverified
                : VerificationStatus.mismatch),
      levels: {
        'structural': VerificationLevel(
          ok: matches,
          applicable: true,
          detail: detail,
        ),
        'symbolic': VerificationLevel(
          ok: matches,
          applicable: true,
          detail: matches
              ? 'finite solution set is explicitly enumerated by the core'
              : 'finite solution sets differ',
        ),
      },
      diagnostics: [detail],
    );
  }

  List<String> _extractSolutionSet(String claim) {
    var value = claim
        .replaceAll(r'\{', '{')
        .replaceAll(r'\}', '}')
        .replaceAll(r'\,', ',')
        .replaceAll(r'\ ', ' ')
        .replaceAll(r'$', '')
        .replaceAll('`', '')
        .trim();
    if (value.isEmpty) return const [];
    final noSolution = RegExp(
      r'(?:no\s+(?:real\s+)?solutions?|empty\s+set|∅|'
      '\u0628\u062f\u0648\u0646\\s+\u062c\u0648\u0627\u0628|\u062c\u0648\u0627\u0628\\s+\u0646\u062f\u0627\u0631\u062f)',
      caseSensitive: false,
      unicode: true,
    );
    if (noSolution.hasMatch(value)) return const ['NOSOLUTION'];
    value = value
        .replaceAll(RegExp(r'^\{|\}$'), '')
        .replaceAll(
          RegExp(r'\b(?:or|and)\b|\u06cc\u0627', caseSensitive: false, unicode: true),
          ',',
        )
        .trim();
    final solutions = <String>[];
    for (final rawPart in value.split(RegExp(r'[,;]'))) {
      var part = rawPart.trim();
      if (part.isEmpty) continue;
      part = part.replaceFirst(
        RegExp(r'^(?:[xyz\u062a])\s*=\s*', caseSensitive: false, unicode: true),
        '',
      );
      final normalized = _normalize(part);
      if (normalized.isNotEmpty && !solutions.contains(normalized)) {
        solutions.add(normalized);
      }
    }
    if (solutions.isEmpty) {
      final single = _normalize(value);
      if (single.isNotEmpty) solutions.add(single);
    }
    return solutions;
  }

  String _normalize(String raw) {
    var value = raw
        .replaceAll(r'\{', '')
        .replaceAll(r'\}', '')
        .replaceAll(r'\,', '')
        .replaceAll(r'$', '')
        .replaceAll('`', '')
        .replaceAll(RegExp(r'\s+'), '')
        .trim();
    value = value.replaceFirst(
      RegExp(r'^[xyz\u062a]=', caseSensitive: false, unicode: true),
      '',
    );
    return value.toLowerCase();
  }

  bool _listEquals(List<String> a, List<String> b) {
    if (a.length != b.length) return false;
    for (var i = 0; i < a.length; i++) {
      if (a[i] != b[i]) return false;
    }
    return true;
  }
}

/// Shared builder for explicit "not verified" results.
abstract final class OrchestratorUnverified {
  static VerificationResult result(String detail) => VerificationResult(
    status: VerificationStatus.unverified,
    levels: {
      'source': VerificationLevel(ok: false, applicable: true, detail: detail),
    },
    diagnostics: [detail],
  );
}
