// HTML export for the notebook.
//
// The app has no PDF dependency, so the export is a self-contained HTML page
// with print styles: "Print to PDF" in any browser produces the PDF without a
// second renderer in the build.  MathJax is loaded when the reader is online;
// offline the LaTeX source stays readable instead of disappearing.
import 'dart:convert';

import '../model/kernel_result.dart';
import '../model/notebook_document.dart';

/// Plain-markdown export: markdown cells stay as written, code cells become
/// fenced blocks and their answers become blockquotes so the file reads well
/// in any editor or static-site renderer.
String notebookToMarkdown(NotebookDocument document, {required String title}) {
  final out = StringBuffer();
  final heading = title.trim();
  if (heading.isNotEmpty) {
    out.writeln('# $heading');
  }
  for (final cell in document.cells) {
    if (cell.source.trim().isEmpty) continue;
    out.writeln();
    _writeMarkdownCell(out, cell);
  }
  final text = out.toString().trimRight();
  return text.isEmpty ? '' : '$text\n';
}

/// Markdown for one cell: markdown cells stay as written, code cells become a
/// fenced block followed by their outputs.
String notebookCellToMarkdown(NotebookCell cell) {
  final out = StringBuffer();
  _writeMarkdownCell(out, cell);
  final text = out.toString().trimRight();
  return text.isEmpty ? '' : '$text\n';
}

void _writeMarkdownCell(StringBuffer out, NotebookCell cell) {
  final source = cell.source.trim();
  if (source.isEmpty) return;
  if (cell.isMarkdown) {
    out.writeln(source);
    return;
  }
  out.writeln('```infinit');
  out.writeln(source);
  out.writeln('```');
  if (cell.outputs.isEmpty) return;
  out.writeln();
  final prompt = cell.executionCount == null ? '' : ' [${cell.executionCount}]';
  out.writeln('**Out$prompt**');
  out.writeln();
  for (final output in cell.outputs) {
    switch (output.kind) {
      case NotebookOutputKind.result:
        _markdownResult(out, output.result);
      case NotebookOutputKind.error:
        out.writeln('> **Error:** ${output.text}');
      case NotebookOutputKind.definition:
        out.writeln('> ${output.text}');
      case NotebookOutputKind.note:
        out.writeln('> ${output.text}');
    }
  }
}

/// Pretty-printed JSON for one cell, matching the cell entry inside a
/// notebook export.
String notebookCellToJson(NotebookCell cell) =>
    const JsonEncoder.withIndent(' ').convert(cell.toJson());

/// Plain-text download of one cell: its source followed by readable outputs
/// without Markdown fences or LaTeX delimiters.
String notebookCellToText(NotebookCell cell) {
  final out = StringBuffer();
  final source = cell.source.trim();
  if (source.isNotEmpty) out.writeln(source);
  if (!cell.isMarkdown) {
    final prompt = cell.executionCount == null
        ? ''
        : ' [${cell.executionCount}]';
    for (final output in cell.outputs) {
      switch (output.kind) {
        case NotebookOutputKind.result:
          final result = output.result;
          if (result == null) continue;
          out.writeln();
          if (!result.ok) {
            out.writeln('Error: ${result.error}');
            continue;
          }
          final answer = result.solutionSet.isNotEmpty
              ? result.solutionSet
              : (result.resultLatex.isNotEmpty
                    ? result.resultLatex
                    : result.resultExpr);
          out.writeln('Out$prompt:');
          if (answer.trim().isNotEmpty) out.writeln(answer.trim());
          for (final step in result.steps) {
            final latex = step.latex.trim();
            final note = step.note.trim();
            if (latex.isEmpty && note.isEmpty) continue;
            out.writeln(
              [
                if (latex.isNotEmpty) latex,
                if (note.isNotEmpty) note,
              ].join(' — '),
            );
          }
        case NotebookOutputKind.error:
          out.writeln();
          out.writeln('Error: ${output.text}');
        case NotebookOutputKind.definition:
        case NotebookOutputKind.note:
          out.writeln();
          out.writeln(output.text);
      }
    }
  }
  final text = out.toString().trimRight();
  return text.isEmpty ? '' : '$text\n';
}

