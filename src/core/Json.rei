let object_: list((string, Js.Json.t)) => Js.Json.t;

let strings: list(string) => Js.Json.t;

let stringField: (Js.Dict.t(Js.Json.t), string) => option(string);

let withField: (Js.Dict.t(Js.Json.t), string, Js.Json.t) => Js.Json.t;

let without: (Js.Dict.t(Js.Json.t), string) => Js.Json.t;

[@mel.scope "Reflect"]
external remove: (Js.Dict.t(Js.Json.t), string) => unit = "deleteProperty";

let appended: (Js.Dict.t(Js.Json.t), string, Js.Json.t) => Js.Json.t;

let firstPresent: (list(string), Js.Dict.t(Js.Json.t)) => option(string);
