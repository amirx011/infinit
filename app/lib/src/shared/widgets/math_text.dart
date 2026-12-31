// Shared reading primitives: page headings, cards, and the math text that
// turns the engine's LaTeX into a tappable formula.
import 'package:flutter/material.dart';
import 'package:flutter_math_fork/flutter_math.dart';

import '../i18n/l10n.dart';
import '../models/models.dart';
import '../ui/design.dart';
import '../ui/theme.dart';
import 'package:infinit/src/shared/i18n/i18n_keys.g.dart';

/// Tells page headers what the shell header already displays.
///
/// The shell header names the active page on every breakpoint. Rendering the
/// same heading again in a large [PageTitle] banner directly underneath it
/// wastes vertical space (especially on phones), so matching titles are
/// suppressed. On wider layouts the subtitle survives as a compact caption so
/// context is not lost.
class ShellPageTitleScope extends InheritedWidget {
  const ShellPageTitleScope({
    super.key,
    required this.headerTitle,
    required this.compact,
    required super.child,
  });

  final String headerTitle;
  final bool compact;

  static ShellPageTitleScope? maybeOf(BuildContext context) =>
      context.dependOnInheritedWidgetOfExactType<ShellPageTitleScope>();

  @override
  bool updateShouldNotify(ShellPageTitleScope oldWidget) =>
      headerTitle != oldWidget.headerTitle || compact != oldWidget.compact;
}

class PageTitle extends StatelessWidget {
  const PageTitle({
    super.key,
    required this.icon,
    required this.title,
    this.subtitle = '',
    this.tone,
    this.compactSubtitle = false,
  });

  final IconData icon;
  final String title;

  /// Optional supporting line. An empty string drops the line entirely, so a
  /// title never carries descriptive filler.
  final String subtitle;
  final Color? tone;

  /// Keeps a meaningful [subtitle] (such as a document name) visible on
  /// compact layouts even when the shell header already shows the title.
  final bool compactSubtitle;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final accent = tone ?? c.accent;
    final shell = ShellPageTitleScope.maybeOf(context);
    if (shell != null && shell.headerTitle.trim() == title.trim()) {
      if (subtitle.trim().isEmpty) return const SizedBox.shrink();
      if (shell.compact && !compactSubtitle) {
        return const SizedBox.shrink();
      }
      return MathText(subtitle, style: Theme.of(context).textTheme.bodySmall);
    }
    return Row(
      crossAxisAlignment: CrossAxisAlignment.start,
      children: [
        Container(
          width: 40,
          height: 40,
          decoration: BoxDecoration(
            color: accent.withValues(alpha: 0.12),
            borderRadius: BorderRadius.circular(12),
            border: Border.all(color: accent.withValues(alpha: 0.28)),
          ),
          child: Icon(icon, color: accent, size: 21),
        ),
        const SizedBox(width: 12),
        Expanded(
          child: Column(
            crossAxisAlignment: CrossAxisAlignment.start,
            children: [
              MathText(
                title,
                style: Theme.of(context).textTheme.titleLarge?.copyWith(
                  fontWeight: FontWeight.w700,
                  letterSpacing: -0.1,
                ),
              ),
              if (subtitle.isNotEmpty) ...[
                const SizedBox(height: 1),
                MathText(
                  subtitle,
                  style: Theme.of(context).textTheme.bodySmall,
                ),
              ],
            ],
          ),
        ),
      ],
    );
  }
}

class SoftCard extends StatelessWidget {
  const SoftCard({
    super.key,
    required this.child,
    this.padding = OdeSpace.card,
    this.color,
    this.borderColor,
    this.elevated = true,
  });

  final Widget child;
  final EdgeInsetsGeometry padding;
  final Color? color;
  final Color? borderColor;
  final bool elevated;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final dark = Theme.of(context).brightness == Brightness.dark;
    return Container(
      decoration: BoxDecoration(
        color: color ?? c.card,
        borderRadius: BorderRadius.circular(OdeRadius.xl),
        border: Border.all(
          color: borderColor ?? c.line,
          width: OdeBorder.hairline,
        ),
        boxShadow: elevated ? OdeElevation.card(dark) : null,
      ),
      padding: padding,
      child: Material(type: MaterialType.transparency, child: child),
    );
  }
}