void _markdownResult(StringBuffer out, KernelResult? result) {
  if (result == null) return;
  if (!result.ok) {
    out.writeln('> **Error:** ${result.error}');
    return;
  }
  final answer = result.solutionSet.isNotEmpty
      ? result.solutionSet
      : (result.resultLatex.isNotEmpty
            ? result.resultLatex
            : result.resultExpr);
  if (answer.trim().isNotEmpty) {
    out.writeln('> $answer');
  }
  for (final step in result.steps) {
    final latex = step.latex.trim();
    final note = step.note.trim();
    if (latex.isEmpty && note.isEmpty) continue;
    final text = [
      if (latex.isNotEmpty) latex,
      if (note.isNotEmpty) note,
    ].join(' — ');
    out.writeln('> - $text');
  }
}

/// LaTeX export: a clean standalone article the reader can compile offline.
/// Persian notebooks include the XeLaTeX/Vazirmatn preamble they need.
String notebookToLatex(
  NotebookDocument document, {
  required String title,
  bool rightToLeft = false,
}) {
  final out = StringBuffer();
  out.writeln(r'\documentclass{article}');
  out.writeln(r'\usepackage{amsmath,amssymb}');
  out.writeln(r'\usepackage[margin=1in]{geometry}');
  if (rightToLeft) {
    out.writeln(
      r'% Compile with XeLaTeX so Vazirmatn shapes the Persian text.',
    );
    out.writeln(r'\usepackage{fontspec}');
    out.writeln(r'\usepackage{xepersian}');
    out.writeln(r'\settextfont{Vazirmatn}');
    out.writeln(r'\setlatintextfont{DejaVu Sans Mono}');
  }
  out.writeln(r'\setlength{\parindent}{0pt}');
  out.writeln(r'\setlength{\parskip}{0.8em}');
  out.writeln();
  out.writeln('\\title{${_texEscape(title.trim())}}');
  out.writeln(r'\date{}');
  out.writeln(r'\begin{document}');
  out.writeln(r'\maketitle');
  for (final cell in document.cells) {
    final source = cell.source.trim();
    if (source.isEmpty) continue;
    out.writeln();
    if (cell.isMarkdown) {
      out.writeln(_texMarkdown(source));
      continue;
    }
    final prompt = cell.executionCount?.toString() ?? '';
    out.writeln('\\subsection*{In [$prompt]}');
    out.writeln(r'\begin{verbatim}');
    out.writeln(source);
    out.writeln(r'\end{verbatim}');
    if (cell.outputs.isEmpty) continue;
    out.writeln();
    final outPrompt = cell.executionCount == null
        ? ''
        : ' [${cell.executionCount}]';
    out.writeln('\\textbf{Out${_texEscape(outPrompt)}}');
    for (final output in cell.outputs) {
      switch (output.kind) {
        case NotebookOutputKind.result:
          _texResult(out, output.result);
        case NotebookOutputKind.error:
          out.writeln(r'\textbf{Error:} ' + _texEscape(output.text));
        case NotebookOutputKind.definition:
        case NotebookOutputKind.note:
          out.writeln(_texEscape(output.text));
      }
    }
  }
  out.writeln();
  out.writeln(r'\end{document}');
  return out.toString();
}

void _texResult(StringBuffer out, KernelResult? result) {
  if (result == null) return;
  if (!result.ok) {
    out.writeln(r'\textbf{Error:} ' + _texEscape(result.error));
    return;
  }
  final answer = result.solutionSet.isNotEmpty
      ? result.solutionSet
      : (result.resultLatex.isNotEmpty
            ? result.resultLatex
            : result.resultExpr);
  if (answer.trim().isNotEmpty) {
    final latexSolutions = result.finiteSolutionsLatex
        .where((value) => value.trim().isNotEmpty)
        .toList();
    final hasLatex =
        latexSolutions.isNotEmpty ||
        result.resultLatex.trim().isNotEmpty ||
        result.solutionSet.trim().isNotEmpty;
    if (hasLatex) {
      final display = latexSolutions.isNotEmpty
          ? latexSolutions.join(r',\quad ')
          : answer;
      out.writeln(r'\[');
      out.writeln(display);
      out.writeln(r'\]');
    } else {
      out.writeln(_texEscape(answer));
    }
  }
  if (result.steps.isEmpty) return;
  out.writeln(r'\begin{itemize}');
  for (final step in result.steps) {
    final latex = step.latex.trim();
    final note = step.note.trim();
    if (latex.isEmpty && note.isEmpty) continue;
    final parts = <String>[
      if (latex.isNotEmpty) r'\[' + latex + r'\]',
      if (note.isNotEmpty) _texInline(note),
    ];
    out.writeln(r'\item ' + parts.join(' '));
  }
  out.writeln(r'\end{itemize}');
}

