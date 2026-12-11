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

let kinds: list(kind);

let channel: kind => string;

let ready: string;

let decode: (kind, Js.Json.t) => result(t, failure);
