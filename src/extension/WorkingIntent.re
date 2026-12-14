let isActive = () => State.showIntents().workingMessage;

let show = (context: Pi.context, message) => {
  State.setWorkingMessage(message);
  Pi.setWorkingMessage(context.ui, message);
};

let showRunning = context => show(context, State.latestRunning());

let streamedCall = (update: Pi.messageUpdate) =>
  switch (update.assistantMessageEvent.kind) {
  | "toolcall_start"
  | "toolcall_delta"
  | "toolcall_end" =>
    Option.bind(
      update.assistantMessageEvent.contentIndex,
      Transcript.toolCallAt(update.message),
    )
  | _ => None
  };

let follow = (update, context) =>
  switch (isActive(), streamedCall(update)) {
  | (true, Some(call)) =>
    switch (State.displayedIntent(call.id)) {
    | Some(text) when State.workingMessage() != Some(text) =>
      show(context, Some(text))
    | Some(_)
    | None => ()
    }
  | (true | false, _) => ()
  };

let start = (started: Pi.toolExecutionStart, context) =>
  switch (started.parentToolCallId, State.knownIntent(started.toolCallId)) {
  | (None, Some(text)) when isActive() =>
    State.startRunning(started.toolCallId, text);
    showRunning(context);
  | (None | Some(_), _) => ()
  };

let finish = (ended: Pi.toolExecutionEnd, context) =>
  if (State.isRunning(ended.toolCallId)) {
    State.finishRunning(ended.toolCallId);
    showRunning(context);
  };

let reset = (_event, context) => {
  State.clearRunning();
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
