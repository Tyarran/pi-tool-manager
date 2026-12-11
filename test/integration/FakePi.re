type tool = {
  name: string,
  label: string,
  description: string,
  parameters: Js.Json.t,
  exposure: option(string),
  defaultActive: option(bool),
  execute: PiTool.execute(Js.Json.t),
};

external tool: PiTool.definition(Js.Json.t) => tool = "%identity";

type handler;

type t = {
  settings: Js.Dict.t(Js.Json.t),
  tools: Hashtbl.t(string, tool),
  mutable active: Names.Set.t,
  handlers: Hashtbl.t(string, handler),
  commands: Hashtbl.t(string, Pi.command),
  shortcuts: Hashtbl.t(string, Pi.shortcut),
  mutable notifications: list((string, string)),
  mutable messages: list((Pi.customMessage, Pi.delivery)),
  annotations: Hashtbl.t(string, Pi.annotations),
  mutable answer: option(bool),
  mutable confirmations: list((string, string)),
  mutable entries: list(Js.Json.t),
  mutable sessionId: string,
  mutable workingMessages: list(option(string)),
  mutable widget: option((Js.Json.t, PiTui.theme) => PiTui.component),
  entryRenderers: Hashtbl.t(string, entryRenderer),
  busHandlers: Hashtbl.t(string, Js.Json.t => unit),
  mutable emitted: list(string),
}
and entryRenderer =
  (Js.Json.t, Js.Json.t, PiTui.theme) => Js.Undefined.t(PiTui.component);

type bus = {
  on: (string, Js.Json.t => unit) => unit,
  emit: (string, Js.Json.t) => unit,
};

type api = {
  events: bus,
  getSettings: unit => Js.Dict.t(Js.Json.t),
  getAllTools: unit => array(Pi.toolInfo),
  getActiveTools: unit => array(string),
  setActiveTools: array(string) => unit,
  on: (string, handler) => unit,
  registerCommand: (string, Pi.command) => unit,
  registerShortcut: (string, Pi.shortcut) => unit,
  registerTool: tool => unit,
  appendEntry: (string, Js.Json.t) => unit,
  sendMessage: (Pi.customMessage, Pi.delivery) => unit,
  registerEntryRenderer: (string, entryRenderer) => unit,
};

type ui = {
  notify: (string, string) => unit,
  confirm: (string, string) => Js.Promise.t(bool),
  setWorkingMessage: Js.Undefined.t(string) => unit,
  setWidget:
    (string, Js.Undefined.t((Js.Json.t, PiTui.theme) => PiTui.component)) =>
    unit,
};

type sessionManager = {
  getSessionId: unit => string,
  getBranch: unit => array(Js.Json.t),
  getEntries: unit => array(Js.Json.t),
};

