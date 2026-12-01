type session = {
  cwd: string,
  id: string,
};

let session = ref(None);

let pending = ref(Names.Map.empty);

let failed = ref(false);

let start = (context: Pi.context) => {
  session :=
    Some({
      cwd: context.cwd,
      id: Pi.sessionId(context.sessionManager),
    });
  pending := Names.Map.empty;
  failed := false;
};

let active = () =>
  switch (State.get(), session^) {
  | (Active(config, current), Some(session)) =>
    Option.map(audit => (audit, current, session), config.audit)
  | (Active(_) | NotConfigured | Invalid(_), _) => None
  };

let expandHome = file =>
  String.length(file) >= 2 && String.sub(file, 0, 2) == "~/"
    ? Node.joinPath(
        Node.homedir(),
        String.sub(file, 2, String.length(file) - 2),
      )
    : file;

let timestamp = () => Js.Date.toISOString(Js.Date.make());

let write = (context: Pi.context, (audit: Audit.config, _, session), event) =>
  try(
    Node.appendFile(
      Node.resolvePath(session.cwd, expandHome(audit.file)),
      Js.Json.stringify(event) ++ "\n",
    )
  ) {
  | error =>
    if (! failed^) {
      failed := true;
      Pi.notify(
        context.ui,
        Catalog.auditFailed(
          Option.bind(Js.Exn.asJsExn(error), Js.Exn.message)
          |> Option.value(~default="unknown error"),
        ),
        `warning,
      );
    }
  };

let callEvent = ((audit, _, session), call, outcome) =>
  Audit.callEvent(
    audit,
    ~timestamp=timestamp(),
    ~sessionId=session.id,
    call,
    outcome,
  );

let decided = (context, toolCall: Pi.toolCall, decision) =>
  switch (active()) {
  | Some((_, current: Session.t, _) as target)
      when !Names.Set.mem(toolCall.toolName, Proxy.tools) =>
    let call = {
      Audit.tool: toolCall.toolName,
      toolCallId: toolCall.toolCallId,
      parentToolCallId: toolCall.parentToolCallId,
      intent: Option.bind(toolCall.parentToolCallId, Intent.of_),
      preset: current.preset,
      arguments: toolCall.input,
      decision,
    };
    switch (decision) {
    | Audit.Blocked(_) =>
      write(context, target, callEvent(target, call, NotRun))
    | Allowed
    | Approved =>
      pending :=
        Names.Map.add(toolCall.toolCallId, (call, Js.Date.now()), pending^)
    };
  | Some(_)
  | None => ()
  };

let finished = (context, result: Pi.toolResult) =>
  switch (Names.Map.find_opt(result.toolCallId, pending^), active()) {
  | (Some((call, startedAt)), Some(target)) =>
    pending := Names.Map.remove(result.toolCallId, pending^);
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

let modifierText = (modifier: Selection.modifier) =>
  switch (modifier) {
  | Add(name) => "+" ++ name
  | Remove(name) => "-" ++ name
  };

let selectionChanged = (context, tools) =>
  switch (active()) {
  | Some((_, current: Session.t, session) as target) =>
    write(
      context,
      target,
      Audit.selectionEvent(
        ~timestamp=timestamp(),
        ~sessionId=session.id,
        ~preset=current.preset,
        ~adjustments=List.map(modifierText, current.adjustments),
        Names.Set.elements(tools),
      ),
    )
  | None => ()
  };
