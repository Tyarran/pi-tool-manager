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

let knownIntents = ref(Names.Map.empty);

let streamedIntents = ref(Names.Map.empty);

let intentGroups = ref(Names.Map.empty);

let runningIntentList = ref([]);

let historyLimitShown = ref(None);

let openGroup = ref(None);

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
  knownIntents := Names.Map.empty;
  streamedIntents := Names.Map.empty;
  intentGroups := Names.Map.empty;
  openGroup := None;
  runningIntentList := [];
  historyLimitShown := None;
};

let historyLimit = () => historyLimitShown^;

let setHistoryLimit = limit => historyLimitShown := limit;

let runningIntents = () => runningIntentList^;

let updateRunningIntents = change =>
  runningIntentList := change(runningIntentList^);

let rememberIntents = declared =>
  knownIntents :=
    List.fold_left(
      (known, declared: Intent.declared) =>
        Names.Map.add(declared.toolCallId, declared.text, known),
      knownIntents^,
      declared,
    );

let knownIntent = toolCallId => Names.Map.find_opt(toolCallId, knownIntents^);

let streamIntent = (toolCallId, text) =>
  streamedIntents := Names.Map.add(toolCallId, text, streamedIntents^);

let clearStreamedIntents = () => streamedIntents := Names.Map.empty;

let isStreamed = toolCallId => Names.Map.mem(toolCallId, streamedIntents^);

let rememberGroup = toolCallIds =>
  switch (toolCallIds) {
  | [first, ..._] =>
    intentGroups := Names.Map.add(first, toolCallIds, intentGroups^)
  | [] => ()
  };

let joinGroup = toolCallId =>
  switch (openGroup^) {
  | Some(first) =>
    let members =
      Option.value(Names.Map.find_opt(first, intentGroups^), ~default=[]);
    intentGroups :=
      Names.Map.add(first, members @ [toolCallId], intentGroups^);
    false;
  | None =>
    openGroup := Some(toolCallId);
    rememberGroup([toolCallId]);
    true;
  };

let closeGroup = () => openGroup := None;

let group = first =>
  Option.value(Names.Map.find_opt(first, intentGroups^), ~default=[first]);

let displayedIntent = toolCallId =>
  switch (knownIntent(toolCallId)) {
  | Some(text) => Some(text)
  | None => Names.Map.find_opt(toolCallId, streamedIntents^)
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

let intentsEnabled = () =>
  switch (current^) {
  | Active(config, _) => config.intents
  | NotConfigured
  | Invalid(_) => false
  };

let showIntents = () =>
  switch (current^) {
  | Active(config, _) when config.intents => config.showIntents
  | Active(_)
  | NotConfigured
  | Invalid(_) => {
      Config.conversation: false,
      workingMessage: false,
    }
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
