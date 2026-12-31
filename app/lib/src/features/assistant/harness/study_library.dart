import 'dart:convert';
import 'dart:io';

import 'package:flutter/services.dart';

import '../../study/study_site.dart';

/// One searchable article from the hosted study library.
///
/// The site is a single React build; its article data sits in the HTML as
/// `window.STUDY_DATA={...}`.  We read that data instead of the rendered DOM so
/// the assistant sees the full theory text, formulas and pitfalls without
/// touching a WebView.
class StudyArticle {
  const StudyArticle({
    required this.id,
    required this.section,
    required this.group,
    required this.title,
    required this.subtitle,
    required this.shortAnswer,
    required this.shortMath,
    required this.keyIdeas,
    required this.theory,
    required this.pitfalls,
    required this.searchText,
    this.order = 0,
  });

  final String id;
  final String section;
  final String group;
  final String title;
  final String subtitle;
  final String shortAnswer;
  final String shortMath;
  final List<String> keyIdeas;
  final List<String> theory;
  final List<String> pitfalls;
  final String searchText;
  final int order;

  Set<String> get titleTokens =>
      StudyConcepts.tokenSet(title).map(StudyConcepts.stem).toSet();
  Set<String> get subtitleTokens =>
      StudyConcepts.tokenSet(subtitle).map(StudyConcepts.stem).toSet();
  Set<String> get coreTokens =>
      StudyConcepts.tokenSet('$shortAnswer $shortMath ${keyIdeas.join(' ')}')
          .map(StudyConcepts.stem)
          .toSet();
  Set<String> get bodyTokens => StudyConcepts.tokenSet(
    '$searchText ${theory.join(' ')} ${pitfalls.join(' ')}',
  ).map(StudyConcepts.stem).toSet();
}

/// A scored library hit with the excerpt the model should ground its answer in.
class StudyMatch {
  const StudyMatch({
    required this.article,
    required this.query,
    required this.score,
    required this.matchedTerms,
  });

  final StudyArticle article;
  final String query;
  final double score;
  final List<String> matchedTerms;

  String get excerpt => _buildExcerpt();

  String _buildExcerpt({int maxChars = 1900}) {
    final buffer = StringBuffer()..writeln('Title: ${article.title}');
    buffer.writeln('Section: ${article.section}');
    if (article.subtitle.trim().isNotEmpty) {
      buffer.writeln('Subtitle: ${article.subtitle.trim()}');
    }
    if (article.shortAnswer.trim().isNotEmpty) {
      buffer.writeln(
        StudyConcepts.clip('Short answer: ${article.shortAnswer}', 760),
      );
    }
    if (article.shortMath.trim().isNotEmpty) {
      buffer.writeln(
        StudyConcepts.clip('Key formula: ${article.shortMath}', 240),
      );
    }

    final terms = matchedTerms.toSet();
    int overlap(String text) =>
        StudyConcepts.tokenSet(text)
            .map(StudyConcepts.stem)
            .where(terms.contains)
            .length;

    final ideas = [...article.keyIdeas]
      ..sort((a, b) => overlap(b).compareTo(overlap(a)));
    for (final idea in ideas.take(2)) {
      final clipped = StudyConcepts.clip(idea, 230);
      if (buffer.length + clipped.length + 16 > maxChars) break;
      buffer.writeln('Key idea: $clipped');
    }

    final paragraphs = [...article.theory]
      ..sort((a, b) => overlap(b).compareTo(overlap(a)));
    for (final paragraph in paragraphs) {
      if (paragraph.trim().isEmpty) continue;
      final clipped = StudyConcepts.clip(paragraph, 520);
      if (buffer.length + clipped.length + 20 > maxChars) break;
      buffer.writeln('Explanation: $clipped');
    }

    final pitfalls = [...article.pitfalls]
      ..sort((a, b) => overlap(b).compareTo(overlap(a)));
    if (pitfalls.isNotEmpty) {
      final clipped = StudyConcepts.clip(pitfalls.first, 260);
      if (buffer.length + clipped.length + 16 <= maxChars) {
        buffer.writeln('Common pitfall: $clipped');
      }
    }
    return buffer.toString().trim();
  }
}

/// Searchable index over the articles hosted at
/// `https://amirx011.github.io/infinit-study/`.
class StudyLibrary {
  StudyLibrary(Iterable<StudyArticle> articles)
    : articles = List.unmodifiable(articles),
      _indexed = [
        for (final article in articles)
          _IndexedArticle(
            article,
            title: article.titleTokens,
            subtitle: article.subtitleTokens,
            core: article.coreTokens,
            body: article.bodyTokens,
          ),
      ];

