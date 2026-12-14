let parameter: string;

let description: string;

type source =
  | Declared
  | Inherited;

type t = {
  text: string,
  source,
};

type invalid =
  | Missing
  | Blank
  | NotAString;

type declaration =
  | Given(string)
  | Invalid(invalid);

let isDeclared: Js.Json.t => bool;

let read: Js.Json.t => declaration;

let take: Js.Json.t => (declaration, Js.Json.t);

type streamed = {
  declaration,
  arguments: Js.Json.t,
};

let remove: Js.Json.t => declaration;

let settle:
  (~streamed: option(streamed), Js.Json.t) => (declaration, Js.Json.t);

let restore: (Js.Json.t, string) => Js.Json.t;
