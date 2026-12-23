import '../contracts/contract_version.dart';
import 'core_reader_models.dart';

/// Converts the raw C++ core bridge envelope into separated answer forms:
/// `raw`, `canonical`, `simplified`, `equivalent` and `numerical`, while
/// preserving solution sets, parametric/piecewise answers and domain notes.
class CoreResultNormalizer {
  const CoreResultNormalizer();

  static CoreReadResult normalize(Map<String, dynamic> envelope) {
    final version = readAssistantContractVersion(envelope);
    checkAssistantContractVersion(version);
    final raw = _map(envelope['raw_result']) ?? const <String, dynamic>{};
    final ok = envelope['ok'] == true;
    final backend = readJsonString(envelope['backend']);
    final status = readJsonString(
      envelope['status'],
      fallback: ok ? 'OK' : 'CORE_ERROR',
    );
    final input = readJsonString(envelope['input']);
    final parsedExpression = readJsonString(envelope['parsed_expression']);
    final rawText = _rawText(raw, backend);
    final canonicalRaw = readJsonString(envelope['canonical_result']);
    final simplifiedRaw = readJsonString(envelope['simplified_result']);
    final numerical = CoreNumericalForm.fromJson(envelope['numerical']);

    final solutionSet = _solutionSetFrom(raw);
    final parametric = CoreParametricForm(
      parameter: readJsonString(raw['param_name'], fallback: 'p'),
      x: _plain(raw['param_x']),
      y: _plain(raw['param_y']),
      singular: raw['param_singular'] == true,
    );
    final piecewiseBranches = _piecewiseBranches(raw);
    final solutionText = readJsonString(raw['solution_set']);
    final parsedSetText = _parseSetText(solutionText);
    final isInterval = _looksLikeInterval(solutionText);
    final rawTextIntervals = _looksLikeInterval(rawText);
    final ast = _map(envelope['ast']);
    final astTruncated =
        envelope['ast_truncated'] == true || ast?['truncated'] == true;

    CoreResultKind derivedKind;
    CoreSolutionSet resolvedSet = solutionSet;
    if (solutionSet.plain.isNotEmpty) {
      derivedKind = CoreResultKind.solutionSet;
    } else if (parsedSetText != null) {
      derivedKind = parsedSetText.isEmpty
          ? CoreResultKind.emptySet
          : CoreResultKind.solutionSet;
      resolvedSet = CoreSolutionSet(plain: parsedSetText, latex: parsedSetText);
    } else if (_isVoidSet(solutionText) || _isVoidSet(rawText)) {
      derivedKind = CoreResultKind.emptySet;
    } else if (parametric.isPresent) {
      derivedKind = CoreResultKind.parametric;
    } else if (piecewiseBranches.isNotEmpty || _looksPiecewise(raw, rawText)) {
      derivedKind = CoreResultKind.piecewise;
    } else if (isInterval || rawTextIntervals) {
      derivedKind = CoreResultKind.intervalSet;
    } else if (numerical.hasNumeric &&
        (canonicalRaw.isEmpty || raw['numeric_only'] == true)) {
      derivedKind = CoreResultKind.numerical;
    } else {
      derivedKind = CoreResultKind.expression;
    }
    if (!ok) derivedKind = CoreResultKind.error;

    String canonical;
    String simplified;
    switch (derivedKind) {
      case CoreResultKind.solutionSet:
        canonical = resolvedSet.canonical;
        simplified = resolvedSet.canonical;
        break;
      case CoreResultKind.emptySet:
        canonical = '{}';
        simplified = '{}';
        break;
      case CoreResultKind.parametric:
        canonical = parametric.canonical.isNotEmpty
            ? parametric.canonical
            : canonicalRaw;
        simplified = simplifiedRaw.isNotEmpty ? simplifiedRaw : canonical;
        break;
      default:
        canonical = canonicalRaw.isNotEmpty ? canonicalRaw : rawText;
        simplified = simplifiedRaw.isNotEmpty ? simplifiedRaw : canonical;
        break;
    }

    final equivalent = <String>[];
    void addForm(String value) {
      final text = value.trim();
      if (text.isNotEmpty && !equivalent.contains(text)) equivalent.add(text);
    }

    if (envelope['equivalent_forms'] is List) {
      for (final item in envelope['equivalent_forms'] as List) {
        if (item is String) addForm(item);
      }
    }
    for (final entry in resolvedSet.plain) {
      addForm(entry);
    }
    if (derivedKind == CoreResultKind.parametric) {
      addForm(parametric.canonical);
    }
    addForm(rawText);
    addForm(canonicalRaw);
    addForm(simplifiedRaw);

    final domainJson = _map(envelope['domain']) ?? const <String, dynamic>{};
    final assumptions = _stringList([
      ..._list(envelope['assumptions']),
      ..._list(domainJson['assumptions']),
      ..._list(raw['assumptions']),
    ]);
    final warnings = _stringList([
      ..._list(envelope['warnings']),
      ..._list(domainJson['warnings']),
      ..._list(raw['warnings']),
    ]);
    final restrictions = _stringList([
      if (raw['domain'] is String) raw['domain'],
      ..._list(raw['domain_restrictions']),
      ..._list(domainJson['restrictions']),
    ]);

    final diagnostics = <CoreDiagnostic>[];
    if (envelope['diagnostics'] is List) {
      for (final item in envelope['diagnostics'] as List) {
        final diagnostic = CoreDiagnostic.fromJson(item);
        if (diagnostic.text.isNotEmpty) diagnostics.add(diagnostic);
      }
    }
    final errorCode = readJsonString(envelope['error_code']);
    final error = readJsonString(envelope['error']);
    if (diagnostics.isEmpty && (errorCode.isNotEmpty || error.isNotEmpty)) {
      diagnostics.add(CoreDiagnostic(code: errorCode, message: error));
    }

    return CoreReadResult(
      version: version,
      envelope: Map<String, dynamic>.from(envelope),
      rawResult: raw,
      backend: backend,
      status: status,
      ok: ok,
      verified: envelope['verified'] == true,
      input: input,
      parsedExpression: parsedExpression,
      rawText: rawText,
      canonical: canonical,
      simplified: simplified,
      equivalentForms: List.unmodifiable(equivalent),
      numerical: numerical,
      kind: derivedKind,
      solutionSet: resolvedSet,
      parametric: parametric,
      piecewiseBranches: List.unmodifiable(piecewiseBranches),
      domain: CoreDomainInfo(
        assumptions: List.unmodifiable(assumptions),
        warnings: List.unmodifiable(warnings),
        restrictions: List.unmodifiable(restrictions),
      ),
      diagnostics: List.unmodifiable(diagnostics),
      category: readJsonString(envelope['category']),
      typeId: readJsonString(envelope['type_id']),
      method: readJsonString(envelope['method']),
      steps: _steps(envelope['steps']),
      ast: ast,
      astTruncated: astTruncated,
      errorCode: errorCode,
      error: error,
    );
  }

