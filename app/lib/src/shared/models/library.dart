/// One solved problem kept in the local library.
///
/// The library is deliberately small and text-only: the page that produced the
/// answer, the input the reader typed, the answer as the engine printed it, and
/// the raw field values so the workbench can be reopened with the same input.
/// Nothing is uploaded and nothing is shared between devices.
class LibraryEntry {
  const LibraryEntry({
    required this.page,
    required this.input,
    required this.answer,
    required this.at,
    this.fields = const {},
  });

  /// Navigation index of the workbench that produced the answer.
  final int page;

  /// The expression shown to the reader (the primary input field).
  final String input;

  /// The answer as plain text; empty when the engine refused the problem.
  final String answer;

  /// Milliseconds since the epoch, used to order the list.
  final int at;

  /// Every text field of the workbench, so "open again" restores the problem.
  final Map<String, String> fields;

  /// Identity of a problem inside one workbench: the same input replaces the
  /// older entry instead of filling the history with duplicates.
  String get key => '$page\u0000$input';

  LibraryEntry copyWith({int? at}) => LibraryEntry(
    page: page,
    input: input,
    answer: answer,
    at: at ?? this.at,
    fields: fields,
  );

  Map<String, dynamic> toJson() => {
    'page': page,
    'input': input,
    'answer': answer,
    'at': at,
    if (fields.isNotEmpty) 'fields': fields,
  };

  /// Returns null for a damaged row instead of failing the whole library: a
  /// settings file written by an older build must never block the app.
  static LibraryEntry? fromJson(Object? raw) {
    if (raw is! Map) return null;
    final page = raw['page'];
    final input = raw['input'];
    if (page is! num || input is! String || input.isEmpty) return null;
    final fields = <String, String>{};
    final rawFields = raw['fields'];
    if (rawFields is Map) {
      for (final entry in rawFields.entries) {
        fields[entry.key.toString()] = entry.value.toString();
      }
    }
    final rawAt = raw['at'];
    return LibraryEntry(
      page: page.toInt(),
      input: input,
      answer: raw['answer']?.toString() ?? '',
      at: rawAt is num ? rawAt.toInt() : 0,
      fields: fields,
    );
  }
}
