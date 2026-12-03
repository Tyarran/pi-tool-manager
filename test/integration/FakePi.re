type tool = PiTool.definition(Js.Json.t);

type handler;

type t = {
  settings: Js.Dict.t(Js.Json.t),
  tools: Hashtbl.t(string, tool),
  mutable active: Names.Set.t,
  handlers: Hashtbl.t(string, handler),
  commands: Hashtbl.t(string, Pi.command),
  mutable notifications: list((string, string)),
  annotations: Hashtbl.t(string, Pi.annotations),
  mutable answer: option(bool),
  mutable confirmations: list((string, string)),
};

type api = {
  getSettings: unit => Js.Dict.t(Js.Json.t),
  getAllTools: unit => array(Pi.toolInfo),
  getActiveTools: unit => array(string),
  setActiveTools: array(string) => unit,
  on: (string, handler) => unit,
  registerCommand: (string, Pi.command) => unit,
  registerTool: tool => unit,
};

type ui = {
  notify: (string, string) => unit,
  confirm: (string, string) => Js.Promise.t(bool),
};

type sessionManager = {getSessionId: unit => string};

type toolContext = {
  cwd: string,
  executeTool:
    (string, Js.Json.t, PiTool.executeOptions) => Js.Promise.t(PiTool.outcome),
};

type theme = {
  fg: (string, string) => string,
  bold: string => string,
};

type loadout = {
  declared: array(PiTool.declared),
  callable: array(PiTool.declared),
  getPromptGuidelines: string => array(string),
};

type renderedNode = {
  text: Js.Undefined.t(string),
  children: Js.Undefined.t(array(PiTui.component)),
};

type renderContext = {
  args: Js.Json.t,
  cwd: string,
  state: Js.Json.t,
  lastComponent: option(PiTui.component),
};

type renderOptions = {
  expanded: bool,
  isPartial: bool,
};

type renderedResult = {
  content: array(PiTool.content),
  details: Js.Json.t,
};

type textContent = {
  [@mel.as "type"]
  kind: string,
  text: string,
};

external toText: PiTool.content => textContent = "%identity";

external toPi: api => Pi.api = "%identity";

external toUi: ui => Pi.ui = "%identity";

external toSessionManager: sessionManager => Pi.sessionManager = "%identity";

external toolResultEvent: Pi.toolResult => Js.Json.t = "%identity";

external toToolContext: toolContext => PiTool.context = "%identity";

external toTheme: theme => PiTui.theme = "%identity";

external toLoadout: loadout => PiTool.loadout = "%identity";

external exposureName: PiTool.exposure => string = "%identity";

external renderedNode: PiTui.component => renderedNode = "%identity";

external toRenderContext: renderContext => PiTool.renderContext = "%identity";

external toRenderOptions: renderOptions => PiTool.renderOptions = "%identity";

external toRenderedResult: renderedResult => PiTool.renderedResult =
  "%identity";

type eventHandler = (Js.Json.t, Pi.context) => Js.Undefined.t(Pi.block);

external asHandler: handler => eventHandler = "%identity";

type toolCallHandler =
  (Pi.toolCall, Pi.context) => Js.Promise.t(Js.Undefined.t(Pi.block));

external asToolCallHandler: handler => toolCallHandler = "%identity";

let projectDirectory = "/tmp";

let builtin = (~exposure=?, name, description) =>
  PiTool.define(
    ~name,
    ~label=name,
    ~description,
    ~exposure?,
    ~parameters=
      Js.Json.parseExn(
        {|{"type": "object", "properties": {"path": {"type": "string"}}}|},
      ),
    (_id, _args, _signal, _onUpdate, _context) =>
    Js.Promise.resolve(PiTool.success("ran " ++ name))
  );

let builtins = [
  builtin("read", "Read a file"),
  builtin("edit", "Edit a file"),
  builtin("bash", "Run a shell command"),
  builtin("grep", "Search file contents"),
];

let create = settings => {
  let fake = {
    settings:
      switch (settings) {
      | Some(settings) =>
        Js.Dict.fromList([("pi-tool-manager", Js.Json.parseExn(settings))])
      | None => Js.Dict.empty()
      },
    tools: Hashtbl.create(16),
    active: Names.Set.empty,
    handlers: Hashtbl.create(8),
    commands: Hashtbl.create(4),
    notifications: [],
    annotations: Hashtbl.create(4),
    answer: None,
    confirmations: [],
  };
  List.iter(
    (tool: tool) => Hashtbl.replace(fake.tools, tool.name, tool),
    builtins,
  );
  fake.active =
    Names.Set.of_list(List.map((tool: tool) => tool.name, builtins));
  fake;
};

