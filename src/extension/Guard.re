let knownTools = pi =>
  Pi.allTools(pi)
  |> Array.to_list
  |> List.map((tool: Pi.toolInfo) => tool.name)
  |> Names.Set.of_list;

let apply = (pi, config, session) =>
  Pi.setActiveTools(
    pi,
    Array.of_list(
      Names.Set.elements(
        Session.active(config, session, ~known=knownTools(pi)),
      ),
    ),
  );

let activeTools = pi =>
  Names.Set.of_list(Array.to_list(Pi.activeTools(pi)));

let sync = pi =>
  switch (State.get()) {
  | Active(config, session)
      when
        Session.needsSync(
          config,
          session,
          ~known=knownTools(pi),
          ~active=activeTools(pi),
        ) =>
    apply(pi, config, session)
  | Active(_)
  | NotConfigured
  | Invalid(_) => ()
  };

type decision =
  | Allowed
  | Blocked(string)
  | Confirm;

let toolInfo = (pi, name) =>
  Pi.allTools(pi)
  |> Array.to_list
  |> List.find_opt((tool: Pi.toolInfo) => tool.name == name);

let callable = (pi, name) =>
  Option.fold(~none=true, ~some=Pi.callable, toolInfo(pi, name));

let noHints = {
  Policy.readOnly: None,
  destructive: None,
  openWorld: None,
};

let hints = (pi, name) =>
  switch (Option.bind(toolInfo(pi, name), tool => tool.annotations)) {
  | Some(annotations) => {
      Policy.readOnly: annotations.readOnlyHint,
      destructive: annotations.destructiveHint,
      openWorld: annotations.openWorldHint,
    }
  | None => noHints
  };

let bypassesIntent = (pi, call: Pi.toolCall) =>
  !Names.Set.mem(call.toolName, Proxy.tools)
  && callable(pi, call.toolName)
  && !Option.fold(~none=false, ~some=Intent.isRunning, call.parentToolCallId);

let block = reason =>
  Js.Undefined.return({
    Pi.block: true,
    reason,
  });

let permission = (pi, config: Config.t, session: Session.t, name) =>
  switch (
    Policy.decide(
      config.policy,
      ~preset=session.preset,
      ~hints=hints(pi, name),
      name,
    )
  ) {
  | Allow => Allowed
  | Ask => Confirm
  | Deny => Blocked(Catalog.denied(name))
  };

let decide = (pi, call: Pi.toolCall) =>
  switch (State.get()) {
  | Active(config, session)
      when
        !
          Session.allows(
            config,
            session,
            ~known=knownTools(pi),
            call.toolName,
          ) =>
    Blocked(Catalog.blocked(call.toolName))
  | Active(config, _) when config.strictIntent && bypassesIntent(pi, call) =>
    Blocked(Catalog.intentRequired(call.toolName))
  | Active(config, session) when !Names.Set.mem(call.toolName, Proxy.tools) =>
    permission(pi, config, session, call.toolName)
  | Active(_)
  | NotConfigured
  | Invalid(_) => Allowed
  };

let maxArgumentsLength = 500;

let summarize = json => {
  let text = Js.Json.stringify(json);
  String.length(text) > maxArgumentsLength
    ? String.sub(text, 0, maxArgumentsLength) ++ "…" : text;
};

let confirm = (call: Pi.toolCall, context: Pi.context) =>
  if (context.hasUI) {
    Pi.confirm(
      context.ui,
      Catalog.confirmTitle(call.toolName),
      Catalog.confirmMessage(
        ~intent=Option.bind(call.parentToolCallId, Intent.of_),
        ~arguments=summarize(call.input),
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
