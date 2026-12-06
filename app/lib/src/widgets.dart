import 'package:flutter/material.dart';
import 'package:flutter/rendering.dart';
import 'package:flutter/services.dart';
import 'package:flutter_math_fork/flutter_math.dart';

import 'app_state.dart';
import 'calc_widgets.dart';
import 'design.dart';
import 'i18n/sentence.dart';
import 'library.dart';
import 'l10n.dart';
import 'models.dart';
import 'solution_plan.dart';
import 'theme.dart';
import 'ux/solve_journal.dart';

class PageTitle extends StatelessWidget {
  const PageTitle({
    super.key,
    required this.icon,
    required this.title,
    required this.subtitle,
    this.tone,
  });

  final IconData icon;
  final String title;
  final String subtitle;
  final Color? tone;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final accent = tone ?? c.accent;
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
              const SizedBox(height: 1),
              MathText(subtitle, style: Theme.of(context).textTheme.bodySmall),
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
    this.padding = const EdgeInsets.all(24),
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
        borderRadius: BorderRadius.circular(20),
        border: Border.all(color: borderColor ?? c.line),
        boxShadow: elevated && !dark
            ? [
                BoxShadow(
                  color: Colors.black.withValues(alpha: 0.05),
                  blurRadius: 18,
                  offset: const Offset(0, 8),
                ),
              ]
            : null,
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
                ?.copyWith(fontSize: 14.5),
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
    this.size = 19,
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

/// LaTeX for the small text style.
///
/// flutter_math_fork 0.7.4 mis-sizes `\left`/`\right` delimiters when they sit
/// in a script-style fraction child (text style), which trips a layout
/// assertion.  Inline formulas are already set small, so plain delimiters look
/// right and lay out reliably.
String inlineSafeMath(String tex) => tex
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
  text = text.replaceAllMapped(
    RegExp(r'\\frac\s*\{([^{}]*)\}\s*\{([^{}]*)\}'),
    (match) => ' ${match[1]} over ${match[2]} ',
  );
  text = text.replaceAllMapped(
    RegExp(r'\\sqrt\s*\{([^{}]*)\}'),
    (match) => ' root of ${match[1]} ',
  );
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
    return Transform.flip(flipX: true, child: child);
  }
}

