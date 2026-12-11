# Contributing to pi-tool-manager

This guide describes how the code is organized and the rules every change follows. The goal is simple, readable code that uses the idioms of Reason and OCaml, with the domain expressed in types.

## Setup

```sh
mise install
opam switch create . 5.5.0 --deps-only --with-test -y
eval $(opam env)
npm ci
```

| Command | Effect |
|---|---|
| `dune build` | Build the extension and the tests |
| `npm test` | Build, run every Jest suite, then the tests against a real pi (`node --test 'test/pi/*.test.mjs'`) |
| `npm run fmt` | Format the Reason sources (`dune build @fmt --auto-promote`) |

The CI checks formatting, builds and runs the tests on every push.

## Architecture

```
src/
├── core/         Pure domain logic. Knows nothing about pi or Node.
├── bindings/     Typed externals for pi, the pi TUI and Node. No logic.
└── extension/    Wires the core to pi: state, events, commands and tools.
test/
├── core/         Unit tests of the core modules.
└── integration/  Tests of the extension against a fake pi.
```

Dependencies only point downwards: `extension` uses `core` and `bindings`; `core` and `bindings` never use `extension`; `core` never uses `bindings`.

Subdirectories are qualified (`(include_subdirs qualified)`): `src/core/commandTool/Spec.re` is the module `CommandTool.Spec`. Group modules in a subdirectory when they form one concept with several parts.

### Core

| Module | Responsibility |
|---|---|
| `Results` | Combine results over lists |
| `Names` | `Set` and `Map` of names (tools, presets, parameters) |
| `Glob` | `*` patterns of tool and variable names |
| `Decode` | JSON decoders that report the path of the faulty value |
| `Json` | Building JSON values, copying objects with a field replaced, removed or appended, and removing a field in place |
| `Errors` | The message of a JavaScript exception |
| `Selection` | Tool selection modifiers (`Add`, `Remove`), presets, patterns and their resolution |
| `Session` | Active preset and adjustments of the current session |
| `CommandParser` | Parsing of the `/tool-preset` and `/tool` arguments |
| `Config` | The `pi-tool-manager` settings, decoded once into precise types |
| `Policy` | `allow` / `ask` / `deny` policies and the permission of a tool |
| `Audit` | Audit log configuration and the JSON events it records, and the origin of a selection change (the user, or an extension and its source) |
| `BusRequest` | The requests other extensions emit on pi's event bus: channels, and their data decoded into a change of preset or of adjustments |
| `Intent` | The `_intent` argument: reading it from arguments, taking it out (as a copy, or in place while it streams), settling the declaration of a finished call, putting it back |
| `SessionEntry` | The data and time of pi's custom session entries |
| `IntentEntry` | The session entry that saves the intents declared in an answer |
| `IntentBlock` | The session entry that shows the intents of an answer in the conversation |
| `IntentGroups` | Which calls of an answer share an intent block |
| `IntentSchema` | Adds `_intent` to a parameter schema, or says why it cannot without changing the schema's meaning |
| `IntentLedger` | Intents of the calls of a session, from the model's answer to the end of the call, and their inheritance by nested calls |
| `Transcript` | Tool calls of assistant messages and tool declarations of system messages, read and replaced as JSON |
| `IntentHistory` | Latest declared intents of a branch, with their time |
| `Catalog` | Texts shown to the model and to the user, including the time of an intent |
| `CommandTool.Token` | Literal and placeholder tokens of a command |
| `CommandTool.ShellTemplate` | Tokenization of shell commands and the placement rules of their placeholders |
| `CommandTool.Spec` | Definition of a command-line tool, decoded from the configuration |
| `CommandTool.Arguments` | Arguments sent by the model, decoded and checked against the definition |
| `CommandTool.Render` | Program arguments, shell command, environment and working directory of a call |
| `CommandTool.Environment` | Variables inherited from pi's environment |
| `CommandTool.Schema` | JSON Schema of a command-line tool |
| `CommandTool.Output` | Bounded output buffer and truncation |
| `CommandTool.Outcome` | How a command ended and the text returned to the model |

### Bindings

`Pi`, `PiTool`, `PiTui` and `Node` declare externals and the records they exchange with JavaScript. They contain no logic beyond building the values JavaScript expects, or sending optional values as `undefined` (`Pi.setWorkingMessage`).

### Extension