class SectionLabel extends StatelessWidget {
  const SectionLabel(this.text, {super.key, this.trailing, this.icon});

  final String text;
  final Widget? trailing;
  final IconData? icon;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    return Row(
      children: [
        if (icon != null) ...[
          Icon(icon, size: 16, color: c.accent),
          const SizedBox(width: 8),
        ],
        Expanded(
          child: MathText(
            text,
            style: Theme.of(context).textTheme.titleMedium
                ?.copyWith(fontSize: OdeType.title),
          ),
        ),
        ?trailing,
      ],
    );
  }
}

/// Long-form reading column.
///
/// Article prose on a wide desktop would otherwise run the full width of the
/// workspace, so lines reach 150 characters and the eye loses the next line.
/// This keeps the cards and their text at a comfortable measure and centres
/// them, in both directions.
class ReadingColumn extends StatelessWidget {
  const ReadingColumn({super.key, required this.child, this.maxWidth = 860});

  final Widget child;
  final double maxWidth;

  @override
  Widget build(BuildContext context) {
    return Center(
      child: ConstrainedBox(
        constraints: BoxConstraints(maxWidth: maxWidth),
        child: child,
      ),
    );
  }
}

class MathBlock extends StatelessWidget {
  const MathBlock({
    super.key,
    required this.math,
    this.size = OdeType.titleLarge,
    this.accent = false,
    this.onCopy,
    this.tooltip,
  });

  final ExView math;
  final double size;
  final bool accent;
  final VoidCallback? onCopy;
  final String? tooltip;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    // Formulas read left to right, but their block follows the page: start
    // aligned in English, start (right) aligned in Persian and Arabic.
    final rightAligned = Directionality.of(context) == TextDirection.rtl;
    // Phone cards are narrow; a display-size formula would be clipped by half.
    final narrow = MediaQuery.sizeOf(context).width < 560;
    final effectiveSize = narrow ? size * 0.82 : size;
    final formula = Row(
      crossAxisAlignment: CrossAxisAlignment.start,
      children: [
        Expanded(
          child: Align(
            alignment: rightAligned
                ? Alignment.centerRight
                : Alignment.centerLeft,
            child: Directionality(
              textDirection: TextDirection.ltr,
              child: Semantics(
                label: spokenMath(math.latex, plain: math.plain),
                excludeSemantics: true,
                child: SingleChildScrollView(
                  scrollDirection: Axis.horizontal,
                  child: Math.tex(
                    inlineSafeMath(math.latex),
                    mathStyle: MathStyle.display,
                    textStyle: TextStyle(
                      fontSize: effectiveSize,
                      color: accent ? c.text : c.text.withValues(alpha: 0.92),
                    ),
                    onErrorFallback: (error) => Text(
                      math.pretty,
                      style: TextStyle(
                        fontFamily: 'DejaVu Sans Mono',
                        fontFamilyFallback: const ['monospace', 'Vazirmatn'],
                        fontSize: effectiveSize,
                        color: accent ? c.text : c.text.withValues(alpha: 0.92),
                      ),
                    ),
                  ),
                ),
              ),
            ),
          ),
        ),
        if (onCopy != null)
          IconButton(
            tooltip: tooltip,
            visualDensity: VisualDensity.compact,
            icon: Icon(Icons.copy_rounded, size: 19, color: c.muted),
            onPressed: onCopy,
          ),
      ],
    );
    // A formula sits on the surface that already groups it. A second rounded
    // panel here made the answer and the live input preview read as nested
    // boxes; the leading rule keeps the emphasis without drawing a card.
    if (!accent) {
      return SizedBox(
        width: double.infinity,
        child: Padding(
          padding: const EdgeInsets.symmetric(horizontal: 2, vertical: 7),
          child: formula,
        ),
      );
    }
    return Container(
      width: double.infinity,
      padding: const EdgeInsetsDirectional.only(start: 14, top: 7, bottom: 7),
      decoration: BoxDecoration(
        border: BorderDirectional(
          start: BorderSide(
            color: c.accent.withValues(alpha: 0.55),
            width: 2.5,
          ),
        ),
      ),
      child: formula,
    );
  }
}

