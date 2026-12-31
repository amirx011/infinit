import 'package:flutter/material.dart';

import 'breakpoints.dart';
import 'design.dart';

/// Surface and semantic tokens for a palette's native light or dark mode.
///
/// Accent roles come from [OdePalette], so one palette record plus these
/// surfaces describes a complete theme.
@immutable
class OdePaletteSurfaces {
  const OdePaletteSurfaces({
    required this.background,
    required this.backgroundAlt,
    required this.surfaceLow,
    required this.card,
    required this.cardAlt,
    required this.surfaceHighest,
    required this.line,
    required this.text,
    required this.muted,
    required this.warning,
    required this.warningSoft,
    required this.success,
    required this.successSoft,
  });

  final Color background;
  final Color backgroundAlt;
  final Color surfaceLow;
  final Color card;
  final Color cardAlt;
  final Color surfaceHighest;
  final Color line;
  final Color text;
  final Color muted;
  final Color warning;
  final Color warningSoft;
  final Color success;
  final Color successSoft;
}

/// A named colour theme. Each palette has a native light or dark mode with its
/// own surface hierarchy and accents; rendering it in the opposite mode uses
/// the standard base surfaces with the palette accents.
@immutable
class OdePalette {
  const OdePalette({
    required this.id,
    required this.labelKey,
    required this.brightness,
    required this.darkAccent,
    required this.lightAccent,
    required this.darkAlt,
    required this.lightAlt,
    required this.darkInfo,
    required this.lightInfo,
    required this.darkCreative,
    required this.lightCreative,
    this.nativeSurfaces,
  });

  final String id;
  final String labelKey;
  final Brightness brightness;
  final OdePaletteSurfaces? nativeSurfaces;
  final Color darkAccent;
  final Color lightAccent;
  final Color darkAlt;
  final Color lightAlt;
  final Color darkInfo;
  final Color lightInfo;
  final Color darkCreative;
  final Color lightCreative;

  bool get isDark => brightness == Brightness.dark;

  static const indigo = OdePalette(
    id: 'indigo',
    labelKey: 'ui.palette.indigo',
    brightness: Brightness.dark,
    nativeSurfaces: _charcoalSurfaces,
    darkAccent: Color(0xFF5993F7),
    lightAccent: Color(0xFF235CDB),
    darkAlt: Color(0xFF8B8CF9),
    lightAlt: Color(0xFF4338CA),
    darkInfo: Color(0xFF38BDF8),
    lightInfo: Color(0xFF03679E),
    darkCreative: Color(0xFFF0ABFC),
    lightCreative: Color(0xFFA21CAF),
  );

  static const catppuccin = OdePalette(
    id: 'catppuccin',
    labelKey: 'ui.palette.catppuccin',
    brightness: Brightness.dark,
    nativeSurfaces: _catppuccinSurfaces,
    darkAccent: Color(0xFF89B4FA),
    lightAccent: Color(0xFF1E5BC6),
    darkAlt: Color(0xFFCBA6F7),
    lightAlt: Color(0xFF6D28D9),
    darkInfo: Color(0xFF89DCEB),
    lightInfo: Color(0xFF03679E),
    darkCreative: Color(0xFFF5C2E7),
    lightCreative: Color(0xFFA21CAF),
  );

  static const dracula = OdePalette(
    id: 'dracula',
    labelKey: 'ui.palette.dracula',
    brightness: Brightness.dark,
    nativeSurfaces: _draculaSurfaces,
    darkAccent: Color(0xFFCAA7FA),
    lightAccent: Color(0xFF6D28D9),
    darkAlt: Color(0xFFFF94D2),
    lightAlt: Color(0xFFA21CAF),
    darkInfo: Color(0xFF8BE9FD),
    lightInfo: Color(0xFF03679E),
    darkCreative: Color(0xFFFFB86C),
    lightCreative: Color(0xFFA74C08),
  );

  static const nord = OdePalette(
    id: 'nord',
    labelKey: 'ui.palette.nord',
    brightness: Brightness.dark,
    nativeSurfaces: _nordSurfaces,
    darkAccent: Color(0xFF90C5D3),
    lightAccent: Color(0xFF2E5F7A),
    darkAlt: Color(0xFFD0B4CC),
    lightAlt: Color(0xFF7B3F76),
    darkInfo: Color(0xFF9BC4C3),
    lightInfo: Color(0xFF2B6A7F),
    darkCreative: Color(0xFFE5B09F),
    lightCreative: Color(0xFF9C4A2F),
  );

  static const gruvbox = OdePalette(
    id: 'gruvbox',
    labelKey: 'ui.palette.gruvbox',
    brightness: Brightness.dark,
    nativeSurfaces: _gruvboxSurfaces,
    darkAccent: Color(0xFFFEA65E),
    lightAccent: Color(0xFFAF3A03),
    darkAlt: Color(0xFFA7C0B6),
    lightAlt: Color(0xFF076678),
    darkInfo: Color(0xFF9AC689),
    lightInfo: Color(0xFF0E6B6B),
    darkCreative: Color(0xFFE0ACBB),
    lightCreative: Color(0xFF8F3F71),
  );

