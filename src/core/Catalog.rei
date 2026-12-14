let intentProblem: (string, IntentLedger.problem) => string;

let inheritedIntentRequired: string => string;

let unsupportedSchema: (string, IntentSchema.unsupported) => string;

let denied: string => string;

let notApproved: string => string;

let confirmationUnavailable: string => string;

let confirmTitle: string => string;

let summary: (~maxLength: int, Js.Json.t) => string;

let confirmMessage:
  (~intent: option(Intent.t), ~arguments: Js.Json.t) => string;

let auditFailed: string => string;

let notConfigured: string;

let noIntents: string;

let emptyCommand: string;

let clock: Js.Date.t => string;

let invalidConfiguration: string => string;

let selectionChange: (~before: Names.Set.t, ~after: Names.Set.t) => string;

let switchedPreset: string => string;

let toolChangeNotice:
  (~preset: option(string), ~before: Names.Set.t, ~after: Names.Set.t) =>
  option(string);

let blocked: string => string;

let extensionError: (~source: option(string), string) => string;