type toolContext = {
  cwd: string,
  executeTool: (string, Js.Json.t, Js.Json.t) => Js.Promise.t(PiTool.result),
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

external toToolContext: toolContext => PiTool.context = "%identity";

type eventHandler('event, 'result) = ('event, Pi.context) => 'result;

external asHandler: handler => eventHandler('event, 'result) = "%identity";

let projectDirectory = "/tmp";

let builtin = (~exposure=?, ~parameters=?, name, description) => {
  name,
  label: name,
  description,
  exposure,
  defaultActive: None,
  parameters:
    Js.Json.parseExn(
      Option.value(
        parameters,
        ~default=
          {|{"type": "object", "properties": {"path": {"type": "string"}}}|},
      ),
    ),
  execute: (_id, args, _signal, _onUpdate, _context) =>
    Js.Promise.resolve(
      PiTool.success("ran " ++ name ++ " " ++ Js.Json.stringify(args)),
    ),
};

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
    shortcuts: Hashtbl.create(2),
    notifications: [],
    messages: [],
    annotations: Hashtbl.create(4),
    answer: None,
    confirmations: [],
    entries: [],
    sessionId: "session-1",
    workingMessages: [],
    widget: None,
    entryRenderers: Hashtbl.create(2),
    busHandlers: Hashtbl.create(4),
    emitted: [],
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

let isCallable = (tool: tool) =>
  switch (tool.exposure) {
  | Some("model-only" | "hidden") => false
  | Some(_)
  | None => true
  };

let infoOf = (fake, tool: tool) => {
  Pi.name: tool.name,
  parameters: tool.parameters,
  annotations: Hashtbl.find_opt(fake.annotations, tool.name),
};

let annotate = (fake, name, annotations) =>
  Hashtbl.replace(fake.annotations, name, annotations);

let entryTimestamp = "2026-12-04T10:30:00.000Z";

let customEntry = (customType, data) =>
  Js.Json.object_(
    Js.Dict.fromList([
      ("type", Js.Json.string("custom")),
      ("timestamp", Js.Json.string(entryTimestamp)),
      ("customType", Js.Json.string(customType)),
      ("data", data),
    ]),
  );

let api = fake =>
  toPi({
    events: {
      on: (channel, handler) =>
        Hashtbl.add(fake.busHandlers, channel, handler),
      emit: (channel, data) => {
        fake.emitted = fake.emitted @ [channel];
        Hashtbl.find_all(fake.busHandlers, channel)
        |> List.rev
        |> List.iter(handler => handler(data));
      },
    },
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
    registerShortcut: (key, shortcut) =>
      Hashtbl.replace(fake.shortcuts, key, shortcut),
    registerTool: register(fake),
    appendEntry: (customType, data) =>
      fake.entries = fake.entries @ [customEntry(customType, data)],
    sendMessage: (message, delivery) =>
      fake.messages = fake.messages @ [(message, delivery)],
    registerEntryRenderer: (customType, renderer) =>
      Hashtbl.replace(fake.entryRenderers, customType, renderer),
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
      setWorkingMessage: message =>
        fake.workingMessages =
          fake.workingMessages @ [Js.Undefined.toOption(message)],
      setWidget: (_key, content) =>
        fake.widget = Js.Undefined.toOption(content),
    }),
  hasUI: Option.is_some(fake.answer),
  sessionManager:
    toSessionManager({
      getSessionId: () => fake.sessionId,
      getBranch: () => Array.of_list(fake.entries),
      getEntries: () => Array.of_list(fake.entries),
    }),
};

let handlers = (fake, event) =>
  Hashtbl.find_all(fake.handlers, event) |> List.rev |> List.map(asHandler);

let emit = (fake, event, payload) =>
  List.iter(
    handler => ignore(handler(payload, context(fake))),
    handlers(fake, event),
  );

let request = (fake, channel, data) => {
  fake.emitted = fake.emitted @ [channel];
  Hashtbl.find_all(fake.busHandlers, channel)
  |> List.rev
  |> List.iter(handler => handler(data));
};

let startSession = (~sessionId="session-1", fake) => {
  fake.sessionId = sessionId;
  emit(fake, "session_start", Js.Json.null);
};

let startTurn = fake => emit(fake, "turn_start", Js.Json.null);

let endTurn = fake => emit(fake, "turn_end", Js.Json.null);

let navigateTree = (fake, entries) => {
  fake.entries = entries;
  emit(fake, "session_tree", Js.Json.null);
};

let transform = (fake, event, field, initial) =>
  List.fold_left(
    (current, handler) =>
      switch (
        Js.Undefined.toOption(
          handler(
            Js.Json.object_(Js.Dict.fromList([(field, current)])),
            context(fake),
          ),
        )
      ) {
      | Some(result) =>
        Option.value(
          Option.bind(Js.Json.decodeObject(result), result =>
            Js.Dict.get(result, field)
          ),
          ~default=current,
        )
      | None => current
      },
    initial,
    handlers(fake, event),
  );

let project = (fake, messages) =>
  transform(
    fake,
    "context_with_system",
    "messages",
    Js.Json.parseExn(messages),
  );

let finalize = (fake, message) =>
  transform(fake, "message_end", "message", message);

let emptyInput = Js.Json.object_(Js.Dict.empty());

let blockReason = (~id="direct", ~parent=?, ~input=emptyInput, fake, toolName) =>
  handlers(fake, "tool_call")
  |> List.map(handler =>
       handler(
         {
           Pi.toolName,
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

let pressShortcut = (fake, key) =>
  switch (Hashtbl.find_opt(fake.shortcuts, key)) {
  | Some(shortcut) => shortcut.handler(context(fake))
  | None => failwith("unknown shortcut " ++ key)
  };

let runCommand = (fake, name, args) =>
  switch (Hashtbl.find_opt(fake.commands, name)) {
  | Some(command) => command.handler(args, context(fake))
  | None => failwith("unknown command " ++ name)
  };

let ended = (fake, id, result: PiTool.result) => {
  emit(
    fake,
    "tool_execution_end",
    {
      Pi.toolCallId: id,
      isError: result.isError,
    },
  );
  Js.Promise.resolve(result);
};

let rec toolContext = (fake, ~parent) =>
  toToolContext({
    cwd: projectDirectory,
    executeTool: (name, args, _options) =>
      executeNested(fake, ~parent, name, args),
  })
and run = (fake, ~id, ~parent=?, ~available, name, args) => {
  emit(
    fake,
    "tool_execution_start",
    {
      Pi.toolCallId: id,
      parentToolCallId: parent,
    },
  );
  switch (Hashtbl.find_opt(fake.tools, name)) {
  | Some(tool) when available(tool) =>
    blockReason(~id, ~parent?, ~input=args, fake, name)
    |> Js.Promise.then_(reason =>
         switch (reason) {
         | Some(reason) => Js.Promise.resolve(PiTool.failure(reason))
         | None =>
           tool.execute(
             id,
             args,
             Js.Nullable.null,
             Js.Nullable.null,
             toolContext(fake, ~parent=id),
           )
         }
       )
    |> Js.Promise.then_(ended(fake, id))
  | Some(_)
  | None => ended(fake, id, PiTool.failure("Tool " ++ name ++ " not found"))
  };
}
and executeNested = (fake, ~parent, name, args) =>
  run(fake, ~id=parent ++ "/1", ~parent, ~available=isCallable, name, args);

let toolCallBlock = ((id, name, arguments)) =>
  Js.Json.object_(
    Js.Dict.fromList([
      ("type", Js.Json.string("toolCall")),
      ("id", Js.Json.string(id)),
      ("name", Js.Json.string(name)),
      ("arguments", Js.Json.parseExn(arguments)),
    ]),
  );

let messageOf = content =>
  Js.Json.object_(
    Js.Dict.fromList([
      ("role", Js.Json.string("assistant")),
      ("content", Js.Json.array(Array.of_list(content))),
      ("provider", Js.Json.string("fake")),
      ("stopReason", Js.Json.string("toolUse")),
    ]),
  );

let assistantMessage = calls => messageOf(List.map(toolCallBlock, calls));

let text = (result: PiTool.result) =>
  result.content
  |> Array.to_list
  |> List.map(toText)
  |> List.filter_map(content =>
       content.kind == "text" ? Some(content.text) : None
     )
  |> String.concat("\n");

let answer = (fake, message) => {
  let message = finalize(fake, message);
  let isActive = (tool: tool) => Names.Set.mem(tool.name, fake.active);
  Transcript.toolCalls(message)
  |> List.fold_left(
       (previous, call: Transcript.toolCall) =>
         previous
         |> Js.Promise.then_(texts =>
              run(
                fake,
                ~id=call.id,
                ~available=isActive,
                call.name,
                call.arguments,
              )
              |> Js.Promise.then_(result =>
                   Js.Promise.resolve(texts @ [text(result)])
                 )
            ),
       Js.Promise.resolve([]),
     )
  |> Js.Promise.then_(texts => {
       endTurn(fake);
       Js.Promise.resolve((message, texts));
     });
};

let respond = (fake, calls) => answer(fake, assistantMessage(calls));

let call = (~id="call", ~intent="Check the behavior", fake, name, args) => {
  let arguments =
    Js.Json.stringify(Intent.restore(Js.Json.parseExn(args), intent));
  respond(fake, [(id, name, arguments)])
  |> Js.Promise.then_(((_, texts)) =>
       Js.Promise.resolve(String.concat("\n", texts))
     );
};

let active = fake => Names.Set.elements(fake.active);

type theme = {fg: (string, string) => string};

external toTheme: theme => PiTui.theme = "%identity";

let theme = toTheme({ fg: (color, text) => "<" ++ color ++ ">" ++ text });

[@mel.send]
external renderComponent: (PiTui.component, int) => array(string) = "render";

let renderEntries = fake =>
  List.filter_map(
    entry =>
      Option.bind(Js.Json.decodeObject(entry), fields =>
        Option.bind(
          Option.bind(
            Js.Dict.get(fields, "customType"),
            Js.Json.decodeString,
          ),
          Hashtbl.find_opt(fake.entryRenderers),
        )
      )
      |> Option.map(render =>
           Js.Undefined.toOption(render(entry, Js.Json.null, theme))
           |> Option.map(component =>
                renderComponent(component, 80)
                |> Array.to_list
                |> List.map(String.trim)
                |> List.filter(line => line != "")
                |> String.concat(" ")
              )
         )
      |> Option.join,
    fake.entries,
  );

let widgetLines = fake =>
  fake.widget
  |> Option.map(content =>
       renderComponent(content(Js.Json.null, theme), 80)
       |> Array.to_list
       |> List.map(String.trim)
     );

let stream = (fake, calls) => {
  let message = assistantMessage(calls);
  let update = (kind, contentIndex) =>
    emit(
      fake,
      "message_update",
      {
        Pi.message,
        assistantMessageEvent: {
          kind,
          contentIndex: Some(contentIndex),
        },
      },
    );
  List.iteri(
    (index, _) => {
      update("toolcall_start", index);
      update("toolcall_end", index);
    },
    calls,
  );
};

type streamEvent =
  | Start(string)
  | Delta(string, option(string))
  | End(string, string);

let streamedBlock = ((id, name)) =>
  Js.Dict.fromList([
    ("type", Js.Json.string("toolCall")),
    ("id", Js.Json.string(id)),
    ("name", Js.Json.string(name)),
    ("arguments", Js.Json.object_(Js.Dict.empty())),
  ]);

let streamEvents = (fake, calls, events) => {
  let blocks = List.map(streamedBlock, calls);
  let message = messageOf(List.map(Js.Json.object_, blocks));
  let indexOf = id =>
    switch (List.find_index(((callId, _)) => callId == id, calls)) {
    | Some(index) => index
    | None => failwith("unknown streamed call " ++ id)
    };
  let setArguments = (id, json) =>
    Js.Dict.set(
      List.nth(blocks, indexOf(id)),
      "arguments",
      Js.Json.parseExn(json),
    );
  let seen =
    List.concat_map(
      event => {
        let (kind, id) =
          switch (event) {
          | Start(id) => ("toolcall_start", id)
          | Delta(id, arguments) =>
            Option.iter(setArguments(id), arguments);
            ("toolcall_delta", id);
          | End(id, arguments) =>
            setArguments(id, arguments);
            ("toolcall_end", id);
          };
        emit(
          fake,
          "message_update",
          {
            Pi.message,
            assistantMessageEvent: {
              kind,
              contentIndex: Some(indexOf(id)),
            },
          },
        );
        List.map(
          block =>
            Js.Json.stringify(Js.Dict.get(block, "arguments") |> Option.get),
          blocks,
        );
      },
      events,
    );
  (message, seen);
};

let respondStreamed = (fake, calls, events) => {
  let (message, seen) = streamEvents(fake, calls, events);
  answer(fake, message)
  |> Js.Promise.then_(((message, texts)) =>
       Js.Promise.resolve((message, texts, seen))
     );
};