/// A formula rendered on the text baseline, for rows and tables where a full
/// [MathBlock] would be too heavy.  Fractions and roots still use the real
/// mathematical layout instead of the linear `.pretty` fallback.
class MathInline extends StatelessWidget {
  const MathInline({super.key, required this.math, this.size = 15, this.color});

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
  });

  final String text;
  final TextStyle? style;
  final TextAlign? textAlign;
  final int? maxLines;
  final TextOverflow? overflow;
  final bool softWrap;

  static final RegExp _pattern = RegExp(r'\$\$([\s\S]+?)\$\$|\$([\s\S]+?)\$');

  /// Opens a formula at a readable display size. The fitted inline form keeps
  /// the sentence together; on a 320 dp phone at the largest text size a long
  /// formula can be reduced a great deal, so the reader can tap it and read
  /// the same TeX in a scrollable dialog at a comfortable base size that still
  /// follows the reader's text scale.
  Future<void> _showEnlargedFormula(BuildContext context, String tex) {
    final l = L10n(
      Localizations.maybeLocaleOf(context) ?? const Locale('en'),
    );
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
              padding: const EdgeInsets.fromLTRB(16, 12, 8, 16),
              child: Column(
                mainAxisSize: MainAxisSize.min,
                crossAxisAlignment: CrossAxisAlignment.stretch,
                children: [
                  Row(
                    children: [
                      Expanded(
                        child: Text(
                          l.t('ui.enlarge_formula'),
                          style: Theme.of(dialogContext).textTheme.titleSmall,
                        ),
                      ),
                      IconButton(
                        tooltip: MaterialLocalizations.of(
                          dialogContext,
                        ).closeButtonTooltip,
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
                            tex,
                            mathStyle: MathStyle.display,
                            // The dialog is scrollable in both axes, so it can
                            // follow the reader's text scale instead of being
                            // pinned; 22 px is the size at 100%.
                            textStyle: TextStyle(fontSize: 22, color: color),
                            onErrorFallback: (error) => Text(
                              tex,
                              style: TextStyle(
                                fontFamily: 'DejaVu Sans Mono',
                                fontFamilyFallback: const [
                                  'monospace',
                                  'Vazirmatn',
                                ],
                                fontSize: 16,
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
      final size = base.fontSize ?? 14;
      if (tex.isNotEmpty) {
        // Isolate the formula from the surrounding sentence so the bidi
        // algorithm keeps Persian/Arabic punctuation on the correct side.
        if (direction == TextDirection.rtl) {
          spans.add(const TextSpan(text: '\u200E'));
        }
        spans.add(
          WidgetSpan(
            alignment: PlaceholderAlignment.middle,
            child: Directionality(
              textDirection: TextDirection.ltr,
              child: Semantics(
                label: spokenMath(tex),
                hint: L10n(
                  Localizations.maybeLocaleOf(context) ?? const Locale('en'),
                ).t('ui.enlarge_formula'),
                button: true,
                onTap: () => _showEnlargedFormula(context, tex),
                excludeSemantics: true,
                // A WidgetSpan is already scaled by the paragraph's text
                // scaler, so the formula must ask for 1.0. Passing the
                // inherited scale applied it twice and pushed formulas out
                // of their line box. The FittedBox keeps a formula that is
                // wider than the column inside it instead of overflowing.
                child: MouseRegion(
                  cursor: SystemMouseCursors.click,
                  child: GestureDetector(
                    behavior: HitTestBehavior.opaque,
                    onTap: () => _showEnlargedFormula(context, tex),
                    child: FittedBox(
                      fit: BoxFit.scaleDown,
                      alignment: Alignment.centerLeft,
                      child: Math.tex(
                        display ? tex : inlineSafeMath(tex),
                        mathStyle: display ? MathStyle.display : MathStyle.text,
                        textStyle: base.copyWith(
                          fontSize: display ? size + 2 : size,
                        ),
                        textScaleFactor: 1,
                        onErrorFallback: (error) => Text(
                          tex,
                          style: base.copyWith(
                            fontFamily: 'DejaVu Sans Mono',
                            fontFamilyFallback: const [
                              'monospace',
                              'Vazirmatn',
                            ],
                          ),
                        ),
                      ),
                    ),
                  ),
                ),
              ),
            ),
          ),
        );
        if (direction == TextDirection.rtl) {
          spans.add(const TextSpan(text: '\u200E'));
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
                fontSize: 12,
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
class LearningCard extends StatefulWidget {
  const LearningCard({
    super.key,
    required this.l10n,
    required this.title,
    required this.idea,
    this.points = const [],
    this.example,
    this.exampleCaption,
    this.pitfall,
    this.expandLabel,
    this.initiallyExpanded = false,
  });

  final L10n l10n;
  final String title;
  final String idea;
  final List<String> points;
  final ExView? example;
  final String? exampleCaption;
  final String? pitfall;
  final String? expandLabel;
  final bool initiallyExpanded;

  @override
  State<LearningCard> createState() => _LearningCardState();
}

class _LearningCardState extends State<LearningCard> {
  late bool _expanded = widget.initiallyExpanded;

  bool get _hasMore =>
      widget.points.isNotEmpty ||
      widget.example != null ||
      widget.pitfall != null;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final l = widget.l10n;
    final theme = Theme.of(context);
    // A quiet aside: the teaching note earns its colour from the icon and the
    // label, not from a tinted surface that competes with the workbench.
    return Container(
      decoration: BoxDecoration(
        color: c.cardAlt,
        borderRadius: BorderRadius.circular(16),
        border: Border.all(color: c.line),
      ),
      padding: const EdgeInsets.fromLTRB(16, 16, 16, 8),
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          Row(
            crossAxisAlignment: CrossAxisAlignment.start,
            children: [
              Container(
                width: 34,
                height: 34,
                decoration: BoxDecoration(
                  color: c.accentAlt.withValues(alpha: 0.14),
                  borderRadius: BorderRadius.circular(10),
                ),
                child: Icon(
                  Icons.school_outlined,
                  size: 19,
                  color: c.accentAlt,
                ),
              ),
              const SizedBox(width: 11),
              Expanded(
                child: Column(
                  crossAxisAlignment: CrossAxisAlignment.start,
                  children: [
                    Text(
                      l.t('ui.study_note'),
                      style: TextStyle(
                        fontFamily: 'Vazirmatn',
                        fontSize: 12,
                        fontWeight: FontWeight.w600,
                        color: c.accentAlt,
                      ),
                    ),
                    const SizedBox(height: 1),
                    MathText(
                      widget.title,
                      style: theme.textTheme.titleMedium?.copyWith(
                        fontSize: 14.5,
                        fontWeight: FontWeight.w700,
                      ),
                    ),
                  ],
                ),
              ),
            ],
          ),
          const SizedBox(height: 10),
          MathText(
            widget.idea,
            style: theme.textTheme.bodyMedium?.copyWith(height: 1.7),
          ),
          if (_hasMore) ...[
            AnimatedCrossFade(
              duration: const Duration(milliseconds: 200),
              sizeCurve: Curves.easeOutCubic,
              crossFadeState: _expanded
                  ? CrossFadeState.showSecond
                  : CrossFadeState.showFirst,
              firstChild: const SizedBox(width: double.infinity, height: 0),
              secondChild: _detail(context),
            ),
            Align(
              alignment: AlignmentDirectional.centerStart,
              child: TextButton.icon(
                onPressed: () => setState(() => _expanded = !_expanded),
                style: TextButton.styleFrom(
                  foregroundColor: c.accentAlt,
                  padding: const EdgeInsets.symmetric(horizontal: 8),
                  minimumSize: const Size(0, 36),
                  textStyle: const TextStyle(
                    fontFamily: 'Vazirmatn',
                    fontSize: 12,
                    fontWeight: FontWeight.w600,
                  ),
                ),
                icon: Icon(
                  _expanded
                      ? Icons.expand_less_rounded
                      : Icons.expand_more_rounded,
                  size: 18,
                ),
                label: Text(
                  _expanded
                      ? l.t('ui.hide_the_detail')
                      : widget.expandLabel ?? l.t('ui.worked_example_pitfalls'),
                ),
              ),
            ),
          ] else
            const SizedBox(height: 8),
        ],
      ),
    );
  }

  Widget _detail(BuildContext context) {
    final c = context.colors;
    final l = widget.l10n;
    final theme = Theme.of(context);
    return Padding(
      padding: const EdgeInsets.only(top: 4),
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          if (widget.points.isNotEmpty) ...[
            const SizedBox(height: 8),
            for (final point in widget.points)
              Padding(
                padding: const EdgeInsets.only(bottom: 7),
                child: Row(
                  crossAxisAlignment: CrossAxisAlignment.start,
                  children: [
                    Padding(
                      padding: const EdgeInsets.only(top: 8),
                      child: Container(
                        width: 5,
                        height: 5,
                        decoration: BoxDecoration(
                          color: c.accentAlt,
                          shape: BoxShape.circle,
                        ),
                      ),
                    ),
                    const SizedBox(width: 9),
                    Expanded(
                      child: MathText(
                        point,
                        style: theme.textTheme.bodySmall?.copyWith(
                          height: 1.65,
                          color: c.text.withValues(alpha: 0.86),
                        ),
                      ),
                    ),
                  ],
                ),
              ),
          ],
          if (widget.example != null) ...[
            const SizedBox(height: 8),
            MathText(
              widget.exampleCaption ?? l.t('ui.a_worked_example'),
              style: theme.textTheme.bodySmall?.copyWith(
                fontWeight: FontWeight.w600,
                color: c.muted,
              ),
            ),
            const SizedBox(height: 7),
            MathBlock(math: widget.example!, size: 17),
          ],
          if (widget.pitfall != null) ...[
            const SizedBox(height: 10),
            Row(
              crossAxisAlignment: CrossAxisAlignment.start,
              children: [
                Icon(
                  Icons.report_gmailerrorred_rounded,
                  size: 17,
                  color: c.warning,
                ),
                const SizedBox(width: 8),
                Expanded(
                  child: MathText(
                    '${l.t('ui.common_pitfall')}: ${widget.pitfall}',
                    style: theme.textTheme.bodySmall?.copyWith(
                      height: 1.65,
                      color: c.muted,
                    ),
                  ),
                ),
              ],
            ),
          ],
          const SizedBox(height: 2),
        ],
      ),
    );
  }
}

/// One tab of the result panel: a name, an icon and the body to show.
class _ResultTab {
  const _ResultTab({
    required this.icon,
    required this.label,
    required this.child,
  });

  final IconData icon;
  final String label;
  final Widget child;
}

/// Steps, Graph and Families behind one segmented control.
///
/// Only the selected body is built: a graph is the most expensive widget on
/// the page, and it has no business being laid out while the reader is
/// reading the steps. The control scrolls horizontally so a long Persian
/// label never squeezes the three segments into unreadable widths.
class _ResultTabs extends StatefulWidget {
  const _ResultTabs({required this.tabs});

  final List<_ResultTab> tabs;

  @override
  State<_ResultTabs> createState() => _ResultTabsState();
}

class _ResultTabsState extends State<_ResultTabs> {
  int _index = 0;

  @override
  void didUpdateWidget(covariant _ResultTabs oldWidget) {
    super.didUpdateWidget(oldWidget);
    if (_index >= widget.tabs.length) _index = 0;
  }

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final selected = _index < widget.tabs.length ? _index : 0;
    return Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        SingleChildScrollView(
          scrollDirection: Axis.horizontal,
          child: SegmentedButton<int>(
            showSelectedIcon: false,
            segments: [
              for (var i = 0; i < widget.tabs.length; i++)
                ButtonSegment<int>(
                  value: i,
                  icon: Icon(widget.tabs[i].icon, size: 17),
                  label: Text(widget.tabs[i].label),
                ),
            ],
            selected: {selected},
            onSelectionChanged: (values) =>
                setState(() => _index = values.first),
            style: ButtonStyle(
              visualDensity: VisualDensity.compact,
              textStyle: WidgetStatePropertyAll(
                const TextStyle(
                  fontFamily: 'Vazirmatn',
                  fontSize: 12.5,
                  fontWeight: FontWeight.w600,
                ),
              ),
              foregroundColor: WidgetStateProperty.resolveWith(
                (states) =>
                    states.contains(WidgetState.selected) ? c.accent : c.muted,
              ),
              side: WidgetStatePropertyAll(BorderSide(color: c.line)),
            ),
          ),
        ),
        const SizedBox(height: OdeSpace.lg),
        widget.tabs[selected].child,
      ],
    );
  }
}

class ResultView extends StatelessWidget {
  const ResultView({
    super.key,
    required this.result,
    required this.l10n,
    this.visual,
    this.problem,
    this.problemFields = const {},
    this.onEditInput,
  });

  final SolveResult result;
  final L10n l10n;

  /// The graph of the current problem.  It sits between the teaching note and
  /// the answer, so a reader sees the picture before reading the solution.
  final Widget? visual;

  /// The expression the reader solved. Supplying it enables "save" (the
  /// library keys an entry by workbench and input). A result shown without it
  /// keeps copy of the answer.
  final String? problem;

  /// The other text fields of the workbench, restored when the problem is
  /// reopened from the library.
  final Map<String, String> problemFields;

  /// Focuses the input field again. Null on a result the reader cannot edit.
  final VoidCallback? onEditInput;

  String get _answerText {
    if (result.mode == 'solve' && result.roots.isNotEmpty) {
      return result.roots.map((root) => root.plain).join(', ');
    }
    for (final math in [result.solution, result.explicitY, result.value]) {
      if (math != null && math.plain.isNotEmpty) return math.plain;
    }
    return result.error;
  }

  String get _answerLatex {
    if (result.mode == 'solve' && result.roots.isNotEmpty) {
      return result.roots.map((root) => root.latex).join(r',\;');
    }
    for (final math in [result.solution, result.explicitY]) {
      if (math != null && math.latex.isNotEmpty) return math.latex;
    }
    return '';
  }

  Future<void> _copyMath(BuildContext context, ExView? math) async {
    if (math == null) return;
    // Plain notation by default; LaTeX only when the reader asks for it.
    final asLatex = SettingsScope.maybeOf(context)?.copyLatex ?? false;
    final text = asLatex
        ? math.latex
        : (math.plain.isNotEmpty ? math.plain : math.pretty);
    await Clipboard.setData(ClipboardData(text: text));
    if (!context.mounted) return;
    ScaffoldMessenger.of(context)
        .showSnackBar(SnackBar(content: Text(l10n.t('ui.copied'))));
  }

  @override
  Widget build(BuildContext context) {
    if (!result.ok) {
      final tried = _whatWeTried(context);
      return Column(
        crossAxisAlignment: CrossAxisAlignment.stretch,
        children: [
          ErrorBanner(
            title: l10n.t('ui.not_solved'),
            message: _errorMessage(),
            hint: _errorHint(),
            onRetry: onEditInput,
            retryLabel: onEditInput == null ? null : l10n.t('ui.edit_input'),
          ),
          if (tried != null) ...[const SizedBox(height: 12), tried],
        ],
      );
    }

    final settings = SettingsScope.maybeOf(context);
    final showSteps = settings?.showSteps ?? true;
    final showChecks = settings?.showChecks ?? true;

    final methodLabel = result.method.isEmpty
        ? ''
        : _methodName(result.method, l10n);
    final methodReason = result.method.isEmpty
        ? ''
        : _methodReason(result.method, l10n);
    final typeLabel = _typeName();
    final c = context.colors;

    final stepsBody = Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        if (showSteps && result.steps.isNotEmpty) _stepsCard(context),
        if (showChecks && result.checks.isNotEmpty) ...[
          if (showSteps && result.steps.isNotEmpty) const SizedBox(height: 18),
          _verificationNode(context),
        ],
        if (showChecks &&
            (result.warnings.isNotEmpty || result.assumptions.isNotEmpty)) ...[
          const SizedBox(height: 18),
          _checksCard(context, includeChecks: false),
        ],
      ],
    );
    final familiesBody = _familiesCard(context);

    // The picture used to sit above the answer on every page. On a phone that
    // pushed the answer below the fold; the tabs keep the answer first and
    // still make the graph one tap away.
    // A tab only exists when it has something to show: switching Steps off in
    // settings must not leave an empty first tab in front of the graph.
    final hasPath =
        (showSteps && result.steps.isNotEmpty) ||
        (showChecks && result.checks.isNotEmpty) ||
        (showChecks &&
            (result.warnings.isNotEmpty || result.assumptions.isNotEmpty));
    final tabs = <_ResultTab>[
      if (hasPath)
        _ResultTab(
          icon: Icons.route_outlined,
          label: l10n.t('ui.steps'),
          child: stepsBody,
        ),
      if (visual != null)
        _ResultTab(
          icon: Icons.show_chart_rounded,
          label: l10n.t('ui.graph'),
          child: result.numericOnly && result.mode != 'topic'
              ? Column(
                  crossAxisAlignment: CrossAxisAlignment.stretch,
                  children: [
                    _NoteRow(
                      icon: Icons.straighten_rounded,
                      text: l10n.t('ui.numeric_graph_note'),
                      color: c.warning,
                    ),
                    const SizedBox(height: 10),
                    visual!,
                  ],
                )
              : visual!,
        ),
      if (familiesBody != null)
        _ResultTab(
          icon: Icons.layers_outlined,
          label: l10n.t('ui.families'),
          child: familiesBody,
        ),
    ];

    return Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        if (result.interpretedAs.isNotEmpty) ...[
          _interpretationCard(context),
          const SizedBox(height: 18),
        ],
        _answerCard(context),
        if (methodLabel.isNotEmpty) ...[
          const SizedBox(height: 14),
          Padding(
            padding: const EdgeInsets.symmetric(horizontal: 2),
            child: MethodBadge(
              label: methodLabel,
              typeLabel: typeLabel.isEmpty || typeLabel == methodLabel
                  ? null
                  : typeLabel,
              detail: methodReason.isEmpty ? null : methodReason,
            ),
          ),
        ],
        const SizedBox(height: 12),
        _actions(context),
        if (tabs.length == 1) ...[
          const SizedBox(height: 18),
          tabs.single.child,
        ] else if (tabs.length > 1) ...[
          const SizedBox(height: 18),
          _ResultTabs(tabs: tabs),
        ],
      ],
    );
  }

  /// Every family the result belongs to: the alternative forms the engine
  /// named, the branches of a family, and any singular solutions. Null when
  /// the engine reported nothing to list.
  Widget? _familiesCard(BuildContext context) {
    final c = context.colors;
    final items = <Widget>[];
    final alternates = <String>[];
    for (final id in result.alsoForms) {
      if (id == result.typeId) continue;
      final key = 'ui.type.$id';
      if (l10n.has(key)) alternates.add(l10n.t(key));
    }
    if (alternates.isNotEmpty) {
      items.add(
        Wrap(
          spacing: 8,
          runSpacing: 8,
          children: [
            for (final name in alternates)
              TypeBadge(name, icon: Icons.layers_outlined),
          ],
        ),
      );
    }
    for (final branch in result.familyBranches) {
      items.add(
        Padding(
          padding: const EdgeInsets.only(top: 10),
          child: MathBlock(math: branch, size: 16),
        ),
      );
    }
    if (result.singular.isNotEmpty) {
      items.add(
        Padding(
          padding: const EdgeInsets.only(top: 14),
          child: SectionLabel(l10n.t('ui.singular_solutions')),
        ),
      );
      for (final single in result.singular) {
        items.add(
          Padding(
            padding: const EdgeInsets.only(top: 8),
            child: MathBlock(math: single, size: 16),
          ),
        );
      }
    }
    if (items.isEmpty) return null;
    return SoftCard(
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          SectionLabel(l10n.t('ui.families'), icon: Icons.layers_outlined),
          const SizedBox(height: 12),
          ...items,
          if (result.family.isNotEmpty) ...[
            const SizedBox(height: 12),
            _NoteRow(
              icon: Icons.info_outline_rounded,
              text: l10n.has('ui.type.${result.family}')
                  ? l10n.t('ui.type.${result.family}')
                  : result.family,
              color: c.muted,
            ),
          ],
        ],
      ),
    );
  }

  /// The last node of the solution path: the engine's substitution checks.
  Widget _verificationNode(BuildContext context) {
    final c = context.colors;
    return StepCard(
      index: result.steps.length + 1,
      title: Text(
        l10n.t('ui.check_by_substitution'),
        style: Theme.of(context).textTheme.titleMedium
            ?.copyWith(fontSize: 14, fontWeight: FontWeight.w700),
      ),
      expanded: true,
      onToggle: () {},
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          for (final check in result.checks)
            Padding(
              padding: const EdgeInsets.only(bottom: 8),
              child: Row(
                crossAxisAlignment: CrossAxisAlignment.start,
                children: [
                  Icon(
                    check.ok
                        ? Icons.verified_rounded
                        : Icons.error_outline_rounded,
                    size: 19,
                    color: check.ok ? c.success : c.warning,
                  ),
                  const SizedBox(width: 9),
                  Expanded(child: _checkBody(context, check)),
                ],
              ),
            ),
        ],
      ),
    );
  }

  /// The forms the engine checked before it gave up.
  ///
  /// The failure message names them in one sentence; this card repeats the
  /// list as badges, collapsed, so the reader can see what was actually tried
  /// instead of guessing whether their type was considered.
  Widget? _whatWeTried(BuildContext context) {
    final List<String> forms;
    final String intro;
    if (result.errorCode == 'ode.f16') {
      forms = const [
        'separable',
        'exact',
        'linear',
        'bernoulli',
        'homogeneous',
        'riccati',
        'clairaut',
        'lagrange',
        'linear_sub',
      ];
      intro = l10n.t('ui.first_order_not_matched');
    } else if (result.errorCode == 'ode.f14') {
      forms = const [
        'linear_cc',
        'quadrature',
        'reduction_missing_x',
        'reduction_missing_y',
      ];
      intro = l10n.t('ui.higher_order_not_matched');
    } else {
      return null;
    }
    final c = context.colors;
    final theme = Theme.of(context);
    return SoftCard(
      padding: EdgeInsets.zero,
      elevated: false,
      child: Theme(
        data: theme.copyWith(dividerColor: Colors.transparent),
        child: ExpansionTile(
          tilePadding: const EdgeInsets.symmetric(
            horizontal: OdeSpace.lg,
            vertical: OdeSpace.xs,
          ),
          childrenPadding: const EdgeInsets.fromLTRB(
            OdeSpace.lg,
            0,
            OdeSpace.lg,
            OdeSpace.lg,
          ),
          leading: Icon(Icons.fact_check_outlined, size: 18, color: c.muted),
          title: Text(
            l10n.t('ui.what_we_tried'),
            style: theme.textTheme.bodyMedium?.copyWith(
              fontWeight: FontWeight.w600,
            ),
          ),
          children: [
            Align(
              alignment: AlignmentDirectional.centerStart,
              child: Text(
                intro,
                style: theme.textTheme.bodySmall?.copyWith(color: c.muted),
              ),
            ),
            const SizedBox(height: OdeSpace.sm),
            Wrap(
              spacing: 8,
              runSpacing: 8,
              children: [
                for (final id in forms)
                  TypeBadge(
                    l10n.has('ui.type.$id') ? l10n.t('ui.type.$id') : id,
                    icon: Icons.check_circle_outline_rounded,
                    tone: c.muted,
                  ),
              ],
            ),
          ],
        ),
      ),
    );
  }

  /// The next action for a failure, chosen by what kind of failure it is.
  ///
  /// The engine's message says what went wrong; this line says what to change,
  /// which is the part a reader cannot infer from "integration failed".
  String? _errorHint() {
    final code = result.errorCode;
    const simplify = {
      'not_integrable',
      'integration_failed',
      'too_complex',
      'too_long',
      'too_many_steps',
    };
    const unsupported = {
      'unsupported',
      'unsupported_form',
      'unsupported_characteristic_polynomial',
      'unknown_family',
      'unknown_topic',
      'unknown_case',
      'complex_repeated_eigenvalue_not_supported',
    };
    const syntax = {
      'bad_expression',
      'invalid_expression',
      'unexpected_token',
      'trailing_input',
      'bad_characters',
      'unknown_function',
      'bad_bounds',
      'bounds_missing',
    };
    if (simplify.contains(code)) return l10n.t('ui.hint_simplify_or_numeric');
    if (unsupported.contains(code)) return l10n.t('ui.hint_unsupported_family');
    if (syntax.contains(code)) return l10n.t('ui.hint_check_syntax');
    return null;
  }

  String _errorMessage() {
    final code = result.errorCode;
    if (code.isNotEmpty) {
      final params = <String, Object?>{...result.errorParams};
      if (result.hasErrorPoint && result.errorPoint != null) {
        params['point'] = _formatNumber(result.errorPoint!);
      }
      final key = 'error.$code';
      final text = l10n.t(key, params);
      if (text != key) return text;
    }
    if (result.error.isNotEmpty) return result.error;
    return l10n.t('error.unavailable');
  }

  Widget _interpretationCard(BuildContext context) {
    final theme = Theme.of(context);
    final c = context.colors;
    return SoftCard(
      padding: const EdgeInsets.symmetric(horizontal: 16, vertical: 12),
      elevated: false,
      child: Row(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          Icon(Icons.info_outline_rounded, size: 18, color: c.accent),
          const SizedBox(width: 10),
          Expanded(
            child: LocalizedSentence(
              l10n: l10n,
              messageKey: 'note.interpreted_as',
              math: [
                MathInline(
                  math: ExView(
                    plain: result.interpretedAs,
                    pretty: result.interpretedAs,
                    latex: result.interpretedAsLatex.isEmpty
                        ? result.interpretedAs
                        : result.interpretedAsLatex,
                  ),
                ),
              ],
              style: theme.textTheme.bodySmall?.copyWith(height: 1.6),
            ),
          ),
        ],
      ),
    );
  }

  String _typeName() {
    if (result.mode == 'derivative') {
      if (result.implicit) return l10n.t('ui.implicit_derivative');
      if (result.order > 3) {
        return l10n.t('ui.derivative_of_order', {'order': result.order});
      }
      switch (result.order) {
        case 3:
          return l10n.t('ui.third_derivative');
        case 2:
          return l10n.t('ui.second_derivative');
        default:
          return l10n.t('ui.first_derivative');
      }
    }
    if (result.mode == 'limit') {
      if (result.side == 'left') return l10n.t('ui.left_hand_limit');
      if (result.side == 'right') {
        return l10n.t('ui.right_hand_limit');
      }
      return l10n.t('ui.limit');
    }
    if (result.mode == 'continuity') {
      return l10n.t('ui.continuity');
    }
    if (result.mode == 'integral') {
      final def = result.definite;
      switch (result.dimension) {
        case 3:
          return def
              ? l10n.t('ui.triple_integral_definite')
              : l10n.t('ui.triple_integral');
        case 2:
          return def
              ? l10n.t('ui.double_integral_definite')
              : l10n.t('ui.double_integral');
        default:
          return def
              ? l10n.t('ui.definite_integral')
              : l10n.t('ui.indefinite_integral');
      }
    }
    final typeKey = 'ui.type.${result.typeId}';
    if (l10n.has(typeKey)) return l10n.t(typeKey);
    return l10n.isFa ? result.typeFa : result.typeEn;
  }

  String _angleText(double angle) => angle == angle.roundToDouble()
      ? '${angle.toStringAsFixed(0)}°'
      : '${angle.toStringAsFixed(1)}°';

  String _joinFormNames(List<String> names) =>
      names.join(l10n.t('ui.list_separator'));

  String _seriesTestLabel(String test) => switch (test) {
    'geometric' => l10n.t('ui.geometric_series'),
    'p-series' => l10n.t('ui.p_series'),
    'ratio' => l10n.t('ui.ratio_test'),
    'root' => l10n.t('ui.root_test'),
    'alternating' => l10n.t('ui.alternating_series'),
    'nth-term' => l10n.t('ui.nth_term_test'),
    _ => l10n.t('ui.numeric_evidence'),
  };

  int _decimals(BuildContext context) =>
      SettingsScope.maybeOf(context)?.decimalPlaces ?? 0;

  String _formatNumber(double v, {int decimals = 0}) {
    if (v.isNaN) return '?';
    if (!v.isFinite) return v.sign < 0 ? '−∞' : '∞';
    if (v.abs() < 1e-12) return '0';
    if (decimals > 0) {
      var fixed = v.toStringAsFixed(decimals);
      if (fixed.contains('.')) {
        fixed = fixed.replaceFirst(RegExp(r'0+$'), '');
        if (fixed.endsWith('.')) fixed = fixed.substring(0, fixed.length - 1);
      }
      return fixed;
    }
    var s = v.toStringAsPrecision(10);
    if (s.contains('e')) return s;
    if (s.contains('.')) s = s.replaceFirst(RegExp(r'0+$'), '');
    if (s.endsWith('.')) s = s.substring(0, s.length - 1);
    return s;
  }

  String _limitSideText(ExView? value, bool infinite, int sign) {
    if (value != null) return value.pretty;
    if (infinite) return sign < 0 ? '−∞' : '∞';
    return l10n.t('ui.does_not_exist');
  }

  /// Badge-ready LaTeX for the two one-sided limits.
  String _limitSideBadge(ExView? value, bool infinite, int sign) {
    if (value != null) return '\$${value.latex}\$';
    if (infinite) return sign < 0 ? r'$-\infty$' : r'$\infty$';
    return l10n.t('ui.does_not_exist');
  }

  String _limitSideLatex(ExView? value, bool infinite, int sign) {
    if (value != null) return value.latex;
    if (infinite) return sign < 0 ? '-\\infty' : '\\infty';
    return '\\text{DNE}';
  }

  /// Badge-ready LaTeX for one gradient component.
  String _gradientLatex(int index, ExView component) {
    final vars = result.vars;
    final variable = index < vars.length && vars[index].isNotEmpty
        ? vars[index]
        : 'x_{${index + 1}}';
    return '\$\\frac{\\partial f}{\\partial $variable} = ${component.latex}\$';
  }

  /// `f_xx` -> `f_{xx}`, so a partial-derivative label keeps its subscript.
  String _partialLabel(String label) {
    final underscore = label.indexOf('_');
    if (underscore < 0) return label;
    return '${label.substring(0, underscore)}_{${label.substring(underscore + 1)}}';
  }

  String _lawName(String id) {
    switch (id) {
      case 'constant':
        return l10n.t('ui.constant_law');
      case 'identity':
        return l10n.t('ui.identity_law');
      case 'sum':
        return l10n.t('ui.sum_law');
      case 'product':
        return l10n.t('ui.product_law');
      case 'quotient':
        return l10n.t('ui.quotient_law');
      case 'power':
        return l10n.t('ui.power_law');
      case 'composite':
        return l10n.t('ui.composition');
      case 'lhopital':
        return l10n.t('ui.l_h_pital');
      case 'algebraic_simplification':
        return l10n.t('ui.algebraic_simplification');
      case 'exponential_rewrite':
        return l10n.t('ui.exponential_rewrite');
      case 'squeeze':
        return l10n.t('ui.squeeze_law');
      case 'two_sided':
        return l10n.t('ui.two_sided_check');
      default:
        return id;
    }
  }

  String _discontinuityName(String kind) {
    switch (kind) {
      case 'removable':
        return l10n.t('ui.removable_discontinuity');
      case 'jump':
        return l10n.t('ui.jump_discontinuity');
      case 'infinite':
        return l10n.t('ui.infinite_discontinuity');
      case 'oscillatory':
        return l10n.t('ui.the_limit_does_not_exist');
      default:
        return l10n.t('ui.not_continuous');
    }
  }

  List<String> get _integralVars =>
      result.vars.isEmpty ? <String>[result.variable] : result.vars;

  ExView? _integralFormula(int decimals) {
    final f = result.normalized;
    if (f == null) return null;
    final vars = _integralVars;
    final latexSigns = vars.length >= 3
        ? '\\iiint'
        : (vars.length == 2 ? '\\iint' : '\\int');
    final prettySigns = vars.length >= 3
        ? '∫∫∫'
        : (vars.length == 2 ? '∫∫' : '∫');
    final diffs = vars.map((v) => '\\,d$v').join();
    final prettyDiffs = vars.map((v) => ' d$v').join();
    final solutionLatex = result.solution?.latex;
    final solutionPretty = result.solution?.pretty;
    final valueText = _formatNumber(result.numericValue, decimals: decimals);
    final rhsLatex = result.divergent
        ? '\\text{diverges}'
        : (solutionLatex ?? (result.hasNumeric ? valueText : '\\text{?}'));
    final rhsPretty = result.divergent
        ? l10n.t('ui.diverges')
        : (solutionPretty ?? (result.hasNumeric ? valueText : '?'));

    String latex;
    String pretty;
    if (result.definite) {
      final buffer = StringBuffer();
      for (var i = vars.length - 1; i >= 0; i--) {
        final lo = i < result.lower.length ? result.lower[i] : '0';
        final hi = i < result.upper.length ? result.upper[i] : '1';
        buffer.write('\\int_{$lo}^{$hi}');
      }
      latex = '$buffer ${f.latex}$diffs';
      latex += ' = $rhsLatex';
      pretty =
          '$prettySigns${result.lower.isEmpty ? '' : ' '}${f.pretty}$prettyDiffs';
      if (result.lower.length == vars.length &&
          result.upper.length == vars.length) {
        final bounds = <String>[];
        for (var i = 0; i < vars.length; i++) {
          bounds.add('${vars[i]}: ${result.lower[i]} → ${result.upper[i]}');
        }
        pretty = '${bounds.join(', ')}:  $pretty';
      }
      pretty += ' = $rhsPretty';
    } else {
      latex = '$latexSigns ${f.latex}$diffs = ${solutionLatex ?? ''} + C';
      pretty =
          '$prettySigns ${f.pretty}$prettyDiffs = ${solutionPretty ?? ''} + C';
    }
    return ExView(plain: pretty, pretty: pretty, latex: latex);
  }

  ExView? _derivativeFormula() {
    final d = result.solution;
    if (d == null) return null;
    final v = result.variable.isEmpty ? 'x' : result.variable;
    final order = result.order <= 0 ? 1 : result.order;
    if (result.implicit) {
      final y = result.vars.isNotEmpty ? result.vars.first : 'y';
      final symbol = order == 1 ? 'd$y/d$v' : 'd^$order$y/d$v^$order';
      final latex = order == 1
          ? '\\frac{d$y}{d$v}'
          : '\\frac{d^{$order}$y}{d$v^{$order}}';
      return ExView(
        plain: '$symbol = ${d.plain}',
        pretty: '$symbol = ${d.pretty}',
        latex: '$latex = ${d.latex}',
      );
    }
    final f = result.normalized;
    if (f == null) return null;
    final symbol = order == 1 ? 'd' : 'd^$order';
    final latexOp = order == 1
        ? '\\frac{d}{d$v}'
        : '\\frac{d^{$order}}{d$v^{$order}}';
    return ExView(
      plain: '$symbol/d$v [${f.plain}] = ${d.plain}',
      pretty: '$symbol/d$v [${f.pretty}] = ${d.pretty}',
      latex: '$latexOp\\left(${f.latex}\\right) = ${d.latex}',
    );
  }

  /// Copy, save and edit, the three things a reader wants next.
  ///
  /// Save needs the workbench index, which only the surrounding journal knows,
  /// and an input string. Without either, the button is omitted rather than
  /// saving an entry that cannot be reopened.
  Widget _actions(BuildContext context) {
    final trimmed = problem?.trim() ?? '';
    final journal = SolveJournal.maybeOf(context);
    final settings = SettingsScope.maybeOf(context);
    final entry = (trimmed.isNotEmpty && journal != null)
        ? LibraryEntry(
            page: journal.page,
            input: trimmed,
            answer: _answerText,
            at: DateTime.now().millisecondsSinceEpoch,
            fields: problemFields,
          )
        : null;
    final saved = entry != null && settings?.isFavorite(entry) == true;

    Widget button(IconData icon, String label, VoidCallback onPressed) {
      return OutlinedButton.icon(
        onPressed: onPressed,
        icon: Icon(icon, size: 17),
        label: Text(label),
        style: OutlinedButton.styleFrom(
          minimumSize: const Size(0, OdeTarget.min),
          padding: const EdgeInsets.symmetric(horizontal: OdeSpace.md),
          textStyle: const TextStyle(
            fontFamily: 'Vazirmatn',
            fontSize: 12.5,
            fontWeight: FontWeight.w600,
          ),
        ),
      );
    }

    final answer = _answerText;
    return Wrap(
      spacing: OdeSpace.sm,
      runSpacing: OdeSpace.sm,
      children: [
        if (answer.isNotEmpty)
          button(Icons.copy_rounded, l10n.t('ui.copy_answer'), () async {
            await Clipboard.setData(ClipboardData(text: answer));
            if (!context.mounted) return;
            ScaffoldMessenger.of(context)
                .showSnackBar(SnackBar(content: Text(l10n.t('ui.copied'))));
          }),
        if (_answerLatex.isNotEmpty)
          button(Icons.code_rounded, l10n.t('ui.copy_latex'), () async {
            await Clipboard.setData(ClipboardData(text: _answerLatex));
            if (!context.mounted) return;
            ScaffoldMessenger.of(context)
                .showSnackBar(SnackBar(content: Text(l10n.t('ui.copied'))));
          }),
        if (entry != null && settings != null)
          button(
            saved ? Icons.bookmark_rounded : Icons.bookmark_add_outlined,
            l10n.t(saved ? 'ui.saved_problem' : 'ui.save_problem'),
            () => settings.toggleFavorite(entry),
          ),
        if (onEditInput != null)
          button(Icons.edit_outlined, l10n.t('ui.edit_input'), onEditInput!),
      ],
    );
  }

  Widget _answerCard(BuildContext context) {
    final c = context.colors;
    final badges = <Widget>[];
    if (result.ok && result.verified && !result.numericOnly) {
      badges.add(VerifiedBadge(label: l10n.t('ui.verified')));
    }
    // A numeric answer must never read like a closed form. The badge and the
    // warning border are the two signals a reader sees before the formula.
    if (result.numericOnly && result.mode != 'topic') {
      badges.add(
        TypeBadge(
          l10n.t('ui.approximate_rk4'),
          icon: Icons.straighten_rounded,
          tone: c.warning,
        ),
      );
    }
    // When the engine named a method, the MethodBadge under this card already
    // carries the problem family; repeating it here would say the same thing
    // twice on one screen.
    if (result.method.isEmpty && _typeName().isNotEmpty) {
      badges.add(TypeBadge(_typeName(), icon: Icons.category_outlined));
    }
    if (result.order > 0) {
      badges.add(TypeBadge(l10n.t('ui.order', {'order': result.order})));
    }
    if (result.mode == 'oblique') {
      final angle = result.trajectoryAngle;
      final text = angle == angle.roundToDouble()
          ? r'$\alpha = ' + angle.toStringAsFixed(0) + r'^\circ$'
          : r'$\alpha = ' + angle.toStringAsFixed(1) + r'^\circ$';
      badges.add(TypeBadge(text, icon: Icons.straighten_rounded));
    }
    if (!result.closedForm) {
      badges.add(
        TypeBadge(
          l10n.t('ui.quadrature_answer'),
          icon: Icons.functions_rounded,
          tone: c.warning,
        ),
      );
    }
    if (result.divergent) {
      badges.add(
        TypeBadge(
          l10n.t('ui.divergent'),
          icon: Icons.trending_up_rounded,
          tone: c.warning,
        ),
      );
    } else if (result.improper) {
      badges.add(
        TypeBadge(
          l10n.t('ui.improper_integral'),
          icon: Icons.warning_amber_rounded,
          tone: c.warning,
        ),
      );
    }
    if (result.ok && !result.verified) {
      badges.add(
        TypeBadge(
          l10n.t('ui.not_verified'),
          icon: Icons.help_outline_rounded,
          tone: c.warning,
        ),
      );
    }
    if (result.timeMs > 0) {
      // The badge sits in an RTL row, so isolate the number and unit as one
      // left-to-right run; otherwise Persian layout prints "ms 1".
      badges.add(
        TypeBadge(
          '\u2066${result.timeMs} ms\u2069',
          icon: Icons.bolt_rounded,
          tone: c.muted,
        ),
      );
    }

    final children = <Widget>[];
    children.add(Wrap(spacing: 8, runSpacing: 8, children: badges));
    final alternates = <String>[];
    for (final id in result.alsoForms) {
      if (id == result.typeId) continue;
      final key = 'ui.type.$id';
      if (l10n.has(key)) alternates.add(l10n.t(key));
    }
    if (alternates.isNotEmpty) {
      children.add(const SizedBox(height: 10));
      children.add(
        _NoteRow(
          icon: Icons.layers_outlined,
          text: l10n.t('ui.also_forms', {'forms': _joinFormNames(alternates)}),
          color: c.muted,
        ),
      );
    }
    children.add(const SizedBox(height: 16));

    if (result.numericOnly && result.mode != 'topic') {
      children.add(SectionLabel(l10n.t('ui.numerical_solution')));
      children.add(const SizedBox(height: 10));
      final rhs = result.numericRhs.isEmpty ? 'f(x, y, y′)' : result.numericRhs;
      final rhsLatex = result.numericRhsLatex.isEmpty
          ? rhs.replaceAll('−', '-')
          : result.numericRhsLatex;
      final order = result.order < 1 ? 1 : result.order;
      final asciiPrime = List.filled(order, "'").join();
      const prettyPrimes = ['', '′', '″', '‴', '⁗'];
      final prettyPrime = order < prettyPrimes.length
          ? prettyPrimes[order]
          : '($order)';
      children.add(
        MathBlock(
          math: ExView(
            plain: "y$asciiPrime = $rhs",
            pretty: "y$prettyPrime = $rhs",
            latex: "y$asciiPrime = $rhsLatex",
          ),
          accent: true,
          size: 22,
          tooltip: l10n.t('ui.copy'),
        ),
      );
      children.add(const SizedBox(height: 12));
      children.add(
        MathText(
          result.numericNote.isEmpty
              ? l10n.t('ui.no_closed_form_was_found_the_curves_below_are_ap')
              : result.numericNote,
          style: Theme.of(context).textTheme.bodyMedium,
        ),
      );
      children.add(const SizedBox(height: 10));
      children.add(
        TypeBadge(
          l10n.t('ui.approximate'),
          icon: Icons.straighten_rounded,
          tone: c.warning,
        ),
      );
    } else if (result.mode == 'wronskian') {
      children.add(SectionLabel(l10n.t('ui.wronskian_determinant')));
      children.add(const SizedBox(height: 10));
      if (result.wronskian != null) {
        children.add(
          MathBlock(
            math: result.wronskian!,
            accent: true,
            size: 22,
            tooltip: l10n.t('ui.copy'),
            onCopy: () => _copyMath(context, result.wronskian),
          ),
        );
      }
      children.add(const SizedBox(height: 12));
      children.add(_independenceBanner(context));
    } else if (result.mode == 'integral') {
      final isDefinite = result.definite;
      children.add(
        SectionLabel(
          isDefinite
              ? l10n.t('ui.definite_integral')
              : l10n.t('ui.indefinite_integral'),
        ),
      );
      children.add(const SizedBox(height: 10));
      final formula = _integralFormula(_decimals(context));
      if (formula != null) {
        children.add(
          MathBlock(
            math: formula,
            accent: true,
            size: 21,
            tooltip: l10n.t('ui.copy'),
            onCopy: () => _copyMath(context, formula),
          ),
        );
      }
      if (isDefinite && result.solution != null && result.hasNumeric) {
        children.add(const SizedBox(height: 10));
        children.add(
          Text(
            '≈ ${_formatNumber(result.numericValue, decimals: _decimals(context))}',
            style: Theme.of(context).textTheme.bodySmall
                ?.copyWith(fontFamily: 'DejaVu Sans Mono', letterSpacing: 0.2),
          ),
        );
      }
      if (result.divergent) {
        children.add(const SizedBox(height: 12));
        children.add(
          _NoteRow(
            icon: Icons.trending_up_rounded,
            text: l10n.t('ui.the_integral_diverges_the_integrand_is_singular'),
            color: c.warning,
          ),
        );
      } else if (result.improper && result.singularities.isNotEmpty) {
        children.add(const SizedBox(height: 12));
        children.add(
          _NoteRow(
            icon: Icons.warning_amber_rounded,
            text: l10n.t('ui.improper_integral', {
              'points': result.singularities.join(', '),
            }),
            color: c.muted,
          ),
        );
      }
    } else if (result.mode == 'limit') {
      children.add(SectionLabel(l10n.t('ui.limit')));
      children.add(const SizedBox(height: 10));
      final f = result.normalized;
      final v = result.variable.isEmpty ? 'x' : result.variable;
      final a = result.point.isEmpty ? '0' : result.point;
      final aTex = result.pointLatex.isEmpty ? a : result.pointLatex;
      final sub = result.side == 'left'
          ? '$a^-'
          : (result.side == 'right' ? '$a^+' : a);
      String rhsLatex;
      String rhsPretty;
      if (result.solution != null) {
        rhsLatex = result.solution!.latex;
        rhsPretty = result.solution!.pretty;
      } else if (result.limitInfinite) {
        rhsLatex = result.limitSign < 0 ? '-\\infty' : '\\infty';
        rhsPretty = result.limitSign < 0 ? '−∞' : '∞';
      } else if (result.hasNumeric) {
        rhsLatex =
            '\\approx ${_formatNumber(result.numericValue, decimals: _decimals(context))}';
        rhsPretty =
            '≈ ${_formatNumber(result.numericValue, decimals: _decimals(context))}';
      } else {
        rhsLatex = '\\text{does not exist}';
        rhsPretty = l10n.t('ui.does_not_exist');
      }
      final bodyLatex = f == null ? '' : f.latex;
      final bodyPretty = f == null ? '' : f.pretty;
      final subTex = result.side == 'left'
          ? '$aTex^-'
          : (result.side == 'right' ? '$aTex^+' : aTex);
      final formula = ExView(
        plain: 'lim $v -> $sub  $bodyPretty  = $rhsPretty',
        pretty: 'lim $v → $sub  ($bodyPretty) = $rhsPretty',
        latex: '\\lim_{$v \\to $subTex} $bodyLatex = $rhsLatex',
      );
      children.add(
        MathBlock(
          math: formula,
          accent: true,
          size: 21,
          tooltip: l10n.t('ui.copy'),
          onCopy: () => _copyMath(context, formula),
        ),
      );
      if (result.side == 'both' &&
          (result.leftExists ||
              result.rightExists ||
              result.leftInfinite ||
              result.rightInfinite)) {
        children.add(const SizedBox(height: 12));
        children.add(
          Wrap(
            spacing: 10,
            runSpacing: 8,
            children: [
              TypeBadge(
                '${l10n.t('ui.left_2')}: ${_limitSideBadge(result.leftValue, result.leftInfinite, result.leftSign)}',
                icon: Icons.west_rounded,
                tone: c.muted,
              ),
              TypeBadge(
                '${l10n.t('ui.right_2')}: ${_limitSideBadge(result.rightValue, result.rightInfinite, result.rightSign)}',
                icon: Icons.east_rounded,
                tone: c.muted,
              ),
            ],
          ),
        );
      }
      if (result.laws.isNotEmpty) {
        children.add(const SizedBox(height: 12));
        children.add(
          MathText(
            '${l10n.t('ui.rules')}: ${result.laws.map((e) => _lawName(e)).join(' · ')}',
            style: Theme.of(context).textTheme.bodySmall,
          ),
        );
      }
    } else if (result.mode == 'continuity') {
      final v = result.variable.isEmpty ? 'x' : result.variable;
      final a = result.point.isEmpty ? '0' : result.point;
      final aTex = result.pointLatex.isEmpty ? a : result.pointLatex;
      final verdict = result.continuous
          ? l10n.t('ui.continuous_at_this_point')
          : _discontinuityName(result.discontinuity);
      children.add(SectionLabel(l10n.t('ui.continuity')));
      children.add(const SizedBox(height: 10));
      children.add(
        Container(
          padding: const EdgeInsets.symmetric(horizontal: 14, vertical: 13),
          decoration: BoxDecoration(
            color: result.continuous ? c.accentSoft : c.warningSoft,
            borderRadius: BorderRadius.circular(14),
            border: Border.all(
              color: (result.continuous ? c.accent : c.warning).withValues(
                alpha: 0.3,
              ),
            ),
          ),
          child: Row(
            children: [
              Icon(
                result.continuous
                    ? Icons.check_circle_rounded
                    : Icons.info_rounded,
                size: 19,
                color: result.continuous ? c.success : c.warning,
              ),
              const SizedBox(width: 9),
              Expanded(
                child: Text(
                  verdict,
                  style: Theme.of(context).textTheme.bodyMedium,
                ),
              ),
            ],
          ),
        ),
      );
      children.add(const SizedBox(height: 12));
      final lines = <ExView>[
        ExView(
          plain:
              'lim $v -> $a-  f = ${_limitSideText(result.leftValue, result.leftInfinite, result.leftSign)}',
          pretty:
              'lim $v → $a⁻  f($v) = ${_limitSideText(result.leftValue, result.leftInfinite, result.leftSign)}',
          latex:
              '\\lim_{$v \\to $aTex^-} f($v) = ${_limitSideLatex(result.leftValue, result.leftInfinite, result.leftSign)}',
        ),
        ExView(
          plain:
              'lim $v -> $a+  f = ${_limitSideText(result.rightValue, result.rightInfinite, result.rightSign)}',
          pretty:
              'lim $v → $a⁺  f($v) = ${_limitSideText(result.rightValue, result.rightInfinite, result.rightSign)}',
          latex:
              '\\lim_{$v \\to $aTex^+} f($v) = ${_limitSideLatex(result.rightValue, result.rightInfinite, result.rightSign)}',
        ),
        ExView(
          plain: 'f($a) = ${result.valueAt?.plain ?? 'undefined'}',
          pretty: 'f($a) = ${result.valueAt?.pretty ?? l10n.t('ui.undefined')}',
          latex: 'f($aTex) = ${result.valueAt?.latex ?? '\\text{undefined}'}',
        ),
      ];
      for (final line in lines) {
        children.add(
          Padding(
            padding: const EdgeInsets.only(bottom: 8),
            child: MathBlock(math: line, size: 18),
          ),
        );
      }
    } else if (result.mode == 'derivative') {
      children.add(SectionLabel(l10n.t('ui.derivative')));
      children.add(const SizedBox(height: 10));
      final formula = _derivativeFormula();
      if (formula != null) {
        children.add(
          MathBlock(
            math: formula,
            accent: true,
            size: 21,
            tooltip: l10n.t('ui.copy'),
            onCopy: () => _copyMath(context, formula),
          ),
        );
      }
    } else if (result.mode == 'behaviour') {
      children.addAll(_behaviourAnswer(context));
    } else if (result.mode == 'tangent') {
      children.addAll(_tangentAnswer(context));
    } else if (result.mode == 'optimize') {
      children.addAll(_optimiseAnswer(context));
    } else if (result.mode == 'related_rates') {
      children.addAll(_relatedRatesAnswer(context));
    } else if (result.mode == 'mvt' ||
        result.mode == 'cauchy' ||
        result.mode == 'lhopital') {
      children.addAll(_theoremAnswer(context));
    } else if (result.mode == 'envelope') {
      children.add(SectionLabel(l10n.t('ui.envelope_of_the_family')));
      children.add(const SizedBox(height: 10));
      if (result.envelope.isEmpty) {
        children.add(
          Container(
            padding: const EdgeInsets.all(16),
            decoration: BoxDecoration(
              color: c.cardAlt,
              borderRadius: BorderRadius.circular(14),
              border: Border.all(color: c.line),
            ),
            child: Text(l10n.t('ui.this_family_has_no_envelope')),
          ),
        );
      } else {
        for (var i = 0; i < result.envelope.length; i++) {
          final curve = result.envelope[i];
          children.add(
            Padding(
              padding: EdgeInsets.only(
                bottom: i == result.envelope.length - 1 ? 0 : 8,
              ),
              child: MathBlock(
                math: ExView(
                  plain: '${curve.plain} = 0',
                  pretty: '${curve.pretty} = 0',
                  latex: '${curve.latex} = 0',
                ),
                accent: true,
                size: 21,
                tooltip: l10n.t('ui.copy'),
                onCopy: () => _copyMath(context, curve),
              ),
            ),
          );
        }
      }
      if (result.parametricAvailable) {
        children.add(const SizedBox(height: 14));
        children.add(SectionLabel(l10n.t('ui.parametric_solution')));
        if (result.paramX != null) {
          children.add(const SizedBox(height: 8));
          children.add(
            _labelledMath('x(${result.paramName})', result.paramX!, context),
          );
        }
        if (result.paramY != null) {
          children.add(const SizedBox(height: 8));
          children.add(
            _labelledMath('y(${result.paramName})', result.paramY!, context),
          );
        }
      }
      if (result.orthogonal != null) {
        final o = result.orthogonal!;
        final expression = result.orthogonalExplicit
            ? 'y = ${o.pretty}'
            : '${o.pretty} = C';
        children.add(const SizedBox(height: 16));
        children.add(SectionLabel(l10n.t('ui.orthogonal_trajectories')));
        children.add(const SizedBox(height: 10));
        children.add(
          MathBlock(
            math: ExView(
              plain: result.orthogonalExplicit
                  ? 'y = ${o.plain}'
                  : '${o.plain} = C',
              pretty: expression,
              latex: result.orthogonalExplicit
                  ? 'y = ${o.latex}'
                  : '${o.latex} = C',
            ),
            accent: true,
            size: 20,
            tooltip: l10n.t('ui.copy'),
            onCopy: () => _copyMath(context, o),
          ),
        );
      }
    } else if (result.mode == 'orthogonal' || result.mode == 'oblique') {
      final t = result.trajectorySolution;
      if (t != null) {
        final explicit = result.trajectoryIsExplicit;
        final oblique = result.mode == 'oblique';
        children.add(
          SectionLabel(
            oblique
                ? l10n.t('ui.oblique_trajectories')
                : l10n.t('ui.orthogonal_trajectories'),
          ),
        );
        children.add(const SizedBox(height: 10));
        final latex = explicit ? 'y = ${t.latex}' : '${t.latex} = C';
        final pretty = explicit ? 'y = ${t.pretty}' : '${t.pretty} = C';
        final plain = explicit ? 'y = ${t.plain}' : '${t.plain} = C';
        children.add(
          MathBlock(
            math: ExView(plain: plain, pretty: pretty, latex: latex),
            accent: true,
            size: 21,
            tooltip: l10n.t('ui.copy'),
            onCopy: () => _copyMath(
              context,
              ExView(plain: plain, pretty: pretty, latex: latex),
            ),
          ),
        );
        if (oblique) {
          children.add(const SizedBox(height: 12));
          children.add(
            _NoteRow(
              icon: Icons.straighten_rounded,
              text: l10n.t('ui.oblique_angle', {
                'angle': _angleText(result.trajectoryAngle),
              }),
              color: c.muted,
            ),
          );
        }
      }
    } else if (result.mode == 'taylor') {
      children.add(
        SectionLabel(
          result.application == 'maclaurin'
              ? l10n.t('ui.maclaurin_polynomial')
              : l10n.t('ui.taylor_polynomial'),
        ),
      );
      children.add(const SizedBox(height: 10));
      if (result.polynomial != null) {
        children.add(
          MathBlock(
            math: result.polynomial!,
            accent: true,
            size: 21,
            tooltip: l10n.t('ui.copy'),
            onCopy: () => _copyMath(context, result.polynomial),
          ),
        );
      }
      if (result.coefficients.isNotEmpty) {
        children.add(const SizedBox(height: 14));
        children.add(SectionLabel(l10n.t('ui.coefficients')));
        children.add(const SizedBox(height: 8));
        children.add(
          Wrap(
            spacing: 8,
            runSpacing: 8,
            children: [
              for (var i = 0; i < result.coefficients.length; i++)
                TypeBadge(
                  '\$c_{$i} = ${result.coefficients[i].latex}\$',
                  icon: Icons.tag_rounded,
                ),
            ],
          ),
        );
      }
      if (result.remainder != null) {
        children.add(const SizedBox(height: 14));
        children.add(SectionLabel(l10n.t('ui.lagrange_remainder')));
        children.add(const SizedBox(height: 8));
        children.add(MathBlock(math: result.remainder!, size: 17));
      }
    } else if (result.mode == 'integral_apps') {
      final label = switch (result.application) {
        'volume' => l10n.t('ui.volume_of_revolution'),
        'arc_length' => l10n.t('ui.arc_length'),
        _ => l10n.t('ui.area_between_curves'),
      };
      children.add(SectionLabel(label));
      children.add(const SizedBox(height: 10));
      final answer = result.value ?? result.solution;
      if (answer != null) {
        children.add(
          MathBlock(
            math: answer,
            accent: true,
            size: 21,
            tooltip: l10n.t('ui.copy'),
            onCopy: () => _copyMath(context, answer),
          ),
        );
      }
      if (result.hasNumeric) {
        children.add(const SizedBox(height: 10));
        children.add(
          Text(
            '≈ ${_formatNumber(result.numericValue, decimals: _decimals(context))}',
            style: Theme.of(context).textTheme.bodySmall
                ?.copyWith(fontFamily: 'DejaVu Sans Mono', letterSpacing: 0.2),
          ),
        );
      }
      if (result.integrand != null) {
        children.add(const SizedBox(height: 14));
        children.add(SectionLabel(l10n.t('ui.integrand')));
        children.add(const SizedBox(height: 8));
        children.add(MathBlock(math: result.integrand!, size: 17));
      }
    } else if (result.mode == 'partial') {
      if (result.functionValue != null) {
        children.add(
          SectionLabel(
            l10n.t('ui.value_at_the_point') +
                (result.pointLabel.isEmpty ? '' : ' ${result.pointLabel}'),
          ),
        );
        children.add(const SizedBox(height: 8));
        children.add(MathBlock(math: result.functionValue!, size: 18));
        children.add(const SizedBox(height: 14));
      }
      if (result.gradient.isNotEmpty) {
        children.add(SectionLabel(l10n.t('ui.gradient')));
        children.add(const SizedBox(height: 10));
        children.add(
          Wrap(
            spacing: 8,
            runSpacing: 8,
            children: [
              for (var i = 0; i < result.gradient.length; i++)
                TypeBadge(
                  _gradientLatex(i, result.gradient[i]),
                  icon: Icons.north_east_rounded,
                ),
            ],
          ),
        );
        children.add(const SizedBox(height: 14));
      }
      if (result.partials.isNotEmpty) {
        children.add(SectionLabel(l10n.t('ui.partial_derivatives')));
        children.add(const SizedBox(height: 8));
        for (final p in result.partials) {
          if (p.value == null) continue;
          children.add(
            Padding(
              padding: const EdgeInsets.only(bottom: 8),
              child: Row(
                children: [
                  SizedBox(
                    width: 64,
                    child: MathText(
                      '\$${_partialLabel(p.label)}\$',
                      style: Theme.of(context).textTheme.bodySmall
                          ?.copyWith(color: c.muted),
                    ),
                  ),
                  Expanded(child: MathBlock(math: p.value!, size: 17)),
                ],
              ),
            ),
          );
        }
      }
      if (result.laplacian != null) {
        children.add(const SizedBox(height: 8));
        children.add(SectionLabel(l10n.t('ui.laplacian')));
        children.add(const SizedBox(height: 8));
        children.add(MathBlock(math: result.laplacian!, size: 17));
      }
      if (result.directional != null) {
        children.add(const SizedBox(height: 14));
        children.add(SectionLabel(l10n.t('ui.directional_derivative')));
        children.add(const SizedBox(height: 8));
        children.add(
          MathBlock(math: result.directional!, accent: true, size: 19),
        );
      }
    } else if (result.mode == 'series') {
      final converges = result.seriesVerdict == 'converges';
      final inconclusive = result.seriesVerdict == 'inconclusive';
      children.add(
        Wrap(
          spacing: 8,
          runSpacing: 8,
          children: [
            TypeBadge(
              inconclusive
                  ? l10n.t('ui.inconclusive')
                  : converges
                  ? l10n.t('ui.converges')
                  : l10n.t('ui.diverges_2'),
              icon: inconclusive
                  ? Icons.help_outline_rounded
                  : converges
                  ? Icons.check_circle_outline_rounded
                  : Icons.cancel_outlined,
              tone: inconclusive
                  ? c.warning
                  : converges
                  ? c.success
                  : Theme.of(context).colorScheme.error,
            ),
            if (result.seriesTest.isNotEmpty)
              TypeBadge(
                _seriesTestLabel(result.seriesTest),
                icon: Icons.rule_rounded,
              ),
          ],
        ),
      );
      children.add(const SizedBox(height: 14));
      if (result.seriesSum != null) {
        children.add(SectionLabel(l10n.t('ui.exact_sum')));
        children.add(const SizedBox(height: 10));
        children.add(
          MathBlock(
            math: result.seriesSum!,
            accent: true,
            size: 21,
            tooltip: l10n.t('ui.copy'),
            onCopy: () => _copyMath(context, result.seriesSum),
          ),
        );
      } else {
        children.add(SectionLabel(l10n.t('ui.numeric_partial_sum')));
        children.add(const SizedBox(height: 8));
        children.add(
          Text(
            _formatNumber(result.partialSum, decimals: _decimals(context)),
            style: Theme.of(context).textTheme.titleMedium
                ?.copyWith(fontFamily: 'DejaVu Sans Mono'),
          ),
        );
      }
    } else if (result.mode == 'solve') {
      // Universal solver: an equation reports every root it found, while a
      // bare expression reports its simplified form.
      final roots = result.roots;
      final answer = result.solution;
      final hasRoots = roots.isNotEmpty;
      children.add(
        SectionLabel(
          l10n.t(hasRoots ? 'ui.roots' : 'ui.simplified'),
          icon: hasRoots ? Icons.checklist_rounded : Icons.short_text_rounded,
        ),
      );
      children.add(const SizedBox(height: 10));
      if (hasRoots) {
        for (var i = 0; i < roots.length; i++) {
          children.add(
            Padding(
              padding: EdgeInsets.only(top: i == 0 ? 0 : 8),
              child: MathBlock(
                math: roots[i],
                accent: true,
                size: 22,
                tooltip: l10n.t('ui.copy'),
                onCopy: () => _copyMath(context, roots[i]),
              ),
            ),
          );
        }
      } else if (answer != null) {
        children.add(
          MathBlock(
            math: answer,
            accent: true,
            size: 22,
            tooltip: l10n.t('ui.copy'),
            onCopy: () => _copyMath(context, answer),
          ),
        );
      }
    } else if (result.mode == 'topic') {
      // Curriculum topics already contain the finished answer.  They are not
      // ODE families, so never append the implicit `= C` suffix here.
      final primary = result.primary;
      children.add(
        SectionLabel(
          l10n.t('ui.simplest_answer'),
          icon: Icons.short_text_rounded,
        ),
      );
      if (result.typeEn.isNotEmpty && result.typeEn != 'topic') {
        children.add(const SizedBox(height: 8));
        children.add(
          TypeBadge(
            l10n.isFa ? result.typeFa : result.typeEn,
            icon: Icons.sell_outlined,
          ),
        );
      }
      children.add(const SizedBox(height: 10));
      final numericText = _formatNumber(
        result.numericValue,
        decimals: _decimals(context),
      );
      if (primary != null) {
        children.add(
          MathBlock(
            math: primary,
            accent: true,
            size: 22,
            tooltip: l10n.t('ui.copy'),
            onCopy: () => _copyMath(context, primary),
          ),
        );
      } else if (result.hasNumeric) {
        children.add(
          MathBlock(
            math: ExView(
              plain: '≈ $numericText',
              pretty: '≈ $numericText',
              latex: '\\approx $numericText',
            ),
            accent: true,
            size: 22,
            tooltip: l10n.t('ui.copy'),
          ),
        );
      }
      final answerIsNumeric =
          primary != null &&
          double.tryParse(primary.plain.replaceAll('−', '-')) != null;
      if (result.hasNumeric && result.point.isNotEmpty && !answerIsNumeric) {
        children.add(const SizedBox(height: 12));
        children.add(
          Container(
            padding: const EdgeInsets.symmetric(horizontal: 14, vertical: 11),
            decoration: BoxDecoration(
              color: c.cardAlt,
              borderRadius: BorderRadius.circular(12),
              border: Border.all(color: c.line),
            ),
            child: Row(
              children: [
                Icon(Icons.pin_rounded, size: 17, color: c.accent),
                const SizedBox(width: 9),
                Expanded(
                  child: MathText(
                    '${l10n.t('ui.at')} \$${result.pointLatex.isEmpty ? result.point : result.pointLatex}\$: $numericText',
                    style: Theme.of(context).textTheme.bodyMedium,
                  ),
                ),
              ],
            ),
          ),
        );
      }
      if (result.numericOnly || result.numericNote.isNotEmpty) {
        children.add(const SizedBox(height: 12));
        children.add(
          TypeBadge(
            l10n.t('ui.numeric_evidence'),
            icon: Icons.straighten_rounded,
            tone: c.warning,
          ),
        );
        if (result.numericNote.isNotEmpty) {
          children.add(const SizedBox(height: 8));
          children.add(
            MathText(
              result.numericNote,
              style: Theme.of(context).textTheme.bodySmall
                  ?.copyWith(height: 1.6, color: c.muted),
            ),
          );
        }
      }
      if (result.functions.isNotEmpty) {
        children.add(const SizedBox(height: 16));
        children.add(
          SectionLabel(
            l10n.t('ui.computed_results'),
            icon: Icons.table_chart_outlined,
          ),
        );
        children.add(const SizedBox(height: 8));
        children.add(_functionsBlock(context));
      }
    } else {
      final primary = result.primary;
      if (primary != null) {
        children.add(
          SectionLabel(
            result.isExplicit
                ? l10n.t('ui.explicit_solution')
                : l10n.t('ui.general_solution'),
          ),
        );
        children.add(const SizedBox(height: 10));
        final expression = result.isExplicit
            ? 'y = ${primary.pretty}'
            : '${primary.pretty} = C';
        final plain = result.isExplicit
            ? 'y = ${primary.plain}'
            : '${primary.plain} = C';
        final latex = result.isExplicit
            ? 'y = ${primary.latex}'
            : '${primary.latex} = C';
        children.add(
          MathBlock(
            math: ExView(plain: plain, pretty: expression, latex: latex),
            accent: true,
            size: 22,
            tooltip: l10n.t('ui.copy'),
            onCopy: () => _copyMath(
              context,
              ExView(plain: plain, pretty: expression, latex: latex),
            ),
          ),
        );
      }
      if (result.parametricAvailable) {
        children.add(const SizedBox(height: 14));
        children.add(SectionLabel(l10n.t('ui.parametric_solution')));
        if (result.paramX != null) {
          children.add(const SizedBox(height: 8));
          children.add(
            _labelledMath('x(${result.paramName})', result.paramX!, context),
          );
        }
        if (result.paramY != null) {
          children.add(const SizedBox(height: 8));
          children.add(
            _labelledMath('y(${result.paramName})', result.paramY!, context),
          );
        }
      }
      if (result.singular.isNotEmpty) {
        children.add(const SizedBox(height: 14));
        children.add(SectionLabel(l10n.t('ui.singular_solutions')));
        for (final s in result.singular) {
          children.add(
            Padding(
              padding: const EdgeInsets.only(top: 8),
              child: MathBlock(math: s, size: 16),
            ),
          );
        }
      }
    }

    return SoftCard(
      borderColor: result.numericOnly && result.mode != 'topic'
          ? c.warning.withValues(alpha: 0.45)
          : null,
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: children,
      ),
    );
  }

  /// Engine-computed tables and label/value lines.
  ///
  /// The strings arrive as raw text with `\t`-separated columns and `\n`
  /// rows, so they stay left-to-right and monospace even in an RTL locale.
  Widget _functionsBlock(BuildContext context) {
    final c = context.colors;
    final style = Theme.of(context).textTheme.bodySmall?.copyWith(
      fontFamily: 'DejaVu Sans Mono',
      fontSize: 12.5,
      height: 1.55,
      color: c.text,
    );
    final rows = <Widget>[];
    for (var i = 0; i < result.functions.length; i++) {
      final entry = result.functions[i];
      final latex = i < result.functionsLatex.length
          ? result.functionsLatex[i]
          : '';
      if (rows.isNotEmpty) rows.add(const SizedBox(height: 8));
      final isMath = latex.isNotEmpty;
      rows.add(
        Container(
          width: double.infinity,
          padding: const EdgeInsets.symmetric(horizontal: 12, vertical: 10),
          decoration: BoxDecoration(
            color: c.cardAlt,
            borderRadius: BorderRadius.circular(12),
            border: Border.all(color: c.line),
          ),
          child: isMath
              ? MathInline(
                  math: ExView(plain: entry, pretty: entry, latex: latex),
                  size: 15,
                )
              : SingleChildScrollView(
                  scrollDirection: Axis.horizontal,
                  child: Text(
                    entry.replaceAll('\t', '    '),
                    textDirection: TextDirection.ltr,
                    textAlign: TextAlign.left,
                    style: style,
                  ),
                ),
        ),
      );
    }
    return Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: rows,
    );
  }

  /// Behaviour analysis: the two derivatives plus the point tables.
  List<Widget> _behaviourAnswer(BuildContext context) {
    final out = <Widget>[];
    if (result.derivative != null) {
      out.add(SectionLabel(l10n.t('ui.first_derivative_f')));
      out.add(const SizedBox(height: 10));
      out.add(
        MathBlock(
          math: result.derivative!,
          accent: true,
          size: 20,
          tooltip: l10n.t('ui.copy'),
          onCopy: () => _copyMath(context, result.derivative),
        ),
      );
      out.add(const SizedBox(height: 14));
    }
    if (result.secondDerivative != null) {
      out.add(SectionLabel(l10n.t('ui.second_derivative_f')));
      out.add(const SizedBox(height: 10));
      out.add(
        MathBlock(
          math: result.secondDerivative!,
          size: 18,
          tooltip: l10n.t('ui.copy'),
          onCopy: () => _copyMath(context, result.secondDerivative),
        ),
      );
      out.add(const SizedBox(height: 14));
    }
    if (result.critical.isNotEmpty) {
      out.add(SectionLabel(l10n.t('ui.critical_points')));
      out.add(const SizedBox(height: 10));
      out.add(
        PointTable(
          points: result.critical,
          l10n: l10n,
          kindLabels: {
            'maximum': l10n.t('ui.maximum'),
            'minimum': l10n.t('ui.minimum'),
            'inflection': l10n.t('ui.flat_point'),
            'undecided': l10n.t('ui.undecided'),
          },
        ),
      );
      out.add(const SizedBox(height: 14));
    }
    if (result.inflections.isNotEmpty) {
      out.add(SectionLabel(l10n.t('ui.inflection_points')));
      out.add(const SizedBox(height: 10));
      out.add(
        PointTable(
          points: result.inflections,
          l10n: l10n,
          kindLabels: {'inflection': l10n.t('ui.inflection')},
        ),
      );
      out.add(const SizedBox(height: 14));
    }
    if (result.pieces.isNotEmpty) {
      out.add(SectionLabel(l10n.t('ui.monotonicity')));
      out.add(const SizedBox(height: 10));
      out.add(MonotoneStrip(pieces: result.pieces, l10n: l10n));
    }
    return out;
  }

  /// Tangent and normal: both line equations, side by side with the slopes.
  List<Widget> _tangentAnswer(BuildContext context) {
    final out = <Widget>[];
    if (result.value != null) {
      out.add(
        _valueLine(context, l10n.t('ui.value_at_the_point_f_a'), result.value!),
      );
      out.add(const SizedBox(height: 8));
    }
    if (result.slope != null) {
      out.add(
        _valueLine(context, l10n.t('ui.tangent_slope_f_a'), result.slope!),
      );
      out.add(const SizedBox(height: 14));
    }
    if (result.tangent != null) {
      out.add(SectionLabel(l10n.t('ui.tangent_line')));
      out.add(const SizedBox(height: 10));
      final formula = ExView(
        plain: 'y = ${result.tangent!.plain}',
        pretty: 'y = ${result.tangent!.pretty}',
        latex: 'y = ${result.tangent!.latex}',
      );
      out.add(
        MathBlock(
          math: formula,
          accent: true,
          size: 21,
          tooltip: l10n.t('ui.copy'),
          onCopy: () => _copyMath(context, formula),
        ),
      );
      out.add(const SizedBox(height: 14));
    }
    if (result.normal != null) {
      out.add(SectionLabel(l10n.t('ui.normal_line')));
      out.add(const SizedBox(height: 10));
      final vertical = result.normalSlope == null;
      final latex = vertical
          ? 'x = ${result.normal!.latex}'
          : 'y = ${result.normal!.latex}';
      final pretty = vertical
          ? 'x = ${result.normal!.pretty}'
          : 'y = ${result.normal!.pretty}';
      final plain = vertical
          ? 'x = ${result.normal!.plain}'
          : 'y = ${result.normal!.plain}';
      final formula = ExView(plain: plain, pretty: pretty, latex: latex);
      out.add(
        MathBlock(
          math: formula,
          accent: true,
          size: 21,
          tooltip: l10n.t('ui.copy'),
          onCopy: () => _copyMath(context, formula),
        ),
      );
    }
    return out;
  }

  /// Optimisation: the extreme values and where they occur.
  List<Widget> _optimiseAnswer(BuildContext context) {
    final out = <Widget>[];
    out.add(SectionLabel(l10n.t('ui.extreme_values')));
    out.add(const SizedBox(height: 12));
    if (result.maximum != null && result.maximumAt != null) {
      out.add(
        _labelledMath(
          l10n.t('ui.maximum_2'),
          ExView(
            plain: 'f(${result.maximumAt!.plain}) = ${result.maximum!.plain}',
            pretty:
                'f(${result.maximumAt!.pretty}) = ${result.maximum!.pretty}',
            latex: 'f(${result.maximumAt!.latex}) = ${result.maximum!.latex}',
          ),
          context,
        ),
      );
      out.add(const SizedBox(height: 8));
    }
    if (result.minimum != null && result.minimumAt != null) {
      out.add(
        _labelledMath(
          l10n.t('ui.minimum_2'),
          ExView(
            plain: 'f(${result.minimumAt!.plain}) = ${result.minimum!.plain}',
            pretty:
                'f(${result.minimumAt!.pretty}) = ${result.minimum!.pretty}',
            latex: 'f(${result.minimumAt!.latex}) = ${result.minimum!.latex}',
          ),
          context,
        ),
      );
      out.add(const SizedBox(height: 8));
    }
    if (result.candidates.isNotEmpty) {
      out.add(const SizedBox(height: 8));
      out.add(SectionLabel(l10n.t('ui.candidates_compared')));
      out.add(const SizedBox(height: 10));
      out.add(
        PointTable(
          points: result.candidates,
          l10n: l10n,
          kindLabels: {
            'stationary': l10n.t('ui.stationary'),
            'endpoint': l10n.t('ui.endpoint'),
          },
        ),
      );
    }
    return out;
  }

  /// Related rates: the isolated rate and, when known, its numeric value.
  List<Widget> _relatedRatesAnswer(BuildContext context) {
    final out = <Widget>[];
    if (result.solution != null) {
      out.add(SectionLabel(l10n.t('ui.isolated_rate')));
      out.add(const SizedBox(height: 10));
      out.add(
        MathBlock(
          math: result.solution!,
          accent: true,
          size: 21,
          tooltip: l10n.t('ui.copy'),
          onCopy: () => _copyMath(context, result.solution),
        ),
      );
      out.add(const SizedBox(height: 14));
    }
    if (result.hasNumeric) {
      out.add(
        _valueLine(
          context,
          l10n.t('ui.at_this_instant'),
          ExView(
            plain: _formatNumber(
              result.numericValue,
              decimals: _decimals(context),
            ),
            pretty: _formatNumber(
              result.numericValue,
              decimals: _decimals(context),
            ),
            latex:
                '\\approx ${_formatNumber(result.numericValue, decimals: _decimals(context)).replaceAll('−', '-')}',
          ),
        ),
      );
    }
    return out;
  }

  /// Mean value and L'Hôpital: the promised point or the limit.
  List<Widget> _theoremAnswer(BuildContext context) {
    final out = <Widget>[];
    if (result.mode == 'lhopital') {
      out.add(SectionLabel(l10n.t('ui.limit')));
      out.add(const SizedBox(height: 10));
      String latex;
      String pretty;
      if (result.solution != null) {
        latex = result.solution!.latex;
        pretty = result.solution!.pretty;
      } else if (result.limitInfinite) {
        latex = result.limitSign < 0 ? '-\\infty' : '\\infty';
        pretty = result.limitSign < 0 ? '−∞' : '∞';
      } else {
        latex = '\\text{does not exist}';
        pretty = l10n.t('ui.does_not_exist');
      }
      out.add(
        MathBlock(
          math: ExView(plain: pretty, pretty: pretty, latex: latex),
          accent: true,
          size: 22,
        ),
      );
      return out;
    }
    if (result.slope != null) {
      out.add(_valueLine(context, l10n.t('ui.secant_slope'), result.slope!));
      out.add(const SizedBox(height: 10));
    }
    if (result.points.isNotEmpty) {
      out.add(SectionLabel(l10n.t('ui.point_guaranteed_by_the_theorem')));
      out.add(const SizedBox(height: 10));
      for (var i = 0; i < result.points.length; i++) {
        final point = result.points[i];
        final value = i < result.pointValues.length
            ? result.pointValues[i]
            : null;
        final pretty = value == null
            ? 'c = ${point.pretty}'
            : 'c = ${point.pretty},  f(c) = ${value.pretty}';
        final latex = value == null
            ? 'c = ${point.latex}'
            : 'c = ${point.latex}, \\quad f(c) = ${value.latex}';
        out.add(
          Padding(
            padding: EdgeInsets.only(
              bottom: i == result.points.length - 1 ? 0 : 8,
            ),
            child: MathBlock(
              math: ExView(plain: pretty, pretty: pretty, latex: latex),
              accent: true,
              size: 20,
            ),
          ),
        );
      }
    }
    return out;
  }

  Widget _valueLine(BuildContext context, String label, ExView math) {
    return Row(
      crossAxisAlignment: CrossAxisAlignment.center,
      children: [
        SizedBox(
          width: 160,
          child: MathText(label, style: Theme.of(context).textTheme.bodySmall),
        ),
        Expanded(child: MathInline(math: math, size: 16)),
      ],
    );
  }

  Widget _labelledMath(String label, ExView math, BuildContext context) {
    return Row(
      crossAxisAlignment: CrossAxisAlignment.start,
      children: [
        SizedBox(
          width: 74,
          child: Padding(
            padding: const EdgeInsets.only(top: 12),
            child: MathText(
              label,
              style: Theme.of(context).textTheme.bodySmall,
            ),
          ),
        ),
        Expanded(child: MathBlock(math: math, size: 18)),
      ],
    );
  }

  Widget _independenceBanner(BuildContext context) {
    final c = context.colors;
    final ok = result.independent;
    return Container(
      padding: const EdgeInsets.symmetric(horizontal: 14, vertical: 12),
      decoration: BoxDecoration(
        color: ok ? c.accentSoft : c.warningSoft,
        borderRadius: BorderRadius.circular(14),
        border: Border.all(
          color: (ok ? c.accent : c.warning).withValues(alpha: 0.25),
        ),
      ),
      child: Row(
        children: [
          Icon(
            ok ? Icons.check_circle_rounded : Icons.info_rounded,
            size: 19,
            color: ok ? c.success : c.warning,
          ),
          const SizedBox(width: 9),
          Expanded(
            child: MathText(
              ok
                  ? l10n.t(
                      'ui.the_functions_are_linearly_independent_on_the_in',
                    )
                  : l10n.t(
                      'ui.the_wronskian_is_zero_the_functions_are_linearly',
                    ),
              style: Theme.of(context).textTheme.bodyMedium,
            ),
          ),
        ],
      ),
    );
  }

  Widget _stepsCard(BuildContext context) {
    return _StepsCard(
      result: result,
      l10n: l10n,
      typeName: _typeName(),
      onCopy: (m) => _copyMath(context, m),
    );
  }

  Widget _checkBody(BuildContext context, CheckView check) {
    final style = Theme.of(context).textTheme.bodyMedium;
    final legacy =
        check.nameKey.isEmpty &&
        check.detailKey.isEmpty &&
        check.detailMath == null;
    if (legacy) {
      return MathText('${check.name}: ${check.detail}', style: style);
    }
    final children = <Widget>[];
    if (check.nameKey.isNotEmpty) {
      children.add(
        LocalizedSentence(
          l10n: l10n,
          messageKey: check.nameKey,
          params: check.params,
          style: style,
        ),
      );
    } else if (check.name.isNotEmpty) {
      children.add(MathText(check.name, style: style));
    }
    if (check.detailMath != null) {
      children.add(const SizedBox(height: 4));
      children.add(
        Directionality(
          textDirection: TextDirection.ltr,
          child: MathInline(math: check.detailMath!),
        ),
      );
    }
    if (check.detailKey.isNotEmpty) {
      children.add(const SizedBox(height: 2));
      children.add(
        LocalizedSentence(
          l10n: l10n,
          messageKey: check.detailKey,
          params: check.params,
          style: Theme.of(context).textTheme.bodySmall
              ?.copyWith(color: Theme.of(context).colorScheme.onSurfaceVariant),
        ),
      );
    } else if (check.detail.isNotEmpty && check.detailMath == null) {
      children.add(MathText(check.detail, style: style));
    }
    return Column(
      crossAxisAlignment: CrossAxisAlignment.start,
      children: children,
    );
  }

  /// Warnings and assumptions. The substitution checks themselves are the
  /// last node of the solution path, so this card only carries the notes.
  Widget _checksCard(BuildContext context, {bool includeChecks = true}) {
    final c = context.colors;
    return SoftCard(
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          SectionLabel(l10n.t('ui.validation'), icon: Icons.verified_outlined),
          if (includeChecks && result.checks.isNotEmpty)
            const SizedBox(height: 12),
          if (includeChecks)
            for (final check in result.checks)
              Padding(
                padding: const EdgeInsets.only(bottom: 8),
                child: Row(
                  crossAxisAlignment: CrossAxisAlignment.start,
                  children: [
                    Icon(
                      check.ok
                          ? Icons.verified_rounded
                          : Icons.error_outline_rounded,
                      size: 19,
                      color: check.ok ? c.success : c.warning,
                    ),
                    const SizedBox(width: 9),
                    Expanded(child: _checkBody(context, check)),
                  ],
                ),
              ),
          if (result.warnings.isNotEmpty) ...[
            const SizedBox(height: 8),
            for (final w in result.warnings)
              _NoteRow(
                icon: Icons.info_outline_rounded,
                text: l10n.t(w),
                color: c.warning,
              ),
          ],
          if (result.assumptions.isNotEmpty) ...[
            const SizedBox(height: 8),
            for (final a in result.assumptions)
              _NoteRow(
                icon: Icons.rule_rounded,
                text: l10n.t(a),
                color: c.muted,
              ),
          ],
        ],
      ),
    );
  }
}

