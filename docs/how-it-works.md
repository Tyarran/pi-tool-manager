# How it works

## The selection

The **selection** is the set of tools the agent may use. It is the `baseTools` list, modified by the active preset, then by the `/tool` adjustments of the session. See [Selection and presets](configuration.md).

## Native tools with an intent

The agent calls the selected tools directly, with their own names and parameters: pi validates, runs and draws them as usual, so an `edit` shows its diff, a `bash` its output as it runs, and the renderers of other extensions and MCP tools apply.

Each selected tool is presented to the model with one more required parameter, `_intent`: a short sentence explaining why the call is necessary. The extension handles it around pi, without wrapping any tool:

1. Before each request, the declarations sent to the model get the `_intent` parameter. The schemas registered in pi do not change.
2. While the model writes each call, the extension takes `_intent` out of its arguments and records it for the id of that call. pi then validates and runs the call with the original arguments only.
3. Before a call runs, the extension checks its intent, then the selection and the policies. A call without an intent, with an empty one or with one that is not a string is blocked with a message telling the model how to fix it.
4. The intents are saved in the session as custom entries. Each request puts them back into the tool calls of the history, so the model sees the calls as it wrote them, after a `/resume`, a `/fork` or a `/tree` too. A call that had no intent never gets one.

An intent is what the model claims, not a proof: it never bypasses the selection, a policy or a confirmation.

Some tools cannot take the parameter without changing the meaning of their schema: a tool that already has an `_intent` parameter, or whose parameters are not a plain object schema (`$ref`, `anyOf`, `oneOf`, `allOf`, `not`, `if`, `propertyNames`, a `patternProperties` that matches `_intent`, and so on). They keep their schema and run without an intent; the extension reports each of them once per session. `minProperties` and `maxProperties` are raised by one, so they still count the other parameters only.

Tool rows never show `_intent`, neither while the model writes the call nor after.

### Display

The intents of an answer show together, one discreet line per call, just above the answer:

```text
◆ Read the configuration file
◆ Fix the typo
```

The lines appear while the model writes the intents, in the order of the calls. pi places them above the answer, so the intents of parallel calls come before the tools. The tools themselves are drawn by pi and their own renderers, exactly as without the extension: an `edit` keeps its diff, a `bash` its live output. Calls without an intent are not listed; they show as tool errors, and an answer without any intent adds nothing.

While the agent works, pi's working message (`Working…`) shows the current intent instead: the one the model is writing, then the one of the running tool. With parallel calls, it shows the intent of the last tool that started. Calls made by another tool keep the intent of that tool. The default message comes back at the end of the turn.

`showIntents` turns each display off on its own; both are on by default:

```json
"showIntents": { "conversation": false, "workingMessage": true }
```

| Key | Default | Description |
|---|---|---|
| `conversation` | `true` | The `◆` lines above each answer. When off, new answers add nothing to the conversation; answers of older sessions leave one empty line. |
| `workingMessage` | `true` | The intent in place of `Working…`. When off, the extension leaves the working message to pi. |

They only change what you see: the model must still give an intent, and the intents are still checked, saved in the session and written to the audit log.

## Turning intents off

Set `"intents": false` to use the tools as pi offers them, with the selection, presets, policies, command-line tools and audit log of the extension only:

- the model sees the original schemas, without `_intent`, and its answers and history are sent as they are;
- no call is blocked for a missing intent, and `strictIntent` has no effect;
- no intent is shown in the conversation or the working message, and `alt+i` is not registered;
- the audit log records `"intent": null`.

`/tool-intents` still lists the intents the session already holds, for example from before the change. The setting is read when the session starts: run `/reload` after changing it.

## A strict whitelist

Only the selected tools are active, so only they are declared to the model. Any other tool is blocked, including calls made indirectly from `codemode` scripts or loaded by `tool_search`. Before every turn, the extension checks the active tools again: tools that registered late, such as the tools of an MCP server that connected after the session started, are enabled when they are selected and disabled otherwise.

## Calls made by other tools

