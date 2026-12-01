type target = {
  audit: Audit.config,
  current: Session.t,
  session: State.auditSession,
};

let expandHome = file =>
  String.starts_with(~prefix="~/", file)
    ? Node.joinPath(
        Node.homedir(),
        String.sub(file, 2, String.length(file) - 2),
      )
    : file;

let sessionOf = (context: Pi.context) =>
  switch (State.get()) {
  | Active({ audit: Some(audit), _ }, _) =>
    Some({
      State.id: Pi.sessionId(context.sessionManager),
      path: Node.resolvePath(context.cwd, expandHome(audit.file)),
    })
  | Active({ audit: None, _ }, _)
  | NotConfigured
  | Invalid(_) => None
  };

let start = context =>
  State.updateAudit(_ =>
    {
      session: sessionOf(context),
      pending: Names.Map.empty,
      failed: false,
    }
  );

let active = () =>
  switch (State.get(), State.audit().session) {
  | (Active(config, current), Some(session)) =>
    Option.map(
      audit =>
        {
          audit,
          current,
          session,
        },
      config.audit,
    )
  | (Active(_) | NotConfigured | Invalid(_), _) => None
  };

let timestamp = () => Js.Date.toISOString(Js.Date.make());

let reportFailure = (context: Pi.context, error) =>
  if (!State.audit().failed) {
    State.updateAudit(audit =>
      {
        ...audit,
        failed: true,
      }
    );
    Pi.notify(
      context.ui,
      Catalog.auditFailed(Decode.exceptionMessage(error)),
      `warning,
    );
  };

let write = (context, target, event) =>
  try(Node.appendFile(target.session.path, Js.Json.stringify(event) ++ "\n")) {
  | error => reportFailure(context, error)
  };

let callEvent = (target, call, outcome) =>
  Audit.callEvent(
    target.audit,
    ~timestamp=timestamp(),
    ~sessionId=target.session.id,
    call,
    outcome,
  );

let remember = (toolCallId, call) =>
  State.updateAudit(audit =>
    {
      ...audit,
      pending:
        Names.Map.add(toolCallId, (call, Js.Date.now()), audit.pending),
    }
  );

let decided = (context, toolCall: Pi.toolCall, decision) =>
  switch (active()) {
  | Some(target) when !Names.Set.mem(toolCall.toolName, Proxy.tools) =>
    let call = {
      Audit.tool: toolCall.toolName,
      toolCallId: toolCall.toolCallId,
      parentToolCallId: toolCall.parentToolCallId,
      intent: Option.bind(toolCall.parentToolCallId, Intent.of_),
      preset: target.current.preset,
      arguments: toolCall.input,
      decision,
    };
    switch (decision) {
    | Audit.Blocked(_) =>
      write(context, target, callEvent(target, call, NotRun))
    | Allowed
    | Approved => remember(toolCall.toolCallId, call)
    };
  | Some(_)
  | None => ()
  };

let finished = (context, result: Pi.toolResult) =>
  switch (
    Names.Map.find_opt(result.toolCallId, State.audit().pending),
    active(),
  ) {
  | (Some((call, startedAt)), Some(target)) =>
    State.updateAudit(audit =>
      {
        ...audit,
        pending: Names.Map.remove(result.toolCallId, audit.pending),
      }
    );
    write(
      context,
      target,
      callEvent(
        target,
        call,
        Finished({
          durationMs: Js.Date.now() -. startedAt,
          isError: result.isError,
        }),
      ),
    );
  | (Some(_), None)
  | (None, _) => ()
  };

let selectionChanged = (context, tools) =>
  switch (active()) {
  | Some(target) =>
    write(
      context,
      target,
      Audit.selectionEvent(
        ~timestamp=timestamp(),
        ~sessionId=target.session.id,
        ~preset=target.current.preset,
        ~adjustments=target.current.adjustments,
        Names.Set.elements(tools),
      ),
    )
  | None => ()
  };
