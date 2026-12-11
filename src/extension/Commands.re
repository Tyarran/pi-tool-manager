let ( let* ) = Result.bind;

let reportUnavailable = (context: Pi.context, state) =>
  Option.iter(
    message => Pi.notify(context.ui, message, `error),
    State.unavailableReason(state),
  );

let update = (pi, context: Pi.context, ~report, change) =>
  switch (State.get()) {
  | Active(config, session) =>
    let known = Tools.names(Tools.all(pi));
    let before = Session.selection(config, session, ~known);
    switch (change(config, session, ~known)) {
    | Ok(session) =>
      State.set(Active(config, session));
      let after = Session.selection(config, session, ~known);
      Guard.apply(pi, after);
      AuditLog.selectionChanged(context, after);
      Pi.notify(context.ui, report(~before, ~after), `info);
    | Error(message) => Pi.notify(context.ui, message, `error)
    };
  | (NotConfigured | Invalid(_)) as state => reportUnavailable(context, state)
  };

let switchPreset = (pi, text, context: Pi.context) =>
  switch (State.get()) {
  | Active(config, _) =>
    switch (
      CommandParser.presetName(~available=Names.keys(config.presets), text)
    ) {
    | Ok(name) =>
      update(
        pi,
        context,
        ~report=(~before as _, ~after as _) => Catalog.switchedPreset(name),
        (config, _session, ~known) =>
          Session.switchPreset(config, ~known, name),
      )
    | Error(message) => Pi.notify(context.ui, message, `error)
    }
  | (NotConfigured | Invalid(_)) as state => reportUnavailable(context, state)
  };

let adjust = (pi, text, context) =>
  update(
    pi,
    context,
    ~report=Catalog.selectionChange,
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
