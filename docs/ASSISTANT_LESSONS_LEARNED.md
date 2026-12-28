# Assistant Lessons Learned

High-value constraints, bugs and guardrails discovered while building the
assistant harness, model hub and global assistant. Each entry follows
Problem → Root Cause → Fix / Guardrail.

## 1. Greetings paid for the full tool loop

- **Problem:** `"hi"`, `"سلام"` and `"thanks"` could enter the constrained
  tool-calling loop, probing the core or stalling on slow CPUs.
- **Root Cause:** Every turn went straight to `MathOrchestrator` with tool
  calling enabled; nothing classified the message before generation.
- **Fix / Guardrail:** `AssistantIntentRouter` in
  `app/lib/src/features/assistant/harness/intent_router.dart` routes before
  generation. `fastChat` disables tools and thinking, `contextualExplain`
  disables tools unless an imperative recompute request is present, and
  `mathAgent` enables both. Keep the router unit tests in
  `app/test/assistant_router_budget_test.dart` green for EN and FA inputs.

## 2. Mathematical vocabulary inside an explanation question

- **Problem:** `"Why was the integrating factor used?"` carries the words
  "integrating factor" but is a question about the supplied steps, not a
  request to recompute.
- **Root Cause:** Treating any math keyword as `mathAgent` sent explanatory
  questions into the tool lane.
- **Fix / Guardrail:** When context is present and the message is an
  explanation question, route to `contextualExplain` unless an imperative
  compute verb (`integrate`, `solve`, `حساب کن`, ...) matches `_directCompute`.
  Seeded ResultView explanations pass `explicitCompute: true` to force the
  exact compute lane.

## 3. Qwen3 thinking blocks can stall a CPU or leak into the answer

- **Problem:** Hybrid models may stream an internal reasoning block (delimited
  by think tags) even after `/no_think`; long reasoning blocks stall small
  devices and must never be shown as the final answer.
- **Root Cause:** Raw tokens were streamed straight to the UI, and tag
  boundaries can be split across arbitrary token chunks.
- **Fix / Guardrail:** `ThinkingBudgetFilter` in
  `thinking_budget.dart` buffers partial tag prefixes, counts streamed
  reasoning chunks, hides the reasoning block and cuts off at
  `maxThinkTokens`. The orchestrator then cancels generation and runs a single
  answer phase with `ThinkingBudgetFilter.closePromptDelta`
  (`\n\u003c/think\u003e\n`) and a `stripReopenedThink` filter that swallows
  accidental re-opened think tags. Reasoning chunks surface separately through
  `ThoughtDeltaEvent` and the collapsed accordion, never as visible answer
  tokens. Use `\u003c` / `\u003e` escapes for full tag literals in Dart
  source.

## 4. Prompt prefix growth destroys the native KV cache

- **Problem:** Dumping the full tool catalogue, notebook environment or app
  metadata into every turn slowed `fastChat` and invalidated the cached system
  prefix when switching lanes.
- **Root Cause:** One large static prompt instead of a stable prefix plus
  per-lane additions.
- **Fix / Guardrail:** `ContextPacker` keeps the base prefix small (< 180
  tokens) and appends tool schemas only for `mathAgent`; notebook environment
  only in `mathAgent`; active ResultView/page context only outside
  `fastChat`. `AssistantPage` merges the seed and `contextProvider` context
  under `[workbench_context]`.

## 5. Untrusted or malformed tool arguments reached FFI

- **Problem:** A model could emit a non-math string to `calc_eval`, an
  unknown tool, or repeat the same call forever.
- **Root Cause:** Tool execution trusted the model output and had only a step
  count.
- **Fix / Guardrail:** `ToolGatekeeper` runs before the dispatcher: strict
  whitelist (`calc_eval`, `core_solve`), non-empty math-expression check
  before FFI, `core_solve` workbench/payload validation, canonical
  `(tool, args)` signature loop breaker and a hard cap of 3 calls per turn.
  The gatekeeper resets at the start of every `mathAgent` turn.

## 6. Worker isolate crash left requests hanging and stale context usable

- **Problem:** `FfiLlmEngine` ignored isolate `onError` / `onExit` messages
  (a two-element `List` and `null`, not a `Map`), so a dead worker left pending
  futures and active token streams hanging. A failed `loadModel` also kept
  `_loaded` / `_ctxAddress` from the previous model.
- **Root Cause:** The receive-port listener returned on any non-map message
  without resetting worker state; `loadModel` only updated success fields.
- **Fix / Guardrail:** Treat non-map worker messages as worker exit, complete
  and fail pending requests/streams, clear `_toWorker` / `_isolate` / loaded
  address so the next call respawns the worker. Clear `_loaded` and
  `_ctxAddress` before sending `load`, and wait for a `shutdown_done` ack
  (bounded timeout) before killing the isolate so `infinit_llm_destroy` frees
  the native context.

