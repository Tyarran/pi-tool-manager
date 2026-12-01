type permission =
  | Allow
  | Ask
  | Deny;

type fallback =
  | Always(permission)
  | FromAnnotations;

type hints = {
  readOnly: option(bool),
  destructive: option(bool),
  openWorld: option(bool),
};

type t = {
  rules: Names.Map.t(permission),
  presets: Names.Map.t(Names.Map.t(permission)),
  fallback,
};

let empty: t;

let decode:
  (~presets: list(string), string, Js.Dict.t(Js.Json.t)) =>
  result(t, string);

let decide: (t, ~preset: option(string), ~hints: hints, string) => permission;