  static const tokyoNight = OdePalette(
    id: 'tokyo_night',
    labelKey: 'ui.palette.tokyo_night',
    brightness: Brightness.dark,
    nativeSurfaces: _tokyoNightSurfaces,
    darkAccent: Color(0xFF7FA6F7),
    lightAccent: Color(0xFF2E5FCC),
    darkAlt: Color(0xFFBB9AF7),
    lightAlt: Color(0xFF6D28D9),
    darkInfo: Color(0xFF7DCFFF),
    lightInfo: Color(0xFF03679E),
    darkCreative: Color(0xFFF88399),
    lightCreative: Color(0xFFB4234A),
  );

  static const paper = OdePalette(
    id: 'paper',
    labelKey: 'ui.palette.paper',
    brightness: Brightness.light,
    nativeSurfaces: _paperSurfaces,
    darkAccent: Color(0xFFFBBF24),
    lightAccent: Color(0xFF92400E),
    darkAlt: Color(0xFFFB923C),
    lightAlt: Color(0xFF9A3412),
    darkInfo: Color(0xFF38BDF8),
    lightInfo: Color(0xFF03669D),
    darkCreative: Color(0xFFF472B6),
    lightCreative: Color(0xFFBB185B),
  );

  static const frost = OdePalette(
    id: 'frost',
    labelKey: 'ui.palette.frost',
    brightness: Brightness.light,
    nativeSurfaces: _frostSurfaces,
    darkAccent: Color(0xFF5CC8FF),
    lightAccent: Color(0xFF0B5C8A),
    darkAlt: Color(0xFF5EEAD4),
    lightAlt: Color(0xFF115E59),
    darkInfo: Color(0xFF38BDF8),
    lightInfo: Color(0xFF03679E),
    darkCreative: Color(0xFFFBBF24),
    lightCreative: Color(0xFFA21CAF),
  );

  static const all = <OdePalette>[
    indigo,
    catppuccin,
    dracula,
    nord,
    gruvbox,
    tokyoNight,
    paper,
    frost,
  ];

  /// Maps stored ids from retired palettes to their successors.
  static String normalizeId(String? raw) => switch (raw) {
    'ocean' => 'frost',
    'amber' => 'paper',
    'graphite' => 'indigo',
    'rose' => 'dracula',
    'emerald' => 'gruvbox',
    'indigo' ||
    'catppuccin' ||
    'dracula' ||
    'nord' ||
    'gruvbox' ||
    'tokyo_night' ||
    'paper' ||
    'frost' => raw!,
    _ => 'indigo',
  };

  static OdePalette byId(String id) {
    final normalized = normalizeId(id);
    return all.firstWhere((palette) => palette.id == normalized);
  }
}

const _charcoalSurfaces = OdePaletteSurfaces(
  background: Color(0xFF181818),
  backgroundAlt: Color(0xFF141414),
  surfaceLow: Color(0xFF1C1C1C),
  card: Color(0xFF1F1F1F),
  cardAlt: Color(0xFF252526),
  surfaceHighest: Color(0xFF2D2D2E),
  line: Color(0xFF2B2B2B),
  text: Color(0xFFECECEC),
  muted: Color(0xFF9A9A9A),
  warning: Color(0xFFF2B45C),
  warningSoft: Color(0xFF2A2318),
  success: Color(0xFF34D399),
  successSoft: Color(0xFF102A22),
);

const _catppuccinSurfaces = OdePaletteSurfaces(
  background: Color(0xFF181825),
  backgroundAlt: Color(0xFF11111B),
  surfaceLow: Color(0xFF1A1C29),
  card: Color(0xFF1E1E2E),
  cardAlt: Color(0xFF313244),
  surfaceHighest: Color(0xFF3A3C4F),
  line: Color(0xFF45475A),
  text: Color(0xFFCDD6F4),
  muted: Color(0xFFA6ADC8),
  warning: Color(0xFFF9E2AF),
  warningSoft: Color(0xFF3B382A),
  success: Color(0xFFA6E3A1),
  successSoft: Color(0xFF1D3B2C),
);

const _draculaSurfaces = OdePaletteSurfaces(
  background: Color(0xFF282A36),
  backgroundAlt: Color(0xFF21222C),
  surfaceLow: Color(0xFF242632),
  card: Color(0xFF2B2E3B),
  cardAlt: Color(0xFF343746),
  surfaceHighest: Color(0xFF44475A),
  line: Color(0xFF4D5068),
  text: Color(0xFFF8F8F2),
  muted: Color(0xFFB8BFD8),
  warning: Color(0xFFF1FA8C),
  warningSoft: Color(0xFF3B3C2B),
  success: Color(0xFF50FA7B),
  successSoft: Color(0xFF1E3A2A),
);