  factory StudyLibrary.empty() => StudyLibrary(const []);

  /// Builds an index from a decoded `window.STUDY_DATA` object.
  factory StudyLibrary.fromStudyData(Map<String, dynamic> data) {
    final raw = data['articles'];
    if (raw is! List) return StudyLibrary.empty();
    final articles = <StudyArticle>[];
    var order = 0;
    for (final entry in raw) {
      if (entry is! Map) continue;
      final map = Map<String, dynamic>.from(entry);
      final id = (map['id'] ?? '').toString().trim();
      if (id.isEmpty) continue;
      final examples = map['examples'] is List
          ? (map['examples'] as List)
                .map((item) {
                  if (item is! Map) return '';
                  return [
                    _blocksText(item['problem']),
                    _blocksText(item['answer']),
                    _blocksText(item['steps']),
                  ].join(' ');
                })
                .join(' ')
          : '';
      articles.add(
        StudyArticle(
          id: id,
          section: (map['section'] ?? '').toString(),
          group: (map['group'] ?? '').toString(),
          title: (map['title'] ?? '').toString().trim(),
          subtitle: (map['subtitle'] ?? '').toString().trim(),
          shortAnswer: _blocksText(map['shortAnswer']),
          shortMath: _shortMath(map['shortMath']),
          keyIdeas: _blockParagraphs(map['keyIdeas']),
          theory: _blockParagraphs(map['theory']),
          pitfalls: _blockParagraphs(map['pitfalls']),
          searchText: '${map['search'] ?? ''} $examples',
          order: order++,
        ),
      );
    }
    return StudyLibrary(articles);
  }

  static final Uri siteUri = StudySiteLauncher.baseUri;
  static StudyLibrary? _cached;
  static Future<StudyLibrary>? _loading;

  /// Loads and caches the hosted library. A network failure, placeholder or
  /// malformed page yields an empty index instead of throwing into a turn.
  ///
  /// Passing [fetch] bypasses the cache and is intended for tests.
  static Future<StudyLibrary> load({
    Future<String> Function(Uri uri)? fetch,
  }) {
    if (fetch != null) return _load(fetch: fetch);
    final cached = _cached;
    if (cached != null) return Future.value(cached);
    final pending = _loading;
    if (pending != null) return pending;
    final future = _load()
        .then((library) {
          // Only a successful non-empty load is cached, so an offline start
          // does not pin an empty index for the rest of the session.
          if (library.articles.isNotEmpty) _cached = library;
          return library;
        })
        .whenComplete(() {
          _loading = null;
        });
    _loading = future;
    return future;
  }

  /// Clears the memoized hosted payload (used by tests).
  static void clearCacheForTesting() {
    _cached = null;
    _loading = null;
  }

  static Future<StudyLibrary> _load({
    Future<String> Function(Uri uri)? fetch,
  }) async {
    await StudyConcepts.load();
    try {
      final html = await (fetch ?? _fetchHtml)(siteUri);
      final data = extractStudyData(html);
      if (data == null) return StudyLibrary.empty();
      return StudyLibrary.fromStudyData(data);
    } catch (_) {
      return StudyLibrary.empty();
    }
  }

  static Future<String> _fetchHtml(Uri uri) async {
    final client = HttpClient()
      ..connectionTimeout = const Duration(seconds: 10);
    try {
      final request = await client.getUrl(uri);
      request.headers.set(HttpHeaders.acceptHeader, 'text/html');
      final response = await request.close();
      if (response.statusCode != HttpStatus.ok) {
        throw HttpException('unexpected HTTP status ${response.statusCode}');
      }
      return await response.transform(utf8.decoder).join();
    } finally {
      client.close(force: true);
    }
  }

  /// Extracts `window.STUDY_DATA` from the hosted HTML, or null when the
  /// article payload is absent.
  static Map<String, dynamic>? extractStudyData(String html) {
    const marker = 'window.STUDY_DATA=';
    final start = html.indexOf(marker);
    if (start < 0) return null;
    final begin = html.indexOf('{', start + marker.length);
    if (begin < 0) return null;
    var depth = 0;
    var inString = false;
    var escaped = false;
    for (var i = begin; i < html.length; i++) {
      final code = html.codeUnitAt(i);
      if (inString) {
        if (escaped) {
          escaped = false;
        } else if (code == 0x5c) {
          escaped = true;
        } else if (code == 0x22) {
          inString = false;
        }
        continue;
      }
      if (code == 0x22) {
        inString = true;
      } else if (code == 0x7b) {
        depth++;
      } else if (code == 0x7d) {
        depth--;
        if (depth == 0) {
          final decoded = jsonDecode(html.substring(begin, i + 1));
          return decoded is Map ? Map<String, dynamic>.from(decoded) : null;
        }
      }
    }
    return null;
  }