/// An empty matrix environment crashes flutter_math_fork 0.7.4 during layout:
/// it indexes the last column of an empty list when `cols == 0`.  The format
/// engine emits `\begin{bmatrix}\end{bmatrix}` while the reader is halfway
/// through typing `det([[`, so give the matrix one invisible cell instead.
final RegExp _emptyMatrix = RegExp(
  r'\\begin\{((?:[pbvVB]?matrix|smallmatrix|array))\}(\{[^{}]*\})?\s*\\end\{\1\}',
);

/// LaTeX that is safe for flutter_math_fork in any style.
String safeMath(String tex) => tex.replaceAllMapped(
  _emptyMatrix,
  (match) =>
      '\\begin{${match[1]}}${match[2] ?? ''}\\phantom{0}\\end{${match[1]}}',
);

/// LaTeX for the small text style.
///
/// flutter_math_fork 0.7.4 mis-sizes `\left`/`\right` delimiters when they sit
/// in a script-style fraction child (text style), which trips a layout
/// assertion.  Inline formulas are already set small, so plain delimiters look
/// right and lay out reliably.
String inlineSafeMath(String tex) =>
    safeMath(tex)
        .replaceAll(RegExp(r'\\(?:left|right|middle)\s*\.'), '')
        .replaceAll(RegExp(r'\\(?:left|right|middle)(?![A-Za-z])\s*'), '');