const _nordSurfaces = OdePaletteSurfaces(
  background: Color(0xFF2E3440),
  backgroundAlt: Color(0xFF272C36),
  surfaceLow: Color(0xFF2A303B),
  card: Color(0xFF333B48),
  cardAlt: Color(0xFF3B4252),
  surfaceHighest: Color(0xFF434C5E),
  line: Color(0xFF4C566A),
  text: Color(0xFFECEFF4),
  muted: Color(0xFFC0C8D6),
  warning: Color(0xFFEBCB8B),
  warningSoft: Color(0xFF3D382A),
  success: Color(0xFFAAC395),
  successSoft: Color(0xFF263529),
);

const _gruvboxSurfaces = OdePaletteSurfaces(
  background: Color(0xFF282828),
  backgroundAlt: Color(0xFF1D2021),
  surfaceLow: Color(0xFF232323),
  card: Color(0xFF2F2E2C),
  cardAlt: Color(0xFF3C3836),
  surfaceHighest: Color(0xFF504945),
  line: Color(0xFF5A5149),
  text: Color(0xFFEBDBB2),
  muted: Color(0xFFC6B9A2),
  warning: Color(0xFFFABD2F),
  warningSoft: Color(0xFF3A321A),
  success: Color(0xFFC0C23A),
  successSoft: Color(0xFF2A3219),
);

const _tokyoNightSurfaces = OdePaletteSurfaces(
  background: Color(0xFF1A1B26),
  backgroundAlt: Color(0xFF16161E),
  surfaceLow: Color(0xFF1C1E2A),
  card: Color(0xFF1F2335),
  cardAlt: Color(0xFF292E42),
  surfaceHighest: Color(0xFF343B58),
  line: Color(0xFF3D4663),
  text: Color(0xFFC0CAF5),
  muted: Color(0xFF9AA5CE),
  warning: Color(0xFFE0AF68),
  warningSoft: Color(0xFF3B3222),
  success: Color(0xFF9ECE6A),
  successSoft: Color(0xFF21351F),
);

const _paperSurfaces = OdePaletteSurfaces(
  background: Color(0xFFF6F0E4),
  backgroundAlt: Color(0xFFEEE5D6),
  surfaceLow: Color(0xFFF8F3E9),
  card: Color(0xFFFFFCF5),
  cardAlt: Color(0xFFFAF4E9),
  surfaceHighest: Color(0xFFE7DCC9),
  line: Color(0xFFE3D7C3),
  text: Color(0xFF241B10),
  muted: Color(0xFF675A48),
  warning: Color(0xFF8B5207),
  warningSoft: Color(0xFFF7E8CD),
  success: Color(0xFF166534),
  successSoft: Color(0xFFE1F1E5),
);

const _frostSurfaces = OdePaletteSurfaces(
  background: Color(0xFFEFF5FB),
  backgroundAlt: Color(0xFFE4EEF7),
  surfaceLow: Color(0xFFF3F8FC),
  card: Color(0xFFFFFFFF),
  cardAlt: Color(0xFFF5F9FD),
  surfaceHighest: Color(0xFFE0EBF5),
  line: Color(0xFFD2E0EE),
  text: Color(0xFF0A1929),
  muted: Color(0xFF4E6175),
  warning: Color(0xFF8B5207),
  warningSoft: Color(0xFFF5EBD8),
  success: Color(0xFF166534),
  successSoft: Color(0xFFE1F2E8),
);

@immutable
class OdeColors extends ThemeExtension<OdeColors> {
  const OdeColors({
    required this.background,
    required this.backgroundAlt,
    required this.surfaceLow,
    required this.card,
    required this.cardAlt,
    required this.surfaceHighest,
    required this.line,
    required this.text,
    required this.muted,
    required this.accent,
    required this.accentSoft,
    required this.accentAlt,
    required this.accentAltSoft,
    required this.warning,
    required this.warningSoft,
    required this.success,
    required this.successSoft,
    required this.info,
    required this.infoSoft,
    required this.creative,
    required this.creativeSoft,
    required this.glow,
  });

  final Color background;
  final Color backgroundAlt;
  final Color surfaceLow;
  final Color card;
  final Color cardAlt;
  final Color surfaceHighest;
  final Color line;
  final Color text;
  final Color muted;

  /// Primary accent used for actions, selection and the logo.
  final Color accent;
  final Color accentSoft;

  /// Companion accent used for study notes and secondary emphasis.
  final Color accentAlt;
  final Color accentAltSoft;

  final Color warning;
  final Color warningSoft;
  final Color success;
  final Color successSoft;

  /// Cyan used for domain/range plots and informational notes.
  final Color info;
  final Color infoSoft;

  /// Rose used for envelopes and secondary highlights.
  final Color creative;
  final Color creativeSoft;

  final Color glow;

  /// Cursor-style charcoal palette used for the dark theme. Keeping these as
  /// semantic tokens lets widgets opt into the same surface hierarchy without
  /// scattering colour literals across feature modules.
  static const darkCanvas = Color(0xFF181818);
  static const darkGutter = Color(0xFF141414);
  static const darkSurfaceLow = Color(0xFF1C1C1C);
  static const darkSurface = Color(0xFF1F1F1F);
  static const darkSurfaceHigh = Color(0xFF252526);
  static const darkSurfaceHighest = Color(0xFF2D2D2E);
  static const darkLine = Color(0xFF2B2B2B);
  static const darkInk = Color(0xFFECECEC);
  static const darkMuted = Color(0xFF9A9A9A);

