let object_ = fields => Js.Json.object_(Js.Dict.fromList(fields));

let strings = items => Js.Json.stringArray(Array.of_list(items));

let stringField = (fields, key) =>
  Option.bind(Js.Dict.get(fields, key), Js.Json.decodeString);

let entries = fields => Array.to_list(Js.Dict.entries(fields));

let withField = (fields, key, value) =>
  Js.Json.object_(
    Js.Dict.fromArray(
      Array.map(
        ((name, current)) => (name, name == key ? value : current),
        Js.Dict.entries(fields),
      ),
    ),
  );

let without = (fields, key) =>
  object_(List.filter(((name, _)) => name != key, entries(fields)));

[@mel.scope "Reflect"]
external deleteProperty: (Js.Dict.t(Js.Json.t), string) => bool =
  "deleteProperty";

let remove = (fields, key) => ignore(deleteProperty(fields, key));

let appended = (fields, key, value) =>
  object_(entries(fields) @ [(key, value)]);

let firstPresent = (keys, fields) =>
  List.find_opt(key => Option.is_some(Js.Dict.get(fields, key)), keys);
