/// Chat-template selection for the local assistant runtime.
///
/// Curated and imported models can carry any chat template in their GGUF
/// metadata.  The per-model profile picks an explicit mode or `auto_from_gguf`,
/// which inspects the embedded template first and falls back to the model
/// architecture.  ChatML is the safe default: the old `<|user|>` /
/// `<|assistant|>` marker protocol is never selected implicitly.
const String kChatTemplateAuto = 'auto_from_gguf';
const String kChatTemplateChatml = 'chatml';
const String kChatTemplateLlama3 = 'llama3';
const String kChatTemplateGemma = 'gemma';

String resolveChatTemplateMode(
  String mode, {
  String ggufChatTemplate = '',
  String architecture = '',
}) {
  final normalized = mode.trim().toLowerCase();
  if (normalized == kChatTemplateChatml ||
      normalized == kChatTemplateLlama3 ||
      normalized == kChatTemplateGemma) {
    return normalized;
  }

  // Unknown or legacy mode names are resolved from the GGUF metadata instead
  // of silently falling back to the marker protocol.
  final template = ggufChatTemplate.toLowerCase();
  if (template.contains('<|im_start|>')) return kChatTemplateChatml;
  if (template.contains('<|start_header_id|>')) return kChatTemplateLlama3;
  if (template.contains('<start_of_turn>')) return kChatTemplateGemma;

  final arch = architecture.toLowerCase();
  if (arch.contains('gemma')) return kChatTemplateGemma;
  if (arch.contains('llama')) return kChatTemplateLlama3;
  if (arch.contains('qwen') ||
      arch.contains('smol') ||
      arch.contains('phi') ||
      arch.contains('nemotron') ||
      arch.contains('minicpm') ||
      arch.contains('deepseek') ||
      arch.contains('mistral')) {
    return kChatTemplateChatml;
  }

  return kChatTemplateChatml;
}
