let ( let* ) = Result.bind;

type kind =
  | SwitchPreset
  | AddTools
  | RemoveTools;

type change =
  | Preset(string)
  | Adjust(list(Selection.modifier));

type t = {
  source: string,
  notify: bool,
  change,
};

type failure = {
  origin: option(string),
  reason: string,
};

let kinds = [SwitchPreset, AddTools, RemoveTools];

let channel = kind =>
  switch (kind) {
  | SwitchPreset => "tool-manager:switch-preset"
  | AddTools => "tool-manager:add-tools"
  | RemoveTools => "tool-manager:remove-tools"
  };

let ready = "tool-manager:ready";

let path = "request";

let nonEmptyString = (path, json) => {
  let* text = Decode.string(path, json);
  String.trim(text) == ""
    ? Decode.fail(path, "must not be empty") : Ok(text);
};

let toolNames = (path, json) => {
  let* names = Decode.list(Decode.string, path, json);
  let* () = names == [] ? Decode.fail(path, "must not be empty") : Ok();
  Selection.parseNames(names)
  |> Result.map_error(message => path ++ " " ++ message)
  |> Result.map(Names.Set.elements);
};

let decodeChange = (kind, fields) =>
  switch (kind) {
  | SwitchPreset =>
    Decode.field(nonEmptyString, "preset", path, fields)
    |> Result.map(name => Preset(name))
  | AddTools =>
    Decode.field(toolNames, "tools", path, fields)
    |> Result.map(names =>
         Adjust(List.map(name => Selection.Add(name), names))
       )
  | RemoveTools =>
    Decode.field(toolNames, "tools", path, fields)
    |> Result.map(names =>
         Adjust(List.map(name => Selection.Remove(name), names))
       )
  };

let decodeRequest = (kind, source, fields) => {
  let* notify =
    Decode.fieldOr(Decode.bool, "notify", ~default=false, path, fields);
  let* change = decodeChange(kind, fields);
  Ok({
    source,
    notify,
    change,
  });
};

let decode = (kind, json) =>
  switch (Decode.object_(path, json)) {
  | Error(reason) =>
    Error({
      origin: None,
      reason,
    })
  | Ok(fields) =>
    switch (Decode.field(nonEmptyString, "source", path, fields)) {
    | Error(reason) =>
      Error({
        origin: None,
        reason,
      })
    | Ok(source) =>
      decodeRequest(kind, source, fields)
      |> Result.map_error(reason =>
           {
             origin: Some(source),
             reason,
           }
         )
    }
  };
