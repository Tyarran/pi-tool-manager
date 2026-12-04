let start = (pi, context: Pi.context) => {
  let state = State.fromSettings(Pi.settings(pi));
  State.set(state);
  State.startIntents(~sessionId=Pi.sessionId(context.sessionManager));
  IntentMiddleware.load(context);
  AuditLog.start(context);
  switch (state) {
  | Active(config, session) =>
    List.iter(CommandTools.register(pi), config.tools);
    IntentHistoryWidget.registerShortcut(pi);
    Guard.apply(pi, config, session, ~known=Tools.names(Tools.all(pi)));
  | Invalid(_) =>
    Option.iter(
      message => Pi.notify(context.ui, message, `error),
      State.unavailableReason(state),
    )
  | NotConfigured => ()
  };
};

let activate = pi => {
  Pi.onSessionStart(pi, (_event, context) => start(pi, context));
  IntentMiddleware.register(pi);
  WorkingIntent.register(pi);
  IntentHistoryWidget.register(pi);
  Guard.register(pi);
  Commands.register(pi);
};
