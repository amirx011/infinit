import '../contracts/verification_result.dart';
import '../reader/core_reader.dart';

/// Compacts a verbose [CoreReadResult] (AST, steps, diagnostics) into a
/// bounded context block for small local models.
///
/// Priority: final result + verification status, then domain/assumptions and
/// method, then a steps summary, then a compact AST.  Only lower-priority
/// sections are truncated, always with an explicit marker.
class ContextSummarizer {
  const ContextSummarizer({
    this.maxChars = 1200,
    this.maxTokens,
    this.maxSteps = 8,
    this.maxAstDepth = 8,
    this.maxAstNodes = 96,
  });

  final int maxChars;
  final int? maxTokens;
  final int maxSteps;
  final int maxAstDepth;
  final int maxAstNodes;

  static const int charsPerToken = 4;

  /// Deterministic token estimate used for the optional token cap.
  static int estimateTokens(String text) =>
      (text.length / charsPerToken).ceil();

  String summarize(
    CoreReadResult result, {
    VerificationResult? verification,
    int? maxChars,
    int? maxTokens,
  }) {
    final charLimit = maxChars ?? this.maxChars;
    final tokenLimit = maxTokens ?? this.maxTokens;
    if (charLimit <= 0) {
      throw ArgumentError.value(charLimit, 'maxChars', 'must be positive');
    }
    if (tokenLimit != null && tokenLimit <= 0) {
      throw ArgumentError.value(tokenLimit, 'maxTokens', 'must be positive');
    }
    var budget = charLimit;
    if (tokenLimit != null) {
      final tokenBudget = tokenLimit * charsPerToken;
      if (tokenBudget < budget) budget = tokenBudget;
    }

    final blocks = <_ContextBlock>[
      _ContextBlock(
        'final',
        _finalSection(result, verification),
        mandatory: true,
      ),
    ];
    final domain = _domainSection(result);
    if (domain.isNotEmpty) blocks.add(_ContextBlock('domain', domain));
    final steps = _stepsSection(result);
    if (steps.isNotEmpty) blocks.add(_ContextBlock('steps', steps));
    final ast = _astSection(result);
    if (ast.isNotEmpty) blocks.add(_ContextBlock('ast', ast));

    return _assemble(blocks, budget);
  }

  String _finalSection(
    CoreReadResult result,
    VerificationResult? verification,
  ) {
    final status = _statusLabel(result, verification);
    final lines = <String>['verification: $status'];
    if (!result.ok) {
      final code = result.errorCode.isEmpty ? result.status : result.errorCode;
      final message = result.error.isEmpty ? 'core read failed' : result.error;
      lines.add('error: $code: $message');
      return lines.join('\n');
    }
    lines.add('result: ${result.primaryText}');
    if (verification != null && verification.error.isNotEmpty) {
      lines.add(
        'verification_error: ${verification.errorCode}: ${verification.error}',
      );
    }
    return lines.join('\n');
  }

  String _statusLabel(CoreReadResult result, VerificationResult? verification) {
    if (verification != null) return verification.status.wireName;
    if (!result.ok) {
      return result.status == 'INVALID_INPUT' ? 'INVALID_INPUT' : 'CORE_ERROR';
    }
    return result.verified ? 'VERIFIED' : 'UNVERIFIED';
  }

  String _domainSection(CoreReadResult result) {
    final lines = <String>[];
    if (result.method.isNotEmpty) {
      final category =
          result.category.isNotEmpty && result.category != result.method
          ? ' (${result.category})'
          : '';
      lines.add('method: ${result.method}$category');
    } else if (result.category.isNotEmpty) {
      lines.add('method: ${result.category}');
    }
    if (result.domain.assumptions.isNotEmpty) {
      lines.add('assumptions: ${result.domain.assumptions.join('; ')}');
    }
    if (result.domain.restrictions.isNotEmpty) {
      lines.add('restrictions: ${result.domain.restrictions.join('; ')}');
    }
    if (result.domain.warnings.isNotEmpty) {
      lines.add('warnings: ${result.domain.warnings.join('; ')}');
    }
    if (result.diagnostics.isNotEmpty) {
      final summary = result.diagnostics
          .map((diagnostic) => diagnostic.text)
          .where((text) => text.isNotEmpty)
          .join('; ');
      if (summary.isNotEmpty) lines.add('diagnostics: $summary');
    }
    return lines.join('\n');
  }