## 7. Cancelled downloads could finish and install

- **Problem:** `cancelDownload(id)` forces the `HttpClient` closed, but the
  response stream can end cleanly instead of throwing; the downloader then
  continued to flush, verify and rename the file after the UI had already
  reported cancellation.
- **Root Cause:** Cancellation was only checked inside the `await for` body
  while receiving chunks, not during finalization; the 416 "already complete"
  branch also bypassed cancellation.
- **Fix / Guardrail:** Check `cancelled()` again before the 416 verify branch
  and after closing the sink and hash input; throw
  `ModelDownloadException.cancelled` while keeping `.part` for resume. The
  regression test is `cancel stops an in-flight download and keeps the partial
  file` in `assistant_model_manager_test.dart`.

## 8. Native JSON parsing read past the string terminator

- **Problem:** `parse_json_string_array` in `assistant/src/infinit_llm.cpp`
  consumed hex digits for `\uXXXX` escapes without checking for the terminating
  NUL, and could read past a truncated escape or surrogate pair.
- **Root Cause:** The parser assumed every escape was four characters long.
- **Fix / Guardrail:** Check `*p == '\0'` before each hex digit in both the
  main escape and surrogate-pair paths. Keep the C ABI free of exceptions and
  fixed-width integer types; C strings must be defensively parsed.

## 9. Cancellation races around native step calls

- **Problem:** `infinit_llm_cancel` is documented as thread-safe so the Flutter
  isolate can flip `std::atomic<bool> cancelled` while the worker isolate is
  inside `llama_decode` / sampler step.
- **Root Cause:** The worker runs generation synchronously, so a normal command
  message could not interrupt it.
- **Fix / Guardrail:** Keep cancellation as an atomic flag checked in the abort
  callback and after sampling; never destroy the native context from another
  thread while a step could run. Main-isolate `cancel()` must only call the
  cancel symbol, never free the context.

## 10. Shell-level global assistant changed every-page goldens

- **Problem:** Adding `GlobalAssistantHost` in `main.dart` changed the golden
  screenshots of home, settings and workbench pages.
- **Root Cause:** The global assistant FAB is intentionally present on every
  page except the assistant page; goldens captured the previous shell.
- **Fix / Guardrail:** Update the affected `app/test/goldens/matrix/*.png`
  baselines when changing shell-level overlays, and keep `GlobalAssistantHost`
  above `SolveStatusBar` in the body stack so the bar remains accessible.
  `InfinitApp` accepts `assistantStorage` so widget tests do not depend on
  models installed on the developer machine.

## 11. Model list ordering must be curated, not arrival order

- **Problem:** The catalogue and Hugging Face file picker listed models in
  arbitrary / alphabetical order instead of best → worst.
- **Root Cause:** Ranking lived nowhere in the model metadata, and HF files
  were sorted by path.
- **Fix / Guardrail:** `quality_rank` (1..21) is curated in
  `model_catalog.json` and mirrored in `kModelCatalog`; both are sorted and
  `sortModelsByQuality` keeps parser output ordered. HF files are sorted by
  quantization precision then size. `check_model_catalog.sh` and
  `nonmath_scanner_assistant_navigation_test.dart` guard the order.

## 12. i18n guard rejects non-ASCII Persian in Dart source

- **Problem:** Adding Persian router keywords or glossary aliases directly as
  UTF-8 in Dart files tripped the i18n leak guard and risked treating source
  copy as UI text.
- **Root Cause:** User-facing Persian lives in `app/assets/i18n/*.json`, and
  the guard scans every Dart file under `app/lib/`, including comments and
  regex literals. Input-vocabulary data is not UI copy.
- **Fix / Guardrail:** Keep Persian/English stopwords and concept aliases in
  `app/assets/assistant/study_i18n_terms.json` and load them once with
  `StudyConcepts.load()` before routing/search. Write Persian regex parts with
  `\uXXXX` escapes, keep new user strings in all six locale files with
  identical keys/placeholders, and run `scripts/audit/check_i18n.sh` after any
  router or i18n change.

## 13. Prompt evaluation beyond llama.cpp `n_batch` and KV prefix loss

- **Problem:** Long prompts could fail or partially write KV positions, and a
  hybrid/recurrent model could keep stale state after an incomplete
  `llama_memory_seq_rm`, corrupting every later turn.
- **Root Cause:** `eval_tokens` submitted the whole token list in one
  `llama_process` call regardless of `n_batch`, and session reset ignored a
  failed trim.