  static Map<String, dynamic>? _map(Object? value) {
    if (value is Map) return Map<String, dynamic>.from(value);
    return null;
  }

  static List<Object?> _list(Object? value) =>
      value is List ? value : const <Object?>[];

  static String _plain(Object? value) {
    if (value is String) return value.trim();
    if (value is Map) {
      final map = Map<String, dynamic>.from(value);
      for (final key in const ['plain', 'value', 'name', 'text']) {
        final v = map[key];
        if (v is String && v.trim().isNotEmpty) return v.trim();
      }
    }
    return '';
  }

  static String _rawText(Map<String, dynamic> raw, String backend) {
    if (backend == 'ode') {
      for (final key in const ['solution', 'explicit_y', 'normalized']) {
        final text = _plain(raw[key]);
        if (text.isNotEmpty) return text;
      }
      return readJsonString(raw['result_expr']).trim();
    }
    final result = readJsonString(raw['result_expr']).trim();
    if (result.isNotEmpty) return result;
    return readJsonString(raw['solution_set']).trim();
  }

  static CoreSolutionSet _solutionSetFrom(Map<String, dynamic> raw) {
    final plain = _stringList(raw['finite_solutions']);
    final latex = _stringList(raw['finite_solutions_latex']);
    if (plain.isEmpty) return const CoreSolutionSet();
    return CoreSolutionSet(
      plain: plain,
      latex: latex.length == plain.length ? latex : plain,
    );
  }

