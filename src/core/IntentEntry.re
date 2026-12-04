type declared = {
  toolCallId: string,
  tool: string,
  text: string,
};

let entryType = "pi-tool-manager.intents";

let encodeDeclared = declared =>
  Json.object_([
    ("toolCallId", Js.Json.string(declared.toolCallId)),
    ("tool", Js.Json.string(declared.tool)),
    ("intent", Js.Json.string(declared.text)),
  ]);

let encode = declared =>
  Json.object_([
    (
      "intents",
      Js.Json.array(Array.of_list(List.map(encodeDeclared, declared))),
    ),
  ]);

let ( let* ) = Result.bind;

let decodeDeclared = (path, json) => {
  let* fields = Decode.object_(path, json);
  let* toolCallId = Decode.field(Decode.string, "toolCallId", path, fields);
  let* tool = Decode.field(Decode.string, "tool", path, fields);
  let* text = Decode.field(Decode.string, "intent", path, fields);
  Ok({
    toolCallId,
    tool,
    text,
  });
};

let decodeIntents = (path, json) => {
  let* data = Decode.object_(path, json);
  Decode.field(Decode.list(decodeDeclared), "intents", path, data);
};

let fromEntry = entry =>
  Option.value(
    SessionEntry.data(~customType=entryType, decodeIntents, entry),
    ~default=[],
  );
