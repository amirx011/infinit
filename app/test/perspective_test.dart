// The crop is a projective warp. A self-intersecting (bow-tie) corner order
// folds the page through the line at infinity: the old code still produced a
// meaningless image there, and a sample that landed on the pole made
// `double.nan.floor()` throw. The crop now keeps the upright original instead.
// In a 400-quad probe of random corner orders, 302 were folded like this.
import 'dart:math' as math;
import 'dart:typed_data';

import 'package:flutter_test/flutter_test.dart';
import 'package:image/image.dart' as img;
import 'package:infinit/src/features/scanner/processing/perspective.dart';

Uint8List _page() {
  final image = img.Image(width: 240, height: 240);
  img.fill(image, color: img.ColorRgb8(255, 255, 255));
  img.fillRect(
    image,
    x1: 40,
    y1: 40,
    x2: 200,
    y2: 200,
    color: img.ColorRgb8(0, 0, 0),
  );
  return Uint8List.fromList(img.encodePng(image));
}

void main() {
  test('a self-intersecting crop falls back instead of crashing', () async {
    final cropped = await perspectiveCrop(_page(), [
      const math.Point<double>(0.1, 0.1),
      const math.Point<double>(0.9, 0.9),
      const math.Point<double>(0.1, 0.9),
      const math.Point<double>(0.9, 0.1),
    ]);
    expect(cropped.width, 240);
    expect(cropped.height, 240);
    expect(cropped.bytes, isNotEmpty);
  });

  test('a normal crop still warps to the selected quad', () async {
    final cropped = await perspectiveCrop(_page(), [
      const math.Point<double>(0.1, 0.1),
      const math.Point<double>(0.9, 0.1),
      const math.Point<double>(0.9, 0.9),
      const math.Point<double>(0.1, 0.9),
    ]);
    expect(cropped.width, greaterThan(32));
    expect(cropped.height, greaterThan(32));
    expect(cropped.width, lessThan(240));
    expect(cropped.height, lessThan(240));
  });
}
