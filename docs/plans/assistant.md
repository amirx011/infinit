# Offline math-reasoning assistant — plan summary (2026-12-18)

1. Native `assistant/` shared library (C++17, llama.cpp) exposing `libinfinit_llm` C ABI:
   streaming generation, GBNF tool/answer grammar, KV prefix cache, thread-safe cancel;
   independent of `libodecore` and shipped only when `INFINIT_ASSISTANT=1`.
2. Flutter vertical slice under `app/lib/src/features/assistant/`: long-lived worker isolate
   over FFI, `MathOrchestrator` bounded tool loop (max 6 steps), two tools — `calc_eval`
   (`calc_kernel_eval_json`) and `core_solve` (`ode_solve`) — with exact-or-no-closed-form
   policy and native result cards.
3. Model catalog + resumable HTTP Range downloader with streaming SHA-256 gate and RAM guard;
   settings section, page/nav registration, helper entry from ResultView, notebook `env`
   context, all new UI strings in the 6 locale files.
4. Six phases with exit gates: native tests/stripped size, Dart engine tests, orchestrator
   tests with mock engine, downloader tests, layout/widget tests, i18n and full CI.
5. Owner decisions: start only **after M1** closes; fetch pinned llama.cpp `.tar.gz` via
   FetchContent with `URL_HASH SHA256`, with a local cache path (`third_party/llama.cpp`)
   to avoid re-downloading for multi-ABI/offline builds; GGUF model/host/hash TBD later;
   Android ABIs: `arm64-v8a` + `x86_64`. No ADR/implementation until then.
