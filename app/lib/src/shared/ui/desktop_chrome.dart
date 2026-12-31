import 'package:flutter/foundation.dart';
import 'package:flutter/material.dart';
import 'package:flutter/services.dart';

import 'system_icon.dart';

/// Sends the active app palette to the desktop runner so the native window
/// chrome (the GTK header bar on Linux and the DWM caption on Windows) is
/// painted in the app's own colours instead of the desktop theme's. Callers
/// pass the sidebar/gutter tone as [background] so the title bar and the
/// desktop sidebar visually join.
Future<void> syncDesktopChrome({
  required bool dark,
  required Color background,
  required Color foreground,
  required Color muted,
  required Color line,
}) async {
  if (kIsWeb) return;
  final platform = defaultTargetPlatform;
  if (platform != TargetPlatform.linux && platform != TargetPlatform.windows) {
    return;
  }
  try {
    await SystemIcon.channel.invokeMethod<void>('chrome', {
      'dark': dark,
      'background': background.toARGB32(),
      'foreground': foreground.toARGB32(),
      'muted': muted.toARGB32(),
      'line': line.toARGB32(),
    });
  } on MissingPluginException {
    // Runners without the channel keep their own window theme.
  } on PlatformException {
    // Older runners without the chrome method keep their own window theme.
  }
}

/// Keeps the native window chrome in sync with [dark] and the app palette.
///
/// The values come from the same resolver as the Material theme, not from
/// `Theme.of`, so a theme animation does not send intermediate colours.
class DesktopChromeSync extends StatefulWidget {
  const DesktopChromeSync({
    super.key,
    required this.dark,
    required this.background,
    required this.foreground,
    required this.muted,
    required this.line,
    required this.child,
  });

  final bool dark;
  final Color background;
  final Color foreground;
  final Color muted;
  final Color line;
  final Widget child;

  @override
  State<DesktopChromeSync> createState() => _DesktopChromeSyncState();
}

class _DesktopChromeSyncState extends State<DesktopChromeSync> {
  (bool, int, int, int, int)? _sent;

  void _sync() {
    final key = (
      widget.dark,
      widget.background.toARGB32(),
      widget.foreground.toARGB32(),
      widget.muted.toARGB32(),
      widget.line.toARGB32(),
    );
    if (key == _sent) return;
    _sent = key;
    syncDesktopChrome(
      dark: widget.dark,
      background: widget.background,
      foreground: widget.foreground,
      muted: widget.muted,
      line: widget.line,
    );
  }

  @override
  void initState() {
    super.initState();
    _sync();
  }

  @override
  void didUpdateWidget(DesktopChromeSync oldWidget) {
    super.didUpdateWidget(oldWidget);
    _sync();
  }

  @override
  Widget build(BuildContext context) => widget.child;
}
