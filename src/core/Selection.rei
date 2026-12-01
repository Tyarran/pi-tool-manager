type modifier =
  | Add(string)
  | Remove(string);

type preset = {
  replacement: option(Names.Set.t),
  modifiers: list(modifier),
};

let parseNames: list(string) => result(Names.Set.t, string);

let parsePreset: list(string) => result(preset, string);

let parseModifiers: list(string) => result(list(modifier), string);

let modifierName: modifier => string;

let expandAll: (~known: Names.Set.t, Names.Set.t) => Names.Set.t;

let apply: (~known: Names.Set.t, Names.Set.t, list(modifier)) => Names.Set.t;

let resolve: (~known: Names.Set.t, ~base: Names.Set.t, preset) => Names.Set.t;

let referencedNames: preset => Names.Set.t;
