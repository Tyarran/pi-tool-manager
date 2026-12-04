let apply = (pi, config, session, ~known) =>
  Pi.setActiveTools(
    pi,
    Array.of_list(
      Names.Set.elements(Session.selection(config, session, ~known)),
    ),
  );

let activeTools = pi =>
  Names.Set.of_list(Array.to_list(Pi.activeTools(pi)));

let sync = pi =>
  switch (State.get()) {
  | Active(config, session) =>
    let known = Tools.names(Tools.all(pi));
    if (Session.needsSync(config, session, ~known, ~active=activeTools(pi))) {
      apply(pi, config, session, ~known);
    };
  | NotConfigured
  | Invalid(_) => ()
  };

type decision =
  | Allowed
  | Blocked(string)
  | Confirm;

let noHints = {
  Policy.readOnly: None,
  destructive: None,
  openWorld: None,
};

let hintsOf = (tool: option(Pi.toolInfo)) =>
  switch (Option.bind(tool, tool => tool.annotations)) {
  | Some(annotations) => {
      Policy.readOnly: annotations.readOnlyHint,
      destructive: annotations.destructiveHint,
      openWorld: annotations.openWorldHint,
    }
  | None => noHints
  };

let block = reason =>
  Js.Undefined.return({
    Pi.block: true,
    reason,
  });

let permission = (config: Config.t, session: Session.t, ~hints, name) =>
  switch (Policy.decide(config.policy, ~preset=session.preset, ~hints, name)) {
  | Allow => Allowed
  | Ask => Confirm
  | Deny => Blocked(Catalog.denied(name))
  };

let intentBlock = (config: Config.t, call: Pi.toolCall, verdict) =>
  switch (verdict: IntentLedger.verdict, call.parentToolCallId) {
  | (Rejected(problem), _) =>
    Some(Catalog.intentProblem(call.toolName, problem))
  | (NoIntent, Some(_)) when config.intents && config.strictIntent =>
    Some(Catalog.inheritedIntentRequired(call.toolName))
  | (NoIntent | Intent(_), _) => None
  };

let decide = (config, session, tools, call: Pi.toolCall, verdict) =>
  if (!Session.allows(config, session, call.toolName)) {
    Blocked(Catalog.blocked(call.toolName));
  } else {
    switch (intentBlock(config, call, verdict)) {
    | Some(reason) => Blocked(reason)
    | None =>
      permission(
        config,
        session,
        ~hints=hintsOf(Tools.find(tools, call.toolName)),
        call.toolName,
      )
    };
  };

let confirm = (call: Pi.toolCall, ~intent, context: Pi.context) =>
  if (context.hasUI) {
    Pi.confirm(
      context.ui,
      Catalog.confirmTitle(call.toolName),
      Catalog.confirmMessage(~intent, ~arguments=call.input),
    )
    |> Js.Promise.then_(approved =>
         Js.Promise.resolve(
           approved
             ? Audit.Approved
             : Audit.Blocked(Catalog.notApproved(call.toolName)),
         )
       );
  } else {
    Js.Promise.resolve(
      Audit.Blocked(Catalog.confirmationUnavailable(call.toolName)),
    );
  };

let resultOf = (decision: Audit.decision) =>
  switch (decision) {
  | Allowed
  | Approved => Js.Undefined.empty
  | Blocked(reason) => block(reason)
  };

let audited = (context, call, ~intent, decision) => {
  AuditLog.decided(context, call, ~intent, decision);
  Js.Promise.resolve(resultOf(decision));
};

let check = (pi, call, context) =>
  switch (State.get()) {
  | Active(config, session) =>
    let tools = Tools.all(pi);
    let verdict =
      config.intents
        ? IntentMiddleware.claim(tools, call) : IntentLedger.NoIntent;
    let intent = IntentLedger.intentOf(verdict);
    (
      switch (decide(config, session, tools, call, verdict)) {
      | Allowed => Js.Promise.resolve(Audit.Allowed)
      | Blocked(reason) => Js.Promise.resolve(Audit.Blocked(reason))
      | Confirm => confirm(call, ~intent, context)
      }
    )
    |> Js.Promise.then_(audited(context, call, ~intent));
  | NotConfigured
  | Invalid(_) => Js.Promise.resolve(Js.Undefined.empty)
  };

let register = pi => {
  Pi.onBeforeAgentStart(pi, (_event, _context) => sync(pi));
  Pi.onTurnStart(pi, (_event, _context) => sync(pi));
  Pi.onToolCall(pi, (call, context) => check(pi, call, context));
  Pi.onToolExecutionEnd(pi, (ended, context) =>
    AuditLog.finished(context, ended)
  );
};