- **Fix / Guardrail:** `eval_tokens` in `assistant/src/infinit_llm.cpp` chunks
  by `n_batch` with explicit positions and sets output logits only on the
  final token of the final chunk. The context stores `prefix_tokens`; when
  `llama_memory_seq_rm` fails, session reset clears memory, resets `n_past`,
  and replays the stored prefix. `test_infinit_llm` covers >512-token chunked
  evaluation, the forced fallback path and sampler initialization when
  `INFINIT_LLM_TEST_MODEL` points at a real GGUF.

## 14. Do not silently fall back to the legacy marker protocol

- **Problem:** Unknown chat templates fell back to `<|user|>` / `<|assistant|>`
  markers, and a failed `inspectGguf` native call was swallowed as a bare
  `library_unavailable` error.
- **Root Cause:** `kChatTemplateLegacy` was a catch-all default, and
  `gguf_inspector.dart` caught every exception without surfacing the cause.
- **Fix / Guardrail:** `resolveChatTemplateMode` now resolves from GGUF
  metadata/architecture and defaults to ChatML; `AssistantPrompt` defaults to
  `kChatTemplateChatml`. `gguf_inspector.dart` includes the exception detail in
  the returned error while keeping the stable prefix.

## 15. Clearing or deleting the active model leaked native RAM

- **Problem:** Selecting "no model" or deleting the active model's file moved
  the controller to `unloaded`/`error` but left the old
  `infinit_llm_ctx_t*` and its weights resident in memory.
- **Root Cause:** `AssistantEngineController._loadActiveModelInternal`
  returned early for a null or missing selection before calling
  `engine.unloadModel()`.
- **Fix / Guardrail:** Every missing-selection branch calls `_releaseEngine()`
  (cancel + unload) before updating state, and `unloadModel()` shares that
  helper. `app/test/assistant_engine_test.dart` covers both the deleted-file
  and cleared-selection reload paths.

## 16. Conceptual math answers must be grounded or honest about the source

- **Problem:** Definitional questions such as "دترمینان چیه" had no data
  source, could fall into the exact-core tool loop, or risked inventing an app
  citation when the study library did not cover the topic.
- **Root Cause:** The router only knew app-context, math and fast-chat lanes;
  the study library was only a WebView page, and general questions were routed
  to fast chat with no own-knowledge instruction.
- **Fix / Guardrail:** `StudyLibrary` fetches the hosted GitHub Pages page,
  parses `window.STUDY_DATA` and indexes 65 articles; `StudyMatch.excerpt`
  keeps TeX annotations and clips the grounded excerpt. `AssistantHarness`
  retrieves deterministically for `studyExplain`, attaches a `study_library`
  `[reference]` or turns a miss into `ownKnowledge` with a `model_knowledge`
  instruction that forbids claiming the library. General questions take the
  `ownKnowledge` lane with tools off. `study_library_test.dart` and the
  harness tests cover hits, TeX extraction, scoring, and misses.

## 17. Page-visible result must reach the global assistant without rebuild loops

- **Problem:** The assistant received page titles and notebook env but not the
  visible `ResultView` problem/answer/steps or the active curriculum article,
  so "explain this result" lacked the content it referred to.
- **Root Cause:** Shared widgets had no page-reading channel to the shell, and
  the shell's context provider only knew route metadata and field values.
- **Fix / Guardrail:** `AssistantPageReadingScope` wraps the shell and
  `ResultView.build` reports a filtered snapshot (no `setState`, no change
  notifier) into `AssistantPageReading`; navigation clears it. The shell merges
  `visible_result`, curriculum `article` details and the last 12 notebook
  cells into `[workbench_context]`, and the router only selects
  `contextualExplain` for explicit page/result questions, never passive
  metadata. `assistant_page_test.dart` checks publishing and clearing.

## 18. Navigator-pushed routes sit outside the shell's assistant host

- **Problem:** The study browser and module directory opened via
  `Navigator.push` had no floating assistant, even though the shell wrapped
  its body stack with `GlobalAssistantHost`.
- **Root Cause:** A pushed `MaterialPageRoute` builds above the shell's
  `GlobalAssistantHost`, not inside its stack.
- **Fix / Guardrail:** Wrap every pushed route with `_withAssistantHost` in
  `main.dart` (sharing `_assistantController`, storage and settings callbacks)
  and supply that page's `contextProvider`. Keep the shell's
  `AssistantPageReadingScope` around the stack so shared result widgets can
  publish live readings.

## 19. Offline docs index: asset copy, FTS5 query safety and citation identity

- **Problem:** Phase 3 needed an offline citation-grounded docs index on
  Android/Linux without opening APK assets through SQLite C, without math or
  hostile input causing `fts5 syntax error`/SQL injection, and without letting
  a model invent citation fields.
- **Root Cause:** SQLite cannot open Android assets directly; raw user text
  passed to FTS5 `MATCH` is a query language (operators, quotes, colons); and
  BM25 rows carry display metadata that must not be reconstructed upstream.
