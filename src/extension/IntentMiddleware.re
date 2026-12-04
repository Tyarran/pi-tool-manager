let isActive = State.intentsEnabled;

let report = (context: Pi.context, name, unsupported) =>
  if (!State.isReported(name)) {
    State.markReported(name);
    Pi.notify(
      context.ui,
      Catalog.unsupportedSchema(name, unsupported),
      `warning,
    );
  };

let enrichDeclaration = (context, ~name, parameters) =>
  switch (IntentSchema.enrich(parameters)) {
  | Ok(enriched) => enriched === parameters ? None : Some(enriched)
  | Error(unsupported) =>
    report(context, name, unsupported);
    None;
  };

let restoreIntents = message =>
  Transcript.replaceArguments(message, call =>
    Option.bind(
      State.knownIntent(call.id),
      text => {
        let restored = Intent.restore(call.arguments, text);
        restored === call.arguments ? None : Some(restored);
      },
    )
  );

let projectMessage = (context, message) =>
  switch (
    Transcript.replaceDeclarations(message, enrichDeclaration(context))
  ) {
  | Some(enriched) => Some(enriched)
  | None => restoreIntents(message)
  };

let project = (transcript: Pi.transcript, context) =>
  if (isActive()) {
    let projected = Array.map(projectMessage(context), transcript.messages);
    Array.exists(Option.is_some, projected)
      ? Js.Undefined.return({
          Pi.messages:
            Array.mapi(
              (index, message) =>
                Option.value(message, ~default=transcript.messages[index]),
              projected,
            ),
        })
      : Js.Undefined.empty;
  } else {
    Js.Undefined.empty;
  };

type taken = {
  call: Transcript.toolCall,
  declaration: Intent.declaration,
  arguments: Js.Json.t,
};

let declare = ({ call, declaration, _ }) =>
  State.updateIntents(ledger =>
    IntentLedger.declare(
      ledger,
      ~toolCallId=call.id,
      ~tool=call.name,
      declaration,
    )
  );

let declaredOf = ({ call, declaration, _ }) =>
  switch (declaration) {
  | Given(text) =>
    Some({
      IntentEntry.toolCallId: call.id,
      tool: call.name,
      text,
    })
  | Invalid(_) => None
  };

let persist = (pi, taken) =>
  switch (List.filter_map(declaredOf, taken)) {
  | [] => ()
  | declared =>
    State.rememberIntents(declared);
    Pi.appendEntry(pi, IntentEntry.entryType, IntentEntry.encode(declared));
  };

let streamedOf = (call: Transcript.toolCall) =>
  switch (State.streamedCall(call.id)) {
  | Some(Taken(streamed)) => Some(streamed)
  | Some(Kept)
  | None => None
  };

let takeIntents = (tools, calls) =>
  calls
  |> List.filter((call: Transcript.toolCall) =>
       Tools.takesIntent(tools, call.name)
     )
  |> List.map((call: Transcript.toolCall) => {
       let (declaration, arguments) =
         Intent.settle(~streamed=streamedOf(call), call.arguments);
       {
         call,
         declaration,
         arguments,
       };
     });

let withoutIntents = (message, taken) =>
  Transcript.replaceArguments(message, call =>
    List.find_opt(
      taken => taken.call.id == call.id && taken.arguments !== call.arguments,
      taken,
    )
    |> Option.map(taken => taken.arguments)
  );

let strip = (pi, finalized: Pi.finalized, _context) =>
  switch (Transcript.toolCalls(finalized.message)) {
  | [_, ..._] as calls when isActive() =>
    let taken = takeIntents(Tools.all(pi), calls);
    List.iter(declare, taken);
    persist(pi, taken);
    State.clearStreamedIntents();
    State.clearStreamedCalls();
    switch (withoutIntents(finalized.message, taken)) {
    | Some(message) => Js.Undefined.return({ Pi.message: message })
    | None => Js.Undefined.empty
    };
  | [_, ..._]
  | [] => Js.Undefined.empty
  };

let claim = (tools, call: Pi.toolCall) =>
  if (isActive()) {
    let (verdict, ledger) =
      IntentLedger.claim(
        State.intents(),
        ~toolCallId=call.toolCallId,
        ~tool=call.toolName,
        ~parentToolCallId=call.parentToolCallId,
        ~required=Tools.takesIntent(tools, call.toolName),
      );
    State.updateIntents(_ => ledger);
    verdict;
  } else {
    IntentLedger.NoIntent;
  };

let load = (context: Pi.context) =>
  Pi.entries(context.sessionManager)
  |> Array.iter(entry => {
       let declared = IntentEntry.fromEntry(entry);
       State.rememberIntents(declared);
       State.rememberGroup(
         List.map(
           (declared: IntentEntry.declared) => declared.toolCallId,
           declared,
         ),
       );
     });

let showStreamed = (pi, call: Transcript.toolCall, text) => {
  let opened = !State.isStreamed(call.id);
  State.streamIntent(call.id, text);
  if (opened && State.showIntents().conversation && State.joinGroup(call.id)) {
    Pi.appendEntry(
      pi,
      IntentBlock.entryType,
      IntentBlock.encode({ firstToolCallId: call.id }),
    );
  };
};

let takesStreamedIntent = (tools, call: Transcript.toolCall) =>
  switch (State.streamedCall(call.id)) {
  | Some(Taken(_)) => true
  | Some(Kept) => false
  | None =>
    let takes = Tools.takesIntent(Lazy.force(tools), call.name);
    if (!takes) {
      State.streamCall(call.id, Kept);
    };
    takes;
  };

let followCall = (pi, tools, call: Transcript.toolCall) =>
  switch (Intent.read(call.arguments)) {
  | Invalid(Missing) => ()
  | Given(_)
  | Invalid(Blank | NotAString) when takesStreamedIntent(tools, call) =>
    let declaration = Intent.remove(call.arguments);
    State.streamCall(
      call.id,
      Taken({
        declaration,
        arguments: call.arguments,
      }),
    );
    switch (declaration) {
    | Given(text) => showStreamed(pi, call, text)
    | Invalid(_) => ()
    };
  | Given(_)
  | Invalid(Blank | NotAString) => ()
  };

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

let follow = (pi, update: Pi.messageUpdate, _context) =>
  if (isActive()) {
    let tools = lazy(Tools.all(pi));
    List.iter(followCall(pi, tools), Transcript.toolCalls(update.message));
  };

let intentText = (theme, texts) =>
  texts
  |> List.map(text => PiTui.fg(theme, "muted", {js|◆ |js} ++ text))
  |> String.concat("\n");

let render = (entry, _options, theme) =>
  switch (IntentBlock.fromEntry(entry)) {
  | Some(block) =>
    let lines = PiTui.line("");
    Js.Undefined.return(
      PiTui.live(() =>
        switch (
          State.showIntents().conversation,
          List.filter_map(
            State.displayedIntent,
            State.group(block.firstToolCallId),
          ),
        ) {
        | (false, _)
        | (true, []) => None
        | (true, texts) =>
          PiTui.setText(lines, intentText(theme, texts));
          Some(lines);
        }
      ),
    );
  | None => Js.Undefined.empty
  };

let finish = (pi, finalized, context) => {
  State.closeGroup();
  strip(pi, finalized, context);
};

let register = pi => {
  Pi.registerEntryRenderer(pi, IntentBlock.entryType, render);
  Pi.onContextWithSystem(pi, project);
  Pi.onMessageUpdate(pi, follow(pi));
  Pi.onMessageEnd(pi, finish(pi));
  Pi.onToolExecutionEnd(pi, (ended, _context) =>
    State.updateIntents(ledger =>
      IntentLedger.finish(ledger, ended.toolCallId)
    )
  );
  Pi.onTurnEnd(
    pi,
    (_event, _context) => {
      State.closeGroup();
      State.clearStreamedCalls();
      State.updateIntents(IntentLedger.clear);
    },
  );
};
