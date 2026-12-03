type config = {
  file: string,
  arguments: bool,
};

type decision =
  | Allowed
  | Approved
  | Blocked(string);

type call = {
  tool: string,
  toolCallId: string,
  parentToolCallId: option(string),
  intent: option(Intent.t),
  preset: option(string),
  arguments: Js.Json.t,
  decision,
};

type outcome =
  | NotRun
  | Finished({
      durationMs: float,
      isError: bool,
    });

let ( let* ) = Result.bind;

let decodeConfig = (path, json) => {
  let* fields = Decode.object_(path, json);
  let* file = Decode.field(Decode.string, "file", path, fields);
  let* arguments =
    Decode.fieldOr(Decode.bool, "arguments", ~default=false, path, fields);
  String.trim(file) == ""
    ? Decode.fail(path ++ ".file", "must not be empty")
    : Ok({
        file,
        arguments,
      });
};

let decode = (path, fields) =>
  Decode.optionalField(decodeConfig, "audit", path, fields);

let text = Js.Json.string;

let optionalText = value =>
  Option.fold(~none=Js.Json.null, ~some=text, value);

let decisionName = decision =>
  switch (decision) {
  | Allowed => "allowed"
  | Approved => "approved"
  | Blocked(_) => "blocked"
  };

let reason = decision =>
  switch (decision) {
  | Blocked(reason) => Some(reason)
  | Allowed
  | Approved => None
  };

let sourceName = (source: Intent.source) =>
  switch (source) {
  | Declared => "declared"
  | Inherited => "inherited"
  };

let intentFields = (intent: option(Intent.t)) => [
  (
    "intent",
    optionalText(Option.map((intent: Intent.t) => intent.text, intent)),
  ),
  (
    "intentSource",
    optionalText(
      Option.map((intent: Intent.t) => sourceName(intent.source), intent),
    ),
  ),
];

let object_ = fields => Js.Json.object_(Js.Dict.fromList(fields));

let outcomeFields = outcome =>
  switch (outcome) {
  | Finished({ durationMs, isError }) => [
      ("durationMs", Js.Json.number(durationMs)),
      ("status", text(isError ? "error" : "success")),
    ]
  | NotRun => [("durationMs", Js.Json.null), ("status", Js.Json.null)]
  };

let callEvent = (config: config, ~timestamp, ~sessionId, call: call, outcome) =>
  object_(
    [
      ("timestamp", text(timestamp)),
      ("sessionId", text(sessionId)),
      ("type", text("tool_call")),
      ("tool", text(call.tool)),
      ("toolCallId", text(call.toolCallId)),
      ("parentToolCallId", optionalText(call.parentToolCallId)),
    ]
    @ intentFields(call.intent)
    @ [
      ("preset", optionalText(call.preset)),
      ("decision", text(decisionName(call.decision))),
      ("reason", optionalText(reason(call.decision))),
    ]
    @ outcomeFields(outcome)
    @ (config.arguments ? [("arguments", call.arguments)] : []),
  );

let selectionEvent = (~timestamp, ~sessionId, ~preset, ~adjustments, tools) =>
  object_([
    ("timestamp", text(timestamp)),
    ("sessionId", text(sessionId)),
    ("type", text("selection")),
    ("preset", optionalText(preset)),
    (
      "adjustments",
      Js.Json.stringArray(
        Array.of_list(List.map(Selection.modifierText, adjustments)),
      ),
    ),
    ("tools", Js.Json.stringArray(Array.of_list(tools))),
  ]);