/// A screen-reader sentence for a formula.
///
/// Glyphs mean nothing to a screen reader and TeX punctuation is worse, so
/// this strips the markup and spells the common operators. A formula is read
/// as "y equals 2 x to the power of 2" instead of "backslash frac".
String spokenMath(String tex, {String? plain}) {
  if (plain != null && plain.trim().isNotEmpty) {
    return plain
        .replaceAll('^', ' to the power of ')
        .replaceAll('*', ' times ')
        .replaceAll('/', ' over ')
        .replaceAll('=', ' equals ')
        .replaceAll('_', ' sub ')
        .replaceAll(RegExp(r'\s+'), ' ')
        .trim();
  }
  var text = tex;
  // Read the arguments of a fraction and a root before the generic command
  // stripper removes the command and leaves the operands side by side.
  text = _speakGroups(text);
  // A superscript degree sign must not be read as "to the power of degrees".
  text = text.replaceAll(r'^{\circ}', ' degrees ');
  text = text.replaceAll(r'^\circ', ' degrees ');

  void say(String command, String words) {
    text = text.replaceAll(
      RegExp('${RegExp.escape(command)}(?![A-Za-z])'),
      words,
    );
  }

  // Longer commands first where one is a prefix of another (`\leq` before
  // `\le`, `\leftarrow` before `\le` is handled by the letter boundary).
  say(r'\Leftrightarrow', ' if and only if ');
  say(r'\Leftarrow', ' is implied by ');
  say(r'\Rightarrow', ' implies ');
  say(r'\longrightarrow', ' tends to ');
  say(r'\rightarrow', ' tends to ');
  say(r'\leftarrow', ' from ');
  say(r'\to', ' tends to ');
  say(r'\leq', ' less or equal ');
  say(r'\le', ' less or equal ');
  say(r'\geq', ' greater or equal ');
  say(r'\ge', ' greater or equal ');
  say(r'\neq', ' not equal ');
  say(r'\ne', ' not equal ');
  say(r'\approx', ' approximately ');
  say(r'\equiv', ' is equivalent to ');
  say(r'\propto', ' proportional to ');
  say(r'\pm', ' plus or minus ');
  say(r'\mp', ' minus or plus ');
  say(r'\infty', ' infinity ');
  say(r'\partial', ' partial ');
  say(r'\nabla', ' del ');
  say(r'\sum', ' sum ');
  say(r'\prod', ' product ');
  say(r'\int', ' integral ');
  say(r'\oint', ' contour integral ');
  say(r'\lim', ' limit ');
  say(r'\forall', ' for all ');
  say(r'\exists', ' there exists ');
  say(r'\in', ' in ');
  say(r'\notin', ' not in ');
  say(r'\subset', ' subset of ');
  say(r'\cup', ' union ');
  say(r'\cap', ' intersection ');
  say(r'\cdot', ' times ');
  say(r'\times', ' times ');
  say(r'\div', ' divided by ');
  say(r'\circ', ' degrees ');
  say(r'\degree', ' degrees ');
  say(r'\cdots', ' and so on ');
  say(r'\ldots', ' and so on ');
  say(r'\dots', ' and so on ');
  say(r'\log', ' log ');
  say(r'\ln', ' natural log ');
  say(r'\sin', ' sine ');
  say(r'\cos', ' cosine ');
  say(r'\tan', ' tangent ');
  say(r'\cot', ' cotangent ');
  say(r'\sec', ' secant ');
  say(r'\csc', ' cosecant ');
  say(r'\sinh', ' hyperbolic sine ');
  say(r'\cosh', ' hyperbolic cosine ');
  say(r'\tanh', ' hyperbolic tangent ');
  say(r'\exp', ' exponential ');
  say(r'\max', ' maximum ');
  say(r'\min', ' minimum ');
  say(r'\det', ' determinant ');
  say(r'\alpha', ' alpha ');
  say(r'\beta', ' beta ');
  say(r'\gamma', ' gamma ');
  say(r'\delta', ' delta ');
  say(r'\epsilon', ' epsilon ');
  say(r'\varepsilon', ' epsilon ');
  say(r'\zeta', ' zeta ');
  say(r'\eta', ' eta ');
  say(r'\theta', ' theta ');
  say(r'\kappa', ' kappa ');
  say(r'\lambda', ' lambda ');
  say(r'\mu', ' mu ');
  say(r'\nu', ' nu ');
  say(r'\xi', ' xi ');
  say(r'\pi', ' pi ');
  say(r'\rho', ' rho ');
  say(r'\sigma', ' sigma ');
  say(r'\tau', ' tau ');
  say(r'\phi', ' phi ');
  say(r'\varphi', ' phi ');
  say(r'\chi', ' chi ');
  say(r'\psi', ' psi ');
  say(r'\omega', ' omega ');
  say(r'\Gamma', ' capital gamma ');
  say(r'\Delta', ' capital delta ');
  say(r'\Theta', ' capital theta ');
  say(r'\Lambda', ' capital lambda ');
  say(r'\Pi', ' capital pi ');
  say(r'\Sigma', ' capital sigma ');
  say(r'\Phi', ' capital phi ');
  say(r'\Psi', ' capital psi ');
  say(r'\Omega', ' capital omega ');
  // Spacing and delimiter commands carry no spoken meaning.
  for (final command in const [
    r'\{',
    r'\}',
    r'\|',
    r'\%',
    r'\&',
    r'\_',
    r'\#',
  ]) {
    text = text.replaceAll(command, ' ');
  }
  for (final command in const [
    r'\,',
    r'\;',
    r'\:',
    r'\!',
    r'\quad',
    r'\qquad',
  ]) {
    text = text.replaceAll(command, ' ');
  }
  text = text.replaceAll(RegExp(r'\\[A-Za-z]+'), ' ');
  text = text.replaceAll(RegExp(r'[{}]'), '');
  text = text.replaceAll('^', ' to the power of ');
  text = text.replaceAll('_', ' sub ');
  text = text.replaceAll('=', ' equals ');
  return text.replaceAll(RegExp(r'\s+'), ' ').trim();
}