String _methodName(String id, L10n l10n) {
  final key = 'ui.method.$id';
  if (l10n.has(key)) return l10n.t(key);
  final typeKey = 'ui.type.$id';
  if (l10n.has(typeKey)) return l10n.t(typeKey);
  return id;
}

/// Why the engine picked this method, in one sentence. Empty when the method
/// has no catalogue entry, so the badge simply omits the line instead of
/// showing a raw key.
String _methodReason(String id, L10n l10n) {
  final key = 'ui.why.$id';
  return l10n.has(key) ? l10n.t(key) : '';
}

class _StepsCard extends StatefulWidget {
  const _StepsCard({
    required this.result,
    required this.l10n,
    required this.typeName,
    this.onCopy,
  });

  final SolveResult result;
  final L10n l10n;
  final String typeName;
  final ValueChanged<ExView?>? onCopy;

  @override
  State<_StepsCard> createState() => _StepsCardState();
}

class _StepsCardState extends State<_StepsCard> {
  /// The step the reader is most likely to want first. Everything else opens
  /// on demand, so a fifteen-step proof does not bury the answer.
  final Set<int> _open = {0};

  @override
  void didUpdateWidget(covariant _StepsCard oldWidget) {
    super.didUpdateWidget(oldWidget);
    if (!identical(oldWidget.result, widget.result)) {
      _open
        ..clear()
        ..add(0);
    }
  }

