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

let modifierText: modifier => string;

let expandAll: (~known: Names.Set.t, Names.Set.t) => Names.Set.t;

let apply: (~known: Names.Set.t, Names.Set.t, list(modifier)) => Names.Set.t;

let resolve: (~known: Names.Set.t, ~base: Names.Set.t, preset) => Names.Set.t;

let covers: (Names.Set.t, string) => bool;

let includes: (~base: bool, list(modifier), string) => bool;

let selects: (~base: Names.Set.t, preset, string) => bool;

let referencedNames: preset => Names.Set.t;

let checkKnown: (~known: Names.Set.t, Names.Set.t) => result(unit, string);

let checkModifiers:
  (~known: Names.Set.t, list(modifier)) => result(unit, string);