- **Fix / Guardrail:** `scripts/common/build_knowledge_index.py` deterministically
  extracts the four-section `INFINIT_USAGE` guide into an external-content FTS5
  database and manifest (`assistant_docs.sqlite`, `knowledge_manifest.json`);
  study articles are hosted on GitHub Pages and are never bundled.
  `check_knowledge_index.sh` verifies schema, counts, hashes, rows and source
  rebuild (logical content digest, because SQLite bytes can differ by version).
  At runtime
  `SqliteFtsStore` verifies the asset SHA-256 before staging a copy to the app
  files dir (Android `ir.infinit/settings` `files_dir`), stamps
  `v<schema>:<sha256>` and opens `OpenMode.readOnly`; it reloads only when the
  copy/stamp is missing or the manifest hash/version changes.
  `KnowledgeQuerySanitizer` tokenizes letters only, quotes every term and builds
  explicit operators (`AND`/`OR`/`NOT`; `NEAR` maps to `AND`; terms default to
  `OR`), never forwarding raw punctuation or SQL. `CitationIntegrity` accepts a
  citation only when `chunk_id`, `document_id`, `title`, `section` and
  `source_uri` match the stored row verbatim, and the semantic reranker is an
  abstract disabled-by-default hook that may only reorder existing FTS hits.
  `app/test/assistant_knowledge_retrieval_test.dart` guards all of this.

## 20. No-model state must not block history or the composer

- **Problem:** With no model installed or loaded, the assistant panel replaced
  its whole body with a load/install card, so persisted history and the
  composer disappeared even though the exact Core + Docs lane still works.
- **Root Cause:** `AssistantPage._body` returned an early blocking card for
  `unloaded`/missing-model states instead of rendering the normal header,
  message list and composer with a compact status banner.
- **Fix / Guardrail:** `_body` always renders the header, history and composer;
  `_offlineBanner` shows `assistant-unloaded-banner` or
  `assistant-load-card` with Model Manager/load actions and the localized
  `assistant.offline_core_docs_note`. Sending without a model returns
  `PARTIAL` with the verified core result, citations and `MODEL_UNAVAILABLE`;
  reopening restores history from `assistant_state.sqlite`.
  `assistant_page_test.dart` and `assistant_offline_e2e_test.dart` cover both
  states and the reopen/send flows.

## 21. Context overflow is a distinct runtime failure

- **Problem:** A too-small `n_ctx` surfaced as `MODEL_UNAVAILABLE` and a
  duplicate warning, hiding the real cause from the reader.
- **Root Cause:** The FFI status `6` (`INFINIT_LLM_ERR_CTX_FULL`) fell through
  generic status handling and provider/orchestrator error mapping only knew
  model-unavailable errors.
- **Fix / Guardrail:** `_statusError` in `ffi_llm_engine.dart` maps status `6`
  to `LlmException.contextFull` (including the current `n_ctx` hint) and
  status `3` to `notLoaded`; `_mapRuntimeError` keeps load failures as
  `MODEL_UNAVAILABLE` but maps context overflow to
  `ModelProviderException('CONTEXT_FULL', ...)`. The orchestrator,
  `ErrorRecovery`, chat controller and message tile carry `CONTEXT_FULL`
  through to `assistant.err.context_full` with the verified core fallback and
  no duplicate warning. `assistant_providers_test.dart`,
  `assistant_request_orchestrator_test.dart` and
  `assistant_offline_e2e_test.dart` guard the split.

## 22. Offline release packaging for the assistant runtime

- **Problem:** Linux bundles did not ship `libinfinit_llm.so` or its
  dependencies with a resolvable `$ORIGIN` rpath, and the Linux/Android build
  scripts could silently retry `pub get` online during an offline build.
- **Root Cause:** `infinit_llm` lacked a DT_RPATH setup matching `libodecore`,
  `build_linux.sh` did not copy/check it or ONNX Runtime beside the engine, and
  both build scripts fell back to an online `pub get` and invoked
  `flutter build` without `--no-pub`.
- **Fix / Guardrail:** Assistant `CMakeLists.txt` sets `INSTALL_RPATH "$ORIGIN"`,
  `BUILD_WITH_INSTALL_RPATH` and `--disable-new-dtags` on desktop Unix;
  `build_linux.sh` copies `libinfinit_llm.so`, checks its ABI/`$ORIGIN`/clean
  `ldd`, and stages `libonnxruntime.so.1` beside `libodecore`. Both build
  scripts fail on offline pub-get failure and pass `--no-pub`;
  `check_packaging.sh` asserts the bundle's assistant ABI, rpath, ONNX Runtime
  and clean-env resolution.
