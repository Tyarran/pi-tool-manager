let ( let* ) = Result.bind;

type origin =
  | User
  | Extension({
      source: string,
      notify: bool,
    });

let auditOrigin = origin =>
  switch (origin) {
  | User => Audit.User
  | Extension({ source, _ }) => Audit.Extension(source)
  };

let toolChanges = (config: Config.t, origin): Config.toolChanges =>
  switch (origin) {
  | User => config.toolChanges
  | Extension({ notify, _ }) => {
      tellModel: notify,
      show: notify,
    }
  };

let showError = (context: Pi.context, origin, message) =>
  Pi.notify(
    context.ui,
    switch (origin) {
    | User => message
    | Extension({ source, _ }) =>
      Catalog.extensionError(~source=Some(source), message)
    },
    `error,
  );

let reportUnavailableTo = (context, origin, state) =>
  Option.iter(showError(context, origin), State.unavailableReason(state));

let reportUnavailable = (context, state) =>
  reportUnavailableTo(context, User, state);

let tellModel = (pi, config, origin, ~preset, ~before, ~after) => {
  let changes = toolChanges(config, origin);
  if (changes.tellModel) {
    Option.iter(
      content =>
        Pi.sendMessage(
          pi,
          {
            customType: "pi-tool-manager.tool-changes",
            content,
            display: changes.show,
          },
          {
            triggerTurn: true,
            deliverAs: "followUp",
          },
        ),
      Catalog.toolChangeNotice(~preset, ~before, ~after),
    );
  };
};

let report = (~preset, ~before, ~after) =>
  switch (preset) {
  | Some(name) => Catalog.switchedPreset(name)
  | None => Catalog.selectionChange(~before, ~after)
  };

let showResult = (context: Pi.context, origin, message) =>
  switch (origin) {
  | User => Pi.notify(context.ui, message, `info)
  | Extension(_) => ()
  };

let update = (pi, context: Pi.context, origin, ~preset, change) =>
  switch (State.get()) {
  | Active(config, session) =>
    let known = Tools.names(Tools.all(pi));
    let before = Session.selection(config, session, ~known);
    switch (change(config, session, ~known)) {
    | Ok(session) =>
      State.set(Active(config, session));
      let after = Session.selection(config, session, ~known);
      Guard.apply(pi, after);
      AuditLog.selectionChanged(context, auditOrigin(origin), after);
      showResult(context, origin, report(~preset, ~before, ~after));
      tellModel(pi, config, origin, ~preset, ~before, ~after);
    | Error(message) => showError(context, origin, message)
    };
  | (NotConfigured | Invalid(_)) as state =>
    reportUnavailableTo(context, origin, state)
  };

let switchTo = (pi, context, origin, name) =>
  update(pi, context, origin, ~preset=Some(name), (config, _session, ~known) =>
    Session.switchPreset(config, ~known, name)
  );

let adjustWith = (pi, context, origin, modifiers) =>
  update(pi, context, origin, ~preset=None, (_config, session, ~known) =>
    Session.adjust(~known, session, modifiers)
  );

let switchPreset = (pi, text, context: Pi.context) =>
  switch (State.get()) {
  | Active(config, _) =>
    switch (
      CommandParser.presetName(~available=Names.keys(config.presets), text)
    ) {
    | Ok(name) => switchTo(pi, context, User, name)
    | Error(message) => showError(context, User, message)
    }
  | (NotConfigured | Invalid(_)) as state => reportUnavailable(context, state)
  };

let adjust = (pi, text, context) =>
  update(
    pi,
    context,
    User,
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