  bool get _allOpen => _open.length >= widget.result.steps.length;

  void _toggleAll() {
    setState(() {
      if (_allOpen) {
        _open.clear();
      } else {
        _open.addAll(List<int>.generate(widget.result.steps.length, (i) => i));
      }
    });
  }

  void _toggle(int index) {
    setState(() {
      if (!_open.remove(index)) _open.add(index);
    });
  }

  Widget _title(BuildContext context, StepView step) {
    final style = Theme.of(context).textTheme.titleMedium
        ?.copyWith(fontSize: 14, fontWeight: FontWeight.w700);
    if (step.titleKey.isNotEmpty) {
      return LocalizedSentence(
        l10n: widget.l10n,
        messageKey: step.titleKey,
        params: step.params,
        style: style,
      );
    }
    return MathText(step.title, style: style);
  }

  @override
  Widget build(BuildContext context) {
    final steps = widget.result.steps;
    return SoftCard(
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          SectionLabel(
            widget.l10n.t('ui.solution_path'),
            icon: Icons.route_outlined,
            trailing: steps.length < 2
                ? null
                : TextButton(
                    onPressed: _toggleAll,
                    style: TextButton.styleFrom(
                      visualDensity: VisualDensity.compact,
                      padding: const EdgeInsets.symmetric(
                        horizontal: OdeSpace.sm,
                      ),
                    ),
                    child: Text(
                      widget.l10n.t(
                        _allOpen ? 'ui.collapse_all' : 'ui.expand_all',
                      ),
                    ),
                  ),
          ),
          _SolutionPlanBlock(
            result: widget.result,
            l10n: widget.l10n,
            typeName: widget.typeName,
          ),
          const SizedBox(height: 18),
          for (var i = 0; i < steps.length; i++)
            StepCard(
              key: ValueKey('step-$i'),
              index: i + 1,
              title: _title(context, steps[i]),
              expanded: _open.contains(i),
              onToggle: () => _toggle(i),
              child: _StepBody(
                step: steps[i],
                l10n: widget.l10n,
                onCopy: widget.onCopy,
              ),
            ),
        ],
      ),
    );
  }
}

