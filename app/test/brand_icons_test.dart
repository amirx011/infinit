// The Android adaptive launcher layers are static PNGs in res/. The foreground
// must stay on the brand accent and the monochrome layer must stay white; the
// build_brand source kit once overwrote both with dark ink, which made the
// icon fade into the black adaptive background on API 26+ launchers.
import 'dart:io';
import 'dart:typed_data';
import 'dart:ui' as ui;

import 'package:flutter_test/flutter_test.dart';

const _densities = ['mdpi', 'hdpi', 'xhdpi', 'xxhdpi', 'xxxhdpi'];
const _accent = 0x4F8DF7;

Future<ui.Image> _readPng(String path) async {
  final codec = await ui.instantiateImageCodec(File(path).readAsBytesSync());
  final frame = await codec.getNextFrame();
  codec.dispose();
  return frame.image;
}

Future<Uint8List> _rgba(ui.Image image) async {
  final data = await image.toByteData(format: ui.ImageByteFormat.rawRgba);
  image.dispose();
  return data!.buffer.asUint8List();
}

String _res(String density, String name) =>
    'android/app/src/main/res/drawable-$density/$name.png';

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();

  test('adaptive foreground keeps the brand accent at every density', () async {
    for (final density in _densities) {
      final path = _res(density, 'ic_launcher_foreground');
      final rgba = await _rgba(await _readPng(path));
      final counts = <int, int>{};
      var opaque = 0;
      for (var i = 0; i < rgba.length; i += 4) {
        if (rgba[i + 3] != 255) continue;
        opaque++;
        final key = (rgba[i] << 16) | (rgba[i + 1] << 8) | rgba[i + 2];
        counts[key] = (counts[key] ?? 0) + 1;
      }
      expect(opaque, greaterThan(0), reason: path);
      final dominant = counts.entries.reduce(
        (a, b) => a.value >= b.value ? a : b,
      );
      expect(
        dominant.key,
        _accent,
        reason:
            '$path paints #${dominant.key.toRadixString(16).padLeft(6, '0')}',
      );
      expect(counts[_accent]!, greaterThan(opaque * 2 ~/ 5), reason: path);
    }
  });

  test('adaptive monochrome layer stays pure white at every density', () async {
    for (final density in _densities) {
      final path = _res(density, 'ic_launcher_monochrome');
      final rgba = await _rgba(await _readPng(path));
      var opaque = 0;
      for (var i = 0; i < rgba.length; i += 4) {
        if (rgba[i + 3] != 255) continue;
        opaque++;
        expect(
          (rgba[i] << 16) | (rgba[i + 1] << 8) | rgba[i + 2],
          0xFFFFFF,
          reason: path,
        );
      }
      expect(opaque, greaterThan(0), reason: path);
    }
  });
}