  final List<StudyArticle> articles;
  final List<_IndexedArticle> _indexed;

  /// Finds the best matching article for a natural-language question.
  /// Returns null when no article matches strongly enough, so a question the
  /// library does not cover falls back to the model's own knowledge.
  StudyMatch? search(String query) {
    final terms = StudyConcepts.expandQuery(query);
    if (terms.isEmpty) return null;
    final distinct = terms.toSet().toList();
    StudyMatch? best;
    for (final entry in _indexed) {
      var score = 0.0;
      var strong = 0;
      var matched = 0;
      final matchedTerms = <String>[];
      for (final term in distinct) {
        if (entry.title.contains(term)) {
          score += 8;
          strong++;
          matched++;
          matchedTerms.add(term);
        } else if (entry.subtitle.contains(term)) {
          score += 4;
          strong++;
          matched++;
          matchedTerms.add(term);
        } else if (entry.core.contains(term)) {
          score += 3;
          strong++;
          matched++;
          matchedTerms.add(term);
        } else if (entry.body.contains(term)) {
          score += 1;
          matched++;
          matchedTerms.add(term);
        }
      }
      if (strong == 0 && matched < 2) continue;
      if (score < 4) continue;
      final coverage = matched / distinct.length;
      final finalScore = score * (0.5 + 0.5 * coverage);
      if (best == null ||
          finalScore > best.score ||
          (finalScore == best.score &&
              entry.article.order < best.article.order)) {
        best = StudyMatch(
          article: entry.article,
          query: query,
          score: finalScore,
          matchedTerms: matchedTerms,
        );
      }
    }
    return best;
  }

  static String _blocksText(Object? value) {
    final blocks = <String>[];
    void visit(Object? node) {
      if (node is List) {
        for (final item in node) {
          visit(item);
        }
      } else if (node is Map) {
        final type = (node['type'] ?? '').toString();
        if (type == 'text') {
          final text = (node['text'] ?? '').toString();
          if (text.isNotEmpty) blocks.add(text);
        } else if (type == 'math') {
          final tex = _mathTex(node['html']);
          if (tex.isNotEmpty) blocks.add('\$$tex\$');
        }
      } else if (node is String && node.isNotEmpty) {
        blocks.add(node);
      }
    }

    visit(value);
    return blocks
        .join(' ')
        .replaceAll(RegExp(r'\s+'), ' ')
        .replaceAll(' \$', ' \$')
        .trim();
  }

  static List<String> _blockParagraphs(Object? value) {
    if (value is! List) return const [];
    final result = <String>[];
    for (final item in value) {
      final text = _blocksText(item).trim();
      if (text.isNotEmpty) result.add(text);
    }
    return result;
  }

  static String _shortMath(Object? value) {
    if (value is! Map) return '';
    final pretty = (value['pretty'] ?? value['plain'] ?? '').toString().trim();
    return pretty;
  }

  static final _texAnnotation = RegExp(
    r'<annotation encoding="application/x-tex">(.*?)</annotation>',
    dotAll: true,
  );
  static final _tags = RegExp(r'<[^>]+>');

  static String _mathTex(Object? html) {
    final raw = (html ?? '').toString();
    final match = _texAnnotation.firstMatch(raw);
    if (match != null) {
      return _decodeEntities(match.group(1) ?? '').trim();
    }
    return _decodeEntities(raw.replaceAll(_tags, '')).trim();
  }

  static String _decodeEntities(String text) => text
      .replaceAll('&lt;', '<')
      .replaceAll('&gt;', '>')
      .replaceAll('&amp;', '&')
      .replaceAll('&quot;', '"')
      .replaceAll('&#39;', "'");
}

class _IndexedArticle {
  const _IndexedArticle(
    this.article, {
    required this.title,
    required this.subtitle,
    required this.core,
    required this.body,
  });

  final StudyArticle article;
  final Set<String> title;
  final Set<String> subtitle;
  final Set<String> core;
  final Set<String> body;
}

/// Deterministic glossary and tokenizer shared by retrieval and the router.
///
/// The library is English while readers ask in Persian, so common mathematical
/// phrases are normalised to their English concept words before scoring.
class StudyConcepts {
  const StudyConcepts._();

