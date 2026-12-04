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

let invalidConfiguration: string => string;

let activeTools: Names.Set.t => string;

let blocked: string => string;
