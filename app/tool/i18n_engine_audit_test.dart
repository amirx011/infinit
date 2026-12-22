import 'dart:convert';
import 'dart:io';

import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/shared/i18n/catalog.dart';
import 'package:infinit/src/shared/models/models.dart';
import 'package:infinit/src/engine/native_engine.dart';
import 'package:infinit/src/shared/catalog/topic_catalog.dart';

/// Runs the whole engine corpus in English and Persian and checks that the
/// answer is the same while the language around it changes.
///
/// Writes `reports/i18n_engine.json` and prints a summary.  Run it from `app/`:
///
///     flutter test tool/i18n_engine_audit_test.dart
void main() {
  TestWidgetsFlutterBinding.ensureInitialized();

  setUpAll(() async => I18n.instance = await I18n.load());

  test('every module answers the same in English and Persian', () {
    final engine = NativeEngine.instance;
    final cases = <String, Map<String, dynamic>>{};

    // 1. The labelled ODE corpus.
    final corpus = jsonDecode(
      File('../testdata/corpus.json').readAsStringSync(),
    ) as List<dynamic>;
    for (final entry in corpus.cast<Map<String, dynamic>>()) {
      final input = entry['input'] as String;
      cases['ode: $input'] = {
        'mode': 'ode',
        'input': input,
        'x': 'x',
        'y': 'y',
      };
    }

    // 2. Every curriculum topic at its default field values.
    for (final spec in kTopicCatalog.values) {
      final params = <String, dynamic>{
        for (final field in spec.fields) field.key: field.initial,
      };
      cases['topic ${spec.backendId}'] = {
        'mode': 'topic',
        'topic': spec.backendId,
        ...params,
      };
    }

    // 3. Every readable `key = value` example of every topic.
    for (final spec in kTopicCatalog.values) {
      final keys = spec.fields.map((field) => field.key).toSet();
      for (final example in spec.examples) {
        final parsed = _parseExample(example, keys);
        if (parsed == null) continue;
        final params = <String, dynamic>{
          for (final field in spec.fields) field.key: field.initial,
          ...parsed,
        };
        cases['topic ${spec.backendId}: $example'] = {
          'mode': 'topic',
          'topic': spec.backendId,
          ...params,
        };
      }
    }

    // 4. One representative request for every non-topic calculus mode.
    cases.addAll(_modeCases());

    final results = <String, dynamic>{};
    final failures = <String>[];
    final missingKeys = <String, Set<String>>{};
    var compared = 0;

    for (final entry in cases.entries) {
      final base = Map<String, dynamic>.from(entry.value);
      final en = engine.solve({...base, 'lang': 'en'});
      final fa = engine.solve({...base, 'lang': 'fa'});
      compared++;

      void same(String field, Object? a, Object? b) {
        if ('$a' != '$b') {
          failures.add('${entry.key}: $field differs: en="$a" fa="$b"');
        }
      }

      same('ok', en.ok, fa.ok);
      same('method', en.method, fa.method);
      same('solution', en.solution?.plain, fa.solution?.plain);
      same('steps', en.steps.length, fa.steps.length);
      same('error_code', _code(en), _code(fa));

      // Error text must be in the requested language, never mixed.
      if (en.error.isNotEmpty && _hasPersianLetters(en.error)) {
        failures.add(
          '${entry.key}: English error contains Persian: ${en.error}',
        );
      }
      if (fa.error.isNotEmpty &&
          _hasProse(fa.error) &&
          !_hasPersianLetters(fa.error)) {
        failures.add('${entry.key}: Persian error is English: ${fa.error}');
      }

      // Step and check keys must resolve in Persian, and the resolved sentence
      // must be Persian whenever the English one is prose.
      for (final step in en.steps) {
        for (final key in [step.titleKey, step.noteKey]) {
          if (key.isEmpty) continue;
          final english = I18n.instance.value('en', key);
          final persian = I18n.instance.value('fa', key);
          if (persian == null) {
            missingKeys.putIfAbsent(key, () => <String>{}).add(entry.key);
          } else if (english != null &&
              _hasProse(english) &&
              !_hasPersianLetters(persian)) {
            missingKeys.putIfAbsent(key, () => <String>{}).add(entry.key);
          }
        }
      }

      results[entry.key] = {
        'ok': en.ok,
        'method': en.method,
        'solution': en.solution?.plain,
        'steps': en.steps.length,
        'error': en.error,
      };
    }

    for (final entry in missingKeys.entries) {
      failures.add(
        'fa.json has no Persian sentence for ${entry.key} '
        '(used by ${entry.value.take(3).join(', ')})',
      );
    }

    final report = {
      'cases': compared,
      'pairs': compared * 2,
      'byKind': {
        'ode': cases.keys.where((key) => key.startsWith('ode: ')).length,
        'topic_default': cases.keys
            .where((key) => key.startsWith('topic ') && !key.contains(': '))
            .length,
        'topic_example': cases.keys
            .where((key) => key.startsWith('topic ') && key.contains(': '))
            .length,
        'mode': cases.keys
            .where(
              (key) => !key.startsWith('ode: ') && !key.startsWith('topic '),
            )
            .length,
      },
      'failures': failures,
      'results': results,
    };
    Directory('../reports').createSync(recursive: true);
    File('../reports/i18n_engine.json')
        .writeAsStringSync(const JsonEncoder.withIndent(' ').convert(report));

    stdout.writeln(
      'I18N ENGINE: $compared cases (${compared * 2} requests) in two '
      'languages, ${failures.length} finding(s)',
    );
    for (final failure in failures.take(40)) {
      stdout.writeln('  $failure');
    }
    expect(failures, isEmpty, reason: failures.join('\n'));
  });

  test('error and validation messages are localized', () {
    final engine = NativeEngine.instance;
    final cases = <String, Map<String, dynamic>>{
      'empty input': {'mode': 'ode', 'input': ''},
      'unclosed group': {'mode': 'ode', 'input': '(('},
      'missing right side': {'mode': 'ode', 'input': "y' = "},
      'trailing operator': {'mode': 'parse', 'input': 'x +'},
      'malformed latex': {'mode': 'latex', 'input': r'\frac{'},
      'unknown topic': {'mode': 'topic', 'topic': 'nope'},
      'matrix entry': {
        'mode': 'topic',
        'topic': 'linear_solve',
        'A': '1,2;x,4',
        'b': '1;2',
      },
      'bad interval': {
        'mode': 'integral',
        'input': '1/(x-2)',
        'x': 'x',
        'definite': true,
        'lower': ['a'],
        'upper': ['b'],
      },
      'bad derivative order': {
        'mode': 'derivative',
        'input': 'x^2',
        'x': 'x',
        'order': 99,
      },
    };

    final rows = <String, dynamic>{};
    final failures = <String>[];
    for (final entry in cases.entries) {
      final en = engine.solve({...entry.value, 'lang': 'en'});
      final fa = engine.solve({...entry.value, 'lang': 'fa'});
      rows[entry.key] = {
        'en_ok': en.ok,
        'fa_ok': fa.ok,
        'en_code': en.errorCode,
        'fa_code': fa.errorCode,
        'en_error': en.error,
        'fa_error': fa.error,
      };
      if (en.ok != fa.ok || en.errorCode != fa.errorCode) {
        failures.add(
          '${entry.key}: en=${en.ok}/${en.errorCode} '
          'fa=${fa.ok}/${fa.errorCode}',
        );
      }
      if (en.error.isNotEmpty && _hasPersianLetters(en.error)) {
        failures.add('${entry.key}: English error contains Persian');
      }
      // `latex` mode is the recognizer's internal converter: its diagnostic
      // goes to the alternatives sheet only as a failure code, so its raw
      // English text is not user-facing.
      if (en.errorCode != 'bad_latex' &&
          fa.error.isNotEmpty &&
          _hasProse(fa.error) &&
          !_hasPersianLetters(fa.error)) {
        failures.add('${entry.key}: Persian error is English: ${fa.error}');
      }
    }

    Directory('../reports').createSync(recursive: true);
    File('../reports/i18n_errors.json')
        .writeAsStringSync(const JsonEncoder.withIndent(' ').convert(rows));
    stdout.writeln(
      'I18N ERRORS: ${cases.length} invalid requests, '
      '${failures.length} finding(s)',
    );
    expect(failures, isEmpty, reason: failures.join('\n'));
  });
}