  static const assetPath = 'assets/assistant/study_i18n_terms.json';

  /// English concept words always work; the Persian glossary is language data
  /// loaded from [assetPath] so no Persian prose lives in Dart sources.
  static const _englishStopwords = <String>{
    'a',
    'an',
    'the',
    'is',
    'are',
    'was',
    'were',
    'be',
    'been',
    'being',
    'am',
    'do',
    'does',
    'did',
    'what',
    'which',
    'who',
    'whom',
    'whose',
    'when',
    'where',
    'why',
    'how',
    'explain',
    'describe',
    'define',
    'definition',
    'meaning',
    'mean',
    'means',
    'tell',
    'about',
    'can',
    'could',
    'would',
    'should',
    'please',
    'me',
    'my',
    'i',
    'we',
    'you',
    'your',
    'it',
    'its',
    'this',
    'that',
    'these',
    'those',
    'of',
    'to',
    'in',
    'on',
    'at',
    'for',
    'from',
    'by',
    'with',
    'and',
    'or',
    'but',
    'as',
    'if',
    'then',
    'than',
    'so',
    'not',
    'no',
    'yes',
    'there',
    'here',
    'some',
    'any',
    'all',
    'more',
    'most',
    'difference',
    'between',
    'vs',
    'versus',
    'give',
    'show',
    'use',
    'using',
    'work',
    'works',
  };

  static const _englishRawAliases = <String, String>{
    'vector': 'vector space linear',
    'vector space': 'vector space linear',
    'matrix': 'matrix linear algebra',
    'determinant': 'determinant',
    'derivative': 'derivative',
    'integral': 'integral',
    'laplace transform': 'laplace transform',
    'laplace': 'laplace transform',
    'probability': 'probability',
    'eigenvalue': 'eigenvalue spectral',
    'eigenvector': 'eigenvector spectral',
    'differential equation': 'differential equation',
    'differential equations': 'differential equation',
    'linear algebra': 'linear algebra',
    'series': 'series convergence',
    'limit': 'limit',
    'continuity': 'continuity',
    'fourier': 'fourier series',
    'markov chain': 'markov chains',
    'regression': 'regression',
    'variance': 'variance describing',
    'hypothesis test': 'testing hypothesis',
    'confidence interval': 'confidence interval estimating',
    'basis': 'basis',
    'group': 'group',
    'graph': 'graph',
    'triangle': 'triangle euclidean',
    'circle': 'circle euclidean',
  };

  static Future<void>? _loading;
  static Map<String, String> _persianRawAliases = const {};
  static Set<String> _persianStopwords = const {};
  static List<_ConceptAlias>? _cachedAliases;
  static Set<String>? _cachedStopwords;

  /// Loads the Persian glossary once.  Missing or malformed assets keep the
  /// English aliases working instead of breaking chat routing.
  static Future<void> load({AssetBundle? bundle}) {
    if (_cachedAliases != null) return Future.value();
    return _loading ??= _readGlossary(bundle ?? rootBundle)
        .whenComplete(() => _loading = null);
  }

  static Future<void> _readGlossary(AssetBundle bundle) async {
    try {
      final decoded = jsonDecode(await bundle.loadString(assetPath));
      if (decoded is Map) {
        final aliases = decoded['aliases'];
        if (aliases is Map) {
          _persianRawAliases = {
            for (final entry in aliases.entries)
              '${entry.key}': '${entry.value}',
          };
        }
        final stopwords = decoded['stopwords'];
        if (stopwords is List) {
          _persianStopwords = {for (final word in stopwords) '$word'};
        }
      }
    } catch (_) {
      // Keep the English aliases working if the asset is missing.
    }
    _cachedAliases = _buildAliases();
    _cachedStopwords = {..._englishStopwords, ..._persianStopwords};
  }

  static List<_ConceptAlias> get _aliases => _cachedAliases ??= _buildAliases();

  static Set<String> get _stopwords =>
      _cachedStopwords ??= {..._englishStopwords, ..._persianStopwords};

  static List<_ConceptAlias> _buildAliases() {
    final aliases = <_ConceptAlias>[];
    final raw = <String, String>{..._englishRawAliases, ..._persianRawAliases};
    for (final entry in raw.entries) {
      final phrase = _tokenize(_normalize(entry.key));
      if (phrase.isEmpty) continue;
      final expansion = _tokenize(_normalize(entry.value));
      if (expansion.isEmpty) continue;
      aliases.add(
        _ConceptAlias(tokens: phrase, expansion: expansion.map(stem).toList()),
      );
    }
    aliases.sort((a, b) {
      final byLength = b.tokens.length.compareTo(a.tokens.length);
      if (byLength != 0) return byLength;
      return b.tokens.join(' ').length.compareTo(a.tokens.join(' ').length);
    });
    return aliases;
  }