String _texMarkdown(String source) {
  final out = StringBuffer();
  final lines = source.replaceAll('\r\n', '\n').split('\n');
  var i = 0;
  while (i < lines.length) {
    final trimmed = lines[i].trim();
    if (trimmed.startsWith('```')) {
      i++;
      final code = StringBuffer();
      while (i < lines.length && !lines[i].trim().startsWith('```')) {
        code.writeln(lines[i]);
        i++;
      }
      if (i < lines.length) i++;
      out.writeln(r'\begin{verbatim}');
      out.write(code);
      out.writeln(r'\end{verbatim}');
      continue;
    }
    if (trimmed.isEmpty) {
      out.writeln(r'\par');
      i++;
      continue;
    }
    final heading = RegExp(r'^(#{1,3})\s+(.*)$').firstMatch(trimmed);
    if (heading != null) {
      final command = switch (heading.group(1)!.length) {
        1 => r'\section*',
        2 => r'\subsection*',
        _ => r'\subsubsection*',
      };
      out.writeln('$command{${_texInline(heading.group(2)!)}}');
      i++;
      continue;
    }
    final bullet = RegExp(r'^[-*]\s+(.*)$').firstMatch(trimmed);
    if (bullet != null) {
      out.writeln(r'\textbullet\ ' + _texInline(bullet.group(1)!));
      i++;
      continue;
    }
    out.writeln(_texInline(trimmed));
    i++;
  }
  return out.toString().trimRight();
}

String _texInline(String text) {
  final out = StringBuffer();
  final plain = StringBuffer();
  void flush() {
    if (plain.isEmpty) return;
    out.write(_texEscape(plain.toString()));
    plain.clear();
  }

  var i = 0;
  while (i < text.length) {
    if (text[i] == r'$') {
      final display = i + 1 < text.length && text[i + 1] == r'$';
      final delimiter = display ? r'$$' : r'$';
      final close = text.indexOf(delimiter, i + delimiter.length);
      if (close >= 0) {
        flush();
        out.write(text.substring(i, close + delimiter.length));
        i = close + delimiter.length;
        continue;
      }
    }
    plain.write(text[i]);
    i++;
  }
  flush();
  return out.toString();
}

String _texEscape(String text) {
  final out = StringBuffer();
  for (final rune in text.runes) {
    switch (String.fromCharCode(rune)) {
      case r'\':
        out.write(r'\textbackslash{}');
      case '&':
        out.write(r'\&');
      case '%':
        out.write(r'\%');
      case r'$':
        out.write(r'\$');
      case '#':
        out.write(r'\#');
      case '_':
        out.write(r'\_');
      case '{':
        out.write(r'\{');
      case '}':
        out.write(r'\}');
      case '~':
        out.write(r'\textasciitilde{}');
      case '^':
        out.write(r'\textasciicircum{}');
      default:
        out.writeCharCode(rune);
    }
  }
  return out.toString();
}

