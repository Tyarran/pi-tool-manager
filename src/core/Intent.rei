let parameter: string;

let description: string;

type source =
  | Declared
  | Inherited;

type t = {
  text: string,
  source,
};

type declaration =
  | Given(string)
  | Missing
  | Blank
  | NotAString;

let take: Js.Json.t => (declaration, Js.Json.t);

let restore: (Js.Json.t, string) => Js.Json.t;

type declared = {
  toolCallId: string,
  tool: string,
  text: string,
};

let entryType: string;

let encode: list(declared) => Js.Json.t;

let fromEntry: Js.Json.t => list(declared);

type block = {firstToolCallId: string};

let blockEntryType: string;

let encodeBlock: block => Js.Json.t;

let blockOf: Js.Json.t => option(block);