/// The formula and the teaching note of one step. The number and the title
/// belong to [StepCard]'s header, so they stay visible while it is closed.
class _StepBody extends StatelessWidget {
  const _StepBody({required this.step, required this.l10n, this.onCopy});

  final StepView step;
  final L10n l10n;
  final ValueChanged<ExView?>? onCopy;

  /// The teaching note under a step.  Notes carry the "why", so they get a
  /// tinted block and near-body contrast instead of the dim caption colour.
  List<Widget> _note(BuildContext context) {
    final c = context.colors;
    final style = Theme.of(context).textTheme.bodySmall?.copyWith(
      fontSize: 13.5,
      height: 1.7,
      color: c.text.withValues(alpha: 0.88),
    );
    final content = <Widget>[];
    if (step.noteKey.isNotEmpty) {
      content.add(
        LocalizedSentence(
          l10n: l10n,
          messageKey: step.noteKey,
          params: step.params,
          style: style,
        ),
      );
    } else if (step.noteLines.isNotEmpty) {
      for (final line in step.noteLines) {
        if (line.text.trim().isEmpty) continue;
        if (content.isNotEmpty) content.add(const SizedBox(height: 4));
        content.add(
          line.math == null
              ? MathText(line.text, style: style)
              : Directionality(
                  textDirection: TextDirection.ltr,
                  child: MathInline(math: line.math!),
                ),
        );
      }
    } else if (step.note.isNotEmpty && step.noteMath == null) {
      content.add(MathText(step.note, style: style));
    }
    if (step.noteMath != null) {
      if (content.isNotEmpty) content.add(const SizedBox(height: 6));
      content.add(
        Directionality(
          textDirection: TextDirection.ltr,
          child: MathInline(math: step.noteMath!),
        ),
      );
    }
    if (content.isEmpty) return const [];
    return [
      const SizedBox(height: 9),
      _NoteBlock(
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.start,
          children: content,
        ),
      ),
    ];
  }

  @override
  Widget build(BuildContext context) {
    return Column(
      crossAxisAlignment: CrossAxisAlignment.start,
      children: [
        if (step.math != null)
          MathBlock(
            math: step.math!,
            size: 16,
            tooltip: l10n.t('ui.copy'),
            onCopy: onCopy == null ? null : () => onCopy!(step.math),
          ),
        ..._note(context),
      ],
    );
  }
}

