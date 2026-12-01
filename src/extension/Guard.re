let apply = (pi, config, session, ~known) =>
  Pi.setActiveTools(
    pi,
    Array.of_list(
      Names.Set.elements(Session.active(config, session, ~known)),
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

let bypassesIntent = (tool, call: Pi.toolCall) =>
  !Names.Set.mem(call.toolName, Proxy.tools)
  && Option.fold(~none=true, ~some=Tools.callable, tool)
  && !Option.fold(~none=false, ~some=Intent.isRunning, call.parentToolCallId);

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

let decide = (pi, call: Pi.toolCall) =>
  switch (State.get()) {
  | Active(config, session)
      when !Session.allows(config, session, call.toolName) =>
    Blocked(Catalog.blocked(call.toolName))
  | Active(config, session) when !Names.Set.mem(call.toolName, Proxy.tools) =>
    let tool = Tools.find(Tools.all(pi), call.toolName);
    config.strictIntent && bypassesIntent(tool, call)
      ? Blocked(Catalog.intentRequired(call.toolName))
      : permission(config, session, ~hints=hintsOf(tool), call.toolName);
  | Active(_)
  | NotConfigured
  | Invalid(_) => Allowed
  };

let confirm = (call: Pi.toolCall, context: Pi.context) =>
  if (context.hasUI) {
    Pi.confirm(
      context.ui,
      Catalog.confirmTitle(call.toolName),
      Catalog.confirmMessage(
        ~intent=Option.bind(call.parentToolCallId, Intent.of_),
        ~arguments=call.input,
      ),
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

let check = (pi, call, context) =>
  (
    switch (decide(pi, call)) {
    | Allowed => Js.Promise.resolve(Audit.Allowed)
    | Blocked(reason) => Js.Promise.resolve(Audit.Blocked(reason))
    | Confirm => confirm(call, context)
    }
  )
  |> Js.Promise.then_(decision => {
       AuditLog.decided(context, call, decision);
       Js.Promise.resolve(resultOf(decision));
     });

let register = pi => {
  Pi.onBeforeAgentStart(pi, (_event, _context) => sync(pi));
  Pi.onTurnStart(pi, (_event, _context) => sync(pi));
  Pi.onToolCall(pi, (call, context) => check(pi, call, context));
  Pi.onToolResult(pi, (result, context) =>
    AuditLog.finished(context, result)
  );
};
