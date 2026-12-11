let ( let* ) = Result.bind;

let reportUnavailable = (context: Pi.context, state) =>
  Option.iter(
    message => Pi.notify(context.ui, message, `error),
    State.unavailableReason(state),
  );

let tellModel = (pi, config: Config.t, ~preset, ~before, ~after) =>
  if (config.toolChanges.tellModel) {
    Option.iter(
      content =>
        Pi.sendMessage(
          pi,
          {
            customType: "pi-tool-manager.tool-changes",
            content,
            display: config.toolChanges.show,
          },
          {
            triggerTurn: true,
            deliverAs: "followUp",
          },
        ),
      Catalog.toolChangeNotice(~preset, ~before, ~after),
    );
  };

let report = (~preset, ~before, ~after) =>
  switch (preset) {
  | Some(name) => Catalog.switchedPreset(name)
  | None => Catalog.selectionChange(~before, ~after)
  };

let update = (pi, context: Pi.context, ~preset, change) =>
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
      Pi.notify(context.ui, report(~preset, ~before, ~after), `info);
      tellModel(pi, config, ~preset, ~before, ~after);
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
      update(pi, context, ~preset=Some(name), (config, _session, ~known) =>
        Session.switchPreset(config, ~known, name)
      )
    | Error(message) => Pi.notify(context.ui, message, `error)
    }
  | (NotConfigured | Invalid(_)) as state => reportUnavailable(context, state)
  };

let adjust = (pi, text, context) =>
  update(
    pi,
    context,
    ~preset=None,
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