class _NoteBlock extends StatelessWidget {
  const _NoteBlock({required this.child});

  final Widget child;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    return Container(
      width: double.infinity,
      padding: const EdgeInsets.fromLTRB(12, 10, 12, 11),
      decoration: BoxDecoration(
        color: c.accentSoft.withValues(alpha: 0.45),
        borderRadius: BorderRadius.circular(11),
        border: Border.all(color: c.accent.withValues(alpha: 0.16)),
      ),
      child: child,
    );
  }
}

class _NoteRow extends StatelessWidget {
  const _NoteRow({required this.icon, required this.text, required this.color});

  final IconData icon;
  final String text;
  final Color color;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    return Padding(
      padding: const EdgeInsets.only(bottom: 7),
      child: Row(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          Icon(icon, size: 17, color: color),
          const SizedBox(width: 8),
          Expanded(
            child: MathText(
              text,
              style: Theme.of(context).textTheme.bodySmall?.copyWith(
                fontSize: 13.2,
                height: 1.6,
                color: c.text.withValues(alpha: 0.86),
              ),
            ),
          ),
        ],
      ),
    );
  }
}

class ExampleChip extends StatelessWidget {
  const ExampleChip({super.key, required this.label, required this.onTap});

  final String label;
  final VoidCallback onTap;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    return ActionChip(
      label: Text(label),
      onPressed: onTap,
      side: BorderSide(color: c.line),
      backgroundColor: c.cardAlt,
      padding: const EdgeInsets.symmetric(horizontal: 4),
    );
  }
}