A tool can call other tools through `ctx.executeTool()`, as a `codemode` script does. These nested calls never go through the model, so they carry no `_intent` of their own. They inherit the intent of the call that made them: a `codemode` call with the intent "List the failing tests" passes it to each tool its script calls. The audit log marks such intents as `inherited`.

By default, a nested call without an intent to inherit still runs, subject to the selection and the policies. Set `"strictIntent": true` to block it: every call to a selected tool then traces back to an intent the model declared.

## Audit log

Set `audit` to record every call to a selected tool, and every change of selection, in a [JSON Lines](https://jsonlines.org) file:

```json
"audit": { "file": "~/.pi/agent/tool-audit.jsonl", "arguments": false }
```

| Key | Default | Description |
|---|---|---|
| `file` | — | Required. Relative paths are resolved from the project directory, `~` is the home directory. |
| `arguments` | `false` | Also record the arguments of each call, without `_intent`. They may contain secrets. |

A call is recorded when it ends, or as soon as it is blocked:

```json
{"timestamp":"2026-12-01T12:00:00.000Z","sessionId":"…","type":"tool_call","tool":"jj_describe","toolCallId":"…","parentToolCallId":null,"intent":"Document the fix","intentSource":"declared","preset":"code","decision":"allowed","reason":null,"durationMs":42,"status":"success"}
```

- `decision` is `allowed`, `approved` (confirmed by you) or `blocked`, with the `reason` of the block: outside the selection, denied by a policy, refused confirmation, or missing intent.
- `intent` is the intent of the call, also when it is blocked. `intentSource` is `declared` when the model wrote it in the call, `inherited` when another tool made the call (see [Calls made by other tools](#calls-made-by-other-tools)), and `null` without an intent.
- `/tool-preset` and `/tool` record a `selection` event with the preset, the adjustments and the selected tools. A change requested by another extension through the [Extension API](api.md) records the same event with a `source` field.

Writing the log never blocks a call: if the file cannot be written, the error is reported once.

## Commands

| Command | Effect |
|---|---|
| `/tool-preset <name>` | Switch to a preset for the current session and reset the `/tool` adjustments. Reports `Switched to preset <name>`. |
| `/tool +name -name …` | Add or remove tools for the current session, on top of the preset. Reports the tools added and removed, one line each, or `No change`. |
| `/tool-intents [count]` | Show or hide, above the editor, the latest intents of the session with their time and tool. Without `count`, it toggles the list and shows `intentHistory.limit` intents (10 by default). With `count`, it shows that many, even if the list is already shown, until the list is hidden. The list follows new answers and `/tree`; it is never sent to the model. `alt+i` toggles it like `/tool-intents` without `count`; change the key with `intentHistory.shortcut`, or turn it off with `""`. A key that pi reserves, such as `ctrl+o`, is refused with a warning at startup. |

Both commands fail without changing anything when a tool is unknown. At session start, the `defaultPreset` is applied with the tools known so far; the others are enabled as soon as they register. The selection is not saved: every new session starts from the `defaultPreset`.

## Telling the model about tool changes

When `/tool` or `/tool-preset` adds or removes at least one tool, the extension tells the model and lets it resume on its own: after a model stops because a tool is unavailable, `/tool +bash` is enough, without writing "I enabled bash". The model receives:

```text
The user switched to preset no-bash.
The user changed your tools.
Added: bash
Removed: edit
Continue your task with the tools now available.
```

The first line only comes with `/tool-preset`, and patterns are expanded to the tools they changed. When the agent is idle, the message starts a turn at once; when it is running, the message waits until it finishes, then starts a turn.

No message is sent when the command changes nothing, when it fails, or when the selection changes without a command: tools that register late, the `defaultPreset` at session start.

`toolChanges` controls this behavior; both keys are on by default:

```json
"toolChanges": { "tellModel": true, "show": true }
```

| Key | Default | Description |
|---|---|---|
| `tellModel` | `true` | Tell the model and resume it. `false` keeps the model waiting for your next message, as before. |
| `show` | `true` | Show the message in the conversation. The model receives it either way. No effect when `tellModel` is `false`. |

## Invalid configuration

If the configuration is invalid, the extension does nothing but report the error: pi keeps its default behavior until the configuration is fixed and reloaded.
