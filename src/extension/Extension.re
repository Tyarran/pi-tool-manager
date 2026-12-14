let start = (pi, context: Pi.context) => {
  let state = State.fromSettings(Pi.settings(pi));
  State.set(state);
  State.startIntents();
  IntentMiddleware.load(context);
  AuditLog.start(context);
  switch (state) {
  | Active(config, session) =>
    List.iter(CommandTools.register(pi), config.tools);
    IntentHistoryWidget.registerShortcut(pi);
    Guard.apply(
      pi,
      Session.selection(config, session, ~known=Tools.names(Tools.all(pi))),
    );
  | Invalid(message) =>
    Pi.notify(context.ui, Catalog.invalidConfiguration(message), `error)
  | NotConfigured => ()
  };
  BusApi.start(pi, context);
};

let activate = pi => {
  Pi.onSessionStart(pi, (_event, context) => start(pi, context));
  IntentMiddleware.register(pi);
  WorkingIntent.register(pi);
  IntentHistoryWidget.register(pi);
  Guard.register(pi);
  Commands.register(pi);
  BusApi.register(pi);
};
