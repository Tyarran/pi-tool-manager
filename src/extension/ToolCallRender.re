type delegation = {
  inner: PiTool.rendererState,
  mutable call: option(PiTui.component),
  mutable result: option(PiTui.component),
};

let stateKey = "pi-tool-manager";

let maxSummaryLength = 300;

let field = (args, key) =>
  Option.bind(Js.Json.decodeObject(args), fields =>
    Js.Dict.get(fields, key)
  );

let text = (args, key) =>
  Option.bind(field(args, key), Js.Json.decodeString);

let innerArguments = args =>
  Option.value(
    field(args, "arguments"),
    ~default=Js.Json.object_(Js.Dict.empty()),
  );

let delegation = context => {
  let states = PiTool.rendererStates(context);
  switch (Js.Dict.get(states, stateKey)) {
  | Some(delegation) => delegation
  | None =>
    let delegation = {
      inner: PiTool.emptyRendererState(),
      call: None,
      result: None,
    };
    Js.Dict.set(states, stateKey, delegation);
    delegation;
  };
};

let renderersOf = (args, context) =>
  Option.bind(text(args, "tool"), tool =>
    PiTool.builtInRenderers(tool, ~cwd=PiTool.renderCwd(context))
  );

let innerContext = (context, delegation, ~args, ~lastComponent) =>
  PiTool.withRenderState(
    context,
    ~args=innerArguments(args),
    ~state=delegation.inner,
    ~lastComponent,
  );

let header = (args, theme) =>
  [Some(Proxy.toolCall), text(args, "intent")]
  |> List.filter_map(Fun.id)
  |> String.concat({js| · |js})
  |> PiTui.fg(theme, `muted)
  |> PiTui.text;

let summary = (args, theme) => {
  let title =
    PiTui.fg(theme, `toolTitle, PiTui.bold(theme, Proxy.toolCall))
    ++ " "
    ++ PiTui.fg(
         theme,
         `accent,
         Option.value(text(args, "tool"), ~default="…"),
       );
  [
    Some(title),
    Option.map(PiTui.fg(theme, `muted), text(args, "intent")),
    Option.map(
      json =>
        PiTui.fg(
          theme,
          `dim,
          Catalog.summary(~maxLength=maxSummaryLength, json),
        ),
      field(args, "arguments"),
    ),
  ]
  |> List.filter_map(Fun.id)
  |> String.concat("\n")
  |> PiTui.text;
};

let renderCall = (args, theme, context) =>
  switch (
    Option.bind(renderersOf(args, context), (renderers: PiTool.renderers) =>
      renderers.renderCall
    )
  ) {
  | Some(render) =>
    let delegation = delegation(context);
    let component =
      render(
        innerArguments(args),
        theme,
        innerContext(
          context,
          delegation,
          ~args,
          ~lastComponent=delegation.call,
        ),
      );
    delegation.call = Some(component);
    PiTui.stack([header(args, theme), component]);
  | None => summary(args, theme)
  };

let renderResult = (result, options, theme, context) => {
  let args = PiTool.renderArguments(context);
  switch (
    Option.bind(renderersOf(args, context), (renderers: PiTool.renderers) =>
      renderers.renderResult
    )
  ) {
  | Some(render) =>
    let delegation = delegation(context);
    let component =
      render(
        result,
        options,
        theme,
        innerContext(
          context,
          delegation,
          ~args,
          ~lastComponent=delegation.result,
        ),
      );
    delegation.result = Some(component);
    component;
  | None => Js.Exn.raiseError("no built-in renderer for this tool")
  };
};