/// Rewrites `\frac` and `\sqrt` arguments to spoken words.
///
/// A regular expression only reaches one level of braces, which fails on
/// nested fractions such as `\frac{\frac{a}{b}}{c}` and drops the index of
/// `\sqrt[3]{x}`. This walks balanced groups instead.
String _speakGroups(String tex) {
  final out = StringBuffer();
  var i = 0;
  while (i < tex.length) {
    if (tex.startsWith(r'\frac', i)) {
      final numerator = _readGroup(tex, i + 5);
      final denominator = numerator == null
          ? null
          : _readGroup(tex, numerator.end);
      if (numerator != null && denominator != null) {
        out.write(
          ' ${_speakGroups(numerator.text)} over '
          '${_speakGroups(denominator.text)} ',
        );
        i = denominator.end;
        continue;
      }
    }
    if (tex.startsWith(r'\sqrt', i)) {
      var j = i + 5;
      String? index;
      if (j < tex.length && tex[j] == '[') {
        final close = tex.indexOf(']', j);
        if (close != -1) {
          index = tex.substring(j + 1, close);
          j = close + 1;
        }
      }
      final argument = _readGroup(tex, j);
      if (argument != null) {
        out.write(
          index == null
              ? ' root of ${_speakGroups(argument.text)} '
              : ' ${_speakGroups(index)} root of '
                    '${_speakGroups(argument.text)} ',
        );
        i = argument.end;
        continue;
      }
    }
    out.write(tex[i]);
    i++;
  }
  return out.toString();
}

class _TeXGroup {
  const _TeXGroup(this.text, this.end);

  final String text;
  final int end;
}

/// Reads one balanced `{...}` group, or a single command/token.
_TeXGroup? _readGroup(String tex, int start) {
  var i = start;
  while (i < tex.length && tex[i].trim().isEmpty) {
    i++;
  }
  if (i >= tex.length) return null;
  if (tex[i] == '{') {
    var depth = 0;
    for (var j = i; j < tex.length; j++) {
      if (tex[j] == '{') {
        depth++;
      } else if (tex[j] == '}') {
        depth--;
        if (depth == 0) return _TeXGroup(tex.substring(i + 1, j), j + 1);
      }
    }
    return null;
  }
  if (tex[i] == r'\') {
    var j = i + 1;
    while (j < tex.length && RegExp(r'[A-Za-z]').hasMatch(tex[j])) {
      j++;
    }
    return _TeXGroup(tex.substring(i, j), j);
  }
  return _TeXGroup(tex[i], i + 1);
}

/// An icon that points the way the text reads.
///
/// Material's directional icons are not mirrored automatically, so a
/// right-pointing "open" arrow would still point right in Persian. This flips
/// it in a right-to-left context; symmetric icons must not use it.
class MirrorIcon extends StatelessWidget {
  const MirrorIcon(this.icon, {super.key, this.size, this.color});

  final IconData icon;
  final double? size;
  final Color? color;

  @override
  Widget build(BuildContext context) {
    final child = Icon(icon, size: size, color: color);
    if (Directionality.of(context) != TextDirection.rtl) return child;
    // Material's directional glyphs already mirror inside [Icon]; wrapping
    // them again turns the mirror back off. Only flip custom static glyphs.
    if (icon.matchTextDirection) return child;
    return Transform.flip(flipX: true, child: child);
  }
}

/// A formula rendered on the text baseline, for rows and tables where a full
/// [MathBlock] would be too heavy.  Fractions and roots still use the real
/// mathematical layout instead of the linear `.pretty` fallback.
class MathInline extends StatelessWidget {
  const MathInline({
    super.key,
    required this.math,
    this.size = OdeType.title,
    this.color,
  });

  final ExView math;
  final double size;
  final Color? color;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final style = TextStyle(fontSize: size, color: color ?? c.text);
    return Directionality(
      textDirection: TextDirection.ltr,
      child: Semantics(
        label: spokenMath(math.latex, plain: math.plain),
        excludeSemantics: true,
        child: SingleChildScrollView(
          scrollDirection: Axis.horizontal,
          child: Math.tex(
            inlineSafeMath(math.latex),
            mathStyle: MathStyle.text,
            textStyle: style,
            onErrorFallback: (error) => Text(
              math.pretty,
              style: style.copyWith(
                fontFamily: 'DejaVu Sans Mono',
                fontFamilyFallback: const ['monospace', 'Vazirmatn'],
              ),
            ),
          ),
        ),
      ),
    );
  }
}

/// Prose with inline mathematics.
///
/// The catalogue stores sentences with `$...$` for inline math and `$$...$$`
/// for display math, exactly the delimiters the TeX renderer expects.  This
/// widget splits the sentence and replaces every formula with a real
/// mathematical layout, so a fraction inside a paragraph stacks instead of
/// collapsing into `a/b`.  Text without delimiters renders as a plain [Text]
/// and costs nothing extra.
class MathText extends StatelessWidget {
  const MathText(
    this.text, {
    super.key,
    this.style,
    this.textAlign,
    this.maxLines,
    this.overflow,
    this.softWrap = true,
    this.interactive = true,
  });

