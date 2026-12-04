type t =
  | NotConfigured
  | Invalid(string)
  | Active(Config.t, Session.t);

type auditSession = {
  id: string,
  path: string,
};

type audit = {
  session: option(auditSession),
  pending: Names.Map.t((Audit.call, float)),
  failed: bool,
};

let get: unit => t;

let set: t => unit;

let startIntents: (~sessionId: string) => unit;

let intents: unit => IntentLedger.t;

let updateIntents: (IntentLedger.t => IntentLedger.t) => unit;

let rememberIntents: list(Intent.declared) => unit;

let knownIntent: string => option(string);

let streamIntent: (string, string) => unit;

let clearStreamedIntents: unit => unit;

let isStreamed: string => bool;

let rememberGroup: list(string) => unit;

let joinGroup: string => bool;

let closeGroup: unit => unit;

let historyLimit: unit => option(int);

let setHistoryLimit: option(int) => unit;

let runningIntents: unit => list((string, string));

let updateRunningIntents:
  (list((string, string)) => list((string, string))) => unit;

let group: string => list(string);

let displayedIntent: string => option(string);

let isReported: string => bool;

let markReported: string => unit;

let audit: unit => audit;

let updateAudit: (audit => audit) => unit;

let logDirectory: unit => option(string);

let setLogDirectory: string => unit;

let fromSettings: Js.Dict.t(Js.Json.t) => t;

let intentsEnabled: unit => bool;

let showIntents: unit => Config.showIntents;

let selection: (~known: Names.Set.t) => Names.Set.t;

let unavailableReason: t => option(string);