  String _stepsSection(CoreReadResult result) {
    if (result.steps.isEmpty) return '';
    final lines = <String>['steps:'];
    final limit = maxSteps < 0 ? 0 : maxSteps;
    final count = result.steps.length < limit ? result.steps.length : limit;
    for (var i = 0; i < count; i++) {
      var summary = result.steps[i].summary
          .replaceAll(RegExp(r'\s+'), ' ')
          .trim();
      if (summary.length > 140) {
        summary = '${summary.substring(0, 137)}...';
      }
      lines.add('${i + 1}. $summary');
    }
    if (count < result.steps.length) {
      lines.add('... ${result.steps.length - count} more steps truncated');
    }
    return lines.join('\n');
  }

  String _astSection(CoreReadResult result) {
    final ast = result.ast;
    if (ast == null) return '';
    final root = ast['root'];
    if (root is! Map) return '';
    final counter = _AstCounter();
    final compact = _compactNode(root, 0, counter);
    if (compact.isEmpty) return '';
    final truncated = result.astTruncated || counter.truncated;
    final suffix = truncated ? ' [ast truncated]' : '';
    return 'ast: $compact$suffix';
  }

  String _compactNode(Object? node, int depth, _AstCounter counter) {
    if (node is! Map) return '';
    if (depth > maxAstDepth || counter.count >= maxAstNodes) {
      counter.truncated = true;
      return '...';
    }
    counter.count++;
    final type = '${node['type'] ?? ''}';
    switch (type) {
      case 'number':
        return '${node['value'] ?? ''}';
      case 'symbol':
        return '${node['name'] ?? ''}';
      case 'add':
        return _operator('+', node['children'], depth, counter);
      case 'multiply':
        return _operator('*', node['children'], depth, counter);
      case 'power':
        final base = _compactNode(node['base'], depth + 1, counter);
        final exponent = _compactNode(node['exponent'], depth + 1, counter);
        return '(^ $base $exponent)';
      case 'function':
        final name = '${node['name'] ?? 'f'}';
        final args = node['arguments'];
        if (args is List) {
          final rendered = <String>[];
          for (final arg in args) {
            rendered.add(_compactNode(arg, depth + 1, counter));
          }
          return '($name ${rendered.join(' ')})';
        }
        return '($name)';
      case 'truncated':
        counter.truncated = true;
        return '...';
      default:
        return '?';
    }
  }

  String _operator(
    String op,
    Object? children,
    int depth,
    _AstCounter counter,
  ) {
    if (children is! List) return '($op)';
    final rendered = <String>[];
    for (final child in children) {
      rendered.add(_compactNode(child, depth + 1, counter));
    }
    return '($op ${rendered.join(' ')})';
  }

  String _assemble(List<_ContextBlock> blocks, int budget) {
    final buffer = StringBuffer();
    var remaining = budget;
    for (var i = 0; i < blocks.length; i++) {
      final block = blocks[i];
      final separator = buffer.isEmpty ? '' : '\n';
      final full = '$separator${block.text}';
      if (full.length <= remaining) {
        buffer.write(full);
        remaining -= full.length;
        continue;
      }
      if (block.mandatory) {
        final fitted = _fit(full, ' [truncated]', remaining);
        buffer.write(fitted);
        remaining -= fitted.length;
        break;
      }
      // Reserve space for explicit markers on the current and all remaining
      // lower-priority sections before spending anything on content.
      final markers = [
        for (var j = i; j < blocks.length; j++) '[${blocks[j].name} truncated]',
      ];
      final markerBudget = markers.fold<int>(
        0,
        (sum, marker) => sum + 1 + marker.length,
      );
      if (markerBudget > remaining) {
        for (final marker in markers) {
          final needed = 1 + marker.length;
          if (remaining < needed) break;
          buffer.write('\n$marker');
          remaining -= needed;
        }
        break;
      }
      final extra = remaining - markerBudget;
      final currentMarker = markers.first;
      if (extra >= 18) {
        final usable = extra - 1;
        var prefix = block.text.length > usable
            ? block.text.substring(0, usable)
            : block.text;
        prefix = prefix.trimRight();
        buffer.write('\n$prefix $currentMarker');
        remaining -= 1 + prefix.length + 1 + currentMarker.length;
        for (var j = i + 1; j < markers.length; j++) {
          final marker = markers[j];
          buffer.write('\n$marker');
          remaining -= 1 + marker.length;
        }
      } else {
        for (final marker in markers) {
          buffer.write('\n$marker');
          remaining -= 1 + marker.length;
        }
      }
      break;
    }
    return buffer.toString();
  }

  String _fit(String text, String marker, int budget) {
    if (budget <= 0) return '';
    if (text.length <= budget) return text;
    if (budget <= marker.length) return marker.substring(0, budget);
    return '${text.substring(0, budget - marker.length)}$marker';
  }
}

class _ContextBlock {
  const _ContextBlock(this.name, this.text, {this.mandatory = false});

  final String name;
  final String text;
  final bool mandatory;
}

class _AstCounter {
  int count = 0;
  bool truncated = false;
}