let register = (fake, tool: tool) => {
  Hashtbl.replace(fake.tools, tool.name, tool);
  if (tool.defaultActive != Some(false)) {
    fake.active = Names.Set.add(tool.name, fake.active);
  };
};

let infoWith = (~annotations=?, tool: tool) => {
  Pi.name: tool.name,
  description: tool.description,
  parameters: tool.parameters,
  namespace: None,
  exposure: Option.map(exposureName, tool.exposure),
  annotations,
};

let isCallable = (tool: tool) => Tools.callable(infoWith(tool));

let infoOf = (fake, tool: tool) =>
  infoWith(
    ~annotations=?Hashtbl.find_opt(fake.annotations, tool.name),
    tool,
  );

let annotate = (fake, name, annotations) =>
  Hashtbl.replace(fake.annotations, name, annotations);

let api = fake =>
  toPi({
    getSettings: () => fake.settings,
    getAllTools: () =>
      Hashtbl.to_seq_values(fake.tools)
      |> List.of_seq
      |> List.map(infoOf(fake))
      |> Array.of_list,
    getActiveTools: () => Array.of_list(Names.Set.elements(fake.active)),
    setActiveTools: names =>
      fake.active =
        names
        |> Array.to_list
        |> List.filter(Hashtbl.mem(fake.tools))
        |> Names.Set.of_list,
    on: (event, handler) => Hashtbl.add(fake.handlers, event, handler),
    registerCommand: (name, command) =>
      Hashtbl.replace(fake.commands, name, command),
    registerTool: register(fake),
  });

let context = fake => {
  Pi.cwd: projectDirectory,
  ui:
    toUi({
      notify: (message, level) =>
        fake.notifications = fake.notifications @ [(level, message)],
      confirm: (title, message) => {
        fake.confirmations = fake.confirmations @ [(title, message)];
        Js.Promise.resolve(Option.value(fake.answer, ~default=false));
      },
    }),
  hasUI: Option.is_some(fake.answer),
  sessionManager: toSessionManager({ getSessionId: () => "session-1" }),
};

let emit = (fake, event, payload) =>
  Hashtbl.find_all(fake.handlers, event)
  |> List.rev
  |> List.iter(handler =>
       ignore(asHandler(handler, payload, context(fake)))
     );

let startSession = fake => emit(fake, "session_start", Js.Json.null);

let startTurn = fake => emit(fake, "turn_start", Js.Json.null);

let emptyInput = Js.Json.object_(Js.Dict.empty());

let blockReason = (~id="direct", ~parent=?, ~input=emptyInput, fake, toolName) =>
  Hashtbl.find_all(fake.handlers, "tool_call")
  |> List.rev
  |> List.map(handler =>
       asToolCallHandler(
         handler,
         {
           toolName,
           toolCallId: id,
           parentToolCallId: parent,
           input,
         },
         context(fake),
       )
     )
  |> Array.of_list
  |> Js.Promise.all
  |> Js.Promise.then_(results =>
       Js.Promise.resolve(
         results
         |> Array.to_list
         |> List.find_map(result =>
              Js.Undefined.toOption(result)
              |> Option.map((block: Pi.block) => block.reason)
            ),
       )
     );

let runCommand = (fake, name, args) =>
  switch (Hashtbl.find_opt(fake.commands, name)) {
  | Some(command) => command.handler(args, context(fake))
  | None => failwith("unknown command " ++ name)
  };

let rejected = message => {
  PiTool.result: PiTool.failure(message),
  isError: true,
  durationMs: None,
};

let isInvalid = args =>
  switch (
    Option.bind(Js.Json.decodeObject(args), fields =>
      Js.Dict.get(fields, "invalid")
    )
  ) {
  | Some(_) => true
  | None => false
  };

let rec toolContext = (fake, ~parent) =>
  toToolContext({
    cwd: projectDirectory,
    executeTool: (name, args, _options) =>
      executeNested(fake, ~parent, name, args),
  })
