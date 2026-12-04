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

let intentLedger = ref(IntentLedger.empty);

let reportedSchemas = ref(Names.Set.empty);

let knownIntents = ref(Names.Map.empty);

let streamedIntents = ref(Names.Map.empty);

type streamedCall =
  | Taken(Intent.streamed)
  | Kept;

let streamedCalls = ref(Names.Map.empty);

let intentGroups = ref(IntentGroups.empty);

let runningIntentList = ref([]);

let shownWorkingMessage = ref(None);

let historyLimitShown = ref(None);

let auditState =
  ref({
    session: None,
    pending: Names.Map.empty,
    failed: false,
  });

let logDirectoryPath = ref(None);

let get = () => current^;

let set = state => current := state;

let startIntents = () => {
  intentLedger := IntentLedger.empty;
  reportedSchemas := Names.Set.empty;
  knownIntents := Names.Map.empty;
  streamedIntents := Names.Map.empty;
  streamedCalls := Names.Map.empty;
  intentGroups := IntentGroups.empty;
  runningIntentList := [];
  shownWorkingMessage := None;
  historyLimitShown := None;
};

let historyLimit = () => historyLimitShown^;

let setHistoryLimit = limit => historyLimitShown := limit;

let startRunning = (toolCallId, text) =>
  runningIntentList := runningIntentList^ @ [(toolCallId, text)];

let isRunning = toolCallId => List.mem_assoc(toolCallId, runningIntentList^);

let finishRunning = toolCallId =>
  runningIntentList := List.remove_assoc(toolCallId, runningIntentList^);

let clearRunning = () => runningIntentList := [];

let latestRunning = () =>
  switch (List.rev(runningIntentList^)) {
  | [(_, text), ..._] => Some(text)
  | [] => None
  };

let workingMessage = () => shownWorkingMessage^;

let setWorkingMessage = message => shownWorkingMessage := message;

let rememberIntents = declared =>
  knownIntents :=
    List.fold_left(
      (known, declared: IntentEntry.declared) =>
        Names.Map.add(declared.toolCallId, declared.text, known),
      knownIntents^,
      declared,
    );

let knownIntent = toolCallId => Names.Map.find_opt(toolCallId, knownIntents^);

let streamIntent = (toolCallId, text) =>
  streamedIntents := Names.Map.add(toolCallId, text, streamedIntents^);

let clearStreamedIntents = () => streamedIntents := Names.Map.empty;

let isStreamed = toolCallId => Names.Map.mem(toolCallId, streamedIntents^);

let streamCall = (toolCallId, call) =>
  streamedCalls := Names.Map.add(toolCallId, call, streamedCalls^);

let streamedCall = toolCallId =>
  Names.Map.find_opt(toolCallId, streamedCalls^);

let clearStreamedCalls = () => streamedCalls := Names.Map.empty;

let rememberGroup = toolCallIds =>
  intentGroups := IntentGroups.remember(intentGroups^, toolCallIds);

let joinGroup = toolCallId => {
  let (opened, groups) = IntentGroups.join(intentGroups^, toolCallId);
  intentGroups := groups;
  opened;
};

let closeGroup = () => intentGroups := IntentGroups.close(intentGroups^);

let group = first => IntentGroups.group(intentGroups^, first);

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
  | Active(config, _) => Config.shownIntents(config)
  | NotConfigured
  | Invalid(_) => Config.hiddenIntents
  };

let unavailableReason = state =>
  switch (state) {
  | Active(_) => None
  | NotConfigured => Some(Catalog.notConfigured)
  | Invalid(message) => Some(Catalog.invalidConfiguration(message))
  };
