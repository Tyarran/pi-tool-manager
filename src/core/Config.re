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

let key = "pi-tool-manager";

let ( let* ) = Result.bind;

let parsed = (parse, path, json) => {
  let* texts = Decode.list(Decode.string, path, json);
  switch (parse(texts)) {
  | Ok(value) => Ok(value)
  | Error(message) => Decode.fail(path, message)
  };
};

let toolNames = parsed(Selection.parseNames);

let preset = _name => parsed(Selection.parsePreset);

let showEverything = {
  conversation: true,
  workingMessage: true,
};

let decodeShowIntents = (path, json) => {
  let* fields = Decode.object_(path, json);
  let* conversation =
    Decode.fieldOr(Decode.bool, "conversation", ~default=true, path, fields);
  let* workingMessage =
    Decode.fieldOr(
      Decode.bool,
      "workingMessage",
      ~default=true,
      path,
      fields,
    );
  Ok({
    conversation,
    workingMessage,
  });
};

let defaultIntentHistory = {
  limit: 10,
  shortcut: Some("alt+i"),
};

let shortcutOf = text =>
  switch (String.trim(text)) {
  | "" => None
  | key => Some(key)
  };

let decodeIntentHistory = (path, json) => {
  let* fields = Decode.object_(path, json);
  let* limit =
    Decode.fieldOr(
      Decode.positiveInt,
      "limit",
      ~default=defaultIntentHistory.limit,
      path,
      fields,
    );
  let* shortcut =
    Decode.optionalField(Decode.string, "shortcut", path, fields);
  Ok({
    limit,
    shortcut:
      Option.fold(
        ~none=defaultIntentHistory.shortcut,
        ~some=shortcutOf,
        shortcut,
      ),
  });
};

let tellEverything = {
  tellModel: true,
  show: true,
};

let decodeToolChanges = (path, json) => {
  let* fields = Decode.object_(path, json);
  let* tellModel =
    Decode.fieldOr(Decode.bool, "tellModel", ~default=true, path, fields);
  let* show =
    Decode.fieldOr(Decode.bool, "show", ~default=true, path, fields);
  Ok({
    tellModel,
    show,
  });
};

let decodeConfig = (path, json) => {
  let* fields = Decode.object_(path, json);
  let* baseTools = Decode.field(toolNames, "baseTools", path, fields);
  let* presets =
    Decode.fieldOr(
      Decode.dict(preset),
      "presets",
      ~default=Names.Map.empty,
      path,
      fields,
    );
  let* defaultPreset =
    Decode.optionalField(Decode.string, "defaultPreset", path, fields);
  let presetNames = Names.keys(presets);
  let* () =
    Decode.checkKnown(
      ~known=presetNames,
      ~what="preset",
      path ++ ".defaultPreset",
      Option.to_list(defaultPreset),
    );
  let* environment =
    CommandTool.Spec.decodeEnvironment(
      ~defaults=CommandTool.Spec.defaultEnvironment,
      path,
      fields,
    );
  let* tools =
    Decode.fieldOr(
      Decode.dict(CommandTool.Spec.decode(~environment)),
      "tools",
      ~default=Names.Map.empty,
      path,
      fields,
    );
  let* intents =
    Decode.fieldOr(Decode.bool, "intents", ~default=true, path, fields);
  let* strictIntent =
    Decode.fieldOr(Decode.bool, "strictIntent", ~default=false, path, fields);
  let* showIntents =
    Decode.fieldOr(
      decodeShowIntents,
      "showIntents",
      ~default=showEverything,
      path,
      fields,
    );
  let* intentHistory =
    Decode.fieldOr(
      decodeIntentHistory,
      "intentHistory",
      ~default=defaultIntentHistory,
      path,
      fields,
    );
  let* toolChanges =
    Decode.fieldOr(
      decodeToolChanges,
      "toolChanges",
      ~default=tellEverything,
      path,
      fields,
    );
  let* policy = Policy.decode(~presets=presetNames, path, fields);
  let* audit = Audit.decode(path, fields);
  Ok({
    baseTools,
    defaultPreset,
    presets,
    tools: List.map(snd, Names.Map.bindings(tools)),
    intents,
    strictIntent,
    showIntents,
    intentHistory,
    toolChanges,
    policy,
    audit,
  });
};

let decode = settings =>
  switch (settings) {
  | None => Ok(None)
  | Some(json) => decodeConfig(key, json) |> Result.map(Option.some)
  };

let hiddenIntents = {
  conversation: false,
  workingMessage: false,
};

let shownIntents = config =>
  config.intents ? config.showIntents : hiddenIntents;
