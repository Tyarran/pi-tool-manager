type tool = {
  name: string,
  description: string,
};

type found = {
  name: string,
  description: string,
  schema: Js.Json.t,
};

let callDescription: (~guidelines: list(string), list(tool)) => string;

let foundTools: list(found) => string;

let expectedParameters: (~name: string, Js.Json.t) => string;

let intentRequired: string => string;

let denied: string => string;

let notApproved: string => string;

let confirmationUnavailable: string => string;

let confirmTitle: string => string;

let summary: (~maxLength: int, Js.Json.t) => string;

let confirmMessage:
  (~intent: option(string), ~arguments: Js.Json.t) => string;

let auditFailed: string => string;

let notConfigured: string;

let invalidConfiguration: string => string;

let activeTools: Names.Set.t => string;

let blocked: string => string;
