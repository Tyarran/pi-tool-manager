type t = {firstToolCallId: string};

let entryType = "pi-tool-manager.intent-block";

let encode = block =>
  Json.object_([
    ("firstToolCallId", Js.Json.string(block.firstToolCallId)),
  ]);

let ( let* ) = Result.bind;

let decode = (path, json) => {
  let* fields = Decode.object_(path, json);
  let* firstToolCallId =
    Decode.field(Decode.string, "firstToolCallId", path, fields);
  Ok({ firstToolCallId: firstToolCallId });
};

let fromEntry = entry =>
  SessionEntry.data(~customType=entryType, decode, entry);
