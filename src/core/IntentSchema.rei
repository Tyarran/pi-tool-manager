type unsupported =
  | NotAnObject
  | Collision
  | Keyword(string);

let enrich: Js.Json.t => result(Js.Json.t, unsupported);

let takesIntent: Js.Json.t => bool;
