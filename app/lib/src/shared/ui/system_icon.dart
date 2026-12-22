import 'package:flutter/foundation.dart';
import 'package:flutter/material.dart';
import 'package:flutter/services.dart';

/// The navigation actions that should follow the desktop's own icon language.
enum SystemIconKind {
  menu(
    linuxNames: [
      'open-menu-symbolic',
      'open-menu',
      'view-sidebar-symbolic',
      'sidebar-show-symbolic',
      'application-menu-symbolic',
    ],
    windowsGlyph: 0xE700,
  ),
  close(
    linuxNames: ['window-close-symbolic', 'window-close', 'close-symbolic'],
    windowsGlyph: 0xE711,
  );

  const SystemIconKind({required this.linuxNames, required this.windowsGlyph});

  /// Icon-theme names tried in order on Linux.
  final List<String> linuxNames;

  /// Segoe Fluent Icons / Segoe MDL2 Assets code point used on Windows.
  final int windowsGlyph;
}

/// Loads a desktop icon from the operating system.
///
/// Linux asks the active GTK icon theme through the runner's
/// `infinit/system_ui` channel and receives tintable PNG bytes. Windows uses
/// the Segoe Fluent Icons / Segoe MDL2 Assets system font directly in Flutter,
/// so it needs no channel. Every other platform and any failure returns null,
/// and [SystemIcon] keeps its Material fallback.
Future<Uint8List?> loadSystemIcon(SystemIconKind kind, {int size = 96}) async {
  if (kIsWeb || defaultTargetPlatform != TargetPlatform.linux) return null;
  try {
    final bytes = await SystemIcon.channel.invokeMethod<Uint8List>('icon', {
      'names': kind.linuxNames,
      'size': size,
    });
    if (bytes == null || bytes.isEmpty) return null;
    return bytes;
  } on MissingPluginException {
    return null;
  } on PlatformException {
    return null;
  }
}

/// A desktop-native menu/close glyph with a Material fallback.
///
/// The app bar owns the open/close affordance, but its shape should look at
/// home on each desktop: the distro's icon theme on Linux and the system icon
/// font on Windows. Android, iOS and widget tests keep the Material icon.
class SystemIcon extends StatefulWidget {
  const SystemIcon({
    super.key,
    required this.kind,
    required this.fallback,
    required this.color,
    this.size = 18,
  });

  final SystemIconKind kind;
  final IconData fallback;
  final Color color;
  final double size;

  static const MethodChannel channel = MethodChannel('infinit/system_ui');

  @override
  State<SystemIcon> createState() => _SystemIconState();
}

class _SystemIconState extends State<SystemIcon> {
  Uint8List? _bytes;
  bool _requested = false;

  bool get _isLinux => !kIsWeb && defaultTargetPlatform == TargetPlatform.linux;

  bool get _isWindows =>
      !kIsWeb && defaultTargetPlatform == TargetPlatform.windows;

  @override
  void didChangeDependencies() {
    super.didChangeDependencies();
    _load();
  }

  @override
  void didUpdateWidget(SystemIcon oldWidget) {
    super.didUpdateWidget(oldWidget);
    if (oldWidget.kind == widget.kind) return;
    _bytes = null;
    _requested = false;
    _load();
  }

  void _load() {
    if (_requested || !_isLinux) return;
    _requested = true;
    loadSystemIcon(widget.kind).then((bytes) {
      if (!mounted || bytes == null) return;
      setState(() => _bytes = bytes);
    });
  }

  @override
  Widget build(BuildContext context) {
    if (_isWindows) {
      return SizedBox(
        width: widget.size,
        height: widget.size,
        child: Center(
          child: Text(
            String.fromCharCode(widget.kind.windowsGlyph),
            textDirection: TextDirection.ltr,
            style: TextStyle(
              fontFamily: 'Segoe Fluent Icons',
              fontFamilyFallback: const ['Segoe MDL2 Assets'],
              fontSize: widget.size,
              height: 1,
              color: widget.color,
            ),
          ),
        ),
      );
    }
    final bytes = _bytes;
    if (_isLinux && bytes != null) {
      return Image.memory(
        bytes,
        width: widget.size,
        height: widget.size,
        color: widget.color,
        colorBlendMode: BlendMode.srcIn,
        filterQuality: FilterQuality.medium,
        gaplessPlayback: true,
        excludeFromSemantics: true,
      );
    }
    return Icon(widget.fallback, size: widget.size, color: widget.color);
  }
}
