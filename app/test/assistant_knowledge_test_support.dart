import 'dart:convert';
import 'dart:io';

import 'package:flutter/services.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/src/features/assistant/knowledge/knowledge.dart';
import 'package:sqlite3/sqlite3.dart';

const manifestKey = KnowledgeManifest.manifestAssetPath;
const sqliteKey = KnowledgeManifest.sqliteAssetPath;

/// Reads bundled assets from the checkout, with optional in-memory overrides.
class FileAssetBundle extends AssetBundle {
  FileAssetBundle({Map<String, Uint8List>? overrides})
    : _overrides = overrides ?? const {};

  final Map<String, Uint8List> _overrides;
  final Map<String, int> loads = {};

  @override
  Future<ByteData> load(String key) async {
    loads[key] = (loads[key] ?? 0) + 1;
    final bytes = _overrides[key] ?? await File(key).readAsBytes();
    return ByteData.sublistView(bytes);
  }
}

Uint8List manifestBytes([Map<String, Object?> overrides = const {}]) {
  final decoded =
      jsonDecode(File(manifestKey).readAsStringSync()) as Map<String, dynamic>;
  decoded.addAll(overrides);
  return Uint8List.fromList(utf8.encode(jsonEncode(decoded)));
}

Future<Uint8List> syntheticDatabase(Directory dir) async {
  final path = '${dir.path}/synthetic.sqlite';
  final db = sqlite3.open(path);
  try {
    db.execute('CREATE TABLE metadata (key TEXT PRIMARY KEY, value TEXT NOT NULL)');
    db.execute("INSERT INTO metadata VALUES ('schema_version', '1')");
  } finally {
    db.close();
  }
  final bytes = await File(path).readAsBytes();
  await File(path).delete();
  return bytes;
}

Future<Directory> tempDir() async {
  final dir = await Directory.systemTemp.createTemp('infinit_knowledge_test_');
  addTearDown(() async {
    if (await dir.exists()) await dir.delete(recursive: true);
  });
  return dir;
}

class RecordingRanker implements KnowledgeSemanticRanker {
  int calls = 0;
  List<String> seen = const [];

  @override
  String get id => 'recording';

  @override
  bool get enabled => true;

  @override
  Future<List<String>> rerank({
    required String query,
    required List<StoredChunk> candidates,
  }) async {
    calls += 1;
    seen = [for (final chunk in candidates) chunk.chunkId];
    return [...seen.reversed, 'study:invented#999'];
  }
}
