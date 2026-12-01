type t =
  | NotConfigured
  | Invalid(string)
  | Active(Config.t, Session.t);

type auditSession = {
  cwd: string,
  id: string,
};

type audit = {
  session: option(auditSession),
  pending: Names.Map.t((Audit.call, float)),
  failed: bool,
};

let current = ref(NotConfigured);

let runningIntents = ref(Names.Map.empty);

let auditState =
  ref({
    session: None,
    pending: Names.Map.empty,
    failed: false,
  });

let logDirectoryPath = ref(None);

let get = () => current^;

let set = state => current := state;

let intents = () => runningIntents^;

let updateIntents = change => runningIntents := change(runningIntents^);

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
  | NotConfigured => Some(Config.key ++ " is not configured")
  | Invalid(message) =>
    Some(
      Printf.sprintf(
        "%s is disabled, fix its configuration: %s",
        Config.key,
        message,
      ),
    )
  };
