---
hide:
  - navigation
---

# pi-tool-manager

<figure markdown="span">
![Logo](images/icon.svg){ width="120" }
</figure>

Restrict, organize and explain the tools your pi agent can use.

A coding agent with a shell can do anything, and every MCP server adds more tools to its reach.
pi-tool-manager is a [pi](https://pi.dev) extension that puts you back in control:
you choose which tools the agent may use with presets that you switch per session,
you replace the shell with command-line tools declared in JSON whose arguments are validated,
and the agent must give the intent behind every tool call in an `_intent` argument,
so the session history and the audit log tell you why each tool was used.

```mermaid
flowchart LR
    LLM[Agent] -->|native call + _intent| PTM
    Settings[settings.json<br/>baseTools, presets, tools] --> PTM
    You["/tool-preset, /tool"] --> PTM
    PTM[pi-tool-manager] -->|selected| Tools[read, edit, MCP tools...]
    PTM -->|selected| JSON[JSON command tools]
    PTM -.->|blocked| Other[bash and any other tool]
```

## Get started

1. [Install the extension](installation.md).
2. Follow the [Quickstart](quickstart.md): a first preset, and the commands to change the tools of a session.

## Guides

- [How it works](how-it-works.md): the selection, the `_intent` argument, the strict whitelist, `strictIntent`, the audit log and the commands.
- [Selection and presets](configuration.md): `baseTools`, presets, `*` patterns, `allow` / `ask` / `deny` policies, and how global and project settings merge.
- [Command-line tools](command-tools.md): declare tools in JSON, with validated parameters, a controlled environment and an optional shell mode.
- [Extension API](api.md): switch the preset and add or remove tools from another extension, through pi's event bus.

## Project

- [Contributing](https://github.com/Tyarran/pi-tool-manager/blob/main/CONTRIBUTING.md): architecture, code guidelines and workflow.
- [Issues](https://github.com/Tyarran/pi-tool-manager/issues): bugs and feature requests.
