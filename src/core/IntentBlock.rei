type t = {firstToolCallId: string};

let entryType: string;

let encode: t => Js.Json.t;

let fromEntry: Js.Json.t => option(t);
