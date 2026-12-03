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

let current = ref(NotConfigured);

let intentLedger = ref(IntentLedger.empty(~sessionId=""));

let reportedSchemas = ref(Names.Set.empty);

let auditState =
  ref({
    session: None,
    pending: Names.Map.empty,
    failed: false,
  });

let logDirectoryPath = ref(None);

let get = () => current^;

let set = state => current := state;

let startIntents = (~sessionId) => {
  intentLedger := IntentLedger.empty(~sessionId);
  reportedSchemas := Names.Set.empty;
};

let intents = () => intentLedger^;

let updateIntents = change => intentLedger := change(intentLedger^);

let isReported = name => Names.Set.mem(name, reportedSchemas^);

let markReported = name =>
  reportedSchemas := Names.Set.add(name, reportedSchemas^);

let audit = () => auditState^;

let updateAudit = change => auditState := change(auditState^);

let logDirectory = () => logDirectoryPath^;

let setLogDirectory = directory => logDirectoryPath := Some(directory);

let fromSettings = settings =>
  switch (Config.decode(Js.Dict.get(settings, Config.key))) {
  | Ok(Some(config)) => Active(config, Session.start(config))
  | Ok(None) => NotConfigured
  | Error(message) => Invalid(message)
  };

let selection = (~known) =>
  switch (get()) {
  | Active(config, session) => Session.selection(config, session, ~known)
  | NotConfigured
  | Invalid(_) => Names.Set.empty
  };

let unavailableReason = state =>
  switch (state) {
  | Active(_) => None
  | NotConfigured => Some(Catalog.notConfigured)
  | Invalid(message) => Some(Catalog.invalidConfiguration(message))
  };
