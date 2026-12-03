type toolCall = {
  id: string,
  name: string,
  arguments: Js.Json.t,
};

let toolCalls: Js.Json.t => list(toolCall);

let toolCallAt: (Js.Json.t, int) => option(toolCall);

let replaceArguments:
  (Js.Json.t, toolCall => option(Js.Json.t)) => option(Js.Json.t);

let replaceDeclarations:
  (Js.Json.t, (~name: string, Js.Json.t) => option(Js.Json.t)) =>
  option(Js.Json.t);

let declarations: Js.Json.t => list((string, Js.Json.t));