String notebookToHtml(
  NotebookDocument document, {
  required String title,
  required String language,
  bool rightToLeft = false,
}) {
  final body = StringBuffer();
  for (final cell in document.cells) {
    if (cell.source.trim().isEmpty) continue;
    if (cell.isMarkdown) {
      body.writeln('<section class="cell markdown">');
      body.writeln(_markdown(cell.source.trim()));
      body.writeln('</section>');
      continue;
    }
    body.writeln('<section class="cell code">');
    final prompt = cell.executionCount ?? '';
    body.writeln('<div class="prompt">In [${_escape('$prompt')}]</div>');
    body.writeln('<pre class="source">${_escape(cell.source.trim())}</pre>');
    if (cell.outputs.isNotEmpty) {
      body.writeln('<div class="output">');
      for (final output in cell.outputs) {
        switch (output.kind) {
          case NotebookOutputKind.result:
            _result(body, output.result);
          case NotebookOutputKind.error:
            body.writeln('<p class="error">${_escape(output.text)}</p>');
          case NotebookOutputKind.definition:
            body.writeln('<p class="definition">${_escape(output.text)}</p>');
          case NotebookOutputKind.note:
            body.writeln('<p class="note">${_escape(output.text)}</p>');
        }
      }
      body.writeln('</div>');
    }
    body.writeln('</section>');
  }

  final direction = rightToLeft ? 'rtl' : 'ltr';
  return '''<!doctype html>
<html lang="${_escape(language)}" dir="$direction">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>${_escape(title)}</title>
<style>
:root { --ink: #1d2433; --muted: #5c6678; --line: #d7dce5; --soft: #f4f6fa; --accent: #3159c4; }
* { box-sizing: border-box; }
body { margin: 0; color: var(--ink); background: #fff; font: 16px/1.7 "Vazirmatn", "Segoe UI", system-ui, sans-serif; }
main { max-width: 860px; margin: 0 auto; padding: 40px 24px 64px; }
h1 { font-size: 30px; margin: 0 0 4px; }
.meta { color: var(--muted); margin: 0 0 32px; font-size: 14px; }
.cell { border: 1px solid var(--line); border-radius: 12px; margin: 0 0 18px; overflow: hidden; break-inside: avoid; }
.cell.markdown { border: 0; border-radius: 0; margin: 0 0 18px; }
.prompt { background: var(--soft); color: var(--muted); padding: 6px 14px; font: 12px/1.5 "DejaVu Sans Mono", monospace; border-bottom: 1px solid var(--line); }
.source { margin: 0; padding: 14px; white-space: pre-wrap; font: 14px/1.55 "DejaVu Sans Mono", monospace; direction: ltr; text-align: left; }
.output { border-top: 1px solid var(--line); padding: 12px 14px; }
.output .answer { font-size: 18px; }
.output .steps { margin: 12px 0 0; padding: 0; list-style: none; color: var(--muted); font-size: 14px; }
.output .steps li { margin: 0 0 6px; }
.error { color: #a52a2a; margin: 0; }
.definition, .note { color: var(--muted); margin: 0; }
.math-raw { font-family: "DejaVu Sans Mono", monospace; direction: ltr; text-align: left; white-space: pre-wrap; }
.markdown h1, .markdown h2, .markdown h3 { margin: 1.2em 0 .4em; line-height: 1.3; }
.markdown p { margin: .5em 0 .8em; }
.markdown ul, .markdown ol { margin: .4em 0 .9em; padding-inline-start: 1.6em; }
.markdown blockquote { margin: .8em 0; padding: .2em 1em; border-inline-start: 3px solid var(--accent); color: var(--muted); }
.markdown pre { background: var(--soft); padding: 12px; border-radius: 8px; direction: ltr; text-align: left; overflow: auto; }
code { font-family: "DejaVu Sans Mono", monospace; font-size: .94em; }
@media print {
  body { font-size: 12pt; }
  main { max-width: none; padding: 0; }
  .cell { border-color: #bbb; }
  .prompt { background: none; }
  .cell.markdown { break-inside: auto; }
}
</style>
<script>
window.MathJax = { tex: { inlineMath: [['\$', '\$']], displayMath: [['\$\$', '\$\$']] } };
</script>
<script async src="https://cdn.jsdelivr.net/npm/mathjax@3/es5/tex-mml-chtml.js"></script>
</head>
<body>
<main>
<h1>${_escape(title)}</h1>
<p class="meta">Infinit Lab · ${_escape(language.toUpperCase())}</p>
$body</main>
</body>
</html>
''';
}

void _result(StringBuffer out, KernelResult? result) {
  if (result == null) return;
  if (!result.ok) {
    out.writeln('<p class="error">${_escape(result.error)}</p>');
    return;
  }
  final answer = result.solutionSet.isNotEmpty
      ? result.solutionSet
      : (result.resultLatex.isNotEmpty
            ? result.resultLatex
            : result.resultExpr);
  if (answer.trim().isNotEmpty) {
    final latexSolutions = result.finiteSolutionsLatex
        .where((value) => value.trim().isNotEmpty)
        .toList();
    final hasLatex =
        latexSolutions.isNotEmpty ||
        result.resultLatex.trim().isNotEmpty ||
        result.solutionSet.trim().isNotEmpty;
    if (hasLatex) {
      final display = latexSolutions.isNotEmpty
          ? latexSolutions.join(r',\quad ')
          : answer;
      out.writeln('<div class="answer">\$\$${_escape(display)}\$\$</div>');
    } else {
      out.writeln('<div class="answer math-raw">${_escape(answer)}</div>');
    }
  }
  if (result.steps.isNotEmpty) {
    out.writeln('<ul class="steps">');
    for (final step in result.steps) {
      final latex = step.latex.trim();
      final note = step.note.trim();
      if (latex.isEmpty && note.isEmpty) continue;
      final text = [
        if (latex.isNotEmpty) '\$\$${_escape(latex)}\$\$',
        if (note.isNotEmpty) _escape(note),
      ].join(' — ');
      out.writeln('<li>$text</li>');
    }
    out.writeln('</ul>');
  }
}

