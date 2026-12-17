// Shared save plumbing for notebook and single-cell exports.
//
// file_selector has no save dialog on Android, so the bytes are staged in the
// app's exports directory and handed to the main activity's MediaStore helper.
// Desktop platforms use the native save dialog directly.
import 'dart:io';

import 'package:file_selector/file_selector.dart';
import 'package:flutter/services.dart';

const MethodChannel _exportChannel = MethodChannel('ir.infinit/settings');

const XTypeGroup kMarkdownExportType = XTypeGroup(
  label: 'Markdown',
  extensions: ['md', 'markdown'],
);

const XTypeGroup kJsonExportType = XTypeGroup(
  label: 'JSON',
  extensions: ['json'],
);

const XTypeGroup kTextExportType = XTypeGroup(
  label: 'Text',
  extensions: ['txt'],
);

/// Writes export bytes to a chosen path on desktop and to the device's
/// Downloads folder on Android, where file_selector has no save dialog.
/// Returns the visible location, or null when the user cancels.
Future<String?> saveNotebookExportFile({
  required String fileName,
  required String mimeType,
  required Uint8List bytes,
  required XTypeGroup typeGroup,
}) async {
  if (Platform.isAndroid) {
    final directory = await _exportChannel.invokeMethod<String>('files_dir');
    if (directory == null || directory.isEmpty) {
      throw StateError('files_dir is unavailable');
    }
    final staging = Directory('$directory/exports');
    await staging.create(recursive: true);
    final temp = File('${staging.path}/$fileName');
    await temp.writeAsBytes(bytes, flush: true);
    try {
      final saved = await _exportChannel.invokeMethod<String>('save_export', {
        'path': temp.path,
        'name': fileName,
        'mime': mimeType,
      });
      if (saved == null || saved.isEmpty) {
        throw StateError('save_export failed');
      }
      return saved;
    } finally {
      try {
        if (await temp.exists()) await temp.delete();
      } catch (_) {}
    }
  }
  final location = await getSaveLocation(
    suggestedName: fileName,
    acceptedTypeGroups: [typeGroup],
  );
  if (location == null) return null;
  final file = XFile.fromData(bytes, mimeType: mimeType, name: fileName);
  await file.saveTo(location.path);
  return location.path;
}