/// Scrolls the nearest scrollable so the widget identified by [key] starts at
/// the top of the viewport. Unlike [Scrollable.ensureVisible], this works even
/// when the target is taller than the viewport (the result column usually is).
void revealWidget(GlobalKey key) {
  WidgetsBinding.instance.addPostFrameCallback((_) {
    WidgetsBinding.instance.addPostFrameCallback((_) {
      WidgetsBinding.instance.addPostFrameCallback((_) {
        final ctx = key.currentContext;
        if (ctx == null) return;
        final box = ctx.findRenderObject();
        if (box is! RenderBox) return;
        final viewport = RenderAbstractViewport.of(box);
        final offset = viewport.getOffsetToReveal(box, 0.0).offset;
        final scrollable = Scrollable.maybeOf(ctx);
        if (scrollable == null) return;
        final position = scrollable.position;
        position.animateTo(
          offset.clamp(position.minScrollExtent, position.maxScrollExtent),
          duration: const Duration(milliseconds: 220),
          curve: Curves.easeOutCubic,
        );
      });
    });
  });
}

/// The "how this is solved" summary that opens the solution path: the method,
/// the standard shape of the problem, the substitution it relies on and the key
/// formulas.  The formulas are language-free mathematics, so the same plan is
/// accurate in every locale; only the four labels are translated.
class _SolutionPlanBlock extends StatelessWidget {
  const _SolutionPlanBlock({
    required this.result,
    required this.l10n,
    required this.typeName,
  });

  final SolveResult result;
  final L10n l10n;
  final String typeName;