  static List<CoreReadStep> _steps(Object? value) {
    if (value is! List) return const [];
    return List.unmodifiable([
      for (final item in value)
        if (item is Map) CoreReadStep.fromJson(Map<String, dynamic>.from(item)),
    ]);
  }

  static List<String> _stringList(Object? values) {
    final out = <String>[];
    void add(Object? item) {
      if (item is String) {
        final text = item.trim();
        if (text.isNotEmpty && !out.contains(text)) out.add(text);
      } else if (item is Map) {
        final code = readJsonString(item['code']);
        final message = readJsonString(item['message']);
        final text = [
          if (code.isNotEmpty) code,
          if (message.isNotEmpty) message,
        ].join(': ').trim();
        if (text.isNotEmpty && !out.contains(text)) out.add(text);
      }
    }

    for (final value in _list(values)) {
      if (value is List) {
        for (final item in value) {
          add(item);
        }
      } else {
        add(value);
      }
    }
    return out;
  }

  static bool _isVoidSet(String text) {
    final t = text.trim();
    return t == r'\varnothing' || t == '{}' || t == r'\{\}';
  }

  static List<String>? _parseSetText(String text) {
    final t = text.trim();
    if (t.isEmpty) return null;
    String inner;
    if (t.startsWith(r'\{') && t.endsWith(r'\}')) {
      inner = t.substring(2, t.length - 2);
    } else if (t.startsWith('{') && t.endsWith('}')) {
      inner = t.substring(1, t.length - 1);
    } else {
      return null;
    }
    if (inner.trim().isEmpty) return [];
    final parts = <String>[];
    var depth = 0;
    var start = 0;
    for (var i = 0; i < inner.length; i++) {
      final char = inner[i];
      if (char == '(' || char == '[') depth++;
      if (char == ')' || char == ']') depth--;
      if (char == ',' && depth == 0) {
        parts.add(inner.substring(start, i).trim());
        start = i + 1;
      }
    }
    parts.add(inner.substring(start).trim());
    return [
      for (final part in parts)
        part
            .replaceAll(r'\,', ',')
            .replaceAll(r'\ ', ' ')
            .replaceAll(r'\!', '')
            .trim(),
    ].where((part) => part.isNotEmpty).toList(growable: false);
  }

  static bool _looksLikeInterval(String text) {
    final t = text.trim();
    if (t.isEmpty) return false;
    final hasBounds =
        (t.startsWith('(') || t.startsWith('[')) &&
        (t.endsWith(')') || t.endsWith(']'));
    return hasBounds &&
        (t.contains(',') || t.contains(r'\infty') || t.contains('cup'));
  }

  static List<String> _piecewiseBranches(Map<String, dynamic> raw) {
    final branches = <String>[];
    void add(Object? value) {
      if (value is String && value.trim().isNotEmpty) {
        if (!branches.contains(value.trim())) branches.add(value.trim());
      } else if (value is Map) {
        final map = Map<String, dynamic>.from(value);
        var valueText = '';
        for (final key in const ['value', 'expr', 'plain']) {
          valueText = _plain(map[key]);
          if (valueText.isNotEmpty) break;
        }
        final text = [
          valueText,
          readJsonString(map['condition']),
        ].where((part) => part.isNotEmpty).join(' if ');
        if (text.isNotEmpty && !branches.contains(text)) branches.add(text);
      } else if (value is List) {
        for (final item in value) {
          add(item);
        }
      }
    }

    add(raw['piecewise']);
    add(raw['branches']);
    add(raw['family_branches']);
    add(raw['functions']);
    return branches;
  }

  static bool _looksPiecewise(Map<String, dynamic> raw, String rawText) {
    if (raw.containsKey('piecewise') || raw.containsKey('branches')) {
      return true;
    }
    final lower = rawText.toLowerCase();
    return lower.contains('piecewise') || lower.contains('otherwise');
  }
}