  static const dark = OdeColors(
    background: darkCanvas,
    backgroundAlt: darkGutter,
    surfaceLow: darkSurfaceLow,
    card: darkSurface,
    cardAlt: darkSurfaceHigh,
    surfaceHighest: darkSurfaceHighest,
    line: darkLine,
    text: darkInk,
    muted: darkMuted,
    accent: Color(0xFF5993F7),
    accentSoft: Color(0xFF232D3E),
    accentAlt: Color(0xFF8B8CF9),
    accentAltSoft: Color(0xFF262840),
    warning: Color(0xFFF2B45C),
    warningSoft: Color(0xFF2A2318),
    success: Color(0xFF34D399),
    successSoft: Color(0xFF102A22),
    info: Color(0xFF22D3EE),
    infoSoft: Color(0xFF10252B),
    creative: Color(0xFFF472B6),
    creativeSoft: Color(0xFF2A1626),
    glow: Color(0xFF2A2A2A),
  );

  static const light = OdeColors(
    background: Color(0xFFF5F7FA),
    backgroundAlt: Color(0xFFEBEFF5),
    surfaceLow: Color(0xFFF2F5FA),
    card: Color(0xFFFFFFFF),
    cardAlt: Color(0xFFF7F9FC),
    surfaceHighest: Color(0xFFE8EDF5),
    line: Color(0xFFE0E6EF),
    text: Color(0xFF0B1220),
    muted: Color(0xFF58657A),
    accent: Color(0xFF235CDB),
    accentSoft: Color(0xFFE7EEFF),
    accentAlt: Color(0xFF4338CA),
    accentAltSoft: Color(0xFFECEBFF),
    warning: Color(0xFF8B5207),
    warningSoft: Color(0xFFFCF0DC),
    success: Color(0xFF166534),
    successSoft: Color(0xFFE4F5EA),
    info: Color(0xFF0E7490),
    infoSoft: Color(0xFFE0F5F9),
    creative: Color(0xFFBE185D),
    creativeSoft: Color(0xFFFCE7F1),
    glow: Color(0xFFC7DBFF),
  );

  /// Builds the palette-aware colour set.
  ///
  /// A palette renders its native surfaces when the requested mode matches
  /// its brightness. In the opposite mode the standard base surfaces are kept
  /// and only tinted with the palette accent, so text and controls stay
  /// readable on every combination.
  static OdeColors themed({
    required OdePalette palette,
    required bool dark,
    bool highContrast = false,
  }) {
    final base = dark ? OdeColors.dark : OdeColors.light;
    final native = dark == palette.isDark ? palette.nativeSurfaces : null;
    final accent = dark ? palette.darkAccent : palette.lightAccent;
    final alt = dark ? palette.darkAlt : palette.lightAlt;
    final info = dark ? palette.darkInfo : palette.lightInfo;
    final creative = dark ? palette.darkCreative : palette.lightCreative;

    Color tint(Color color, double amount) =>
        Color.alphaBlend(accent.withValues(alpha: amount), color);

    // High-contrast surfaces move away from the ink colour on every palette:
    // darker than any dark native surface, lighter than any light one, so the
    // ratio can only rise.
    final background = highContrast
        ? (dark ? const Color(0xFF101010) : const Color(0xFFF8FAFE))
        : (native?.background ??
              (dark
                  ? tint(base.background, 0.020)
                  : tint(base.background, 0.010)));
    final backgroundAlt = highContrast
        ? (dark ? const Color(0xFF0C0C0C) : const Color(0xFFEFF4FC))
        : (native?.backgroundAlt ??
              (dark
                  ? tint(base.backgroundAlt, 0.015)
                  : tint(base.backgroundAlt, 0.008)));
    final surfaceLow = highContrast
        ? (dark ? const Color(0xFF151515) : const Color(0xFFF7FAFE))
        : (native?.surfaceLow ?? tint(base.surfaceLow, dark ? 0.018 : 0.008));
    final card = highContrast
        ? (dark ? const Color(0xFF191919) : Colors.white)
        : (native?.card ?? tint(base.card, dark ? 0.020 : 0.004));
    final cardAlt = highContrast
        ? (dark ? const Color(0xFF222223) : const Color(0xFFFAFCFF))
        : (native?.cardAlt ?? tint(base.cardAlt, dark ? 0.025 : 0.006));
    final surfaceHighest = highContrast
        ? (dark ? const Color(0xFF2A2A2C) : const Color(0xFFEEF3FA))
        : (native?.surfaceHighest ??
              tint(base.surfaceHighest, dark ? 0.030 : 0.012));

    // Dark palettes keep borders subtle: blend the native line toward the page
    // background so cards, dividers and the desktop title-bar hairline stay
    // visible without glowing. High contrast keeps its stronger line above.
    final rawLine =
        native?.line ??
        (dark ? tint(base.line, 0.04) : tint(base.line, 0.02));
    final line = highContrast
        ? (dark ? const Color(0xFF454545) : const Color(0xFFB7C5DC))
        : (dark
              ? Color.alphaBlend(rawLine.withValues(alpha: 0.55), background)
              : rawLine);

    return base.copyWith(
      background: background,
      backgroundAlt: backgroundAlt,
      surfaceLow: surfaceLow,
      card: card,
      cardAlt: cardAlt,
      surfaceHighest: surfaceHighest,
      line: line,
      text: highContrast
          ? (dark ? const Color(0xFFF5F5F5) : const Color(0xFF050A14))
          : (native?.text ?? base.text),
      muted: highContrast
          ? (dark ? const Color(0xFFC8C8C8) : const Color(0xFF3B4964))
          : (native?.muted ?? base.muted),
      accent: accent,
      // Keep the soft tint subtle in high contrast too: a stronger alpha
      // would brighten the dark surface and lower the accent-on-soft ratio.
      accentSoft: Color.alphaBlend(
        accent.withValues(alpha: dark ? 0.17 : 0.11),
        background,
      ),
      accentAlt: alt,
      accentAltSoft: Color.alphaBlend(
        alt.withValues(alpha: dark ? 0.16 : 0.10),
        background,
      ),
      warning: native?.warning ?? base.warning,
      warningSoft: native?.warningSoft ?? base.warningSoft,
      success: native?.success ?? base.success,
      successSoft: native?.successSoft ?? base.successSoft,
      info: info,
      infoSoft: Color.alphaBlend(
        info.withValues(alpha: dark ? 0.16 : 0.10),
        background,
      ),
      creative: creative,
      creativeSoft: Color.alphaBlend(
        creative.withValues(alpha: dark ? 0.16 : 0.10),
        background,
      ),
      glow: accent.withValues(alpha: dark ? 0.34 : 0.26),
    );
  }