  @override
  Widget build(BuildContext context) {
    final plan = solutionPlanFor(result);
    final methodKey = result.method.isEmpty ? '' : 'ui.method.${result.method}';
    final methodName = methodKey.isNotEmpty && l10n.has(methodKey)
        ? l10n.t(methodKey)
        : result.method;
    if (plan == null && methodName.isEmpty) return const SizedBox.shrink();
    final c = context.colors;
    final theme = Theme.of(context).textTheme;

    Widget math(String latex) => Padding(
      padding: const EdgeInsets.only(top: 6, bottom: 2),
      child: Directionality(
        textDirection: TextDirection.ltr,
        child: SingleChildScrollView(
          scrollDirection: Axis.horizontal,
          child: Math.tex(
            latex,
            textStyle: TextStyle(fontSize: 15, color: c.text),
            onErrorFallback: (error) => Text(
              latex,
              style: TextStyle(
                fontFamily: 'DejaVu Sans Mono',
                fontSize: 12.5,
                color: c.text.withValues(alpha: 0.8),
              ),
            ),
          ),
        ),
      ),
    );

    Widget label(String text) => Text(
      text,
      style: theme.bodySmall?.copyWith(
        fontSize: 12,
        fontWeight: FontWeight.w700,
        letterSpacing: 0.2,
        color: c.text.withValues(alpha: 0.72),
      ),
    );

    return Container(
      margin: const EdgeInsets.only(top: 16),
      padding: const EdgeInsets.fromLTRB(14, 12, 14, 12),
      decoration: BoxDecoration(
        color: c.accentSoft.withValues(alpha: 0.55),
        borderRadius: BorderRadius.circular(14),
        border: Border.all(color: c.accent.withValues(alpha: 0.22)),
      ),
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          Row(
            children: [
              Icon(Icons.route_rounded, size: 16, color: c.accent),
              const SizedBox(width: 8),
              Expanded(
                child: Text(
                  l10n.t('ui.how_this_was_solved'),
                  style: theme.titleSmall?.copyWith(
                    fontSize: 13,
                    fontWeight: FontWeight.w700,
                  ),
                ),
              ),
              Flexible(
                child: Text(
                  methodName.isEmpty ? typeName : '$typeName · $methodName',
                  textAlign: TextAlign.end,
                  maxLines: 2,
                  overflow: TextOverflow.ellipsis,
                  style: theme.bodySmall?.copyWith(
                    fontSize: 11.5,
                    fontWeight: FontWeight.w600,
                    color: c.accent,
                  ),
                ),
              ),
            ],
          ),
          if (plan != null && plan.form != null) ...[
            const SizedBox(height: 10),
            label(l10n.t('ui.standard_form')),
            math(plan.form!),
          ],
          if (plan != null && plan.substitution != null) ...[
            const SizedBox(height: 6),
            label(l10n.t('ui.substitution')),
            math(plan.substitution!),
          ],
          if (plan != null && plan.steps.isNotEmpty) ...[
            const SizedBox(height: 6),
            label(l10n.t('ui.key_formulas')),
            for (final line in plan.steps) math(line),
          ],
        ],
      ),
    );
  }
}

// ------------------------------------------------------------ design system
//
// The reusable pieces named in docs/ui_design_system.md. They read the spacing
// and radius tokens from design.dart and the colour roles from OdeColors, so a
// screen can compose them without inventing sizes of its own.

/// The method that produced the answer, as a pill, with an optional second
/// pill naming the problem type and a one-line reason underneath.
///
/// This is deliberately not a [Chip]: a chip is an action, and the method is a
/// label. Using the pill shape keeps the answer card free of controls that do
/// nothing when tapped.
class MethodBadge extends StatelessWidget {
  const MethodBadge({
    super.key,
    required this.label,
    this.typeLabel,
    this.detail,
    this.icon = Icons.route_rounded,
  });

  /// Localized method name, for example "Undetermined coefficients".
  final String label;

  /// Localized problem family, for example "Constant coefficients".
  final String? typeLabel;

  /// One sentence explaining why this method fits. May contain `$...$` math.
  final String? detail;

  final IconData icon;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final theme = Theme.of(context).textTheme;
    Widget pill(String text, {required Color color, IconData? leading}) {
      return Container(
        padding: OdeSpace.pill,
        decoration: BoxDecoration(
          color: color.withValues(alpha: 0.07),
          borderRadius: BorderRadius.circular(OdeRadius.pill),
          border: Border.all(color: color.withValues(alpha: 0.26)),
        ),
        child: Row(
          mainAxisSize: MainAxisSize.min,
          children: [
            if (leading != null) ...[
              Icon(leading, size: 14, color: color),
              const SizedBox(width: OdeSpace.xs + 1),
            ],
            Flexible(
              child: MathText(
                text,
                maxLines: 1,
                overflow: TextOverflow.ellipsis,
                style: TextStyle(
                  fontFamily: 'Vazirmatn',
                  fontSize: 12,
                  fontWeight: FontWeight.w600,
                  color: color,
                ),
              ),
            ),
          ],
        ),
      );
    }

    return Column(
      crossAxisAlignment: CrossAxisAlignment.start,
      children: [
        Wrap(
          spacing: OdeSpace.sm,
          runSpacing: OdeSpace.sm,
          crossAxisAlignment: WrapCrossAlignment.center,
          children: [
            pill(label, color: c.accent, leading: icon),
            if (typeLabel != null && typeLabel!.isNotEmpty)
              pill(typeLabel!, color: c.muted),
          ],
        ),
        if (detail != null && detail!.trim().isNotEmpty) ...[
          const SizedBox(height: OdeSpace.sm),
          MathText(detail!, style: theme.bodySmall?.copyWith(height: 1.6)),
        ],
      ],
    );
  }
}

/// A success pill shown only when the engine really checked the answer.
///
/// Pass it behind the caller's `result.verified`; it must never be rendered
/// because a solution "looks right".
class VerifiedBadge extends StatelessWidget {
  const VerifiedBadge({super.key, required this.label});

  final String label;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    return Container(
      padding: OdeSpace.pill,
      decoration: BoxDecoration(
        color: c.success.withValues(alpha: 0.08),
        borderRadius: BorderRadius.circular(OdeRadius.pill),
        border: Border.all(color: c.success.withValues(alpha: 0.3)),
      ),
      child: Row(
        mainAxisSize: MainAxisSize.min,
        children: [
          Icon(Icons.verified_rounded, size: 14, color: c.success),
          const SizedBox(width: OdeSpace.xs + 1),
          Flexible(
            child: Text(
              label,
              maxLines: 1,
              overflow: TextOverflow.ellipsis,
              style: Theme.of(context).textTheme.bodySmall?.copyWith(
                fontSize: 12,
                fontWeight: FontWeight.w600,
                color: c.success,
              ),
            ),
          ),
        ],
      ),
    );
  }
}

/// One numbered step that opens and closes.
///
/// The whole header is the hit target, not only the chevron, because the title
/// is what a reader aims at. The header is at least [OdeTarget.min] tall.
class StepCard extends StatelessWidget {
  const StepCard({
    super.key,
    required this.index,
    required this.title,
    required this.child,
    required this.expanded,
    required this.onToggle,
    this.subtitle,
  });

  final int index;

  /// Localized step title; may contain math delimiters.
  final Widget title;

  final Widget child;
  final bool expanded;
  final VoidCallback onToggle;

  /// Optional one-line hint, shown in the header when the step is closed.
  final Widget? subtitle;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final radius = BorderRadius.circular(OdeRadius.md);
    return Container(
      margin: const EdgeInsets.only(bottom: OdeSpace.md),
      decoration: BoxDecoration(
        color: expanded ? c.cardAlt : Colors.transparent,
        borderRadius: radius,
        border: Border.all(
          color: expanded ? c.accent.withValues(alpha: 0.22) : c.line,
        ),
      ),
      child: Material(
        type: MaterialType.transparency,
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.stretch,
          children: [
            Semantics(
              button: true,
              expanded: expanded,
              child: InkWell(
                borderRadius: radius,
                onTap: onToggle,
                child: ConstrainedBox(
                  constraints: const BoxConstraints(minHeight: OdeTarget.min),
                  child: Padding(
                    padding: const EdgeInsets.symmetric(
                      horizontal: OdeSpace.md,
                      vertical: OdeSpace.sm,
                    ),
                    child: Row(
                      children: [
                        Container(
                          width: 27,
                          height: 27,
                          alignment: Alignment.center,
                          decoration: BoxDecoration(
                            color: expanded ? c.accentSoft : c.card,
                            shape: BoxShape.circle,
                            border: Border.all(
                              color: c.accent.withValues(alpha: 0.35),
                            ),
                          ),
                          child: Text(
                            '$index',
                            style: TextStyle(
                              fontFamily: 'Vazirmatn',
                              fontSize: 12,
                              fontWeight: FontWeight.w700,
                              color: c.accent,
                            ),
                          ),
                        ),
                        const SizedBox(width: OdeSpace.md),
                        Expanded(
                          child: Column(
                            crossAxisAlignment: CrossAxisAlignment.start,
                            mainAxisSize: MainAxisSize.min,
                            children: [
                              title,
                              if (!expanded && subtitle != null) ...[
                                const SizedBox(height: 2),
                                subtitle!,
                              ],
                            ],
                          ),
                        ),
                        const SizedBox(width: OdeSpace.sm),
                        AnimatedRotation(
                          turns: expanded ? 0.5 : 0,
                          duration: OdeMotion.of(context, OdeMotion.fast),
                          child: Icon(
                            Icons.expand_more_rounded,
                            size: 20,
                            color: c.muted,
                          ),
                        ),
                      ],
                    ),
                  ),
                ),
              ),
            ),
            if (expanded)
              Padding(
                padding: const EdgeInsets.fromLTRB(
                  OdeSpace.md,
                  0,
                  OdeSpace.md,
                  OdeSpace.md,
                ),
                child: child,
              ),
          ],
        ),
      ),
    );
  }
}

/// A neutral placeholder for a panel that has nothing to show yet.
class EmptyState extends StatelessWidget {
  const EmptyState({
    super.key,
    required this.icon,
    required this.title,
    this.message,
    this.action,
  });

  final IconData icon;
  final String title;
  final String? message;
  final Widget? action;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final theme = Theme.of(context).textTheme;
    return Container(
      width: double.infinity,
      padding: const EdgeInsets.all(OdeSpace.xxl),
      decoration: BoxDecoration(
        color: c.cardAlt.withValues(alpha: 0.6),
        borderRadius: BorderRadius.circular(OdeRadius.xl),
        border: Border.all(color: c.line),
      ),
      child: Column(
        children: [
          Container(
            width: 44,
            height: 44,
            decoration: BoxDecoration(
              color: c.accentSoft.withValues(alpha: 0.7),
              borderRadius: BorderRadius.circular(OdeRadius.md),
            ),
            child: Icon(icon, size: 22, color: c.accent),
          ),
          const SizedBox(height: OdeSpace.md),
          Text(
            title,
            textAlign: TextAlign.center,
            style: theme.titleMedium?.copyWith(
              fontSize: 15,
              fontWeight: FontWeight.w700,
            ),
          ),
          if (message != null) ...[
            const SizedBox(height: OdeSpace.xs + 2),
            Text(message!, textAlign: TextAlign.center, style: theme.bodySmall),
          ],
          if (action != null) ...[const SizedBox(height: OdeSpace.md), action!],
        ],
      ),
    );
  }
}

/// Bars in the shape of the content that is loading.
///
/// It is deliberately static: a shimmering skeleton is motion without
/// information, and an infinite animation would keep widget tests from
/// settling.
class LoadingSkeleton extends StatelessWidget {
  const LoadingSkeleton({super.key, this.lines = 3, this.label});

  final int lines;

  /// Localized announcement for screen readers, for example "Solving".
  final String? label;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final widths = <double>[0.62, 0.9, 0.78, 0.86, 0.55];
    final body = Column(
      crossAxisAlignment: CrossAxisAlignment.start,
      children: [
        for (var i = 0; i < lines; i++) ...[
          if (i > 0) const SizedBox(height: OdeSpace.sm),
          FractionallySizedBox(
            widthFactor: widths[i % widths.length],
            child: Container(
              height: 12,
              decoration: BoxDecoration(
                color: c.line.withValues(alpha: 0.55),
                borderRadius: BorderRadius.circular(OdeRadius.xs),
              ),
            ),
          ),
        ],
      ],
    );
    if (label == null) return body;
    return Semantics(label: label, liveRegion: true, child: body);
  }
}

/// A failed operation with a plain explanation and, when it can work, a retry.
class ErrorBanner extends StatelessWidget {
  const ErrorBanner({
    super.key,
    required this.title,
    required this.message,
    this.hint,
    this.onRetry,
    this.retryLabel,
  });

  final String title;
  final String message;

  /// What the reader can do next, in their own words.
  final String? hint;

  final VoidCallback? onRetry;
  final String? retryLabel;

  @override
  Widget build(BuildContext context) {
    final scheme = Theme.of(context).colorScheme;
    final theme = Theme.of(context).textTheme;
    return Container(
      width: double.infinity,
      padding: const EdgeInsets.all(OdeSpace.lg),
      decoration: BoxDecoration(
        color: scheme.errorContainer,
        borderRadius: BorderRadius.circular(OdeRadius.md),
        border: Border.all(color: scheme.error.withValues(alpha: 0.4)),
      ),
      child: Row(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          Icon(Icons.error_outline_rounded, color: scheme.error),
          const SizedBox(width: OdeSpace.md),
          Expanded(
            child: Column(
              crossAxisAlignment: CrossAxisAlignment.start,
              children: [
                Text(
                  title,
                  style: theme.titleMedium?.copyWith(
                    fontSize: 14,
                    fontWeight: FontWeight.w700,
                    color: scheme.error,
                  ),
                ),
                const SizedBox(height: OdeSpace.xs + 2),
                MathText(
                  message,
                  style: theme.bodyMedium?.copyWith(fontSize: 13),
                ),
                if (hint != null) ...[
                  const SizedBox(height: OdeSpace.sm),
                  Text(hint!, style: theme.bodySmall),
                ],
                if (onRetry != null) ...[
                  const SizedBox(height: OdeSpace.xs),
                  TextButton.icon(
                    onPressed: onRetry,
                    icon: const Icon(Icons.refresh_rounded, size: 17),
                    label: Text(retryLabel ?? ''),
                  ),
                ],
              ],
            ),
          ),
        ],
      ),
    );
  }
}
