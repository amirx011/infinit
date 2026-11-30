import 'dart:io';

import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/app_version.dart';

/// The generated file must match the package that is actually built.
void main() {
  test('app_version.dart matches app/pubspec.yaml', () {
    final pubspec = File('pubspec.yaml').readAsStringSync();
    final match = RegExp(
      r'^version:\s*(\d+\.\d+\.\d+)\+(\d+)\s*$',
      multiLine: true,
    ).firstMatch(pubspec);
    expect(match, isNotNull, reason: 'pubspec has no version line');
    expect(kAppVersion, match!.group(1));
    expect(kAppBuildNumber, int.parse(match.group(2)!));
  });
}
