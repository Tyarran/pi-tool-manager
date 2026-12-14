let handle = (pi, context: Pi.context, kind, json) =>
  switch (BusRequest.decode(kind, json)) {
  | Error({ origin, reason }) =>
    Pi.notify(
      context.ui,
      Catalog.extensionError(~source=origin, reason),
      `error,
    )
  | Ok({ source, notify, change }) =>
    let origin =
      Commands.Extension({
        source,
        notify,
      });
    switch (change) {
    | Preset(name) => Commands.switchTo(pi, context, origin, name)
    | Adjust(modifiers) =>
      Commands.adjustWith(pi, context, origin, modifiers)
    };
  };

let receive = (pi, kind, json) =>
  switch (State.bus().context) {
  | Some(context) => handle(pi, context, kind, json)
  | None =>
    State.updateBus(bus =>
      {
        ...bus,
        pending: bus.pending @ [(kind, json)],
      }
    )
  };

let register = pi => {
  State.updateBus(_ =>
    {
      context: None,
      pending: [],
    }
  );
  List.iter(
    kind =>
      Pi.onEvent(pi, BusRequest.channel(kind), json =>
        receive(pi, kind, json)
      ),
    BusRequest.kinds,
  );
  Pi.onSessionShutdown(pi, (_event, _context) =>
    State.updateBus(bus =>
      {
        ...bus,
        context: None,
      }
    )
  );
};

let start = (pi, context) => {
  let pending = State.bus().pending;
  State.updateBus(_ =>
    {
      context: Some(context),
      pending: [],
    }
  );
  List.iter(((kind, json)) => handle(pi, context, kind, json), pending);
  Pi.emitEvent(pi, BusRequest.ready, Js.Json.null);
};