  final String text;
  final TextStyle? style;
  final TextAlign? textAlign;
  final int? maxLines;
  final TextOverflow? overflow;
  final bool softWrap;

  /// Inline formulas open a larger view when tapped. Inside a row that already
  /// has its own action (an example that opens a workbench) the nested target
  /// is both confusing and smaller than the 48 dp guideline, so the caller can
  /// keep the spoken label and drop only the tap.
  final bool interactive;

  static final RegExp _pattern = RegExp(r'\$\$([\s\S]+?)\$\$|\$([\s\S]+?)\$');

  /// Opens a formula at a readable display size. The fitted inline form keeps
  /// the sentence together; on a 320 dp phone at the largest text size a long
  /// formula can be reduced a great deal, so the reader can tap it and read
  /// the same TeX in a scrollable dialog at a comfortable base size that still
  /// follows the reader's text scale.
  Future<void> _showEnlargedFormula(BuildContext context, String tex) {
    final l = L10n(Localizations.maybeLocaleOf(context) ?? const Locale('en'));
    return showDialog<void>(
      context: context,
      builder: (dialogContext) {
        final media = MediaQuery.sizeOf(dialogContext);
        final color =
            DefaultTextStyle.of(dialogContext).style.color ??
            Theme.of(dialogContext).colorScheme.onSurface;
        return Dialog(
          insetPadding: const EdgeInsets.all(16),
          child: ConstrainedBox(
            constraints: const BoxConstraints(maxWidth: 680),
            child: Padding(
              padding: const EdgeInsetsDirectional.fromSTEB(16, 12, 8, 16),
              child: Column(
                mainAxisSize: MainAxisSize.min,
                crossAxisAlignment: CrossAxisAlignment.stretch,
                children: [
                  Row(
                    children: [
                      Expanded(
                        child: Text(
                          l.t(I18nKeys.ui_enlarge_formula),
                          style: Theme.of(dialogContext).textTheme.titleSmall,
                        ),
                      ),
                      IconButton(
                        tooltip: MaterialLocalizations.of(dialogContext)
                            .closeButtonTooltip,
                        icon: const Icon(Icons.close_rounded),
                        onPressed: () => Navigator.of(dialogContext).pop(),
                      ),
                    ],
                  ),
                  const SizedBox(height: 4),
                  SizedBox(
                    height: (media.height * 0.45)
                        .clamp(120.0, 420.0)
                        .toDouble(),
                    child: SingleChildScrollView(
                      child: SingleChildScrollView(
                        scrollDirection: Axis.horizontal,
                        child: Directionality(
                          textDirection: TextDirection.ltr,
                          child: Math.tex(
                            safeMath(tex),
                            mathStyle: MathStyle.display,
                            // The dialog is scrollable in both axes, so it can
                            // follow the reader's text scale instead of being
                            // pinned; 22 px is the size at 100%.
                            textStyle: TextStyle(
                              fontSize: OdeType.headline,
                              color: color,
                            ),
                            onErrorFallback: (error) => Text(
                              tex,
                              style: TextStyle(
                                fontFamily: 'DejaVu Sans Mono',
                                fontFamilyFallback: const [
                                  'monospace',
                                  'Vazirmatn',
                                ],
                                fontSize: OdeType.title,
                                color: color,
                              ),
                            ),
                          ),
                        ),
                      ),
                    ),
                  ),
                ],
              ),
            ),
          ),
        );
      },
    );
  }

