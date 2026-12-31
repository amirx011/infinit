part of 'scan_flow.dart';

/// Where the scan came from. Only "Type" never reaches the review screen: it
/// closes the sheet so the caller can focus its own field.
enum ScanSource { camera, gallery, paste, ink, type }

class ScanOutcome {
  const ScanOutcome({
    this.result,
    required this.image,
    required this.text,
    this.retake = false,
    this.manual = false,
  });

  /// Null when the user typed the expression because recognition failed; the
  /// caller only needs `text` in that case.
  final ScanResult? result;

  /// The image the recognizer actually saw, kept for the symbol overlay.
  final Uint8List image;

  /// The confirmed expression: the matrix form for a matrix reading, the
  /// parser syntax otherwise, or whatever the user typed in the editor.
  final String text;

  /// The user asked to retake instead of confirming; the caller reopens the
  /// same source without leaving the scan flow.
  final bool retake;

  /// The text came from the manual editor, not from a recognised reading.
  final bool manual;
}

const _imageTypes = XTypeGroup(
  label: 'images',
  extensions: [
    'png',
    'jpg',
    'jpeg',
    'webp',
    'bmp',
    'gif',
    'tif',
    'tiff',
    // iPhone and some Android cameras hand over HEIC; the platform codec
    // decodes it in normalizeForScanner, so the picker may offer it.
    'heic',
    'heif',
  ],
);

/// Opens the source sheet and, when the user picks a picture or the board,
/// runs the review flow. Returns null on cancel and when the user chooses to
/// type instead.
Future<ScanOutcome?> scanExpression(
  BuildContext context, {
  L10n? l10n,
  ScanSource? source,
  Uint8List? initialBytes,
}) async {
  final text = l10n ?? L10n(Localizations.localeOf(context));
  final android = defaultTargetPlatform == TargetPlatform.android;
  // The in-app camera is Android-only. A caller that asks for it elsewhere
  // falls back to the source sheet so desktop users still reach gallery,
  // paste, handwriting and typing.
  final requested = source == ScanSource.camera && !android ? null : source;

  // A desktop drop already has its image, so it skips the source sheet. A
  // retake asks for another file the same way the gallery does.
  if (initialBytes != null && initialBytes.isNotEmpty) {
    var bytes = initialBytes;
    while (true) {
      if (!context.mounted) return null;
      final outcome = await Navigator.of(context).push<ScanOutcome>(
        MaterialPageRoute(
          builder: (_) => ScanFlowPage(l10n: text, bytes: bytes),
        ),
      );
      if (outcome == null || !outcome.retake) return outcome;
      if (!context.mounted) return null;
      final acquired = await _acquire(context, ScanSource.gallery, text);
      if (acquired == null || acquired.bytes.isEmpty) return null;
      bytes = acquired.bytes;
    }
  }

  // A caller that already knows the source (the home screen's camera and pen
  // buttons) skips the chooser; the field button still shows it.
  final picked =
      requested ??
      await showModalBottomSheet<ScanSource>(
        context: context,
        showDragHandle: true,
        isScrollControlled: true,
        builder: (context) => _SourceSheet(l10n: text),
      );
  if (picked == null || picked == ScanSource.type) return null;

  // The Android camera owns its whole path: shutter, recognition, confirmation
  // card. Only a confirmed reading leaves the page, so the field never receives
  // something the user has not seen.
  if (picked == ScanSource.camera) {
    if (!context.mounted) return null;
    return Navigator.of(context).push<ScanOutcome>(
      MaterialPageRoute(builder: (_) => CameraScanPage(l10n: text)),
    );
  }

  while (true) {
    if (!context.mounted) return null;
    final acquired = await _acquire(context, picked, text);
    if (acquired == null || acquired.bytes.isEmpty) return null;
    if (!context.mounted) return null;
    final outcome = await Navigator.of(context).push<ScanOutcome>(
      MaterialPageRoute(
        builder: (_) => ScanFlowPage(
          l10n: text,
          bytes: acquired.bytes,
          allowCrop: picked != ScanSource.ink,
          initialReading: acquired.reading,
          ink: acquired.ink,
        ),
      ),
    );
    if (outcome == null || !outcome.retake) return outcome;
    // Retake keeps the user in the flow and returns to the same source.
  }
}

