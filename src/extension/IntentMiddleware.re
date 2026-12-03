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
  | declared => Pi.appendEntry(pi, Intent.entryType, Intent.encode(declared))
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

let register = pi => {
  Pi.onContextWithSystem(pi, project);
  Pi.onMessageEnd(pi, strip(pi));
  Pi.onToolExecutionEnd(pi, (ended, _context) =>
    State.updateIntents(ledger =>
      IntentLedger.finish(ledger, ended.toolCallId)
    )
  );
  Pi.onTurnEnd(pi, (_event, _context) =>
    State.updateIntents(IntentLedger.clear)
  );
};