/// A deliberately small markdown reader, matching the notebook's own renderer:
/// headings, lists, quotes, fenced code and paragraphs.  Inline math is left
/// intact for MathJax.
String _markdown(String source) {
  final lines = source.replaceAll('\r\n', '\n').split('\n');
  final out = StringBuffer();
  var i = 0;
  var paragraph = StringBuffer();
  var inList = false;
  var listOrdered = false;

  void flushParagraph() {
    if (paragraph.isEmpty) return;
    out.writeln('<p>${_inline(paragraph.toString().trim())}</p>');
    paragraph = StringBuffer();
  }

  void closeList() {
    if (!inList) return;
    out.writeln(listOrdered ? '</ol>' : '</ul>');
    inList = false;
  }

  while (i < lines.length) {
    final line = lines[i];
    final trimmed = line.trim();
    if (trimmed.isEmpty) {
      flushParagraph();
      closeList();
      i++;
      continue;
    }
    if (trimmed.startsWith('```')) {
      flushParagraph();
      closeList();
      i++;
      final code = StringBuffer();
      while (i < lines.length && !lines[i].trim().startsWith('```')) {
        code.writeln(lines[i]);
        i++;
      }
      if (i < lines.length) i++;
      out.writeln('<pre>${_escape(code.toString().trimRight())}</pre>');
      continue;
    }
    final heading = RegExp(r'^(#{1,6})\s+(.*)$').firstMatch(trimmed);
    if (heading != null) {
      flushParagraph();
      closeList();
      final level = heading.group(1)!.length.clamp(1, 3);
      out.writeln('<h$level>${_inline(heading.group(2)!.trim())}</h$level>');
      i++;
      continue;
    }
    if (RegExp(r'^(-{3,}|\*{3,}|_{3,})$').hasMatch(trimmed)) {
      flushParagraph();
      closeList();
      out.writeln('<hr>');
      i++;
      continue;
    }
    if (trimmed.startsWith('>')) {
      flushParagraph();
      closeList();
      final quote = StringBuffer();
      while (i < lines.length && lines[i].trim().startsWith('>')) {
        if (quote.isNotEmpty) quote.write(' ');
        quote.write(lines[i].trim().substring(1).trimLeft());
        i++;
      }
      out.writeln('<blockquote>${_inline(quote.toString())}</blockquote>');
      continue;
    }
    final bullet = RegExp(r'^\s*[-*+]\s+(.*)$').firstMatch(line);
    final ordered = RegExp(r'^\s*\d+[.)]\s+(.*)$').firstMatch(line);
    if (bullet != null || ordered != null) {
      flushParagraph();
      final isOrdered = ordered != null;
      if (!inList || listOrdered != isOrdered) {
        closeList();
        out.writeln(isOrdered ? '<ol>' : '<ul>');
        inList = true;
        listOrdered = isOrdered;
      }
      out.writeln('<li>${_inline((ordered ?? bullet)!.group(1)!.trim())}</li>');
      i++;
      continue;
    }
    if (paragraph.isNotEmpty) paragraph.write(' ');
    paragraph.write(trimmed);
    i++;
  }
  flushParagraph();
  closeList();
  return out.toString();
}

String _emphasize(String html) {
  var text = html.replaceAllMapped(
    RegExp(r'\*\*([^*]+)\*\*'),
    (match) => '<strong>${match.group(1)}</strong>',
  );
  text = text.replaceAllMapped(
    RegExp(r'`([^`]+)`'),
    (match) => '<code>${match.group(1)}</code>',
  );
  return text;
}

String _inline(String text) {
  final escaped = _escape(text);
  final out = StringBuffer();
  final plain = StringBuffer();
  void flushPlain() {
    if (plain.isEmpty) return;
    out.write(_emphasize(plain.toString()));
    plain.clear();
  }

  var i = 0;
  while (i < escaped.length) {
    final doubleDollar = escaped.startsWith(r'$$', i);
    final delimiter = doubleDollar ? r'$$' : (escaped[i] == r'$' ? r'$' : null);
    if (delimiter != null) {
      final close = escaped.indexOf(delimiter, i + delimiter.length);
      if (close > i + delimiter.length) {
        flushPlain();
        out.write(escaped.substring(i, close + delimiter.length));
        i = close + delimiter.length;
        continue;
      }
    }
    plain.write(escaped[i]);
    i++;
  }
  flushPlain();
  return out.toString();
}

String _escape(String text) =>
    const HtmlEscape(HtmlEscapeMode.element).convert(text);
