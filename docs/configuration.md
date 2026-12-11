# Selection and presets

The extension reads the `pi-tool-manager` key from pi's settings: `~/.pi/agent/settings.json` for global settings, `<project>/.pi/settings.json` for project overrides. Project settings are deep-merged over global settings: objects merge key by key, arrays are replaced. A project can therefore replace a preset, or override a single field of a [command-line tool](command-tools.md).

```json
{
  "pi-tool-manager": {
    "baseTools": ["read", "edit", "write", "bash", "jj"],
    "defaultPreset": "no-bash",
    "presets": {
      "no-bash": ["-bash"],
      "read-only": ["-edit", "-write", "-bash"],
      "only-read": ["read"]
    },
    "tools": {}
  }
}
```

| Key | Type | Description |
|---|---|---|
| `baseTools` | string[] | Required. Tool names or [patterns](#patterns). |
| `presets` | object | Preset name → list of entries, described below. |
| `defaultPreset` | string | Preset applied at session start. Without it, the base list is used. |
| `tools` | object | [Command-line tools](command-tools.md) to register. |
| `policies` / `presetPolicies` / `defaultPolicy` | object / object / string | Confirm or deny selected tools. See [Policies](#policies). |
| `audit` | object | Write an [audit log](how-it-works.md#audit-log) of the tool calls. |
| `intents` | boolean | `true` (default) requires an [`_intent`](how-it-works.md#native-tools-with-an-intent) on every call. `false` turns the whole feature off; see [Turning intents off](how-it-works.md#turning-intents-off). |
| `showIntents` | object | Where the intents are shown: `{ "conversation": true, "workingMessage": true }`. See [Display](how-it-works.md#display). |
| `intentHistory` | object | `{ "limit": 10, "shortcut": "alt+i" }`: how many intents `/tool-intents` shows, and the key that toggles them (`""` turns it off). See [Commands](how-it-works.md#commands). |
| `toolChanges` | object | `{ "tellModel": true, "show": true }`: whether `/tool` and `/tool-preset` tell the model about the tools they changed and resume it, and whether that message shows in the conversation. See [Telling the model about tool changes](how-it-works.md#telling-the-model-about-tool-changes). |
| `strictIntent` | boolean | Block the calls other tools make without an intent to inherit. See [Calls made by other tools](how-it-works.md#calls-made-by-other-tools). |
| `inheritEnv` / `allowedEnv` | boolean / string[] | Default [environment](command-tools.md#tool-definition) of the command-line tools. |

## Preset entries

A preset follows the same rules as pi's `defaultTools`:

- `+name` adds a tool to the base list;
- `-name` removes a tool from it;
- plain names replace the base list, then the `+name` and `-name` entries apply in order.

| Preset | Selection with the example above |
|---|---|
| `["-bash"]` | `read`, `edit`, `write`, `jj` |
| `["-edit", "-write", "-bash"]` | `read`, `jj` |
| `["read"]` | `read` |

The `/tool +name -name` adjustments of a session apply on top of the preset with the same rules.

## Patterns

Every entry can be a pattern where `*` matches any characters, for example to select the tools of an MCP server without naming them one by one:

```json
{
  "baseTools": ["read", "edit", "mcp__palace__*"],
  "presets": {
    "review": ["-edit", "-mcp__palace__delete_*"]
  }
}
```

- A pattern selects every registered tool it matches, including tools registered later, such as the tools of an MCP server that connects after the session started.
- `+pattern` adds the matching tools, `-pattern` removes the selected tools it matches. Entries apply in order.
- `/tool +pattern` fails when the pattern matches no registered tool; a pattern in the configuration may match nothing yet.
- `/tool` reports the tools it added and removed, with each pattern expanded to the tools it currently matches.

## Policies

A selected tool runs without asking by default. `policies` changes that for some tools, by name or [pattern](#patterns):

```json
{
  "policies": {
    "jj_git_push": "ask",
    "mcp__palace__delete_*": "ask",
    "bash": "deny"
  },
  "presetPolicies": {
    "review": { "edit": "deny" }
  },
  "defaultPolicy": "allow"
}
```

| Permission | Effect |
|---|---|
| `allow` | The tool runs. |
| `ask` | pi asks you to confirm the call, showing the tool, its arguments and the intent of the call. Without a user interface, for example in print mode, the call is blocked. |
| `deny` | The call is blocked, even though the tool is selected. |

- Policies only apply to selected tools: a tool outside the selection is always blocked.
- An exact name wins over patterns. Among patterns, the longest one wins; with the same length, the strictest permission wins.
- `presetPolicies` adds or overrides policies while a preset is active.
- `defaultPolicy` applies to the tools no policy matches: `allow` (default), `ask`, `deny`, or `annotations`. With `annotations`, pi asks before running a tool unless it declares itself read-only, or neither destructive nor open-world, as MCP servers do through their tool annotations. These hints come from the tool's author and are not verified.
