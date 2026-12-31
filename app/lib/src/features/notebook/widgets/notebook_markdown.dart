// A small markdown reader for markdown cells.
//
// The notebook is offline and already ships a TeX renderer, so this widget
// covers the block forms a math notebook actually uses (headings, lists,
// quotes, fenced code, display math) and the inline forms that mix with
// formulas (bold, italic, code and `$...$`).  It is deliberately not a full
// CommonMark implementation.
import 'package:flutter/material.dart';
import 'package:flutter_math_fork/flutter_math.dart';

import '../../../shared/models/models.dart';
import '../../../shared/ui/theme.dart';
import '../../../shared/widgets/widgets.dart';
import '../../../shared/ui/design.dart';

class NotebookMarkdown extends StatelessWidget {
  const NotebookMarkdown(this.source, {super.key});

  final String source;

  @override
  Widget build(BuildContext context) {
    final blocks = _parse(source);
    if (blocks.isEmpty) return const SizedBox.shrink();
    return Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        for (final block in blocks) ...[
          _BlockView(block: block),
          if (block is! _Rule) const SizedBox(height: 8),
        ],
      ],
    );
  }
}

sealed class _Block {
  const _Block();
}

class _Heading extends _Block {
  const _Heading(this.level, this.text);

  final int level;
  final String text;
}

class _Paragraph extends _Block {
  const _Paragraph(this.text);

  final String text;
}

class _ListBlock extends _Block {
  const _ListBlock({required this.ordered, required this.items});

  final bool ordered;
  final List<String> items;
}

class _CodeBlock extends _Block {
  const _CodeBlock(this.text);

  final String text;
}

class _Quote extends _Block {
  const _Quote(this.text);

  final String text;
}

class _MathBlock extends _Block {
  const _MathBlock(this.tex);

  final String tex;
}

class _Rule extends _Block {
  const _Rule();
}

List<_Block> _parse(String source) {
  final lines = source.replaceAll('\r\n', '\n').split('\n');
  final blocks = <_Block>[];
  var i = 0;

  while (i < lines.length) {
    final line = lines[i];
    final trimmed = line.trim();
    if (trimmed.isEmpty) {
      i++;
      continue;
    }

    if (trimmed.startsWith(r'$$')) {
      final buffer = StringBuffer();
      var rest = trimmed.substring(2);
      if (rest.length >= 2 && rest.endsWith(r'$$')) {
        buffer.write(rest.substring(0, rest.length - 2));
        i++;
      } else {
        buffer.writeln(rest);
        i++;
        while (i < lines.length && !lines[i].trim().endsWith(r'$$')) {
          buffer.writeln(lines[i]);
          i++;
        }
        if (i < lines.length) {
          final closing = lines[i].trim();
          buffer.write(closing.substring(0, closing.length - 2));
          i++;
        }
      }
      blocks.add(_MathBlock(buffer.toString().trim()));
      continue;
    }

    if (trimmed.startsWith('```')) {
      final buffer = StringBuffer();
      i++;
      while (i < lines.length && !lines[i].trim().startsWith('```')) {
        buffer.writeln(lines[i]);
        i++;
      }
      if (i < lines.length) i++;
      blocks.add(_CodeBlock(buffer.toString().trimRight()));
      continue;
    }

    final heading = RegExp(r'^(#{1,6})\s+(.*)$').firstMatch(trimmed);
    if (heading != null) {
      blocks.add(_Heading(heading.group(1)!.length, heading.group(2)!.trim()));
      i++;
      continue;
    }

    if (RegExp(r'^(-{3,}|\*{3,}|_{3,})$').hasMatch(trimmed)) {
      blocks.add(const _Rule());
      i++;
      continue;
    }

    if (trimmed.startsWith('>')) {
      final buffer = StringBuffer();
      while (i < lines.length && lines[i].trim().startsWith('>')) {
        final text = lines[i].trim().substring(1).trimLeft();
        if (buffer.isNotEmpty) buffer.write(' ');
        buffer.write(text);
        i++;
      }
      blocks.add(_Quote(buffer.toString()));
      continue;
    }

    final bullet = RegExp(r'^\s*[-*+]\s+(.*)$').firstMatch(line);
    final ordered = RegExp(r'^\s*\d+[.)]\s+(.*)$').firstMatch(line);
    if (bullet != null || ordered != null) {
      final isOrdered = ordered != null;
      final items = <String>[];
      while (i < lines.length) {
        final b = RegExp(r'^\s*[-*+]\s+(.*)$').firstMatch(lines[i]);
        final o = RegExp(r'^\s*\d+[.)]\s+(.*)$').firstMatch(lines[i]);
        if (isOrdered && o != null) {
          items.add(o.group(1)!);
          i++;
        } else if (!isOrdered && b != null) {
          items.add(b.group(1)!);
          i++;
        } else {
          break;
        }
      }
      blocks.add(_ListBlock(ordered: isOrdered, items: items));
      continue;
    }

    final buffer = StringBuffer();
    final start = i;
    while (i < lines.length) {
      final current = lines[i];
      final text = current.trim();
      if (text.isEmpty) break;
      // Only stop for actual block openers. A line such as `#hashtag` or a
      // bare `#` is a paragraph continuation, not a heading; stopping for any
      // leading `#` left the outer loop on the same line forever.
      if (i > start &&
          (RegExp(r'^#{1,6}\s+').hasMatch(text) ||
              RegExp(r'^(-{3,}|\*{3,}|_{3,})$').hasMatch(text) ||
              text.startsWith('```') ||
              text.startsWith(r'$$') ||
              text.startsWith('>') ||
              RegExp(r'^\s*[-*+]\s+').hasMatch(current) ||
              RegExp(r'^\s*\d+[.)]\s+').hasMatch(current))) {
        break;
      }
      if (buffer.isNotEmpty) buffer.write(' ');
      buffer.write(text);
      i++;
    }
    blocks.add(_Paragraph(buffer.toString()));
  }

  return blocks;
}

