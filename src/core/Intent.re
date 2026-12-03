let parameter = "_intent";

let description = "Briefly explain why this tool call is necessary to achieve the user's current objective.";

type source =
  | Declared
  | Inherited;

type t = {
  text: string,
  source,
};

type declaration =
  | Given(string)
  | Missing
  | Blank
  | NotAString;

let declarationOf = value =>
  switch (Js.Json.decodeString(value)) {
  | Some(text) when String.trim(text) == "" => Blank
  | Some(text) => Given(String.trim(text))
  | None => NotAString
  };

let without = (name, fields) =>
  Js.Dict.entries(fields)
  |> Array.to_list
  |> List.filter(((key, _)) => key != name)
  |> Js.Dict.fromList
  |> Js.Json.object_;

let take = arguments =>
  switch (
    Option.bind(Js.Json.decodeObject(arguments), fields =>
      Option.map(value => (fields, value), Js.Dict.get(fields, parameter))
    )
  ) {
  | Some((fields, value)) => (
      declarationOf(value),
      without(parameter, fields),
    )
  | None => (Missing, arguments)
  };

let restore = (arguments, text) =>
  switch (Js.Json.decodeObject(arguments)) {
  | Some(fields) when Option.is_none(Js.Dict.get(fields, parameter)) =>
    Js.Json.object_(
      Js.Dict.fromList(
        Array.to_list(Js.Dict.entries(fields))
        @ [(parameter, Js.Json.string(text))],
      ),
    )
  | Some(_)
  | None => arguments
  };

type declared = {
  toolCallId: string,
  tool: string,
  text: string,
};

let entryType = "pi-tool-manager.intents";

let encodeDeclared = declared =>
  Js.Json.object_(
    Js.Dict.fromList([
      ("toolCallId", Js.Json.string(declared.toolCallId)),
      ("tool", Js.Json.string(declared.tool)),
      ("intent", Js.Json.string(declared.text)),
    ]),
  );

let encode = declared =>
  Js.Json.object_(
    Js.Dict.fromList([
      (
        "intents",
        Js.Json.array(Array.of_list(List.map(encodeDeclared, declared))),
      ),
    ]),
  );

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

let decodeEntry = json => {
  let* fields = Decode.object_("entry", json);
  let* kind = Decode.field(Decode.string, "type", "entry", fields);
  let* customType =
    Decode.field(Decode.string, "customType", "entry", fields);
  if (kind == "custom" && customType == entryType) {
    let* data = Decode.field(Decode.object_, "data", "entry", fields);
    Decode.field(Decode.list(decodeDeclared), "intents", "entry.data", data);
  } else {
    Ok([]);
  };
};

let fromEntry = json => Result.value(decodeEntry(json), ~default=[]);