String _code(SolveResult result) => result.errorCode;

bool _hasPersianLetters(String text) =>
    RegExp(r'[\u0621-\u064A\u066E-\u06D3\u06FA-\u06FF\u200C]').hasMatch(text);

/// Four or more Latin letters in a row is prose, not a symbol or a variable.
/// Placeholders and `$...$` math are stripped first: `{var} → {point}` is a
/// template, not an English sentence.
bool _hasProse(String text) {
  final plain = text
      .replaceAll(RegExp(r'\$\$[\s\S]+?\$\$|\$[\s\S]+?\$'), ' ')
      .replaceAll(RegExp(r'\{[A-Za-z_][A-Za-z0-9_]*\}'), ' ');
  return RegExp(r'[A-Za-z]{4,}').hasMatch(plain);
}

/// Turns `k = 0.2, y₀ = 100` into `{k: 0.2, y0: 100}` when the keys are real
/// fields of the topic.  Examples that are prose or pictures return null.
Map<String, String>? _parseExample(String example, Set<String> keys) {
  final values = <String, String>{};
  final pattern = RegExp(r'([A-Za-z_][A-Za-z0-9_₀-₉]*)\s*=\s*([^,،;]+)');
  for (final match in pattern.allMatches(example)) {
    final key = _normalize(match.group(1)!);
    if (!keys.contains(key)) continue;
    final value = match.group(2)!.trim();
    if (value.isEmpty || value.contains('→')) continue;
    values[key] = value;
  }
  return values.isEmpty ? null : values;
}