| Module | Responsibility |
|---|---|
| `State` | The only module-level mutable state: configuration, session, intent ledger, known and running intents, streamed calls and their intents, intent groups, the working message shown, whether the intent history is shown, reported schemas, audit session, log directory |
| `Tools` | The tools registered in pi, read once per event: names, lookup by name, whether a tool takes an intent |
| `Guard` | Keeps the active tools in sync, and decides each call: intent, selection, `strictIntent`, policies and confirmation |
| `IntentMiddleware` | Adds `_intent` to the declarations and history sent to the model, takes it out of the calls while they stream and of finished answers, keeps the ledger up to date, and draws the intent block of each call |
| `WorkingIntent` | Shows the current intent in pi's working message |
| `IntentHistoryWidget` | `/tool-intents`: the latest intents in a widget above the editor |
| `AuditLog` | Writes the audit events |
| `Commands` | `/tool-preset` and `/tool`, the change of selection they share with the event bus, and the message that tells the model about the tools it changed |
| `BusApi` | Listens to the requests of other extensions on pi's event bus, keeps those that arrive before the session starts, and emits `tool-manager:ready` |
| `CommandTools` | Registration of the command-line tools |
| `Runner` | Runs a process, bounds its output and kills its process group |
| `Logs` | Private files holding the full output of truncated commands |
| `Extension` | Entry point: wires everything together, nothing else |

## Code guidelines

### Keep the core pure

The core is a set of functions from values to values. Effects (pi calls, processes, files, time) live in `extension/`, through `bindings/`. A function that needs an effect receives its result as an argument: `Session.adjust(~known, session, entries)` takes the known tool names instead of asking pi.

### Parse, don't validate

Untrusted input (settings, command arguments, model arguments) is decoded once, at the boundary, into precise types. After decoding, the code never inspects strings again: a modifier is `Add("bash")`, not `"+bash"`.

### Make illegal states unrepresentable

Prefer variants to booleans, strings and options that depend on each other.

```reason
type command =
  | Argv(list(token))
  | Shell(list(token));
```

rather than a `shell: bool` next to a `command` whose type depends on it.

### Use the right data structure

- `Names.Set` for sets of names (selection, known tools).
- `Names.Map` for lookups by name (presets, parameters).
- `list` for ordered sequences (command tokens, modifiers applied in order).
- `array` only at the JavaScript boundary.

### Errors are values

- The core returns `result('a, string)` and never raises.
- Chain results with `let*` (`Result.bind`) instead of nested `switch`.
- Error messages are English sentences that name the faulty value: `pi-tool-manager.presets.code contains an empty tool name`.
- `failwith` and exceptions are only acceptable in tests.
- In `extension/`, effects that may throw (files, signals) are wrapped in `try` where they happen: a failing log or kill never crashes pi.

### Match exhaustively

Never use a wildcard `_` on a variant defined in this project: adding a constructor must break the build where it is not handled.

### Small modules, minimal interfaces

- Every module has a `.rei` interface exposing only what other modules use. Helpers stay private.
- A module has one responsibility, stated by its name. If a module needs a sentence with "and" to describe it, split it.
- Functions stay short; extract a named function rather than nesting.

### Naming

- Names come from the domain: `selection`, `preset`, `adjustment`, `spec`, `argument`.
- Functions are verbs (`resolve`, `decode`, `render`), values are nouns.
- Labeled arguments (`~known`, `~home`) when two arguments of the same type could be swapped.
- No abbreviations except well-known ones (`argv`, `env`, `cwd`, `json`).

### No comments

Code explains itself through names and types. Do not add comments; rename or extract instead.

### Bindings

- Every external is typed with records or abstract types; `Js.t({..})` is not allowed.
- Objects passed to JavaScript are built with records or `[@mel.obj]`.
- Optional JavaScript values are `option` (or `Js.Nullable.t` at the boundary, converted immediately).

### State

`State` holds every module-level `ref` of the project, behind functions (`State.get`, `State.updateAudit`…). Other modules receive values, or go through these functions. The only other `ref`s are local to a function, such as the supervision of a process in `Runner`.

### Formatting

Run `npm run fmt` before committing. The CI rejects unformatted code.

## Tests

- Every core module has a test file named after it: `test/core/Selection_test.re`, `test/core/CommandToolSpec_test.re` for `CommandTool.Spec`.
- Tests use the public interface (`.rei`) only.
- Prefer `testAll` with a table of cases to repeated tests. `testAll` has no promise version: for asynchronous cases, iterate over the table with `List.iter` and `testPromise`.
- Integration tests in `test/integration/` load the extension with a fake pi written in Reason and check its behavior: registered tools, active tools, blocked calls, confirmations, commands, the audit log, and real command execution. `FakePi` models what the extension relies on: tool exposures, `parentToolCallId`, annotations, `ctx.ui.confirm`, the `context_with_system`, `message_update`, `message_end`, `tool_call`, `tool_execution_end` and `turn_end` events, and session entries. Extend it when the extension starts relying on another behavior of pi.
- `test/pi/` runs the extension in a real pi session, built with the SDK and a faux provider, with `node --test`. It checks what a fake cannot: the real order of the events, the arguments pi validates and passes to the tools, parallel calls, resumed sessions and nested calls.
- A bug fix comes with a test that fails without the fix.

## Workflow

- Version control uses [jj](https://jj-vcs.github.io/jj/).
- Commits follow [Conventional Commits](https://www.conventionalcommits.org/): `feat:`, `fix:`, `refactor:`, `test:`, `docs:`, `chore:`.
- A commit that completes an issue ends with `Closes #<number>`.
- Each commit builds, is formatted and passes the tests.