  @override
  Widget build(BuildContext context) {
    final base = style ?? DefaultTextStyle.of(context).style;
    final direction = Directionality.of(context);
    final matches = _pattern.allMatches(text);
    if (matches.isEmpty) {
      return Text(
        text,
        style: style,
        textAlign: textAlign,
        textDirection: direction,
        maxLines: maxLines,
        overflow: overflow,
        softWrap: softWrap,
      );
    }

    final spans = <InlineSpan>[];
    var cursor = 0;
    for (final match in matches) {
      if (match.start > cursor) {
        spans.add(TextSpan(text: text.substring(cursor, match.start)));
      }
      final display = match.group(1) != null;
      final tex = (match.group(1) ?? match.group(2) ?? '').trim();
      final size = base.fontSize ?? OdeType.body;
      if (tex.isNotEmpty) {
        // Isolate the formula from the surrounding sentence so the bidi
        // algorithm keeps Persian/Arabic punctuation on the correct side.
        if (direction == TextDirection.rtl) {
          spans.add(const TextSpan(text: '\u2066'));
        }
        // A WidgetSpan is already scaled by the paragraph's text scaler, so
        // the formula must ask for 1.0. Passing the inherited scale applied it
        // twice and pushed formulas out of their line box. The FittedBox keeps
        // a formula that is wider than the column inside it from overflowing.
        final formula = FittedBox(
          fit: BoxFit.scaleDown,
          alignment: AlignmentDirectional.centerStart,
          child: Math.tex(
            display ? safeMath(tex) : inlineSafeMath(tex),
            mathStyle: display ? MathStyle.display : MathStyle.text,
            textStyle: base.copyWith(fontSize: display ? size + 2 : size),
            textScaleFactor: 1,
            onErrorFallback: (error) => Text(
              tex,
              style: base.copyWith(
                fontFamily: 'DejaVu Sans Mono',
                fontFamilyFallback: const ['monospace', 'Vazirmatn'],
              ),
            ),
          ),
        );
        spans.add(
          WidgetSpan(
            alignment: PlaceholderAlignment.middle,
            child: Directionality(
              textDirection: TextDirection.ltr,
              child: interactive
                  ? Semantics(
                      label: spokenMath(tex),
                      hint: L10n(
                        Localizations.maybeLocaleOf(context) ??
                            const Locale('en'),
                      ).t(I18nKeys.ui_enlarge_formula),
                      button: true,
                      onTap: () => _showEnlargedFormula(context, tex),
                      excludeSemantics: true,
                      child: MouseRegion(
                        cursor: SystemMouseCursors.click,
                        child: GestureDetector(
                          behavior: HitTestBehavior.opaque,
                          onTap: () => _showEnlargedFormula(context, tex),
                          child: formula,
                        ),
                      ),
                    )
                  : Semantics(
                      label: spokenMath(tex),
                      excludeSemantics: true,
                      child: formula,
                    ),
            ),
          ),
        );
        if (direction == TextDirection.rtl) {
          spans.add(const TextSpan(text: '\u2069'));
        }
      }
      cursor = match.end;
    }
    if (cursor < text.length) {
      spans.add(TextSpan(text: text.substring(cursor)));
    }

    return Text.rich(
      TextSpan(children: spans),
      style: style,
      textAlign: textAlign,
      textDirection: direction,
      maxLines: maxLines,
      overflow: overflow,
      softWrap: softWrap,
    );
  }
}

class TypeBadge extends StatelessWidget {
  const TypeBadge(this.text, {super.key, this.icon, this.tone});

  final String text;
  final IconData? icon;
  final Color? tone;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final color = tone ?? c.accent;
    return Container(
      padding: const EdgeInsets.symmetric(horizontal: 12, vertical: 6),
      decoration: BoxDecoration(
        color: color.withValues(alpha: 0.06),
        borderRadius: BorderRadius.circular(100),
        border: Border.all(color: color.withValues(alpha: 0.28)),
      ),
      child: Row(
        mainAxisSize: MainAxisSize.min,
        children: [
          if (icon != null) ...[
            Icon(icon, size: 14, color: color),
            const SizedBox(width: 5),
          ],
          Flexible(
            child: MathText(
              text,
              maxLines: 1,
              overflow: TextOverflow.ellipsis,
              style: TextStyle(
                fontFamily: 'Vazirmatn',
                fontSize: OdeType.caption,
                fontWeight: FontWeight.w600,
                color: color,
              ),
            ),
          ),
        ],
      ),
    );
  }
}

/// A compact study note attached to a module. The key idea stays visible so the
/// page teaches while it computes; the worked example and pitfalls open on
/// demand so the workspace is not pushed off screen.