  /// True when the text names a mathematical concept the glossary knows.
  static bool mentionsConcept(String text) {
    final tokens = _tokenize(_normalize(text));
    if (tokens.isEmpty) return false;
    for (final alias in _aliases) {
      if (_containsSequence(tokens, alias.tokens)) return true;
    }
    return false;
  }

  /// Expands a natural-language query into English concept tokens.
  static List<String> expandQuery(String query) {
    final tokens = _tokenize(_normalize(query));
    if (tokens.isEmpty) return const [];
    final consumed = List<bool>.filled(tokens.length, false);
    final expanded = <String>[];
    for (final alias in _aliases) {
      final len = alias.tokens.length;
      var i = 0;
      while (i + len <= tokens.length) {
        var match = true;
        for (var j = 0; j < len; j++) {
          if (tokens[i + j] != alias.tokens[j]) {
            match = false;
            break;
          }
        }
        if (match) {
          expanded.addAll(alias.expansion);
          for (var j = 0; j < len; j++) {
            consumed[i + j] = true;
          }
          i += len;
        } else {
          i++;
        }
      }
    }
    for (var i = 0; i < tokens.length; i++) {
      if (consumed[i]) continue;
      final token = tokens[i];
      if (_stopwords.contains(token)) continue;
      final stemmed = stem(token);
      if (stemmed.length < 2 || _stopwords.contains(stemmed)) continue;
      expanded.add(stemmed);
    }
    return expanded;
  }

  static bool _containsSequence(List<String> haystack, List<String> needle) {
    if (needle.isEmpty || needle.length > haystack.length) return false;
    for (var i = 0; i + needle.length <= haystack.length; i++) {
      var match = true;
      for (var j = 0; j < needle.length; j++) {
        if (haystack[i + j] != needle[j]) {
          match = false;
          break;
        }
      }
      if (match) return true;
    }
    return false;
  }

  static String _normalize(String input) => input
      .toLowerCase()
      .replaceAll(RegExp('[\u064B-\u065F\u0670\u0640]'), '')
      .replaceAll('\u064a', '\u06cc')
      .replaceAll('\u0649', '\u06cc')
      .replaceAll('\u0643', '\u06a9')
      .replaceAll('\u0629', '\u0647')
      .replaceAll('\u0623', '\u0627')
      .replaceAll('\u0625', '\u0627')
      .replaceAll('\u0622', '\u0627')
      .replaceAll('\u0624', '\u0648')
      .replaceAll('\u200c', ' ')
      .replaceAll('\u200e', ' ')
      .replaceAll('\u200f', ' ');

  static List<String> _tokenize(String text) => [
    for (final match in RegExp(r'[a-z0-9\u0600-\u06FF]+').allMatches(text))
      match.group(0)!,
  ];

  static Set<String> tokenSet(String text) =>
      _tokenize(_normalize(text)).toSet();

  static String clip(String text, int max) {
    final trimmed = text.replaceAll(RegExp(r'\s+'), ' ').trim();
    if (trimmed.length <= max) return trimmed;
    return '${trimmed.substring(0, max - 1).trimRight()}…';
  }

  static const _irregular = <String, String>{
    'matrices': 'matrix',
    'indices': 'index',
    'vertices': 'vertex',
    'bases': 'basis',
    'axes': 'axis',
    'analyses': 'analysis',
    'hypotheses': 'hypothesis',
    'formulae': 'formula',
  };

  static String stem(String token) {
    final irregular = _irregular[token];
    if (irregular != null) return irregular;
    if (token.length <= 3) return token;
    if (token.endsWith('ies') && token.length > 4) {
      return '${token.substring(0, token.length - 3)}y';
    }
    if (token.endsWith('es') &&
        (token.endsWith('ses') ||
            token.endsWith('xes') ||
            token.endsWith('zes') ||
            token.endsWith('ches') ||
            token.endsWith('shes'))) {
      return token.substring(0, token.length - 2);
    }
    if (token.endsWith('s') &&
        !token.endsWith('ss') &&
        !token.endsWith('us') &&
        token.length > 3) {
      return token.substring(0, token.length - 1);
    }
    return token;
  }
}

class _ConceptAlias {
  const _ConceptAlias({required this.tokens, required this.expansion});

  final List<String> tokens;
  final List<String> expansion;
}
