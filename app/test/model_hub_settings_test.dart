import 'package:flutter_test/flutter_test.dart';
import 'package:infinit/app/shell/app_state.dart';
import 'package:infinit/src/features/settings/settings_store.dart';

void main() {
  test('persists the Hugging Face mirror host and token privately', () async {
    final store = MemorySettingsPersistence();
    final first = AppSettings(persistence: store);
    await first.load();
    expect(first.hfHost, 'huggingface.co');
    expect(first.hfToken, isEmpty);

    await first.setHfHost('https://HF-Mirror.com/proxy');
    await first.setHfToken('  hf_secret  ');
    expect(first.hfHost, 'hf-mirror.com');
    expect(first.hfToken, 'hf_secret');

    final second = AppSettings(persistence: store);
    await second.load();
    expect(second.hfHost, 'hf-mirror.com');
    expect(second.hfToken, 'hf_secret');

    await second.setHfHost('   ');
    expect(second.hfHost, 'huggingface.co');
  });

  test(
    'assistant enablement and floating button default on and persist',
    () async {
      final store = MemorySettingsPersistence();
      final first = AppSettings(persistence: store);
      await first.load();
      expect(first.assistantEnabled, isTrue);
      expect(first.assistantFloatingButton, isTrue);
      expect(first.showAssistantFloatingButton, isTrue);

      // Disabling the assistant also hides the quick-access button.
      await first.setAssistantFloatingButton(false);
      expect(first.showAssistantFloatingButton, isFalse);
      await first.setAssistantEnabled(false);
      expect(first.showAssistantFloatingButton, isFalse);

      final second = AppSettings(persistence: store);
      await second.load();
      expect(second.assistantEnabled, isFalse);
      expect(second.assistantFloatingButton, isFalse);
      expect(second.showAssistantFloatingButton, isFalse);

      await second.setAssistantEnabled(true);
      expect(second.showAssistantFloatingButton, isFalse);
      await second.setAssistantFloatingButton(true);
      expect(second.showAssistantFloatingButton, isTrue);
    },
  );
}