class _BlockView extends StatelessWidget {
  const _BlockView({required this.block});

  final _Block block;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final theme = Theme.of(context);
    final base = theme.textTheme.bodyMedium ?? const TextStyle();
    switch (block) {
      case _Heading(:final level, :final text):
        final size = switch (level) {
          1 => OdeType.headline,
          2 => OdeType.titleLarge,
          3 => OdeType.title,
          _ => OdeType.body,
        };
        return Padding(
          padding: const EdgeInsets.only(top: 4),
          child: _InlineText(
            text,
            style: base.copyWith(
              fontSize: size,
              fontWeight: FontWeight.w700,
              height: 1.35,
            ),
          ),
        );
      case _Paragraph(:final text):
        return _InlineText(text, style: base.copyWith(height: 1.65));
      case _ListBlock(:final ordered, :final items):
        return Column(
          crossAxisAlignment: CrossAxisAlignment.stretch,
          children: [
            for (var index = 0; index < items.length; index++)
              Padding(
                padding: const EdgeInsets.only(bottom: 3),
                child: Row(
                  crossAxisAlignment: CrossAxisAlignment.start,
                  children: [
                    SizedBox(
                      width: 22,
                      child: Text(
                        ordered ? '${index + 1}.' : '•',
                        textAlign: TextAlign.center,
                        style: base.copyWith(color: c.accent),
                      ),
                    ),
                    const SizedBox(width: 6),
                    Expanded(
                      child: _InlineText(
                        items[index],
                        style: base.copyWith(height: 1.6),
                      ),
                    ),
                  ],
                ),
              ),
          ],
        );
      case _CodeBlock(:final text):
        return Container(
          width: double.infinity,
          padding: const EdgeInsets.all(12),
          decoration: BoxDecoration(
            color: c.cardAlt,
            borderRadius: BorderRadius.circular(10),
            border: Border.all(color: c.line),
          ),
          child: Text(
            text,
            textDirection: TextDirection.ltr,
            style: base.copyWith(
              fontFamily: 'DejaVu Sans Mono',
              fontFamilyFallback: const ['monospace', 'Vazirmatn'],
              fontSize: OdeType.label,
              height: 1.5,
            ),
          ),
        );
      case _Quote(:final text):
        return Container(
          padding: const EdgeInsetsDirectional.fromSTEB(12, 8, 12, 8),
          decoration: BoxDecoration(
            color: c.cardAlt,
            border: BorderDirectional(
              start: BorderSide(color: c.accent, width: 3),
            ),
          ),
          child: _InlineText(
            text,
            style: base.copyWith(color: c.muted, height: 1.6),
          ),
        );
      case _MathBlock(:final tex):
        return MathBlock(
          math: ExView(plain: tex, pretty: tex, latex: tex),
          size: OdeType.titleLarge,
        );
      case _Rule():
        return Divider(height: 16, color: c.line);
    }
  }
}

class _InlineText extends StatelessWidget {
  const _InlineText(this.text, {this.style});

  final String text;
  final TextStyle? style;

  static final _inline = RegExp(
    r'\$([^$\n]+)\$|\*\*([^*\n]+)\*\*|`([^`\n]+)`|\*([^*\n]+)\*',
  );

  @override
  Widget build(BuildContext context) {
    final base = style ?? DefaultTextStyle.of(context).style;
    final spans = <InlineSpan>[];
    var index = 0;
    for (final match in _inline.allMatches(text)) {
      if (match.start > index) {
        spans.add(TextSpan(text: text.substring(index, match.start)));
      }
      final math = match.group(1);
      final bold = match.group(2);
      final code = match.group(3);
      final italic = match.group(4);
      if (math != null) {
        spans.add(
          WidgetSpan(
            alignment: PlaceholderAlignment.middle,
            child: Directionality(
              textDirection: TextDirection.ltr,
              child: Math.tex(
                safeMath(math),
                mathStyle: MathStyle.text,
                textStyle: base,
                onErrorFallback: (_) => Text(math, style: style),
              ),
            ),
          ),
        );
      } else if (bold != null) {
        spans.add(
          TextSpan(
            text: bold,
            style: base.copyWith(fontWeight: FontWeight.w700),
          ),
        );
      } else if (code != null) {
        spans.add(
          TextSpan(
            text: code,
            style: base.copyWith(
              fontFamily: 'DejaVu Sans Mono',
              fontFamilyFallback: const ['monospace', 'Vazirmatn'],
              fontSize: (base.fontSize ?? OdeType.body) * 0.94,
            ),
          ),
        );
      } else if (italic != null) {
        spans.add(
          TextSpan(
            text: italic,
            style: base.copyWith(fontStyle: FontStyle.italic),
          ),
        );
      }
      index = match.end;
    }
    if (index < text.length) {
      spans.add(TextSpan(text: text.substring(index)));
    }
    return Text.rich(TextSpan(children: spans, style: base));
  }
}
