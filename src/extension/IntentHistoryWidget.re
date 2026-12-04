let key = "pi-tool-manager.intent-history";

let limit = 10;

let line = (theme, item: IntentHistory.item) =>
  PiTui.fg(theme, "dim", IntentHistory.clock(item.time))
  ++ " "
  ++ PiTui.fg(theme, "accent", item.tool)
  ++ PiTui.fg(theme, "muted", {js| · |js} ++ item.text);

let content = (items, _tui, theme) =>
  PiTui.line(
    switch (items) {
    | [] => PiTui.fg(theme, "muted", Catalog.noIntents)
    | [_, ..._] => String.concat("\n", List.map(line(theme), items))
    },
  );

let draw = (context: Pi.context) =>
  Pi.setWidget(
    context.ui,
    key,
    Some(
      content(
        IntentHistory.recent(
          ~limit,
          Array.to_list(Pi.branch(context.sessionManager)),
        ),
      ),
    ),
  );

let refresh = (_event, context) =>
  if (State.isHistoryShown()) {
    draw(context);
  };

let toggle = (_args, context: Pi.context) =>
  switch (State.get()) {
  | Active(_) when State.isHistoryShown() =>
    State.setHistoryShown(false);
    Pi.setWidget(context.ui, key, None);
  | Active(_) =>
    State.setHistoryShown(true);
    draw(context);
  | (NotConfigured | Invalid(_)) as state =>
    Option.iter(
      message => Pi.notify(context.ui, message, `error),
      State.unavailableReason(state),
    )
  };

let register = pi => {
  Pi.registerCommand(
    pi,
    "tool-intents",
    {
      description: "Show or hide the latest intents of the session above the editor",
      handler: toggle,
    },
  );
  Pi.onMessageEnd(
    pi,
    (_finalized, context) => {
      refresh((), context);
      Js.Undefined.empty;
    },
  );
  Pi.onSessionTree(pi, refresh);
};
