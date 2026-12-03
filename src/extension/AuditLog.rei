let start: Pi.context => unit;

let decided:
  (Pi.context, Pi.toolCall, ~intent: option(Intent.t), Audit.decision) => unit;

let finished: (Pi.context, Pi.toolExecutionEnd) => unit;

let selectionChanged: (Pi.context, Names.Set.t) => unit;
