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

type bus = {
  context: option(Pi.context),
  pending: list((BusRequest.kind, Js.Json.t)),
};

let get: unit => t;

let set: t => unit;

let startIntents: unit => unit;

let intents: unit => IntentLedger.t;

let updateIntents: (IntentLedger.t => IntentLedger.t) => unit;

let rememberIntents: list(IntentEntry.declared) => unit;

let knownIntent: string => option(string);

type streamedCall =
  | Taken(Intent.streamed)
  | Kept;

let streamCall: (string, streamedCall) => unit;

let streamedCall: string => option(streamedCall);

let clearStreamedCalls: unit => unit;

let streamedIntent: string => option(string);

let rememberGroup: list(string) => unit;

let joinGroup: string => bool;

let closeGroup: unit => unit;

let group: string => list(string);

let displayedIntent: string => option(string);

let historyLimit: unit => option(int);

let setHistoryLimit: option(int) => unit;

let startRunning: (string, string) => unit;

let isRunning: string => bool;

let finishRunning: string => unit;

let clearRunning: unit => unit;

let latestRunning: unit => option(string);

let workingMessage: unit => option(string);

let setWorkingMessage: option(string) => unit;

let isReported: string => bool;

let markReported: string => unit;

let audit: unit => audit;

let updateAudit: (audit => audit) => unit;

let bus: unit => bus;

let updateBus: (bus => bus) => unit;

let logDirectory: unit => option(string);

let setLogDirectory: string => unit;

let fromSettings: Js.Dict.t(Js.Json.t) => t;

let intentsEnabled: unit => bool;

let showIntents: unit => Config.showIntents;

let unavailableReason: t => option(string);