  @override
  OdeColors copyWith({
    Color? background,
    Color? backgroundAlt,
    Color? surfaceLow,
    Color? card,
    Color? cardAlt,
    Color? surfaceHighest,
    Color? line,
    Color? text,
    Color? muted,
    Color? accent,
    Color? accentSoft,
    Color? accentAlt,
    Color? accentAltSoft,
    Color? warning,
    Color? warningSoft,
    Color? success,
    Color? successSoft,
    Color? info,
    Color? infoSoft,
    Color? creative,
    Color? creativeSoft,
    Color? glow,
  }) {
    return OdeColors(
      background: background ?? this.background,
      backgroundAlt: backgroundAlt ?? this.backgroundAlt,
      surfaceLow: surfaceLow ?? this.surfaceLow,
      card: card ?? this.card,
      cardAlt: cardAlt ?? this.cardAlt,
      surfaceHighest: surfaceHighest ?? this.surfaceHighest,
      line: line ?? this.line,
      text: text ?? this.text,
      muted: muted ?? this.muted,
      accent: accent ?? this.accent,
      accentSoft: accentSoft ?? this.accentSoft,
      accentAlt: accentAlt ?? this.accentAlt,
      accentAltSoft: accentAltSoft ?? this.accentAltSoft,
      warning: warning ?? this.warning,
      warningSoft: warningSoft ?? this.warningSoft,
      success: success ?? this.success,
      successSoft: successSoft ?? this.successSoft,
      info: info ?? this.info,
      infoSoft: infoSoft ?? this.infoSoft,
      creative: creative ?? this.creative,
      creativeSoft: creativeSoft ?? this.creativeSoft,
      glow: glow ?? this.glow,
    );
  }

  @override
  OdeColors lerp(OdeColors? other, double t) {
    if (other == null) return this;
    return OdeColors(
      background: Color.lerp(background, other.background, t)!,
      backgroundAlt: Color.lerp(backgroundAlt, other.backgroundAlt, t)!,
      surfaceLow: Color.lerp(surfaceLow, other.surfaceLow, t)!,
      card: Color.lerp(card, other.card, t)!,
      cardAlt: Color.lerp(cardAlt, other.cardAlt, t)!,
      surfaceHighest: Color.lerp(surfaceHighest, other.surfaceHighest, t)!,
      line: Color.lerp(line, other.line, t)!,
      text: Color.lerp(text, other.text, t)!,
      muted: Color.lerp(muted, other.muted, t)!,
      accent: Color.lerp(accent, other.accent, t)!,
      accentSoft: Color.lerp(accentSoft, other.accentSoft, t)!,
      accentAlt: Color.lerp(accentAlt, other.accentAlt, t)!,
      accentAltSoft: Color.lerp(accentAltSoft, other.accentAltSoft, t)!,
      warning: Color.lerp(warning, other.warning, t)!,
      warningSoft: Color.lerp(warningSoft, other.warningSoft, t)!,
      success: Color.lerp(success, other.success, t)!,
      successSoft: Color.lerp(successSoft, other.successSoft, t)!,
      info: Color.lerp(info, other.info, t)!,
      infoSoft: Color.lerp(infoSoft, other.infoSoft, t)!,
      creative: Color.lerp(creative, other.creative, t)!,
      creativeSoft: Color.lerp(creativeSoft, other.creativeSoft, t)!,
      glow: Color.lerp(glow, other.glow, t)!,
    );
  }
}

