# Extension API

Other pi extensions can change the tools of the current session through pi's event bus (`pi.events`). A request goes through the same code as `/tool-preset` and `/tool`: the same resolution of the entries, the same [policies](configuration.md#policies), the same audit log.

The bus carries untyped values, so the contract is the one on this page.

## Requests

An extension emits a request on one of three channels:

| Channel | Data | Effect |
|---|---|---|
| `tool-manager:switch-preset` | `{ source, preset, notify? }` | Switch to a preset and reset the adjustments of the session. |
| `tool-manager:add-tools` | `{ source, tools, notify? }` | Add tools to the selection. |
| `tool-manager:remove-tools` | `{ source, tools, notify? }` | Remove tools from the selection. |

```ts
pi.events.emit("tool-manager:switch-preset", { source: "tempete", preset: "read-only" });
pi.events.emit("tool-manager:add-tools", { source: "tempete", tools: ["mcp__docs__*"] });
pi.events.emit("tool-manager:remove-tools", { source: "tempete", tools: ["bash"], notify: true });
```

| Field | Type | Description |
|---|---|---|
| `source` | string | Required, not empty. The name of the extension: it prefixes the errors shown to the user and is recorded in the audit log. |
| `preset` | string | Required for `switch-preset`. A preset of the configuration. |
| `tools` | array of strings | Required and not empty for `add-tools` and `remove-tools`. Tool names or `*` patterns, like the entries of a preset, without the `+` or `-` prefix: the channel says whether the tools are added or removed. |
| `notify` | boolean | `false` by default. See [Silent by default](#silent-by-default). |

Requests are fire-and-forget: there is no answer and no operation to read the selection. An extension that needs to know the result watches the tools of pi.

A tool that is not registered yet is handled like `/tool` does: a name that is unknown fails, and a pattern is expanded against the tools known at that time.

## Silent by default

A request changes the selection and nothing else: no message in the conversation, and the model is not told. With `"notify": true`, the extension tells the model about the tools that changed and lets it resume, and the message shows in the conversation, as [`toolChanges`](how-it-works.md#telling-the-model-about-tool-changes) does for the commands. The `toolChanges` settings do not apply to requests: `notify` decides.

No message is sent when the request changes nothing.

## Errors

A request that fails changes nothing, and the error shows to the user in the conversation, prefixed with the `source`:

```text
tempete: Unknown preset "ghost" (available: no-bash, read-only)
```

The error is never sent to the model, whatever `notify` says. A request fails when:

- `source` is missing or empty (the error is prefixed with `pi-tool-manager`, since the source is unknown);
- the data does not follow the table above;
- the preset or a tool is unknown, or a pattern matches no tool;
- the extension has no valid configuration.

## Timing

`tool-manager:ready` is emitted at every `session_start`, once the extension has applied the configuration: at startup, and after `/new`, `/resume`, `/fork` and `/reload`. A client sends its requests when it receives it, or later.

```ts
pi.events.on("tool-manager:ready", () => {
  pi.events.emit("tool-manager:switch-preset", { source: "tempete", preset: "read-only" });
});
```

The bus keeps nothing: a request emitted before pi-tool-manager is loaded is lost. When pi-tool-manager has loaded but the session has not started yet, it keeps the requests it receives and handles them, in order, as the session starts.

## Lifetime

Like `/tool` and `/tool-preset`, a request changes the selection of the current session in memory only. Every `session_start` starts again from the `defaultPreset`, and the client sends its requests again when it receives `tool-manager:ready`.

## Audit log

When the [audit log](how-it-works.md#audit-log) is on, a request records a `selection` event like the commands do, with its `source`. The events of the commands have no `source`.

```json
{"timestamp":"2026-12-01T12:00:00.000Z","sessionId":"…","type":"selection","source":"tempete","preset":"read-only","adjustments":[],"tools":["read"]}
```
