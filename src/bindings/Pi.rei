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

let sessionId: sessionManager => string;

let branch: sessionManager => array(Js.Json.t);

let appendEntry: (api, string, Js.Json.t) => unit;

let sendMessage: (api, customMessage, delivery) => unit;

let onToolExecutionStart: (api, (toolExecutionStart, context) => unit) => unit;

let onToolExecutionEnd: (api, (toolExecutionEnd, context) => unit) => unit;

let onAgentEnd: (api, (Js.Json.t, context) => unit) => unit;

let setWorkingMessage: (ui, option(string)) => unit;

let setWidget:
  (ui, string, option((Js.Json.t, PiTui.theme) => PiTui.component)) => unit;

let onSessionTree: (api, (Js.Json.t, context) => unit) => unit;

let onTurnEnd: (api, (Js.Json.t, context) => unit) => unit;

let entries: sessionManager => array(Js.Json.t);

let registerEntryRenderer:
  (
    api,
    string,
    (Js.Json.t, Js.Json.t, PiTui.theme) => Js.Undefined.t(PiTui.component)
  ) =>
  unit;

let onMessageUpdate: (api, (messageUpdate, context) => unit) => unit;

let onContextWithSystem:
  (api, (transcript, context) => Js.Undefined.t(transcript)) => unit;

let onMessageEnd:
  (api, (finalized, context) => Js.Undefined.t(finalized)) => unit;

let confirm: (ui, string, string) => Js.Promise.t(bool);

let notify: (ui, string, level) => unit;

let settings: api => Js.Dict.t(Js.Json.t);

let allTools: api => array(toolInfo);

let activeTools: api => array(string);

let setActiveTools: (api, array(string)) => unit;

let registerTool: (api, PiTool.definition('params)) => unit;

let registerCommand: (api, string, command) => unit;

type shortcut = {
  description: string,
  handler: context => unit,
};

let registerShortcut: (api, string, shortcut) => unit;

let onSessionStart: (api, (Js.Json.t, context) => unit) => unit;

let onSessionShutdown: (api, (Js.Json.t, context) => unit) => unit;

let onEvent: (api, string, Js.Json.t => unit) => unit;

let emitEvent: (api, string, Js.Json.t) => unit;

let onBeforeAgentStart: (api, (Js.Json.t, context) => unit) => unit;

let onTurnStart: (api, (Js.Json.t, context) => unit) => unit;

let onToolCall:
  (api, (toolCall, context) => Js.Promise.t(Js.Undefined.t(block))) => unit;
