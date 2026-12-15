// Rapid preference changes must not race. Two writes started back to back have
// to reach storage in the order they were requested, otherwise an older map
// can land last and resurrect a setting the reader already changed.
import 'dart:async';

import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/app/shell/app_state.dart';
import 'package:infinit/src/features/settings/settings_store.dart';

/// The first save blocks until [release] is called; later saves complete at
/// once. Recording the completion order makes an unsynchronised writer fail.
class _OrderedPersistence implements SettingsPersistence {
  final List<Map<String, String>> writes = [];
  final List<int> completed = [];
  final Completer<void> _gate = Completer<void>();
  var _index = 0;

  void release() {
    if (!_gate.isCompleted) _gate.complete();
  }

  @override
  Future<Map<String, String>> load() async => <String, String>{};

  @override
  Future<void> save(Map<String, String> values) async {
    final index = _index++;
    writes.add(Map<String, String>.from(values));
    if (index == 0) await _gate.future;
    completed.add(index);
  }

  @override
  Future<void> setLauncherPalette(String palette) async {}
}

void main() {
  test('rapid writes are serialised and the newest state lands last', () async {
    final persistence = _OrderedPersistence();
    final settings = AppSettings(persistence: persistence);

    final first = settings.setThemeMode(ThemeMode.light);
    final second = settings.setShowGraphs(false);

    // Nothing may reach storage until the microtask that starts the chain; the
    // second write must wait behind the blocked first one.
    await Future<void>.delayed(Duration.zero);
    expect(persistence.writes, hasLength(1));
    expect(persistence.completed, isEmpty);

    persistence.release();
    await first;
    await second;

    expect(persistence.completed, [0, 1]);
    expect(persistence.writes.last['show_graphs'], 'false');
    expect(persistence.writes.last['theme'], 'light');
  });
}
