let key = "pi-tool-manager.intent-history";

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

let draw = (context: Pi.context, ~limit) => {
  State.setHistoryLimit(Some(limit));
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
};

let hide = (context: Pi.context) => {
  State.setHistoryLimit(None);
  Pi.setWidget(context.ui, key, None);
};

let refresh = (_event, context) =>
  Option.iter(limit => draw(context, ~limit), State.historyLimit());

let answer = (config: Config.t, context: Pi.context, request) =>
  switch (request: CommandParser.historyRequest, State.historyLimit()) {
  | (Toggle, Some(_)) => hide(context)
  | (Toggle, None) => draw(context, ~limit=config.intentHistory.limit)
  | (Show(limit), _) => draw(context, ~limit)
  };

let toggle = (args, context: Pi.context) =>
  switch (State.get()) {
  | Active(config, _) =>
    switch (CommandParser.historyRequest(args)) {
    | Ok(request) => answer(config, context, request)
    | Error(message) => Pi.notify(context.ui, message, `error)
    }
  | (NotConfigured | Invalid(_)) as state =>
    Option.iter(
      message => Pi.notify(context.ui, message, `error),
      State.unavailableReason(state),
    )
  };

let registerShortcut = pi =>
  switch (State.get()) {
  | Active(config, _) when config.intents =>
    Option.iter(
      key =>
        Pi.registerShortcut(
          pi,
          key,
          {
            description: "Show or hide the latest intents of the session",
            handler: context => toggle("", context),
          },
        ),
      config.intentHistory.shortcut,
    )
  | Active(_)
  | NotConfigured
  | Invalid(_) => ()
  };

let register = pi => {
  Pi.registerCommand(
    pi,
    "tool-intents",
    {
      description: "Show or hide the latest intents of the session above the editor: /tool-intents [count]",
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