extension OdeTheme on BuildContext {
  OdeColors get colors => Theme.of(this).extension<OdeColors>()!;
}

ThemeData buildOdeTheme({
  required bool dark,
  OdePalette palette = OdePalette.indigo,
  bool highContrast = false,
  bool compact = false,
  double? viewportWidth,
}) {
  final c = OdeColors.themed(
    palette: palette,
    dark: dark,
    highContrast: highContrast,
  );
  // Smoothly scale type with the viewport width instead of switching on a
  // binary compact flag. Callers without a viewport keep the 1.0x baseline.
  final fluid = viewportWidth == null
      ? 1.0
      : OdeBreakpoints.fluidScale(viewportWidth);
  double type(double base) => base * fluid;
  final scheme =
      ColorScheme.fromSeed(
        brightness: dark ? Brightness.dark : Brightness.light,
        seedColor: c.accent,
      ).copyWith(
        primary: c.accent,
        onPrimary: dark ? const Color(0xFF06101F) : Colors.white,
        secondary: c.accentAlt,
        onSecondary: dark ? const Color(0xFF0B1024) : Colors.white,
        surface: dark ? c.background : c.card,
        onSurface: c.text,
        onSurfaceVariant: dark ? c.muted : null,
        surfaceContainerLowest: dark ? c.backgroundAlt : null,
        surfaceContainerLow: dark ? c.surfaceLow : null,
        surfaceContainer: dark ? c.card : null,
        surfaceContainerHigh: dark ? c.cardAlt : null,
        surfaceContainerHighest: dark ? c.surfaceHighest : null,
        outline: c.line,
        outlineVariant: dark ? c.line : c.line.withValues(alpha: 0.65),
        error: dark ? const Color(0xFFF4A8A0) : const Color(0xFFB3261E),
      );

  final base = ThemeData(
    useMaterial3: true,
    brightness: dark ? Brightness.dark : Brightness.light,
    colorScheme: scheme,
    fontFamily: 'Vazirmatn',
    scaffoldBackgroundColor: c.background,
    focusColor: c.accent.withValues(alpha: 0.22),
    hoverColor: c.accent.withValues(alpha: 0.06),
    visualDensity: compact ? VisualDensity.compact : VisualDensity.standard,
    materialTapTargetSize: compact
        ? MaterialTapTargetSize.shrinkWrap
        : MaterialTapTargetSize.padded,
  );

  final textTheme = base.textTheme.apply(
    bodyColor: c.text,
    displayColor: c.text,
    // Vazirmatn covers Latin, Persian and Arabic. The remaining families let
    // Cyrillic, Devanagari and CJK fall back to a readable system face.
    fontFamilyFallback: const [
      'SpaceGrotesk',
      'Noto Sans',
      'Noto Sans Arabic',
      'Noto Sans Devanagari',
      'Noto Sans CJK SC',
      'Noto Sans CJK JP',
      'Noto Sans CJK KR',
    ],
  );

  // Derive each override from the themed style so the Vazirmatn family is
  // never dropped. Building a bare TextStyle here would silently fall back to
  // the platform font for that role.
  TextStyle? role(
    TextStyle? base, {
    double? fontSize,
    FontWeight? fontWeight,
    double? height,
    double? letterSpacing,
    Color? color,
  }) => base?.copyWith(
    fontSize: fontSize,
    fontWeight: fontWeight,
    height: height,
    letterSpacing: letterSpacing,
    color: color,
  );

  final controlRadius = BorderRadius.circular(compact ? 12 : 14);

  final theme = base.copyWith(
    extensions: [c],
    textTheme: textTheme.copyWith(
      headlineSmall: role(
        textTheme.headlineSmall,
        fontSize: type(OdeType.headline),
        fontWeight: FontWeight.w700,
        letterSpacing: -0.4,
        height: 1.35,
        color: c.text,
      ),
      titleLarge: role(
        textTheme.titleLarge,
        fontSize: type(OdeType.titleLarge),
        fontWeight: FontWeight.w700,
        height: 1.4,
        color: c.text,
      ),
      titleMedium: role(
        textTheme.titleMedium,
        fontSize: type(OdeType.title),
        fontWeight: FontWeight.w600,
        height: 1.5,
        color: c.text,
      ),
      bodyMedium: role(
        textTheme.bodyMedium,
        fontSize: type(OdeType.body),
        height: 1.7,
        color: c.text,
      ),
      bodySmall: role(
        textTheme.bodySmall,
        fontSize: type(OdeType.caption),
        height: 1.6,
        color: c.muted,
      ),
      labelLarge: role(
        textTheme.labelLarge,
        fontSize: type(OdeType.body),
        fontWeight: FontWeight.w600,
        color: c.text,
      ),
    ),
    inputDecorationTheme: InputDecorationTheme(
      filled: true,
      fillColor: dark ? c.cardAlt : Colors.white,
      contentPadding: EdgeInsets.symmetric(
        horizontal: 18,
        vertical: compact ? 13 : 16,
      ),
      hintStyle: TextStyle(
        fontFamily: 'Vazirmatn',
        color: c.muted,
        height: 1.6,
      ),
      labelStyle: TextStyle(fontFamily: 'Vazirmatn', color: c.muted),
      floatingLabelStyle: TextStyle(
        fontFamily: 'Vazirmatn',
        color: c.accent,
        fontWeight: FontWeight.w600,
      ),
      prefixIconColor: c.muted,
      suffixIconColor: c.muted,
      border: OutlineInputBorder(
        borderRadius: BorderRadius.circular(compact ? 13 : OdeRadius.field),
        borderSide: BorderSide(color: c.line, width: OdeBorder.hairline),
      ),
      enabledBorder: OutlineInputBorder(
        borderRadius: BorderRadius.circular(compact ? 13 : OdeRadius.field),
        borderSide: BorderSide(color: c.line, width: OdeBorder.hairline),
      ),
      focusedBorder: OutlineInputBorder(
        borderRadius: BorderRadius.circular(compact ? 13 : OdeRadius.field),
        borderSide: BorderSide(color: c.accent, width: OdeBorder.focusRing),
      ),
      errorBorder: OutlineInputBorder(
        borderRadius: BorderRadius.circular(compact ? 13 : OdeRadius.field),
        borderSide: BorderSide(
          color: scheme.error.withValues(alpha: 0.7),
          width: OdeBorder.hairline,
        ),
      ),
    ),
    snackBarTheme: SnackBarThemeData(
      behavior: SnackBarBehavior.floating,
      backgroundColor: dark ? c.cardAlt : const Color(0xFF10203A),
      contentTextStyle: const TextStyle(
        fontFamily: 'Vazirmatn',
        color: Colors.white,
      ),
      shape: RoundedRectangleBorder(borderRadius: BorderRadius.circular(14)),
    ),
    dividerTheme: DividerThemeData(
      color: c.line,
      thickness: OdeBorder.hairline,
      space: OdeBorder.hairline,
    ),
    filledButtonTheme: FilledButtonThemeData(
      style: FilledButton.styleFrom(
        backgroundColor: c.accent,
        foregroundColor: dark ? const Color(0xFF06101F) : Colors.white,
        padding: EdgeInsets.symmetric(
          horizontal: 26,
          vertical: compact ? 15 : 18,
        ),
        textStyle: const TextStyle(
          fontFamily: 'Vazirmatn',
          fontSize: OdeType.body,
          fontWeight: FontWeight.w700,
        ),
        shape: RoundedRectangleBorder(
          borderRadius: BorderRadius.circular(compact ? 13 : 16),
        ),
      ),
    ),
    outlinedButtonTheme: OutlinedButtonThemeData(
      style: OutlinedButton.styleFrom(
        foregroundColor: c.text,
        side: BorderSide(color: c.line, width: OdeBorder.hairline),
        padding: EdgeInsets.symmetric(
          horizontal: 20,
          vertical: compact ? 13 : 16,
        ),
        textStyle: const TextStyle(
          fontFamily: 'Vazirmatn',
          fontSize: OdeType.body,
          fontWeight: FontWeight.w600,
        ),
        shape: RoundedRectangleBorder(borderRadius: controlRadius),
      ),
    ),
    textButtonTheme: TextButtonThemeData(
      style: TextButton.styleFrom(
        foregroundColor: c.accent,
        textStyle: const TextStyle(
          fontFamily: 'Vazirmatn',
          fontSize: OdeType.label,
          fontWeight: FontWeight.w600,
        ),
        shape: RoundedRectangleBorder(borderRadius: BorderRadius.circular(10)),
      ),
    ),
    segmentedButtonTheme: SegmentedButtonThemeData(
      style: ButtonStyle(
        visualDensity: compact ? VisualDensity.compact : VisualDensity.standard,
        side: WidgetStatePropertyAll(BorderSide(color: c.line)),
        backgroundColor: WidgetStateProperty.resolveWith((states) {
          if (states.contains(WidgetState.selected)) return c.accentSoft;
          return Colors.transparent;
        }),
        foregroundColor: WidgetStateProperty.resolveWith((states) {
          if (states.contains(WidgetState.selected)) return c.accent;
          return c.muted;
        }),
        textStyle: const WidgetStatePropertyAll(
          TextStyle(
            fontFamily: 'Vazirmatn',
            fontSize: OdeType.label,
            fontWeight: FontWeight.w600,
          ),
        ),
        shape: WidgetStatePropertyAll(
          RoundedRectangleBorder(borderRadius: controlRadius),
        ),
      ),
    ),
    // A filled accent track reads as a solid coloured pill, which is too loud
    // for a settings row.  Keep the track a soft tint and let the thumb and
    // outline carry the accent.  The off outline is lifted towards the ink
    // colour so it stays visible on the dark card surfaces.
    switchTheme: SwitchThemeData(
      thumbColor: WidgetStateProperty.resolveWith(
        (states) => states.contains(WidgetState.selected) ? c.accent : c.muted,
      ),
      trackColor: WidgetStateProperty.resolveWith(
        (states) => states.contains(WidgetState.selected)
            ? c.accentSoft
            : Color.alphaBlend(
                c.text.withValues(alpha: dark ? 0.12 : 0.05),
                c.cardAlt,
              ),
      ),
      trackOutlineColor: WidgetStateProperty.resolveWith(
        (states) => states.contains(WidgetState.selected)
            ? c.accent.withValues(alpha: 0.5)
            : Color.alphaBlend(
                c.text.withValues(alpha: dark ? 0.55 : 0.45),
                c.line,
              ),
      ),
    ),
    sliderTheme: base.sliderTheme.copyWith(
      activeTrackColor: c.accent,
      inactiveTrackColor: c.line,
      thumbColor: c.accent,
      overlayColor: c.accent.withValues(alpha: 0.12),
      valueIndicatorColor: c.accent,
    ),
    progressIndicatorTheme: ProgressIndicatorThemeData(
      color: c.accent,
      linearTrackColor: c.line,
      circularTrackColor: c.line,
    ),
    chipTheme: base.chipTheme.copyWith(
      backgroundColor: dark ? c.cardAlt : Colors.white,
      side: BorderSide(color: c.line, width: OdeBorder.hairline),
      labelStyle: TextStyle(
        fontFamily: 'Vazirmatn',
        color: c.muted,
        fontSize: OdeType.caption,
      ),
      shape: RoundedRectangleBorder(borderRadius: BorderRadius.circular(11)),
      padding: const EdgeInsets.symmetric(horizontal: 6, vertical: 2),
    ),
    iconTheme: IconThemeData(color: c.muted),
    tooltipTheme: TooltipThemeData(
      decoration: BoxDecoration(
        color: dark ? c.cardAlt : const Color(0xFF10203A),
        borderRadius: BorderRadius.circular(9),
        border: Border.all(
          color: c.line.withValues(alpha: 0.7),
          width: OdeBorder.hairline,
        ),
      ),
      textStyle: const TextStyle(
        fontFamily: 'Vazirmatn',
        fontSize: OdeType.caption,
        color: Colors.white,
      ),
      waitDuration: const Duration(milliseconds: 500),
    ),
    scrollbarTheme: ScrollbarThemeData(
      thumbColor: WidgetStateProperty.resolveWith(
        (states) => c.muted.withValues(
          alpha: states.contains(WidgetState.hovered) ? 0.65 : 0.38,
        ),
      ),
      radius: const Radius.circular(8),
      thickness: WidgetStateProperty.resolveWith(
        (states) => states.contains(WidgetState.hovered) ? 7 : 5,
      ),
      crossAxisMargin: 3,
    ),
    textSelectionTheme: TextSelectionThemeData(
      cursorColor: c.accent,
      selectionColor: c.accent.withValues(alpha: 0.24),
      selectionHandleColor: c.accent,
    ),
    dialogTheme: DialogThemeData(
      backgroundColor: dark ? c.cardAlt : c.card,
      surfaceTintColor: Colors.transparent,
      shape: RoundedRectangleBorder(
        borderRadius: BorderRadius.circular(22),
        side: BorderSide(color: c.line, width: OdeBorder.hairline),
      ),
    ),
    bottomSheetTheme: BottomSheetThemeData(
      backgroundColor: dark ? c.cardAlt : c.card,
      modalBackgroundColor: dark ? c.cardAlt : c.card,
      surfaceTintColor: Colors.transparent,
      shape: const RoundedRectangleBorder(
        borderRadius: BorderRadius.vertical(top: Radius.circular(26)),
      ),
    ),
  );

  if (!dark) return theme;

  return theme.copyWith(
    appBarTheme: AppBarThemeData(
      backgroundColor: c.background,
      foregroundColor: c.text,
      surfaceTintColor: Colors.transparent,
      elevation: 0,
      scrolledUnderElevation: 0,
    ),
    navigationBarTheme: NavigationBarThemeData(
      backgroundColor: c.backgroundAlt,
      surfaceTintColor: Colors.transparent,
      indicatorColor: c.accentSoft,
    ),
    bottomNavigationBarTheme: BottomNavigationBarThemeData(
      backgroundColor: c.backgroundAlt,
      selectedItemColor: c.accent,
      unselectedItemColor: c.muted,
    ),
    drawerTheme: DrawerThemeData(
      backgroundColor: c.backgroundAlt,
      surfaceTintColor: Colors.transparent,
    ),
    cardTheme: CardThemeData(
      color: c.card,
      surfaceTintColor: Colors.transparent,
      shape: RoundedRectangleBorder(borderRadius: BorderRadius.circular(20)),
    ),
  );
}

BoxDecoration pageBackground(OdeColors c) => BoxDecoration(
  gradient: LinearGradient(
    begin: Alignment.topLeft,
    end: Alignment.bottomRight,
    colors: [c.backgroundAlt, c.background, c.background],
    stops: const [0, 0.5, 1],
  ),
);