String _normalize(String text) => text.replaceAllMapped(
  RegExp('[₀-₉]'),
  (match) => '${match[0]!.codeUnitAt(0) - 0x2080}',
);

Map<String, Map<String, dynamic>> _modeCases() => {
  'integral indefinite': {'mode': 'integral', 'input': 'x*e^x', 'x': 'x'},
  'integral definite': {
    'mode': 'integral',
    'input': 'sin(x)',
    'x': 'x',
    'definite': true,
    'lower': ['0'],
    'upper': ['pi'],
  },
  'integral 2d': {
    'mode': 'integral',
    'input': 'x*y',
    'x': 'x',
    'vars': ['x', 'y'],
    'dimension': 2,
  },
  'integral 3d': {
    'mode': 'integral',
    'input': 'x*y*z',
    'x': 'x',
    'vars': ['x', 'y', 'z'],
    'dimension': 3,
  },
  'derivative': {'mode': 'derivative', 'input': 'x^3 + sin(x)', 'x': 'x'},
  'derivative order 2': {
    'mode': 'derivative',
    'input': 'x^3 + sin(x)',
    'x': 'x',
    'order': 2,
  },
  'limit': {'mode': 'limit', 'input': 'sin(x)/x', 'x': 'x', 'point': '0'},
  'continuity': {'mode': 'continuity', 'input': '1/x', 'x': 'x', 'point': '0'},
  'wronskian': {
    'mode': 'wronskian',
    'functions': ['x', 'x^2'],
    'x': 'x',
  },
  'envelope': {
    'mode': 'envelope',
    'input': 'y = c*x + c^2',
    'c': 'c',
    'x': 'x',
    'y': 'y',
  },
  'orthogonal': {
    'mode': 'orthogonal',
    'input': 'y = c*x + c^2',
    'c': 'c',
    'orthogonal': true,
    'x': 'x',
    'y': 'y',
  },
  'oblique': {
    'mode': 'oblique',
    'input': 'y = c*x + c^2',
    'c': 'c',
    'angle': 45,
    'x': 'x',
    'y': 'y',
  },
  'behaviour': {
    'mode': 'behaviour',
    'input': 'x^3 - 3x',
    'x': 'x',
    'xmin': -3,
    'xmax': 3,
  },
  'tangent': {'mode': 'tangent', 'input': 'x^2', 'x': 'x', 'at': '1'},
  'optimize': {
    'mode': 'optimize',
    'input': 'x^2 - 4x',
    'x': 'x',
    'xmin': -5,
    'xmax': 5,
  },
  'related rates': {
    'mode': 'related_rates',
    'input': 'x^2 + y^2 = 25',
    'var': 'x',
    'rate_var': 'y',
    't': 't',
  },
  'mean value': {'mode': 'mvt', 'input': 'x^2', 'x': 'x', 'a': 0, 'b': 2},
  'cauchy': {
    'mode': 'cauchy',
    'input': 'x^2',
    'g': 'x^3',
    'x': 'x',
    'a': 1,
    'b': 2,
  },
  'lhopital': {
    'mode': 'lhopital',
    'input': 'sin(x)',
    'g': 'x',
    'x': 'x',
    'point': '0',
  },
  'taylor': {'mode': 'taylor', 'input': 'e^x', 'x': 'x', 'a': 0, 'order': 4},
  'integral apps area': {
    'mode': 'integral_apps',
    'kind': 'area',
    'input': 'x^2',
    'g': '0',
    'x': 'x',
    'a': 0,
    'b': 1,
    'axis': 'x',
  },
  'integral apps volume': {
    'mode': 'integral_apps',
    'kind': 'volume',
    'input': 'x^2',
    'g': '0',
    'x': 'x',
    'a': 0,
    'b': 1,
    'axis': 'x',
  },
  'integral apps arc': {
    'mode': 'integral_apps',
    'kind': 'arc_length',
    'input': 'x^2',
    'g': '',
    'x': 'x',
    'a': 0,
    'b': 1,
    'axis': 'x',
  },
  'partial': {
    'mode': 'partial',
    'input': 'x^2*y + y^3',
    'vars': 'x,y',
    'point': '1,2',
    'direction': '1,1',
  },
  'series': {'mode': 'series', 'input': '1/n^2', 'n': 'n', 'start': 1},
};
