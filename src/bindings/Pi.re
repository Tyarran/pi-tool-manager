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

type annotations = {
  readOnlyHint: option(bool),
  destructiveHint: option(bool),
  openWorldHint: option(bool),
};

type toolInfo = {
  name: string,
  parameters: Js.Json.t,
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

type toolExecutionStart = {
  toolCallId: string,
  parentToolCallId: option(string),
};

type toolExecutionEnd = {
  toolCallId: string,
  isError: bool,
};

type transcript = {messages: array(Js.Json.t)};

type finalized = {message: Js.Json.t};

type streamEvent = {
  [@mel.as "type"]
  kind: string,
  contentIndex: option(int),
};

type messageUpdate = {
  message: Js.Json.t,
  assistantMessageEvent: streamEvent,
};

type block = {
  block: bool,
  reason: string,
};

type customMessage = {
  customType: string,
  content: string,
  display: bool,
};

type delivery = {
  triggerTurn: bool,
  deliverAs: string,
};

[@mel.send] external sessionId: sessionManager => string = "getSessionId";

[@mel.send] external branch: sessionManager => array(Js.Json.t) = "getBranch";

[@mel.send]
external appendEntry: (api, string, Js.Json.t) => unit = "appendEntry";

[@mel.send]
external sendMessage: (api, customMessage, delivery) => unit = "sendMessage";

[@mel.send]
external onToolExecutionStart:
  (
    api,
    [@mel.as "tool_execution_start"] _,
    (toolExecutionStart, context) => unit
  ) =>
  unit =
  "on";

[@mel.send]
external onAgentEnd:
  (api, [@mel.as "agent_end"] _, (Js.Json.t, context) => unit) => unit =
  "on";

[@mel.send]
external workingMessage: (ui, Js.Undefined.t(string)) => unit =
  "setWorkingMessage";

let setWorkingMessage = (ui, message) =>
  workingMessage(ui, Js.Undefined.fromOption(message));

[@mel.send]
external widget:
  (ui, string, Js.Undefined.t((Js.Json.t, PiTui.theme) => PiTui.component)) =>
  unit =
  "setWidget";

let setWidget = (ui, key, content) =>
  widget(ui, key, Js.Undefined.fromOption(content));

[@mel.send]
external onSessionTree:
  (api, [@mel.as "session_tree"] _, (Js.Json.t, context) => unit) => unit =
  "on";

[@mel.send]
external onToolExecutionEnd:
  (
    api,
    [@mel.as "tool_execution_end"] _,
    (toolExecutionEnd, context) => unit
  ) =>
  unit =
  "on";

[@mel.send]
external entries: sessionManager => array(Js.Json.t) = "getEntries";

[@mel.send]
external registerEntryRenderer:
  (
    api,
    string,
    (Js.Json.t, Js.Json.t, PiTui.theme) => Js.Undefined.t(PiTui.component)
  ) =>
  unit =
  "registerEntryRenderer";

[@mel.send]
external onMessageUpdate:
  (api, [@mel.as "message_update"] _, (messageUpdate, context) => unit) => unit =
  "on";

[@mel.send]
external onTurnEnd:
  (api, [@mel.as "turn_end"] _, (Js.Json.t, context) => unit) => unit =
  "on";

[@mel.send]
external onContextWithSystem:
  (
    api,
    [@mel.as "context_with_system"] _,
    (transcript, context) => Js.Undefined.t(transcript)
  ) =>
  unit =
  "on";

[@mel.send]
external onMessageEnd:
  (
    api,
    [@mel.as "message_end"] _,
    (finalized, context) => Js.Undefined.t(finalized)
  ) =>
  unit =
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

type shortcut = {
  description: string,
  handler: context => unit,
};

[@mel.send]
external registerShortcut: (api, string, shortcut) => unit =
  "registerShortcut";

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

type eventBus;

[@mel.get] external events: api => eventBus = "events";

[@mel.send]
external busOn: (eventBus, string, Js.Json.t => unit) => unit = "on";

[@mel.send] external busEmit: (eventBus, string, Js.Json.t) => unit = "emit";

let onEvent = (pi, channel, handler) => busOn(events(pi), channel, handler);

let emitEvent = (pi, channel, data) => busEmit(events(pi), channel, data);

[@mel.send]
external onSessionShutdown:
  (api, [@mel.as "session_shutdown"] _, (Js.Json.t, context) => unit) => unit =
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
