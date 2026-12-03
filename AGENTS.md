# AGENTS.md

Guidance for coding agents working on pi-tool-manager, a [pi](https://pi.dev) extension written in Reason and compiled to JavaScript with Melange. It restricts the tools of the agent to a selection, exposes them through `tool_call` (with a mandatory intent) and `tool_find`, turns JSON definitions into command-line tools, and applies policies and an audit log.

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
| Test | `npm test` (`dune build && jest`) |
| One test file | `dune build && npx jest Policy_test` |
| Documentation preview | `mise run docs` |

- Jest runs the compiled files in `_build/default/test/`. If `dune build` fails, Jest still runs the previous build: always chain with `&&` and read the build output first.
- The formatter rewrites files in place; run it before building so the build checks the final code.
- CI (`.github/workflows/ci.yml`) checks formatting, builds and runs the tests on every push.

## Where to change what

| Change | Modules |
|---|---|
| A configuration key | `core/Config` (decoding), the module of the feature, `docs/configuration.md` |
| Which tools are selected | `core/Selection`, `core/Session`, `core/Glob` |
| Whether a call is allowed | `extension/Guard` (selection, `strictIntent`, policies, confirmation), `core/Session.allows`, `core/Policy` |
| Reading the tools registered in pi | `extension/Tools`: call `Tools.all(pi)` once per event and pass the list down |
| What the model reads | `core/Catalog`, `core/Proxy`, `extension/ToolCall`, `extension/ToolFind` |
| How a `tool_call` is drawn | `extension/ToolCallRender`, `PiTool.builtInRenderers` |
| Command-line tools | `core/commandTool/*` (pure), `extension/CommandTools`, `extension/Runner`, `extension/Logs` |
| Audit log | `core/Audit` (events), `extension/AuditLog` (writing) |
| Calls into pi or Node | `bindings/Pi`, `bindings/PiTool`, `bindings/PiTui`, `bindings/Node` |
| Mutable state | `extension/State` only |

Adding a module means adding its `.rei`, a test file for core modules, and a row in the tables of CONTRIBUTING.md.

## pi behavior the code relies on

The pi API is typed in `node_modules/@earendil-works/pi-coding-agent/dist/core/extensions/types.d.ts`, and documented in `docs/extensions.md` of the same package. Check them before binding something new.

- Tool exposures: `direct` and `model-only` tools are declared while active; only `direct`, `codemode` and `deferred` tools are callable through `ctx.executeTool()`. A `model-only` tool can never run through `tool_call`, so it keeps its declaration (`ToolCall.prepareLoadout`). `tool_call` and `tool_find` are `direct`, so `codemode` scripts can call them; `Tools.proxied` keeps them out of what `tool_call` and `tool_find` reach.
- `prepareLoadout` receives `declared`, `callable` and `registered` tools; `hiddenDeclarations` hides tools from the model while they stay active and callable.
- Nested calls go through the `tool_call` and `tool_result` handlers. They carry `parentToolCallId`, and their `toolCallId` is `<parent id>/<n>`. `strictIntent` and the intent of policies and audit events rely on it.
- A `tool_call` handler may return a promise; the guard always does, because `ask` waits for `ctx.ui.confirm`. Without a user interface (`ctx.hasUI` is false), `ask` blocks.
- `pi.getAllTools()` reports `exposure` and MCP `annotations`; MCP tools may register late, even from inside the `tool_call` handler of their first call. Selections are therefore resolved against the registered tools each time, and `Session.allows` matches the called name against the selection entries directly, without needing it to be registered. `getAllTools` rebuilds every tool on each call: go through `Tools.all` once per event.
- `tool_call` draws calls to built-in tools with their own renderers, taken from the `create<Name>ToolDefinition` factories of the package. The renderers of other tools are out of reach: `getAllTools()` and `ctx.tools` strip them, and a `registerToolRenderer` resolver only sees the tool being drawn, so extensions that redraw built-in tools, such as pi-pigment, do not apply. Throwing from `renderResult` makes pi fall back to its plain-text result. Jest replaces the package with `test/stubs/pi-coding-agent.cjs`.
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
- `test/integration/FakePi.re` stands in for pi. `FakePi.call` runs a tool with the id `call`, nested calls get `<parent>/1`, `FakePi.blockReason` returns a promise, `fake.answer` sets the answer of `confirm` (`None` means no user interface), `FakePi.annotate` sets MCP annotations, and `FakePi.prepareLoadout` runs the `prepareLoadout` of a tool.
- In `Extension_test.re`, `start(~settings, ~tools)` loads the extension then registers late tools, and `resolvesTo(matcher)` asserts on a promise.
- `test/integration/Runner_test.re` runs real processes; keep its timeouts short with `~killGraceMs`.
- A bug fix comes with a test that fails without it.

## Workflow

- Version control is [jj](https://jj-vcs.github.io/jj/), not git.
- Conventional Commits in English: `feat:`, `fix:`, `refactor:`, `test:`, `docs:`, `chore:`. One commit per issue, ending with `Closes #<number>`.
- Before each commit: format, build, run every test.
- User-visible changes update `docs/` (configuration keys, behavior) in the same commit.
- No comments in the code; names and types carry the meaning.
