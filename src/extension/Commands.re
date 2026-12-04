let ( let* ) = Result.bind;

let reportUnavailable = (context: Pi.context, state) =>
  Option.iter(
    message => Pi.notify(context.ui, message, `error),
    State.unavailableReason(state),
  );

let update = (pi, context: Pi.context, change) =>
  switch (State.get()) {
  | Active(config, session) =>
    let known = Tools.names(Tools.all(pi));
    switch (change(config, session, ~known)) {
    | Ok(session) =>
      State.set(Active(config, session));
      let tools = Session.selection(config, session, ~known);
      Guard.apply(pi, tools);
      AuditLog.selectionChanged(context, tools);
      Pi.notify(context.ui, Catalog.activeTools(tools), `info);
    | Error(message) => Pi.notify(context.ui, message, `error)
    };
  | (NotConfigured | Invalid(_)) as state => reportUnavailable(context, state)
  };

let switchPreset = (pi, text, context) =>
  update(
    pi,
    context,
    (config, _session, ~known) => {
      let* name =
        CommandParser.presetName(
          ~available=Names.keys(config.presets),
          text,
        );
      Session.switchPreset(config, ~known, name);
    },
  );

let adjust = (pi, text, context) =>
  update(
    pi,
    context,
    (_config, session, ~known) => {
      let* modifiers = CommandParser.adjustments(text);
      Session.adjust(~known, session, modifiers);
    },
  );

let register = pi => {
  Pi.registerCommand(
    pi,
    "tool-preset",
    {
      description: "Switch the tool preset for the current session: /tool-preset <name>",
      handler: switchPreset(pi),
    },
  );
  Pi.registerCommand(
    pi,
    "tool",
    {
      description: "Add or remove tools for the current session: /tool +name -name",
      handler: adjust(pi),
    },
  );
};
