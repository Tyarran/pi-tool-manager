type declared = {
  toolCallId: string,
  tool: string,
  text: string,
};

let entryType: string;

let encode: list(declared) => Js.Json.t;

let fromEntry: Js.Json.t => list(declared);
