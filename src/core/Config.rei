type showIntents = {
  conversation: bool,
  workingMessage: bool,
};

type intentHistory = {
  limit: int,
  shortcut: option(string),
};

type toolChanges = {
  tellModel: bool,
  show: bool,
};

type t = {
  baseTools: Names.Set.t,
  defaultPreset: option(string),
  presets: Names.Map.t(Selection.preset),
  tools: list(CommandTool.Spec.t),
  intents: bool,
  strictIntent: bool,
  showIntents,
  intentHistory,
  toolChanges,
  policy: Policy.t,
  audit: option(Audit.config),
};

let key: string;

let decode: option(Js.Json.t) => result(option(t), string);

let hiddenIntents: showIntents;

let shownIntents: t => showIntents;
