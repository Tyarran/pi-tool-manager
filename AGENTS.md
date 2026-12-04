# AGENTS.md

Guidance for coding agents working on pi-tool-manager, a [pi](https://pi.dev) extension written in Reason and compiled to JavaScript with Melange. It restricts the tools of the agent to a selection, requires an `_intent` argument on every native tool call (added to the schemas the model sees, removed before pi validates the call), turns JSON definitions into command-line tools, and applies policies and an audit log.

Read [CONTRIBUTING.md](CONTRIBUTING.md) before changing code: it holds the architecture, the module tables and the code guidelines. This file adds what an agent needs to work in the repository without rediscovering it.

## Environment

- The OCaml toolchain lives in a local opam switch, `_opam/`. `dune` is not on the `PATH` of a fresh shell: run `eval $(opam env)` or prefix commands with `PATH=$PWD/_opam/bin:$PATH`.
- Node.js and opam come from `mise.toml`; `node_modules/` holds Jest and the pi packages used for types.
- Generated directories: `_build/` (dune), `site/` (documentation build). Never edit them.

## Commands

| Task | Command |
|---|---|
| Format | `dune build @fmt --auto-promote` (or `npm run fmt`) |
| Build | `dune build` |
| Test | `npm test` (`dune build && jest && node --test 'test/pi/*.test.mjs'`) |
| One test file | `dune build && npx jest Policy_test` |
| Tests against a real pi | `dune build && node --test 'test/pi/*.test.mjs'` |
| Documentation preview | `mise run docs` |

- Jest runs the compiled files in `_build/default/test/`. If `dune build` fails, Jest still runs the previous build: always chain with `&&` and read the build output first.
- The formatter rewrites files in place; run it before building so the build checks the final code.
- CI (`.github/workflows/ci.yml`) checks formatting, builds and runs the tests on every push.

## Where to change what

| Change | Modules |
|---|---|
| A configuration key | `core/Config` (decoding), the module of the feature, `docs/configuration.md` |
| Which tools are selected | `core/Selection`, `core/Session`, `core/Glob` |
| Whether a call is allowed | `extension/Guard` (intent, selection, `strictIntent`, policies, confirmation), `core/Session.allows`, `core/Policy` |
| Reading the tools registered in pi | `extension/Tools`: call `Tools.all(pi)` once per event and pass the list down |
| The `_intent` argument (`intents: false` turns it off: `State.intentsEnabled`) | `core/Intent` (reading, taking out, restoring), `core/IntentEntry` and `core/IntentBlock` (session entries, through `core/SessionEntry`), `core/IntentSchema` (schemas), `core/IntentLedger` (lifecycle), `core/IntentGroups` (blocks of an answer), `core/Transcript` (messages), `extension/IntentMiddleware` (events and the intent block), `extension/WorkingIntent` (working message), `core/IntentHistory` and `extension/IntentHistoryWidget` (`/tool-intents`) |
| What the model reads | `core/Catalog`, `core/IntentSchema` |
| Command-line tools | `core/commandTool/*` (pure), `extension/CommandTools`, `extension/Runner`, `extension/Logs` |
| Audit log | `core/Audit` (events), `extension/AuditLog` (writing) |
| Calls into pi or Node | `bindings/Pi`, `bindings/PiTool`, `bindings/PiTui`, `bindings/Node` |
| Mutable state | `extension/State` only |

Adding a module means adding its `.rei`, a test file for core modules, and a row in the tables of CONTRIBUTING.md.

## pi behavior the code relies on

The pi API is typed in `node_modules/@earendil-works/pi-coding-agent/dist/core/extensions/types.d.ts`, and documented in `docs/extensions.md` of the same package. Check them before binding something new.

- Tool exposures: `direct` and `model-only` tools are declared while active; only `direct`, `codemode` and `deferred` tools are callable through `ctx.executeTool()`. `tool_search` activates `deferred` tools with `setActiveTools`, and `Guard.sync` puts the selection back on the next `turn_start`.
- Per request: `context` handlers, then `context_with_system`, which receives a `structuredClone` of the transcript with every system message and sends its result as it is. Tool declarations live in the `toolsAdded` of system messages, the leading one and later ones; replaying them gives the current tools. A `context` handler that returns new messages collapses the system messages, which breaks the prompt cache: `IntentMiddleware` therefore edits declarations and history in `context_with_system` only, and returns the same message objects when nothing changes.
- The agent loop awaits `message_end` handlers before it reads the tool calls of the message, and pi replaces the message in place with the returned one, so the calls run with the arguments `IntentMiddleware` returns. The replaced message is the one persisted. pi then validates the arguments against the original schemas, and only valid calls reach `tool_call`.
- `tool_call` is skipped for unknown tools and invalid arguments; a blocked or aborted call skips `tool_result`. `tool_execution_end` ends every finalized call, so audit and intents are closed there; `turn_end` drops the intents of calls that never ran (aborted or failed responses).
- Nested calls go through the `tool_call` and `tool_execution_end` handlers, after pi validated them. They carry `parentToolCallId`, and their `toolCallId` is `<parent id>/<n>`. They never go through `message_end`: they inherit the intent of their parent from the ledger.
- `pi.appendEntry` stores intents as custom entries on the current branch; `ctx.sessionManager.getBranch()` gives them back after `/resume`, `/fork` or `/tree`. Custom entries never reach the model. They are appended during `message_end`, so they come just before the assistant message in the branch and stay with it on `/tree`.
- Tool rendering is never touched. The intents of an answer show in one custom entry (`pi-tool-manager.intent-block`, keyed by the first call that streams an intent), drawn by `pi.registerEntryRenderer`. pi puts a blank line (`Spacer`) above every custom entry and every tool, so one entry per answer keeps the intents together without blank lines between them.
- The entry is appended on the first `message_update` where a call has a non-empty `_intent`, so answers without intents get no entry. pi awaits extension handlers before the interactive mode sees the event, and `appendEntry` emits `entry_appended` at once. While a message streams, the interactive mode inserts every custom entry before the streaming assistant message (`addCustomEntryToChat`): the intents show above the answer, not next to each tool; no public API places an entry between two tools. The partial tool call already has its `id`; its `arguments` are parsed as they stream. `message_end` and `turn_end` close the group.
- `CustomEntryComponent` calls the entry renderer once, but pi-tui renders every component on each frame. The renderer therefore returns a live component (`PiTui.live`) that reads the group (`State.group`, backed by `IntentGroups`) and `State.displayedIntent` when drawn, and updates one `Text` with `setText` so pi-tui keeps its wrapped lines: the streamed intents while the model writes, then the declared ones.
- On `/resume`, the entry of an answer comes before its assistant message in the branch, as it did live. `IntentMiddleware.load` rebuilds the groups from the `pi-tool-manager.intents` entries at `session_start` (one per answer, its first intent is the key); on `/reload`, pi draws the history before it, and the live entries show the intents on the next frame.
- Jest replaces `@earendil-works/pi-tui` with `test/stubs/pi-tui.cjs`.
- A `tool_call` handler may return a promise; the guard always does, because `ask` waits for `ctx.ui.confirm`. Without a user interface (`ctx.hasUI` is false), `ask` blocks.
- `pi.getAllTools()` reports `exposure` and MCP `annotations`; MCP tools may register late, even from inside the `tool_call` handler of their first call. Selections are therefore resolved against the registered tools each time, and `Session.allows` matches the called name against the selection entries directly, without needing it to be registered. `getAllTools` rebuilds every tool on each call: go through `Tools.all` once per event.
- The interactive mode draws each streamed call with the `arguments` of every `message_update`, read after the extension handlers, and does not read them again at `message_end`. `IntentMiddleware` therefore records the declaration of every call on each `message_update` (`toolcall_start` may already hold `_intent`) and removes `_intent` from its arguments in place, so tool rows never show it. pi-ai's streaming parser never reuses an arguments object it handed out, and the object of `toolcall_end` is the one of the final message: at `message_end`, `Intent.settle` uses the recorded declaration when the arguments are the object it cleaned, and reads the arguments otherwise.
- `ctx.ui.setWorkingMessage(text)` replaces `Working…` while the agent runs; `setWorkingMessage()` restores the default. `WorkingIntent` registers after `IntentMiddleware`, so it reads intents already recorded for the same event. Without a user interface, the call is a no-op.
- SDK sessions only emit `session_start` after `session.bindExtensions()`; pass `{ uiContext }` to test UI calls.
- An invalid configuration leaves pi's tools untouched (fail-open). This is a deliberate choice; keep it unless asked otherwise.

## Reason and Melange pitfalls

- `open Jest` brings a `Runner` functor that shadows the extension's `Runner`: alias it first (`module CommandRunner = Runner;`).
- The formatter turns `resolve(. ())` into `resolve(.)`, which does not compile: resolve a promise with a value instead.
- When two records share a field name (`arguments` in `Audit.config` and `Audit.call`), annotate the parameter type, or inference picks the wrong record.
- Optional JavaScript fields bind to `option`: `undefined` is `None`.
- JavaScript exceptions: catch them with `try` / `| exception`, then read the message with `Js.Exn.asJsExn` and `Js.Exn.message`.
- Libraries are unwrapped: every module name is global. Subdirectories of `src/core` are qualified, so `src/core/commandTool/Spec.re` is `CommandTool.Spec`.
- The core must not use `bindings/` or Node: pass effects in as arguments (`~known`, `~home`, `~parent`).

## Tests

- Core modules are tested through their `.rei` in `test/core/<Module>_test.re`; modules in `commandTool/` are named `CommandTool<Module>_test.re`.
- `test/core/Helpers.re` has `Helpers.ok` (unwrap a result or fail) and `Helpers.config` (decode a configuration); `test/core/Specs.re` decodes command-line tools.
- `test/integration/FakePi.re` stands in for pi. `FakePi.respond` plays a model answer: it builds an assistant message with the given tool calls, runs the `message_end` handlers, then runs each call through `tool_call` and `tool_execution_end`, and ends the turn. `FakePi.call` does it for one call with an `_intent`. Nested calls get `<parent>/1`, `FakePi.blockReason` runs the `tool_call` handlers alone, `FakePi.project` runs the `context_with_system` handlers, `fake.entries` holds the entries appended with `appendEntry`, `fake.answer` sets the answer of `confirm` (`None` means no user interface), and `FakePi.annotate` sets MCP annotations. `FakePi.stream` emits `message_update` with whole calls; `FakePi.streamEvents` plays `toolcall_start`, `toolcall_delta` and `toolcall_end` events with new or reused arguments objects and returns the arguments seen after each one, and `FakePi.respondStreamed` then answers with the same message. FakePi does not validate arguments.
- `test/pi/RealPi.test.mjs` runs the extension in a real pi session (SDK and faux provider) with `node --test`: the order of events, the arguments pi validates and runs, parallel calls, resumed sessions and nested calls. Use it whenever the extension relies on a new behavior of pi.
- In `Extension_test.re`, `start(~settings, ~tools)` loads the extension then registers late tools, and `resolvesTo(matcher)` asserts on a promise.
- `test/integration/Runner_test.re` runs real processes; keep its timeouts short with `~killGraceMs`.
- A bug fix comes with a test that fails without it.

## Workflow

- Version control is [jj](https://jj-vcs.github.io/jj/), not git.
- Conventional Commits in English: `feat:`, `fix:`, `refactor:`, `test:`, `docs:`, `chore:`. One commit per issue, ending with `Closes #<number>`.
- Before each commit: format, build, run every test.
- User-visible changes update `docs/` (configuration keys, behavior) in the same commit.
- No comments in the code; names and types carry the meaning.
