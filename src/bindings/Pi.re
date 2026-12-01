type api;

type ui;

type sessionManager;

type context = {
  cwd: string,
  ui,
  hasUI: bool,
  sessionManager,
};

type level = [
  | `info
  | `warning
  | `error
];

type namespace = {
  name: string,
  description: option(string),
  instructions: option(string),
};

type annotations = {
  readOnlyHint: option(bool),
  destructiveHint: option(bool),
  openWorldHint: option(bool),
};

type toolInfo = {
  name: string,
  description: string,
  parameters: Js.Json.t,
  namespace: option(namespace),
  exposure: option(string),
  annotations: option(annotations),
};

type command = {
  description: string,
  handler: (string, context) => unit,
};

type toolCall = {
  toolName: string,
  toolCallId: string,
  parentToolCallId: option(string),
  input: Js.Json.t,
};

type toolResult = {
  toolCallId: string,
  isError: bool,
};

type exposure =
  | Direct
  | ModelOnly
  | Codemode
  | Deferred
  | Hidden;

type block = {
  block: bool,
  reason: string,
};

let exposureOf = (tool: toolInfo) =>
  switch (tool.exposure) {
  | Some("direct") => Some(Direct)
  | Some("model-only") => Some(ModelOnly)
  | Some("codemode") => Some(Codemode)
  | Some("deferred") => Some(Deferred)
  | Some("hidden") => Some(Hidden)
  | Some(_)
  | None => None
  };

[@mel.send] external sessionId: sessionManager => string = "getSessionId";

[@mel.send]
external onToolResult:
  (api, [@mel.as "tool_result"] _, (toolResult, context) => unit) => unit =
  "on";

[@mel.send]
external confirm: (ui, string, string) => Js.Promise.t(bool) = "confirm";

[@mel.send] external notify: (ui, string, level) => unit = "notify";

[@mel.send] external settings: api => Js.Dict.t(Js.Json.t) = "getSettings";

[@mel.send] external allTools: api => array(toolInfo) = "getAllTools";

[@mel.send] external activeTools: api => array(string) = "getActiveTools";

[@mel.send]
external setActiveTools: (api, array(string)) => unit = "setActiveTools";

[@mel.send]
external registerTool: (api, PiTool.definition('params)) => unit =
  "registerTool";

[@mel.send]
external registerCommand: (api, string, command) => unit = "registerCommand";

[@mel.send]
external onSessionStart:
  (api, [@mel.as "session_start"] _, (Js.Json.t, context) => unit) => unit =
  "on";

[@mel.send]
external onBeforeAgentStart:
  (api, [@mel.as "before_agent_start"] _, (Js.Json.t, context) => unit) => unit =
  "on";

[@mel.send]
external onTurnStart:
  (api, [@mel.as "turn_start"] _, (Js.Json.t, context) => unit) => unit =
  "on";

[@mel.send]
external onToolCall:
  (
    api,
    [@mel.as "tool_call"] _,
    (toolCall, context) => Js.Promise.t(Js.Undefined.t(block))
  ) =>
  unit =
  "on";
