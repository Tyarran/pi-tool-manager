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

let callable = (pi, name) =>
  Pi.allTools(pi)
  |> Array.to_list
  |> List.find_opt((tool: Pi.toolInfo) => tool.name == name)
  |> Option.fold(~none=true, ~some=Pi.callable);

let bypassesIntent = (pi, call: Pi.toolCall) =>
  !Names.Set.mem(call.toolName, Proxy.tools)
  && callable(pi, call.toolName)
  && !Option.fold(~none=false, ~some=Intent.isRunning, call.parentToolCallId);

let block = reason =>
  Js.Undefined.return({
    Pi.block: true,
    reason,
  });

let check = (pi, call: Pi.toolCall) =>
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
    block(Catalog.blocked(call.toolName))
  | Active(config, _) when config.strictIntent && bypassesIntent(pi, call) =>
    block(Catalog.intentRequired(call.toolName))
  | Active(_)
  | NotConfigured
  | Invalid(_) => Js.Undefined.empty
  };

let register = pi => {
  Pi.onBeforeAgentStart(pi, (_event, _context) => sync(pi));
  Pi.onTurnStart(pi, (_event, _context) => sync(pi));
  Pi.onToolCall(pi, (call, _context) => check(pi, call));
};
