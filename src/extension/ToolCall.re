type params = {
  tool: string,
  intent: string,
  arguments: option(Js.Json.t),
};

let emptyArguments = Js.Json.object_(Js.Dict.empty());

let expectedParameters = (pi, name, outcome: PiTool.outcome) =>
  if (outcome.isError && Option.is_none(outcome.durationMs)) {
    Tools.find(Tools.all(pi), name)
    |> Option.map((tool: Pi.toolInfo) =>
         [|PiTool.text(Catalog.expectedParameters(~name, tool.parameters))|]
       )
    |> Option.value(~default=[||]);
  } else {
    [||];
  };

let resultOf = (pi, name, outcome: PiTool.outcome) =>
  PiTool.withContent(
    outcome.result,
    ~content=
      Array.append(
        outcome.result.content,
        expectedParameters(pi, name, outcome),
      ),
    ~isError=outcome.isError,
  );

let check = (pi, ~selection, params) => {
  let tools = Tools.all(pi);
  Proxy.checkCall(
    ~selection=selection(~known=Tools.names(tools)),
    ~notCallable=Tools.notCallable(tools),
    ~tool=params.tool,
    ~intent=params.intent,
  );
};

let execute = (pi, ~selection, id, params, signal, onUpdate, context) =>
  switch (check(pi, ~selection, params)) {
  | Error(message) => Js.Promise.resolve(PiTool.failure(message))
  | Ok () =>
    Intent.during(id, ~intent=params.intent, () =>
      PiTool.executeTool(
        context,
        params.tool,
        Option.value(params.arguments, ~default=emptyArguments),
        {
          signal,
          onUpdate,
        },
      )
    )
    |> Js.Promise.then_(outcome =>
         Js.Promise.resolve(resultOf(pi, params.tool, outcome))
       )
  };

let prepareLoadout = loadout => {
  let callable =
    PiTool.callable(loadout)
    |> Array.to_list
    |> List.map((tool: PiTool.declared) => tool.name)
    |> Names.Set.of_list;
  let hidden =
    PiTool.declared(loadout)
    |> Array.to_list
    |> List.filter((tool: PiTool.declared) =>
         Names.Set.mem(tool.name, callable)
         && !Names.Set.mem(tool.name, Proxy.tools)
       );
  let guidelines =
    List.concat_map(
      (tool: PiTool.declared) =>
        Array.to_list(PiTool.promptGuidelines(loadout, tool.name)),
      hidden,
    );
  let tools =
    List.map(
      (tool: PiTool.declared) =>
        {
          Catalog.name: tool.name,
          description: tool.description,
        },
      hidden,
    );
  {
    PiTool.descriptions:
      Js.Dict.fromList([
        (Proxy.toolCall, Catalog.callDescription(~guidelines, tools)),
      ]),
    hiddenDeclarations:
      Array.of_list(List.map((tool: PiTool.declared) => tool.name, hidden)),
  };
};

let reachesTools = input =>
  switch (Option.bind(Js.Dict.get(input, "tool"), Js.Json.decodeString)) {
  | Some(tool) => PiTool.someTools([|tool|])
  | None => PiTool.someTools([||])
  };

let register = (pi, ~selection) =>
  Pi.registerTool(
    pi,
    PiTool.define(
      ~name=Proxy.toolCall,
      ~label="Tool Call",
      ~description=Catalog.callDescription(~guidelines=[], []),
      ~promptSnippet=
        "Call any available tool, with the intent behind the call",
      ~promptGuidelines=[|
        "Use tool_call to call every tool: pass its name in tool, its parameters in arguments, and a short intent explaining why you call it.",
      |],
      ~parameters=Proxy.callParameters,
      ~defaultActive=false,
      ~reachesTools,
      ~prepareLoadout,
      ~renderCall=ToolCallRender.renderCall,
      ~renderResult=ToolCallRender.renderResult,
      (id, params, signal, onUpdate, context) =>
      execute(pi, ~selection, id, params, signal, onUpdate, context)
    ),
  );
