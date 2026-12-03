let isActive = () =>
  switch (State.get()) {
  | Active(_) => true
  | NotConfigured
  | Invalid(_) => false
  };

let show = (context: Pi.context, message) =>
  Pi.setWorkingMessage(context.ui, message);

let latest = intents =>
  switch (List.rev(intents)) {
  | [(_, text), ..._] => Some(text)
  | [] => None
  };

let showRunning = context => show(context, latest(State.runningIntents()));

let follow = (update: Pi.messageUpdate, context) =>
  switch (
    isActive(),
    update.assistantMessageEvent.kind,
    Option.bind(update.assistantMessageEvent.contentIndex, index =>
      Transcript.toolCallAt(update.message, index)
    ),
  ) {
  | (true, "toolcall_delta" | "toolcall_end", Some(call)) =>
    Option.iter(
      text => show(context, Some(text)),
      State.displayedIntent(call.id),
    )
  | (true | false, _, _) => ()
  };

let start = (started: Pi.toolExecutionStart, context) =>
  switch (started.parentToolCallId, State.knownIntent(started.toolCallId)) {
  | (None, Some(text)) when isActive() =>
    State.updateRunningIntents(running =>
      running @ [(started.toolCallId, text)]
    );
    showRunning(context);
  | (None | Some(_), _) => ()
  };

let finish = (ended: Pi.toolExecutionEnd, context) =>
  if (List.mem_assoc(ended.toolCallId, State.runningIntents())) {
    State.updateRunningIntents(List.remove_assoc(ended.toolCallId));
    showRunning(context);
  };

let reset = (_event, context) => {
  State.updateRunningIntents(_ => []);
  if (isActive()) {
    show(context, None);
  };
};

let register = pi => {
  Pi.onMessageUpdate(pi, follow);
  Pi.onToolExecutionStart(pi, start);
  Pi.onToolExecutionEnd(pi, finish);
  Pi.onTurnEnd(pi, reset);
  Pi.onAgentEnd(pi, reset);
};