and executeNested = (fake, ~parent, name, args) => {
  let id = parent ++ "/1";
  blockReason(~id, ~parent, ~input=args, fake, name)
  |> Js.Promise.then_(reason =>
       switch (reason, Hashtbl.find_opt(fake.tools, name)) {
       | (Some(reason), _) => Js.Promise.resolve(rejected(reason))
       | (None, None) =>
         Js.Promise.resolve(rejected("Tool " ++ name ++ " not found"))
       | (None, Some(tool)) when !isCallable(tool) =>
         Js.Promise.resolve(rejected("Tool " ++ name ++ " is not callable"))
       | (None, Some(_)) when isInvalid(args) =>
         Js.Promise.resolve(rejected("Validation failed"))
       | (None, Some(tool)) =>
         tool.execute(
           id,
           args,
           Js.Nullable.null,
           Js.Nullable.null,
           toolContext(fake, ~parent=id),
         )
         |> Js.Promise.then_((result: PiTool.result) => {
              emit(
                fake,
                "tool_result",
                toolResultEvent({
                  toolCallId: id,
                  isError: result.isError,
                }),
              );
              Js.Promise.resolve({
                PiTool.result,
                isError: result.isError,
                durationMs: Some(1.0),
              });
            })
       }
     );
};

let find = (fake, name) =>
  switch (Hashtbl.find_opt(fake.tools, name)) {
  | Some(tool) => tool
  | None => failwith("unknown tool " ++ name)
  };

let call = (~id="call", fake, name, args) =>
  find(fake, name).execute(
    id,
    Js.Json.parseExn(args),
    Js.Nullable.null,
    Js.Nullable.null,
    toolContext(fake, ~parent=id),
  );

let active = fake => Names.Set.elements(fake.active);

let text = (result: PiTool.result) =>
  result.content
  |> Array.to_list
  |> List.map(toText)
  |> List.filter_map(content =>
       content.kind == "text" ? Some(content.text) : None
     )
  |> String.concat("\n");

let theme =
  toTheme({
    fg: (color, text) => Printf.sprintf("<%s>%s", color, text),
    bold: text => "*" ++ text ++ "*",
  });

let rec renderedLines = component => {
  let node = renderedNode(component);
  switch (
    Js.Undefined.toOption(node.text),
    Js.Undefined.toOption(node.children),
  ) {
  | (Some(text), _) => [text]
  | (None, Some(children)) =>
    children |> Array.to_list |> List.concat_map(renderedLines)
  | (None, None) => []
  };
};

let rendererState = () => Js.Json.object_(Js.Dict.empty());

let renderContext = (~state, args) =>
  toRenderContext({
    args,
    cwd: projectDirectory,
    state,
    lastComponent: None,
  });

let renderCall = (~state=rendererState(), fake, args) => {
  let args = Js.Json.parseExn(args);
  switch (find(fake, "tool_call").renderCall) {
  | Some(render) =>
    renderedLines(render(args, theme, renderContext(~state, args)))
  | None => failwith("tool_call must render its calls")
  };
};

let renderResult = (~state=rendererState(), fake, ~details, args) =>
  switch (find(fake, "tool_call").renderResult) {
  | Some(render) =>
    renderedLines(
      render(
        toRenderedResult({
          content: [||],
          details: Js.Json.parseExn(details),
        }),
        toRenderOptions({
          expanded: true,
          isPartial: false,
        }),
        theme,
        renderContext(~state, Js.Json.parseExn(args)),
      ),
    )
  | None => failwith("tool_call must render its results")
  };

let prepareLoadout = (fake, name, loadout) =>
  switch (find(fake, name).prepareLoadout) {
  | Some(prepare) => prepare(loadout)
  | None => failwith(name ++ " must prepare the loadout")
  };

let description = (changes: PiTool.loadoutChanges, name) =>
  Option.value(Js.Dict.get(changes.descriptions, name), ~default="");

let loadout = (~guidelines, ~notCallable=[], declared) =>
  toLoadout({
    declared: Array.of_list(declared),
    callable:
      declared
      |> List.filter((tool: PiTool.declared) =>
           !List.mem(tool.name, notCallable)
         )
      |> Array.of_list,
    getPromptGuidelines: name =>
      Array.of_list(
        Option.value(List.assoc_opt(name, guidelines), ~default=[]),
      ),
  });
