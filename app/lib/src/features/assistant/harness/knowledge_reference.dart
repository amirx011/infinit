import 'study_library.dart';

/// Prompt-side reference bundle attached to a turn.
///
/// [source] tells the model where the material came from: the app's offline
/// study library or its own general knowledge.  The instruction keeps the
/// answer honest in both cases.
class AssistantReference {
  const AssistantReference._();

  static const studyInstruction =
      'The excerpt below comes from the app\'s bundled offline study library. '
      'Answer in the user\'s language, primarily from this excerpt, and name '
      'the article title when you use it. If the excerpt only covers part of '
      'the question, say what the library covers and then answer the rest from '
      'general knowledge without claiming the library said it. Do not invent '
      'formulas or results that are not in the excerpt.';

  static const ownKnowledgeInstruction =
      'No matching study-library article was found for this question. Answer '
      'in the user\'s language from your own general mathematics knowledge. '
      'Do not claim the app or the study library provided this answer. Be '
      'explicit when you are unsure of a definition or result, and never '
      'invent an exact symbolic or numeric computation; exact computation is '
      'handled by the app\'s core tools.';

  static const generalInstruction =
      'This is a general question outside the app\'s bundled data. Answer in '
      'the user\'s language from your own general knowledge. Do not claim the '
      'app or the study library provided the answer. If the question is about '
      'the current page, the page context above is authoritative. If you are '
      'unsure, say so plainly; do not invent facts or exact computations.';

  static Map<String, dynamic> study(StudyMatch match) => <String, dynamic>{
    'source': 'study_library',
    'article': <String, dynamic>{
      'id': match.article.id,
      'title': match.article.title,
      'section': match.article.section,
    },
    'excerpt': match.excerpt,
    'instruction': studyInstruction,
  };

  static Map<String, dynamic> ownKnowledge({
    required bool libraryMiss,
  }) => <String, dynamic>{
    'source': 'model_knowledge',
    if (libraryMiss) 'library_search': 'no_match',
    'instruction': libraryMiss ? ownKnowledgeInstruction : generalInstruction,
  };
}
