let start: Pi.context => unit;

let decided: (Pi.context, Pi.toolCall, Audit.decision) => unit;

let finished: (Pi.context, Pi.toolResult) => unit;

let selectionChanged: (Pi.context, Names.Set.t) => unit;
