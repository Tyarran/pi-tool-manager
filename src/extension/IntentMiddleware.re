let isActive = () =>
  switch (State.get()) {
  | Active(_) => true
  | NotConfigured
  | Invalid(_) => false
  };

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

let declaredIntents = (context: Pi.context) =>
  Pi.branch(context.sessionManager)
  |> Array.to_list
  |> List.concat_map(Intent.fromEntry)
  |> List.fold_left(
       (intents, declared: Intent.declared) =>
         Names.Map.add(declared.toolCallId, declared.text, intents),
       Names.Map.empty,
     );

let restoreIntents = (intents, message) =>
  Transcript.replaceArguments(message, call =>
    Option.bind(
      Names.Map.find_opt(call.id, intents),
      text => {
        let restored = Intent.restore(call.arguments, text);
        restored === call.arguments ? None : Some(restored);
      },
    )
  );

let projectMessage = (context, intents, message) =>
  switch (
    Transcript.replaceDeclarations(message, enrichDeclaration(context))
  ) {
  | Some(enriched) => Some(enriched)
  | None => restoreIntents(intents, message)
  };

let project = (transcript: Pi.transcript, context) =>
  if (isActive()) {
    let intents = declaredIntents(context);
    let projected =
      Array.map(projectMessage(context, intents), transcript.messages);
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
      Intent.toolCallId: call.id,
      tool: call.name,
      text,
    })
  | Missing
  | Blank
  | NotAString => None
  };

let persist = (pi, taken) =>
  switch (List.filter_map(declaredOf, taken)) {
  | [] => ()
  | declared =>
    State.rememberIntents(declared);
    Pi.appendEntry(pi, Intent.entryType, Intent.encode(declared));
  };

let takeIntents = (tools, calls) =>
  calls
  |> List.filter((call: Transcript.toolCall) =>
       Tools.takesIntent(tools, call.name)
     )
  |> List.map((call: Transcript.toolCall) => {
       let (declaration, arguments) = Intent.take(call.arguments);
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
    switch (withoutIntents(finalized.message, taken)) {
    | Some(message) => Js.Undefined.return({ Pi.message: message })
    | None => Js.Undefined.empty
    };
  | [_, ..._]
  | [] => Js.Undefined.empty
  };

let claim = (tools, call: Pi.toolCall) => {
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
};

let load = (context: Pi.context) =>
  Pi.entries(context.sessionManager)
  |> Array.iter(entry => {
       let declared = Intent.fromEntry(entry);
       State.rememberIntents(declared);
       State.rememberGroup(
         List.map(
           (declared: Intent.declared) => declared.toolCallId,
           declared,
         ),
       );
     });

let streamedText = (call: Transcript.toolCall) =>
  switch (Intent.take(call.arguments)) {
  | (Given(text), _) => Some(text)
  | (Missing | Blank | NotAString, _) => None
  };

let startStreaming = (pi, call: Transcript.toolCall, text) =>
  if (Tools.takesIntent(Tools.all(pi), call.name)) {
    State.streamIntent(call.id, text);
    if (State.showIntents().conversation && State.joinGroup(call.id)) {
      Pi.appendEntry(
        pi,
        Intent.blockEntryType,
        Intent.encodeBlock({ firstToolCallId: call.id }),
      );
    };
  };

let streamIntent = (pi, call: Transcript.toolCall) =>
  switch (streamedText(call)) {
  | Some(text) when State.isStreamed(call.id) =>
    State.streamIntent(call.id, text)
  | Some(text) => startStreaming(pi, call, text)
  | None => ()
  };

let follow = (pi, update: Pi.messageUpdate, _context) =>
  switch (
    isActive(),
    update.assistantMessageEvent.kind,
    Option.bind(update.assistantMessageEvent.contentIndex, index =>
      Transcript.toolCallAt(update.message, index)
    ),
  ) {
  | (true, "toolcall_delta" | "toolcall_end", Some(call)) =>
    streamIntent(pi, call)
  | (true | false, _, _) => ()
  };

let intentLines = (theme, texts) =>
  texts
  |> List.map(text => PiTui.fg(theme, "muted", {js|◆ |js} ++ text))
  |> String.concat("\n")
  |> PiTui.line;

let render = (entry, _options, theme) =>
  switch (Intent.blockOf(entry)) {
  | Some(block) =>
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
        | (true, texts) => Some(intentLines(theme, texts))
        }
      ),
    )
  | None => Js.Undefined.empty
  };

let finish = (pi, finalized, context) => {
  State.closeGroup();
  strip(pi, finalized, context);
};

let register = pi => {
  Pi.registerEntryRenderer(pi, Intent.blockEntryType, render);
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
      State.updateIntents(IntentLedger.clear);
    },
  );
};