/// One capture for the chosen source: a gallery picker or the handwriting
/// board. The camera is handled above.
Future<({Uint8List bytes, ScanResult? reading, Map<String, dynamic>? ink})?>
_acquire(BuildContext context, ScanSource source, L10n text) async {
  switch (source) {
    case ScanSource.camera:
      return null;
    case ScanSource.gallery:
      final file = await openFile(acceptedTypeGroups: const [_imageTypes]);
      if (file == null) return null;
      try {
        return (bytes: await file.readAsBytes(), reading: null, ink: null);
      } catch (_) {
        if (!context.mounted) return null;
        await showDialog<void>(
          context: context,
          builder: (context) => AlertDialog(
            title: Text(text.t(I18nKeys.scan_result_failed)),
            content: Text(text.t(I18nKeys.scan_error_image)),
            actions: [
              TextButton(
                onPressed: () => Navigator.of(context).pop(),
                child: Text(text.t(I18nKeys.ui_close)),
              ),
            ],
          ),
        );
        return null;
      }
    case ScanSource.paste:
      final import = DesktopImageImport();
      final path = await import.clipboardPath();
      if (path == null) {
        if (!context.mounted) return null;
        ScaffoldMessenger.of(context)
            .showSnackBar(SnackBar(content: Text(text.t(I18nKeys.scan_import_empty))));
        return null;
      }
      final image = await import.readPath(path, temporary: true);
      if (image == null) {
        if (!context.mounted) return null;
        ScaffoldMessenger.of(context)
            .showSnackBar(SnackBar(content: Text(text.t(I18nKeys.scan_error_image))));
        return null;
      }
      return (bytes: image.bytes, reading: null, ink: null);
    case ScanSource.ink:
      final capture = await Navigator.of(context).push<BoardCapture>(
        MaterialPageRoute(builder: (_) => HandwritingBoardPage(l10n: text)),
      );
      if (capture == null) return null;
      return (bytes: capture.bytes, reading: capture.reading, ink: capture.ink);
    case ScanSource.type:
      return null;
  }
}

class _SourceSheet extends StatelessWidget {
  const _SourceSheet({required this.l10n});

  final L10n l10n;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    final desktop = DesktopImageImport.isDesktop;
    final android = defaultTargetPlatform == TargetPlatform.android;
    final options = <(ScanSource, IconData, String)>[
      if (android)
        (
          ScanSource.camera,
          Icons.photo_camera_outlined,
          l10n.t(I18nKeys.scan_source_camera),
        ),
      (
        ScanSource.gallery,
        Icons.photo_library_outlined,
        l10n.t(I18nKeys.scan_source_gallery),
      ),
      if (desktop)
        (
          ScanSource.paste,
          Icons.content_paste_rounded,
          l10n.t(I18nKeys.scan_source_paste),
        ),
      (ScanSource.ink, Icons.draw_outlined, l10n.t(I18nKeys.scan_source_handwrite)),
      (ScanSource.type, Icons.keyboard_outlined, l10n.t(I18nKeys.scan_source_type)),
    ];
    // The sheet lists up to five sources on Android (four on desktop); at 200%
    // text on a small phone they are taller than the screen, so the list scrolls
    // instead of clipping the last option below the edge.
    final content = SafeArea(
      child: SingleChildScrollView(
        padding: const EdgeInsets.fromLTRB(20, 4, 20, 20),
        child: Column(
          mainAxisSize: MainAxisSize.min,
          crossAxisAlignment: CrossAxisAlignment.stretch,
          children: [
            Text(
              l10n.t(I18nKeys.scan_entry_title),
              style: Theme.of(context).textTheme.titleMedium,
              textAlign: TextAlign.center,
            ),
            const SizedBox(height: 4),
            Text(
              l10n.t(I18nKeys.scan_entry_hint),
              style: Theme.of(context).textTheme.bodySmall
                  ?.copyWith(color: c.muted),
              textAlign: TextAlign.center,
            ),
            if (desktop) ...[
              const SizedBox(height: 6),
              Text(
                l10n.t(I18nKeys.scan_import_drop_hint),
                style: Theme.of(context).textTheme.bodySmall
                    ?.copyWith(color: c.muted),
                textAlign: TextAlign.center,
              ),
            ],
            const SizedBox(height: 16),
            Wrap(
              spacing: 10,
              runSpacing: 10,
              alignment: WrapAlignment.center,
              children: [
                for (final (source, icon, label) in options)
                  SizedBox(
                    width: 150,
                    child: _SourceButton(
                      icon: icon,
                      label: label,
                      onTap: () => Navigator.of(context).pop(source),
                    ),
                  ),
              ],
            ),
          ],
        ),
      ),
    );
    if (!desktop) return content;
    return CallbackShortcuts(
      bindings: {
        const SingleActivator(LogicalKeyboardKey.keyV, control: true): () =>
            Navigator.of(context).pop(ScanSource.paste),
        const SingleActivator(LogicalKeyboardKey.keyV, meta: true): () =>
            Navigator.of(context).pop(ScanSource.paste),
      },
      child: Focus(autofocus: true, child: content),
    );
  }
}

class _SourceButton extends StatelessWidget {
  const _SourceButton({
    required this.icon,
    required this.label,
    required this.onTap,
  });

  final IconData icon;
  final String label;
  final VoidCallback onTap;

  @override
  Widget build(BuildContext context) {
    final c = context.colors;
    return InkWell(
      borderRadius: BorderRadius.circular(16),
      onTap: onTap,
      child: Container(
        padding: const EdgeInsets.symmetric(horizontal: 12, vertical: 18),
        decoration: BoxDecoration(
          color: c.cardAlt,
          borderRadius: BorderRadius.circular(16),
          border: Border.all(color: c.line),
        ),
        child: Column(
          mainAxisSize: MainAxisSize.min,
          children: [
            Icon(icon, size: 26, color: c.accent),
            const SizedBox(height: 8),
            Text(
              label,
              textAlign: TextAlign.center,
              style: Theme.of(context).textTheme.bodyMedium,
            ),
          ],
        ),
      ),
    );
  }
}
