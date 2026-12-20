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

  test('assistant enablement and floating button are opt-in and persisted', () async {
    final store = MemorySettingsPersistence();
    final first = AppSettings(persistence: store);
    await first.load();
    expect(first.assistantEnabled, isFalse);
    expect(first.assistantFloatingButton, isFalse);
    expect(first.showAssistantFloatingButton, isFalse);

    await first.setAssistantFloatingButton(true);
    expect(first.showAssistantFloatingButton, isFalse);
    await first.setAssistantEnabled(true);
    expect(first.showAssistantFloatingButton, isTrue);

    final second = AppSettings(persistence: store);
    await second.load();
    expect(second.assistantEnabled, isTrue);
    expect(second.assistantFloatingButton, isTrue);
    expect(second.showAssistantFloatingButton, isTrue);

    await second.setAssistantEnabled(false);
    expect(second.showAssistantFloatingButton, isFalse);
  });
}
