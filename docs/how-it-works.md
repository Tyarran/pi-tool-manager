# How it works

## The selection

The **selection** is the set of tools the agent may use. It is the `baseTools` list, modified by the active preset, then by the `/tool` adjustments of the session. See [Selection and presets](configuration.md).

## Two tools for the agent

The agent only sees two tools:

- `tool_call` runs a tool of the selection. It takes the name of the tool, its arguments, and a mandatory `intent`: a short sentence explaining why the agent calls it. The intent stays in the session history next to the call.
- `tool_find` searches the selection by keywords and returns the description and the parameter schema of the matches, so the agent knows how to call them.

Both are also callable from other tools, so a `codemode` script can call `tools.tool_call(...)` and `tools.tool_find(...)`. Neither can call the other through `tool_call`.

### Display

A `tool_call` to one of pi's built-in tools (`read`, `bash`, `powershell`, `edit`, `write`, `grep`, `find`, `ls`) is drawn by pi's renderer of that tool, under a line with the intent: an `edit` shows its diff, a `bash` its output as it runs. Extensions that redraw built-in tools, such as pi-pigment, do not apply to these calls. Other tools, such as MCP tools or the tools of other extensions, keep a summary of the tool, the intent and the arguments, and the plain text of their result: pi gives extensions no access to their renderers.

The selected tools stay active so that `tool_call` can reach them, but their declarations are hidden from the model. The description of `tool_call` lists them with their guidelines. When a call is rejected before running, for example because of invalid arguments, the result includes the expected parameter schema so the agent can correct itself.

Selected tools that other tools cannot call, such as `model-only` tools that ask the user or orchestrate other tools, keep their declaration: the agent calls them directly, and neither `tool_call` nor `tool_find` lists them.

## A strict whitelist

Any tool outside the selection is blocked, including calls made indirectly from `codemode` scripts or loaded by `tool_search`. Before every turn, the extension checks the active tools again: tools that registered late, such as the tools of an MCP server that connected after the session started, are enabled when they are selected and disabled otherwise.

## strictIntent

By default, the intent is only recorded for calls made through `tool_call`: a `codemode` script, for example, can call a selected tool without one. Set `"strictIntent": true` to block every call to a selected tool that does not come from a running `tool_call`.

- `tool_call` and `tool_find` stay available, as well as selected tools that `tool_call` cannot run, such as `model-only` tools.
- `codemode` scripts can no longer call the selected tools directly: they call them through `tools.tool_call({ tool, arguments, intent })`, and find them with `tools.tool_find({ query })`.

## Audit log

Set `audit` to record every call to a selected tool, and every change of selection, in a [JSON Lines](https://jsonlines.org) file:

```json
"audit": { "file": "~/.pi/agent/tool-audit.jsonl", "arguments": false }
```

| Key | Default | Description |
|---|---|---|
| `file` | — | Required. Relative paths are resolved from the project directory, `~` is the home directory. |
| `arguments` | `false` | Also record the arguments of each call. They may contain secrets. |

A call is recorded when it ends, or as soon as it is blocked:

```json
{"timestamp":"2026-12-01T12:00:00.000Z","sessionId":"…","type":"tool_call","tool":"jj_describe","toolCallId":"…","parentToolCallId":"…","intent":"Document the fix","preset":"code","decision":"allowed","reason":null,"durationMs":42,"status":"success"}
```

- `decision` is `allowed`, `approved` (confirmed by you) or `blocked`, with the `reason` of the block: outside the selection, denied by a policy, refused confirmation, or missing intent.
- `intent` is the intent of the `tool_call` that made the call; `tool_call` and `tool_find` are not recorded themselves.
- `/tool-preset` and `/tool` record a `selection` event with the preset, the adjustments and the selected tools.

Writing the log never blocks a call: if the file cannot be written, the error is reported once.

## Commands

| Command | Effect |
|---|---|
| `/tool-preset <name>` | Switch to a preset for the current session and reset the `/tool` adjustments. |
| `/tool +name -name …` | Add or remove tools for the current session, on top of the preset. |

Both commands fail without changing anything when a tool is unknown. At session start, the `defaultPreset` is applied with the tools known so far; the others are enabled as soon as they register. The selection is not saved: every new session starts from the `defaultPreset`.

## Invalid configuration

If the configuration is invalid, the extension does nothing but report the error: pi keeps its default behavior until the configuration is fixed and reloaded.
