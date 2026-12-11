open Jest;
open Expect;

[@mel.module "node:fs"]
external readFile: (string, [@mel.as "utf8"] _) => string = "readFileSync";

[@mel.send]
external executeTool:
  (PiTool.context, string, Js.Json.t, Js.Json.t) =>
  Js.Promise.t(PiTool.result) =
  "executeTool";

let settings =
    (
      ~baseTools={|["read", "edit", "bash", "echo", "count"]|},
      ~strictIntent=false,
      ~extra="",
      (),
    ) =>
  Printf.sprintf(
    {|{
  "strictIntent": %b,
  "baseTools": %s,
  "defaultPreset": "no-bash",
  "presets": {"no-bash": ["-bash"], "read-only": ["read"]},
  %s
  "tools": {
    "echo": {
      "description": "Print words",
      "command": ["printf", "%%s|", "{words}"],
      "parameters": {"words": {"type": "array", "required": true, "deny": ["--evil"]}}
    },
    "count": {
      "description": "Count words with a shell pipeline",
      "shell": true,
      "command": "printf '%%s\\n' {words} | wc -l",
      "parameters": {"words": {"type": "array", "required": true}}
    }
  }
}|},
    strictIntent,
    baseTools,
    extra,
  );

let start = (~settings=Some(settings()), ~tools=[], ()) => {
  let fake = FakePi.create(settings);
  Extension.activate(FakePi.api(fake));
  FakePi.startSession(fake);
  List.iter(FakePi.register(fake), tools);
  fake;
};

let ask = FakePi.builtin(~exposure="model-only", "ask", "Ask the user");

let script =
  FakePi.tool @@
  PiTool.define(
    ~name="script",
    ~label="script",
    ~description="Run a script that reads a file",
    ~parameters=Js.Json.parseExn({|{"type": "object", "properties": {}}|}),
    (_id, _args, _signal, _onUpdate, context) =>
    executeTool(
      context,
      "read",
      Js.Json.parseExn({|{"path": "a"}|}),
      Js.Json.parseExn("{}"),
    )
  );

let ownIntent =
  FakePi.builtin(
    ~parameters=
      {|{"type": "object", "properties": {"_intent": {"type": "string"}}}|},
    "own_intent",
    "A tool with its own _intent parameter",
  );

let startWith = (~strictIntent=false, ~extra="", ~tools=[], baseTools) =>
  start(
    ~settings=Some(settings(~baseTools, ~strictIntent, ~extra, ())),
    ~tools,
    (),
  );

let resolvesTo = (matcher, promise) =>
  promise
  |> Js.Promise.then_(value => Js.Promise.resolve(matcher(expect(value))));

let missingIntent = tool =>
  Printf.sprintf(
    {|Tool "%s" requires a non-empty "_intent" argument explaining why this operation is necessary.|},
    tool,
  );

let tempFile = () =>
  Node.joinPath(
    Node.tmpdir(),
    "pi-tool-manager-audit-" ++ Node.randomUUID() ++ ".jsonl",
  );

let auditSettings = (~file, ~extra="", baseTools) =>
  Printf.sprintf(
    {|{
  "baseTools": %s,
  "presets": {"read-only": ["-edit"]},
  "policies": {"edit": "deny"},
  %s
  "audit": {"file": %s}
}|},
    baseTools,
    extra,
    Js.Json.stringify(Js.Json.string(file)),
  );

let auditFields = [
  "type",
  "tool",
  "toolCallId",
  "intent",
  "intentSource",
  "preset",
  "decision",
  "reason",
  "status",
  "sessionId",
];

let summary = line => {
  let event = Js.Json.decodeObject(Js.Json.parseExn(line)) |> Option.get;
  List.filter_map(
    key =>
      Js.Dict.get(event, key)
      |> Option.map(value => (key, Js.Json.stringify(value))),
    auditFields,
  );
};

let readEvents = file => {
  let lines =
    readFile(file)
    |> String.trim
    |> String.split_on_char('\n')
    |> List.map(summary);
  Node.remove(
    file,
    {
      recursive: false,
      force: true,
    },
  );
  lines;
};

let systemMessage = {|[
  {"role": "system", "content": "prompt", "toolsAdded": [
    {"name": "read", "description": "Read a file", "parameters": {"type": "object", "properties": {"path": {"type": "string"}}, "required": ["path"]}},
    {"name": "search", "description": "Search", "parameters": {"type": "object", "anyOf": [{"required": ["q"]}]}}
  ], "timestamp": 0},
  {"role": "user", "content": "hi", "timestamp": 1}
]|};

let declaredSchema = (messages, name) =>
  Js.Json.decodeArray(messages)
  |> Option.get
  |> Array.to_list
  |> List.concat_map(Transcript.declarations)
  |> List.assoc(name)
  |> Js.Json.stringify;

describe("session start", () => {
  test("activates the default preset", () =>
    expect(FakePi.active(start()))
    |> toEqual(["count", "echo", "edit", "read"])
  );

  test("keeps the tools of pi when the extension is not configured", () => {
    let fake = start(~settings=None, ());
    expect((FakePi.active(fake), fake.notifications))
    |> toEqual((["bash", "edit", "grep", "read"], []));
  });

  test("reports an invalid configuration and keeps the tools of pi", () => {
    let fake = start(~settings=Some({|{"baseTools": "read"}|}), ());
    expect((FakePi.active(fake), fake.notifications))
    |> toEqual((
         ["bash", "edit", "grep", "read"],
         [
           (
             "error",
             "pi-tool-manager is disabled, fix its configuration: pi-tool-manager.baseTools must be an array",
           ),
         ],
       ));
  });
});

describe("commands", () => {
  test("/tool-preset switches the preset", () => {
    let fake = start();
    FakePi.runCommand(fake, "tool-preset", "read-only");
    expect((FakePi.active(fake), fake.notifications))
    |> toEqual((["read"], [("info", "Switched to preset read-only")]));
  });

  test("/tool-preset reports the preset even when it is already active", () => {
    let fake = start();
    FakePi.runCommand(fake, "tool-preset", "no-bash");
    expect(fake.notifications)
    |> toEqual([("info", "Switched to preset no-bash")]);
  });

  testAll(
    "/tool reports the tools it added and removed",
    [
      ("+bash -edit", "Added: bash\nRemoved: edit"),
      ("+bash", "Added: bash"),
      ("-edit", "Removed: edit"),
      ("+read", "No change"),
      ("-bash", "No change"),
    ],
    ((args, message)) => {
      let fake = start();
      FakePi.runCommand(fake, "tool", args);
      expect(fake.notifications) |> toEqual([("info", message)]);
    },
  );

  test("/tool lists every tool a pattern added", () => {
    let fake =
      start(
        ~tools=[
          FakePi.builtin("mcp__docs__search", "Search docs"),
          FakePi.builtin("mcp__jira__search", "Search Jira"),
        ],
        (),
      );
    FakePi.runCommand(fake, "tool", "+mcp__*");
    expect(fake.notifications)
    |> toEqual([("info", "Added: mcp__docs__search, mcp__jira__search")]);
  });

  test("/tool adjusts the session until the next preset switch", () => {
    let fake = start();
    FakePi.runCommand(fake, "tool", "+bash -edit");
    let adjusted = FakePi.active(fake);
    FakePi.runCommand(fake, "tool-preset", "no-bash");
    expect((adjusted, FakePi.active(fake)))
    |> toEqual((
         ["bash", "count", "echo", "read"],
         ["count", "echo", "edit", "read"],
       ));
  });

  testAll(
    "report errors without changing the tools",
    [
      (
        "tool-preset",
        "",
        "Usage: /tool-preset <name> (available: no-bash, read-only)",
      ),
      (
        "tool-preset",
        "code",
        "Unknown preset \"code\" (available: no-bash, read-only)",
      ),
      ("tool", "+ghost", "Unknown tools: ghost"),
      (
        "tool",
        "bash",
        "Invalid entry \"bash\": use +name to add a tool and -name to remove one",
      ),
    ],
    ((command, args, message)) => {
      let fake = start();
      let before = FakePi.active(fake);
      FakePi.runCommand(fake, command, args);
      expect((FakePi.active(fake), fake.notifications))
      |> toEqual((before, [("error", message)]));
    },
  );
});

describe("toolChanges", () => {
  let sent = (fake: FakePi.t) =>
    List.map(
      ((message: Pi.customMessage, delivery: Pi.delivery)) =>
        (
          message.customType,
          message.content,
          message.display,
          delivery.triggerTurn,
          delivery.deliverAs,
        ),
      fake.messages,
    );

  let startTelling = toolChanges =>
    startWith(
      ~extra={|"toolChanges": |} ++ toolChanges ++ ",",
      {|["read", "edit", "bash", "echo", "count"]|},
    );

  test("tells the model the tools /tool changed and resumes it", () => {
    let fake = start();
    FakePi.runCommand(fake, "tool", "+bash -edit");
    expect(sent(fake))
    |> toEqual([
         (
           "pi-tool-manager.tool-changes",
           "The user changed your tools.\nAdded: bash\nRemoved: edit\nContinue your task with the tools now available.",
           true,
           true,
           "followUp",
         ),
       ]);
  });

  test("names the preset /tool-preset switched to", () => {
    let fake = start();
    FakePi.runCommand(fake, "tool-preset", "read-only");
    expect(List.map(((_, content, _, _, _)) => content, sent(fake)))
    |> toEqual([
         "The user switched to preset read-only.\nThe user changed your tools.\nRemoved: count, echo, edit\nContinue your task with the tools now available.",
       ]);
  });

  testAll(
    "says nothing when the tools stay the same",
    [
      ("tool", "+read"),
      ("tool", "-bash"),
      ("tool-preset", "no-bash"),
      ("tool", "+ghost"),
      ("tool-preset", "code"),
    ],
    ((command, args)) => {
      let fake = start();
      FakePi.runCommand(fake, command, args);
      expect(fake.messages) |> toEqual([]);
    },
  );

  test("says nothing when tellModel is off, and still notifies the user", () => {
    let fake = startTelling({|{"tellModel": false}|});
    FakePi.runCommand(fake, "tool", "+bash");
    expect((fake.messages, fake.notifications))
    |> toEqual(([], [("info", "Added: bash")]));
  });

  test("hides the message from the conversation when show is off", () => {
    let fake = startTelling({|{"show": false}|});
    FakePi.runCommand(fake, "tool", "+bash");
    expect(List.map(((_, _, display, _, _)) => display, sent(fake)))
    |> toEqual([false]);
  });

  test("says nothing about tools that register late", () => {
    let fake =
      startWith(
        ~tools=[FakePi.builtin("mcp__docs__search", "Search docs")],
        {|["read", "mcp__docs__*"]|},
      );
    FakePi.startTurn(fake);
    expect((FakePi.active(fake), fake.messages))
    |> toEqual((["mcp__docs__search", "read"], []));
  });
});

describe("guard", () => {
  testPromise("selects late tools matched by a pattern", () => {
    let fake =
      startWith(
        ~tools=[
          FakePi.builtin("mcp__docs__search", "Search docs"),
          FakePi.builtin("mcp__jira__search", "Search Jira"),
        ],
        {|["read", "echo", "count", "mcp__docs__*"]|},
      );
    FakePi.startTurn(fake);
    Js.Promise.all2((
      FakePi.call(fake, "mcp__docs__search", {|{"path": "q"}|}),
      FakePi.blockReason(fake, "mcp__jira__search"),
    ))
    |> Js.Promise.then_(((docs, jira)) =>
         Js.Promise.resolve((FakePi.active(fake), docs, jira))
       )
    |> resolvesTo(
         toEqual((
           ["count", "echo", "mcp__docs__search", "read"],
           {|ran mcp__docs__search {"path":"q"}|},
           Some(
             "mcp__jira__search is not allowed by the active tool selection (pi-tool-manager)",
           ),
         )),
       );
  });

  test("re-applies the selection when tools appear", () => {
    let fake =
      startWith(
        ~tools=[
          FakePi.builtin("late", "Registered late"),
          FakePi.builtin("intruder", "Not selected"),
        ],
        {|["read", "edit", "bash", "echo", "count", "late"]|},
      );
    FakePi.startTurn(fake);
    expect(FakePi.active(fake))
    |> toEqual(["count", "echo", "edit", "late", "read"]);
  });

  testPromise("blocks calls outside the selection", () =>
    FakePi.blockReason(start(), "bash")
    |> resolvesTo(
         toEqual(
           Some(
             "bash is not allowed by the active tool selection (pi-tool-manager)",
           ),
         ),
       )
  );

  testPromise("runs a command tool without a shell", () =>
    FakePi.call(start(), "echo", {|{"words": ["a b", "$(whoami)"]}|})
    |> resolvesTo(toEqual("stdout:\na b|$(whoami)|\n\nExit code: 0"))
  );

  testPromise("rejects invalid arguments of a command tool", () =>
    FakePi.call(start(), "echo", {|{"words": ["--evil"]}|})
    |> resolvesTo(toEqual("words does not allow \"--evil\""))
  );

  testPromise("quotes the values of a shell command", () =>
    FakePi.call(start(), "count", {|{"words": ["a", "b; echo hacked"]}|})
    |> resolvesTo(toEqual("stdout:\n2\n\nExit code: 0"))
  );
});

describe("intent schemas", () => {
  test("adds a required _intent parameter to the declared tools", () =>
    expect(declaredSchema(FakePi.project(start(), systemMessage), "read"))
    |> toEqual(
         {|{"type":"object","properties":{"path":{"type":"string"},"_intent":{"type":"string","minLength":1,"description":"Briefly explain why this tool call is necessary to achieve the user's current objective."}},"required":["path","_intent"]}|},
       )
  );

  test("keeps the schemas registered in pi", () => {
    let fake = start();
    ignore(FakePi.project(fake, systemMessage));
    expect(Js.Json.stringify(Hashtbl.find(fake.tools, "read").parameters))
    |> toEqual({|{"type":"object","properties":{"path":{"type":"string"}}}|});
  });

  test("leaves a schema it cannot extend and reports it once", () => {
    let fake = start();
    let messages = FakePi.project(fake, systemMessage);
    ignore(FakePi.project(fake, systemMessage));
    expect((declaredSchema(messages, "search"), fake.notifications))
    |> toEqual((
         {|{"type":"object","anyOf":[{"required":["q"]}]}|},
         [
           (
             "warning",
             {|pi-tool-manager: search runs without an intent because its parameter schema uses "anyOf" at the top level|},
           ),
         ],
       ));
  });

  test("leaves the transcript alone when the extension is not configured", () =>
    expect(
      Js.Json.stringify(
        FakePi.project(start(~settings=None, ()), systemMessage),
      ),
    )
    |> toEqual(Js.Json.stringify(Js.Json.parseExn(systemMessage)))
  );
});

describe("intents", () => {
  testPromise("gives the tool its arguments without the intent", () =>
    FakePi.call(start(), "read", {|{"path": "a"}|})
    |> resolvesTo(toEqual({|ran read {"path":"a"}|}))
  );

  testPromise("removes the intent from the message pi keeps", () =>
    FakePi.respond(
      start(),
      [("a", "read", {|{"path": "a", "_intent": "Read it"}|})],
    )
    |> Js.Promise.then_(((message, _)) =>
         Js.Promise.resolve(
           Transcript.toolCalls(message)
           |> List.map((call: Transcript.toolCall) =>
                Js.Json.stringify(call.arguments)
              ),
         )
       )
    |> resolvesTo(toEqual([{|{"path":"a"}|}]))
  );

  testPromise("blocks the calls without a valid intent", () =>
    FakePi.respond(
      start(),
      [
        ("a", "read", {|{"path": "a"}|}),
        ("b", "read", {|{"path": "b", "_intent": "  "}|}),
        ("c", "edit", {|{"path": "c", "_intent": 3}|}),
        ("d", "read", {|{"path": "d", "_intent": "Read d"}|}),
      ],
    )
    |> Js.Promise.then_(((_, texts)) => Js.Promise.resolve(texts))
    |> resolvesTo(
         toEqual([
           missingIntent("read"),
           missingIntent("read") ++ " The one given is empty.",
           missingIntent("edit") ++ " \"_intent\" must be a string.",
           {|ran read {"path":"d"}|},
         ]),
       )
  );

  testPromise("lets a tool keep its own _intent parameter", () => {
    let fake = startWith(~tools=[ownIntent], {|["read", "own_intent"]|});
    FakePi.startTurn(fake);
    FakePi.respond(fake, [("a", "own_intent", {|{"_intent": "mine"}|})])
    |> Js.Promise.then_(((_, texts)) =>
         Js.Promise.resolve((texts, fake.notifications))
       )
    |> resolvesTo(toEqual(([{|ran own_intent {"_intent":"mine"}|}], [])));
  });

  testPromise("takes the intents of the tools that take one only", () => {
    let fake = startWith(~tools=[ownIntent], {|["read", "own_intent"]|});
    FakePi.startTurn(fake);
    FakePi.respond(
      fake,
      [
        ("a", "own_intent", {|{"_intent": "mine"}|}),
        ("b", "read", {|{"path": "b", "_intent": "Read b"}|}),
      ],
    )
    |> Js.Promise.then_(((_, texts)) => Js.Promise.resolve(texts))
    |> resolvesTo(
         toEqual([
           {|ran own_intent {"_intent":"mine"}|},
           {|ran read {"path":"b"}|},
         ]),
       );
  });

  testPromise("leaves a tool that already declares the same _intent", () => {
    let enriched =
      FakePi.builtin(
        ~parameters=
          {|{"type": "object", "properties": {"_intent": {"type": "string", "minLength": 1, "description": "Briefly explain why this tool call is necessary to achieve the user's current objective."}}, "required": ["_intent"]}|},
        "enriched",
        "A tool that already asks for an intent",
      );
    let fake = startWith(~tools=[enriched], {|["read", "enriched"]|});
    FakePi.startTurn(fake);
    FakePi.respond(fake, [("a", "enriched", {|{"_intent": "mine"}|})])
    |> Js.Promise.then_(((_, texts)) => Js.Promise.resolve(texts))
    |> resolvesTo(toEqual([{|ran enriched {"_intent":"mine"}|}]));
  });

  test("leaves the messages without tool calls", () => {
    let message = Js.Json.parseExn({|{"role": "user", "content": "hi"}|});
    expect(FakePi.finalize(start(), message) === message) |> toBe(true);
  });

  test("sends the same transcript for the same history", () => {
    let fake = start();
    let first = Js.Json.stringify(FakePi.project(fake, systemMessage));
    expect(Js.Json.stringify(FakePi.project(fake, systemMessage)))
    |> toEqual(first);
  });

  testPromise("requires an intent from late tools", () => {
    let fake =
      startWith(
        ~tools=[FakePi.builtin("mcp__docs__search", "Search docs")],
        {|["read", "mcp__docs__*"]|},
      );
    FakePi.startTurn(fake);
    FakePi.respond(fake, [("a", "mcp__docs__search", {|{"path": "q"}|})])
    |> Js.Promise.then_(((_, texts)) => Js.Promise.resolve(texts))
    |> resolvesTo(toEqual([missingIntent("mcp__docs__search")]));
  });

  testPromise("does not reuse an intent across sessions", () => {
    let fake = start();
    ignore(
      FakePi.finalize(
        fake,
        FakePi.assistantMessage([
          ("a", "read", {|{"path": "a", "_intent": "Read"}|}),
        ]),
      ),
    );
    FakePi.startSession(~sessionId="session-2", fake);
    FakePi.blockReason(~id="a", fake, "read")
    |> resolvesTo(toEqual(Some(missingIntent("read"))));
  });

  testPromise("forgets the intents of calls that never ran", () => {
    let fake = start();
    ignore(
      FakePi.finalize(
        fake,
        FakePi.assistantMessage([
          ("a", "read", {|{"path": "a", "_intent": "Read"}|}),
        ]),
      ),
    );
    FakePi.endTurn(fake);
    FakePi.blockReason(~id="a", fake, "read")
    |> resolvesTo(toEqual(Some(missingIntent("read"))));
  });

  testPromise("restores the intents in the history sent to the model", () => {
    let fake = start();
    FakePi.respond(
      fake,
      [
        ("a", "read", {|{"path": "a", "_intent": "Read a"}|}),
        ("b", "read", {|{"path": "b"}|}),
      ],
    )
    |> Js.Promise.then_(((message, _)) =>
         Js.Promise.resolve(
           FakePi.project(fake, "[" ++ Js.Json.stringify(message) ++ "]")
           |> Js.Json.decodeArray
           |> Option.get
           |> Array.to_list
           |> List.concat_map(Transcript.toolCalls)
           |> List.map((call: Transcript.toolCall) =>
                Js.Json.stringify(call.arguments)
              ),
         )
       )
    |> resolvesTo(
         toEqual([{|{"path":"a","_intent":"Read a"}|}, {|{"path":"b"}|}]),
       );
  });
});

describe("streamed intents", () => {
  let showsIntent = seen =>
    List.exists(text => Js.String.includes(~search="_intent", text), seen);

  let streamedRead = (~id="a", ~path="a", intent) => [
    FakePi.Start(id),
    Delta(id, Some({|{"path": "|} ++ path ++ {|"}|})),
    Delta(id, Some({|{"path": "|} ++ path ++ {|", "_intent": "Rea"}|})),
    Delta(id, None),
    Delta(
      id,
      Some({|{"path": "|} ++ path ++ {|", "_intent": |} ++ intent ++ "}"),
    ),
    End(id, {|{"path": "|} ++ path ++ {|", "_intent": |} ++ intent ++ "}"),
  ];

  let intents = fake =>
    fake.FakePi.entries
    |> List.concat_map(IntentEntry.fromEntry)
    |> List.map((declared: IntentEntry.declared) => declared.text);

  test("never leaves the intent in the arguments pi draws", () => {
    let (_, seen) =
      FakePi.streamEvents(
        start(),
        [("a", "read")],
        streamedRead({|"Read a"|}),
      );
    expect((showsIntent(seen), List.rev(seen) |> List.hd))
    |> toEqual((false, {|{"path":"a"}|}));
  });

  testPromise("runs the call with the intent it streamed", () => {
    let fake = start();
    FakePi.respondStreamed(
      fake,
      [("a", "read")],
      streamedRead({|"Read a"|}),
    )
    |> Js.Promise.then_(((message, texts, _)) =>
         Js.Promise.resolve((
           texts,
           intents(fake),
           Transcript.toolCalls(message)
           |> List.map((call: Transcript.toolCall) =>
                Js.Json.stringify(call.arguments)
              ),
         ))
       )
    |> resolvesTo(
         toEqual((
           [{|ran read {"path":"a"}|}],
           ["Read a"],
           [{|{"path":"a"}|}],
         )),
       );
  });

  testPromise("takes an intent streamed before the other arguments", () => {
    let fake = start();
    FakePi.respondStreamed(
      fake,
      [("a", "read")],
      [
        Start("a"),
        Delta("a", Some({|{"_intent": "Re"}|})),
        Delta("a", Some({|{"_intent": "Read a"}|})),
        Delta("a", Some({|{"_intent": "Read a", "path": "a"}|})),
        End("a", {|{"_intent": "Read a", "path": "a"}|}),
      ],
    )
    |> Js.Promise.then_(((_, texts, seen)) =>
         Js.Promise.resolve((texts, intents(fake), showsIntent(seen)))
       )
    |> resolvesTo(
         toEqual(([{|ran read {"path":"a"}|}], ["Read a"], false)),
       );
  });

  testPromise("blocks the calls that streamed an invalid intent", () => {
    let fake = start();
    FakePi.respondStreamed(
      fake,
      [("a", "read"), ("b", "edit"), ("c", "read")],
      streamedRead(~id="a", {|"  "|})
      @ streamedRead(~id="b", ~path="b", "3")
      @ [
        Start("c"),
        Delta("c", Some({|{"path": "c"}|})),
        End("c", {|{"path": "c"}|}),
      ],
    )
    |> Js.Promise.then_(((_, texts, seen)) =>
         Js.Promise.resolve((texts, showsIntent(seen)))
       )
    |> resolvesTo(
         toEqual((
           [
             missingIntent("read") ++ " The one given is empty.",
             missingIntent("edit") ++ " \"_intent\" must be a string.",
             missingIntent("read"),
           ],
           false,
         )),
       );
  });

  testPromise(
    "reads the final arguments when they hold no streamed intent", () => {
    let fake = start();
    FakePi.respondStreamed(
      fake,
      [("a", "read")],
      [
        Start("a"),
        Delta("a", Some({|{"path": "a", "_intent": "Read a"}|})),
        End("a", "{}"),
      ],
    )
    |> Js.Promise.then_(((_, texts, _)) =>
         Js.Promise.resolve((texts, intents(fake)))
       )
    |> resolvesTo(toEqual(([missingIntent("read")], [])));
  });

  testPromise("cleans calls streamed side by side", () => {
    let fake = start();
    FakePi.respondStreamed(
      fake,
      [("a", "read"), ("b", "read")],
      [
        Start("a"),
        Delta("a", Some({|{"path": "a", "_intent": "Read"}|})),
        Start("b"),
        Delta("b", Some({|{"path": "b"}|})),
        Delta("a", Some({|{"path": "a", "_intent": "Read a"}|})),
        Delta("b", Some({|{"path": "b", "_intent": "Read b"}|})),
        End("a", {|{"path": "a", "_intent": "Read a"}|}),
        End("b", {|{"path": "b", "_intent": "Read b"}|}),
      ],
    )
    |> Js.Promise.then_(((_, texts, seen)) =>
         Js.Promise.resolve((
           texts,
           showsIntent(seen),
           FakePi.renderEntries(fake),
         ))
       )
    |> resolvesTo(
         toEqual((
           [{|ran read {"path":"a"}|}, {|ran read {"path":"b"}|}],
           false,
           [{js|<muted>◆ Read a <muted>◆ Read b|js}],
         )),
       );
  });

  testPromise("leaves the _intent of a tool that declares its own", () => {
    let fake = startWith(~tools=[ownIntent], {|["read", "own_intent"]|});
    FakePi.startTurn(fake);
    FakePi.respondStreamed(
      fake,
      [("a", "own_intent")],
      [
        Start("a"),
        Delta("a", Some({|{"_intent": "mine"}|})),
        End("a", {|{"_intent": "mine"}|}),
      ],
    )
    |> Js.Promise.then_(((_, texts, seen)) =>
         Js.Promise.resolve((texts, seen))
       )
    |> resolvesTo(
         toEqual((
           [{|ran own_intent {"_intent":"mine"}|}],
           [{|{}|}, {|{"_intent":"mine"}|}, {|{"_intent":"mine"}|}],
         )),
       );
  });

  test("leaves the arguments alone when intents are off", () => {
    let fake = startWith(~extra={|"intents": false,|}, {|["read", "edit"]|});
    let (message, seen) =
      FakePi.streamEvents(
        fake,
        [("a", "read")],
        streamedRead({|"Read a"|}),
      );
    expect((
      showsIntent(seen),
      FakePi.finalize(fake, message) === message,
      fake.entries,
      fake.workingMessages,
    ))
    |> toEqual((true, true, [], []));
  });

  testPromise("forgets the intent of an aborted answer", () => {
    let fake = start();
    let (message, seen) =
      FakePi.streamEvents(
        fake,
        [("a", "read")],
        [
          Start("a"),
          Delta("a", Some({|{"path": "a", "_intent": "Rea"}|})),
        ],
      );
    let finalized = FakePi.finalize(fake, message);
    FakePi.endTurn(fake);
    FakePi.blockReason(~id="a", fake, "read")
    |> Js.Promise.then_(reason =>
         Js.Promise.resolve((
           reason,
           showsIntent(seen),
           intents(fake),
           Transcript.toolCalls(finalized)
           |> List.map((call: Transcript.toolCall) =>
                Js.Json.stringify(call.arguments)
              ),
         ))
       )
    |> resolvesTo(
         toEqual((
           Some(missingIntent("read")),
           false,
           ["Rea"],
           [{|{"path":"a"}|}],
         )),
       );
  });

  test("shows the intent while it streams", () => {
    let fake = start();
    ignore(
      FakePi.streamEvents(
        fake,
        [("a", "read")],
        streamedRead({|"Read a"|}),
      ),
    );
    expect((fake.workingMessages, FakePi.renderEntries(fake)))
    |> toEqual(([Some("Rea"), Some("Read a")], [{js|<muted>◆ Read a|js}]));
  });

  testPromise("sends the streamed intent back to the model", () => {
    let fake = start();
    FakePi.respondStreamed(
      fake,
      [("a", "read")],
      streamedRead({|"Read a"|}),
    )
    |> Js.Promise.then_(((message, _, _)) =>
         Js.Promise.resolve(
           FakePi.project(fake, "[" ++ Js.Json.stringify(message) ++ "]")
           |> Js.Json.decodeArray
           |> Option.get
           |> Array.to_list
           |> List.concat_map(Transcript.toolCalls)
           |> List.map((call: Transcript.toolCall) =>
                Js.Json.stringify(call.arguments)
              ),
         )
       )
    |> resolvesTo(toEqual([{|{"path":"a","_intent":"Read a"}|}]));
  });

  testPromise("passes a streamed intent to nested calls", () => {
    let fake =
      startWith(~strictIntent=true, ~tools=[script], {|["read", "script"]|});
    FakePi.startTurn(fake);
    FakePi.respondStreamed(
      fake,
      [("s", "script")],
      [
        Start("s"),
        Delta("s", Some({|{"_intent": "Run the script"}|})),
        End("s", {|{"_intent": "Run the script"}|}),
      ],
    )
    |> Js.Promise.then_(((_, texts, _)) => Js.Promise.resolve(texts))
    |> resolvesTo(toEqual([{|ran read {"path":"a"}|}]));
  });

  testPromise("records the streamed intent in the audit log", () => {
    let file = tempFile();
    let fake =
      start(~settings=Some(auditSettings(~file, {|["read", "edit"]|})), ());
    FakePi.respondStreamed(
      fake,
      [("a", "read")],
      streamedRead({|"Read the file"|}),
    )
    |> Js.Promise.then_(_ =>
         Js.Promise.resolve(
           readEvents(file)
           |> List.map(event =>
                (
                  List.assoc_opt("intent", event),
                  List.assoc_opt("intentSource", event),
                )
              ),
         )
       )
    |> resolvesTo(
         toEqual([(Some({|"Read the file"|}), Some({|"declared"|}))]),
       );
  });
});

describe("intent display", () => {
  let intentLine = text => {js|<muted>◆ |js} ++ text;

  let blocks = fake =>
    fake.FakePi.entries
    |> List.filter_map(IntentBlock.fromEntry)
    |> List.map((block: IntentBlock.t) => block.firstToolCallId);

  let answer = [
    ("a", "read", {|{"path": "a", "_intent": "Read a"}|}),
    ("b", "read", {|{"path": "b"}|}),
    ("c", "edit", {|{"path": "c", "_intent": "Fix c"}|}),
  ];

  test("shows the intents of an answer together, in one block", () => {
    let fake = start();
    FakePi.stream(fake, answer);
    expect((blocks(fake), FakePi.renderEntries(fake)))
    |> toEqual((
         ["a"],
         [intentLine("Read a") ++ " " ++ intentLine("Fix c")],
       ));
  });

  test("opens no block for an answer without intents", () => {
    let fake = startWith(~tools=[ownIntent], {|["read", "own_intent"]|});
    FakePi.startTurn(fake);
    FakePi.stream(
      fake,
      [
        ("a", "own_intent", {|{"_intent": "mine"}|}),
        ("b", "read", {|{"path": "b"}|}),
      ],
    );
    expect(blocks(fake)) |> toEqual([]);
  });

  testPromise("opens a new block for each answer", () => {
    let fake = start();
    FakePi.stream(fake, answer);
    FakePi.respond(fake, answer)
    |> Js.Promise.then_(_ => {
         FakePi.stream(
           fake,
           [("d", "read", {|{"path": "d", "_intent": "Read d"}|})],
         );
         Js.Promise.resolve((blocks(fake), FakePi.renderEntries(fake)));
       })
    |> resolvesTo(
         toEqual((
           ["a", "d"],
           [
             intentLine("Read a") ++ " " ++ intentLine("Fix c"),
             intentLine("Read d"),
           ],
         )),
       );
  });

  test("shows the intents of a resumed session", () => {
    let fake = start();
    fake.entries = [
      FakePi.customEntry(
        IntentBlock.entryType,
        IntentBlock.encode({ firstToolCallId: "old-1" }),
      ),
      FakePi.customEntry(
        IntentEntry.entryType,
        IntentEntry.encode([
          {
            IntentEntry.toolCallId: "old-1",
            tool: "read",
            text: "Read the old file",
          },
          {
            IntentEntry.toolCallId: "old-2",
            tool: "edit",
            text: "Fix it",
          },
        ]),
      ),
    ];
    FakePi.startSession(~sessionId="session-0", fake);
    expect(FakePi.renderEntries(fake))
    |> toEqual([
         intentLine("Read the old file") ++ " " ++ intentLine("Fix it"),
       ]);
  });

  test("leaves the rendering of the tools to pi", () => {
    let fake = start();
    expect(Hashtbl.length(fake.entryRenderers)) |> toEqual(1);
  });
});

describe("showIntents", () => {
  let answer = [
    ("a", "read", {|{"path": "a", "_intent": "Read a"}|}),
    ("b", "edit", {|{"path": "b", "_intent": "Fix b"}|}),
  ];

  let startShowing = showIntents =>
    startWith(
      ~extra={|"showIntents": |} ++ showIntents ++ ",",
      {|["read", "edit"]|},
    );

  let shown = fake => (
    FakePi.renderEntries(fake),
    fake.FakePi.workingMessages,
  );

  testAll(
    "shows the intents where the configuration asks",
    [
      (
        {|{}|},
        (
          [{js|<muted>◆ Read a <muted>◆ Fix b|js}],
          [Some("Read a"), Some("Fix b")],
        ),
      ),
      (
        {|{"conversation": false}|},
        ([], [Some("Read a"), Some("Fix b")]),
      ),
      (
        {|{"workingMessage": false}|},
        ([{js|<muted>◆ Read a <muted>◆ Fix b|js}], []),
      ),
      ({|{"conversation": false, "workingMessage": false}|}, ([], [])),
    ],
    ((showIntents, expected)) => {
      let fake = startShowing(showIntents);
      FakePi.stream(fake, answer);
      expect(shown(fake)) |> toEqual(expected);
    },
  );

  testPromise("still requires and records the intents when none are shown", () => {
    let fake =
      startShowing({|{"conversation": false, "workingMessage": false}|});
    FakePi.respond(
      fake,
      [
        ("a", "read", {|{"path": "a", "_intent": "Read a"}|}),
        ("b", "read", {|{"path": "b"}|}),
      ],
    )
    |> Js.Promise.then_(((_, texts)) =>
         Js.Promise.resolve((
           texts,
           fake.entries
           |> List.concat_map(IntentEntry.fromEntry)
           |> List.length,
         ))
       )
    |> resolvesTo(
         toEqual(([{|ran read {"path":"a"}|}, missingIntent("read")], 1)),
       );
  });
});

describe("working message", () => {
  let answer = [
    ("a", "read", {|{"path": "a", "_intent": "Read a"}|}),
    ("b", "read", {|{"path": "b"}|}),
    ("c", "edit", {|{"path": "c", "_intent": "Fix c"}|}),
  ];

  test("shows each intent while the model writes it", () => {
    let fake = start();
    FakePi.stream(fake, answer);
    expect(fake.workingMessages)
    |> toEqual([Some("Read a"), Some("Fix c")]);
  });

  testPromise(
    "shows the intent of the running tool, then the default message", () => {
    let fake = start();
    FakePi.respond(fake, answer)
    |> Js.Promise.then_(_ => Js.Promise.resolve(fake.workingMessages))
    |> resolvesTo(
         toEqual([Some("Read a"), None, Some("Fix c"), None, None]),
       );
  });

  testPromise("keeps the intent of the calling tool during nested calls", () => {
    let fake = startWith(~tools=[script], {|["read", "script"]|});
    FakePi.startTurn(fake);
    FakePi.call(~id="s", ~intent="Run the script", fake, "script", "{}")
    |> Js.Promise.then_(_ => Js.Promise.resolve(fake.workingMessages))
    |> resolvesTo(toEqual([Some("Run the script"), None, None]));
  });

  testPromise("leaves the working message alone when not configured", () => {
    let fake = start(~settings=None, ());
    FakePi.stream(fake, answer);
    FakePi.respond(fake, answer)
    |> Js.Promise.then_(_ => Js.Promise.resolve(fake.workingMessages))
    |> resolvesTo(toEqual([]));
  });
});

describe("/tool-intents", () => {
  let time = Catalog.clock(Js.Date.fromString(FakePi.entryTimestamp));

  let historyLine = (tool, text) =>
    {js|<dim>|js} ++ time ++ " <accent>" ++ tool ++ {js|<muted> · |js} ++ text;

  let answer = [
    ("a", "read", {|{"path": "a", "_intent": "Read a"}|}),
    ("b", "edit", {|{"path": "b", "_intent": "Fix b"}|}),
  ];

  testPromise("shows the latest intents, then hides them", () => {
    let fake = start();
    FakePi.respond(fake, answer)
    |> Js.Promise.then_(_ => {
         FakePi.runCommand(fake, "tool-intents", "");
         let shown = FakePi.widgetLines(fake);
         FakePi.runCommand(fake, "tool-intents", "");
         Js.Promise.resolve((shown, FakePi.widgetLines(fake)));
       })
    |> resolvesTo(
         toEqual((
           Some([
             historyLine("read", "Read a"),
             historyLine("edit", "Fix b"),
           ]),
           None,
         )),
       );
  });

  test("says when there is no intent yet", () => {
    let fake = start();
    FakePi.runCommand(fake, "tool-intents", "");
    expect(FakePi.widgetLines(fake))
    |> toEqual(Some(["<muted>No intents in this session yet"]));
  });

  testPromise("follows the new intents while it is shown", () => {
    let fake = start();
    FakePi.runCommand(fake, "tool-intents", "");
    FakePi.respond(fake, answer)
    |> Js.Promise.then_(_ => Js.Promise.resolve(FakePi.widgetLines(fake)))
    |> resolvesTo(
         toEqual(
           Some([
             historyLine("read", "Read a"),
             historyLine("edit", "Fix b"),
           ]),
         ),
       );
  });

  testPromise("keeps the 10 latest intents", () => {
    let fake = start();
    let calls =
      List.init(12, index =>
        (
          "call-" ++ string_of_int(index),
          "read",
          Printf.sprintf({|{"path": "a", "_intent": "Read %d"}|}, index),
        )
      );
    FakePi.respond(fake, calls)
    |> Js.Promise.then_(_ => {
         FakePi.runCommand(fake, "tool-intents", "");
         Js.Promise.resolve(
           Option.map(
             lines => (List.length(lines), List.hd(lines)),
             FakePi.widgetLines(fake),
           ),
         );
       })
    |> resolvesTo(toEqual(Some((10, historyLine("read", "Read 2")))));
  });

  testPromise("follows the branch after /tree", () => {
    let fake = start();
    FakePi.respond(fake, answer)
    |> Js.Promise.then_(_ => {
         FakePi.runCommand(fake, "tool-intents", "");
         FakePi.navigateTree(fake, []);
         Js.Promise.resolve(FakePi.widgetLines(fake));
       })
    |> resolvesTo(toEqual(Some(["<muted>No intents in this session yet"])));
  });

  test("reports that the extension is not configured", () => {
    let fake = start(~settings=None, ());
    FakePi.runCommand(fake, "tool-intents", "");
    expect((FakePi.widgetLines(fake), fake.notifications))
    |> toEqual((None, [("error", "pi-tool-manager is not configured")]));
  });

  let manyCalls =
    List.init(12, index =>
      (
        "call-" ++ string_of_int(index),
        "read",
        Printf.sprintf({|{"path": "a", "_intent": "Read %d"}|}, index),
      )
    );

  let lineCount = fake => Option.map(List.length, FakePi.widgetLines(fake));

  let startLimited = () =>
    startWith(
      ~extra={|"intentHistory": {"limit": 5},|},
      {|["read", "edit"]|},
    );

  testPromise("uses the limit of the settings", () => {
    let fake = startLimited();
    FakePi.respond(fake, manyCalls)
    |> Js.Promise.then_(_ => {
         FakePi.runCommand(fake, "tool-intents", "");
         Js.Promise.resolve(lineCount(fake));
       })
    |> resolvesTo(toEqual(Some(5)));
  });

  testPromise(
    "lets the command override the limit, and keeps it while shown", () => {
    let fake = startLimited();
    FakePi.respond(fake, manyCalls)
    |> Js.Promise.then_(_ => {
         FakePi.runCommand(fake, "tool-intents", "3");
         let shown = lineCount(fake);
         FakePi.runCommand(fake, "tool-intents", "8");
         let resized = lineCount(fake);
         FakePi.respond(
           fake,
           [("x", "read", {|{"path": "x", "_intent": "Read x"}|})],
         )
         |> Js.Promise.then_(_ =>
              Js.Promise.resolve((shown, resized, lineCount(fake)))
            );
       })
    |> resolvesTo(toEqual((Some(3), Some(8), Some(8))));
  });

  testPromise("goes back to the settings after the widget is hidden", () => {
    let fake = startLimited();
    FakePi.respond(fake, manyCalls)
    |> Js.Promise.then_(_ => {
         FakePi.runCommand(fake, "tool-intents", "3");
         FakePi.runCommand(fake, "tool-intents", "");
         let hidden = lineCount(fake);
         FakePi.runCommand(fake, "tool-intents", "");
         Js.Promise.resolve((hidden, lineCount(fake)));
       })
    |> resolvesTo(toEqual((None, Some(5))));
  });

  testPromise("toggles the list with alt+i", () => {
    let fake = start();
    FakePi.respond(fake, answer)
    |> Js.Promise.then_(_ => {
         FakePi.pressShortcut(fake, "alt+i");
         let shown = FakePi.widgetLines(fake);
         FakePi.pressShortcut(fake, "alt+i");
         Js.Promise.resolve((shown, FakePi.widgetLines(fake)));
       })
    |> resolvesTo(
         toEqual((
           Some([
             historyLine("read", "Read a"),
             historyLine("edit", "Fix b"),
           ]),
           None,
         )),
       );
  });

  testAll(
    "registers the shortcut of the configuration",
    [
      ("", ["alt+i"]),
      ({|"intentHistory": {"shortcut": "ctrl+shift+i"},|}, ["ctrl+shift+i"]),
      ({|"intentHistory": {"shortcut": ""},|}, []),
    ],
    ((extra, expected)) => {
      let fake = startWith(~extra, {|["read"]|});
      expect(List.of_seq(Hashtbl.to_seq_keys(fake.shortcuts)))
      |> toEqual(expected);
    },
  );

  test("registers no shortcut when not configured", () => {
    let fake = start(~settings=None, ());
    expect(Hashtbl.length(fake.shortcuts)) |> toEqual(0);
  });

  test("reports an invalid count and leaves the widget alone", () => {
    let fake = start();
    FakePi.runCommand(fake, "tool-intents", "many");
    expect((FakePi.widgetLines(fake), fake.notifications))
    |> toEqual((
         None,
         [
           (
             "error",
             "Usage: /tool-intents [count], where count is a positive integer",
           ),
         ],
       ));
  });
});

describe("intents disabled", () => {
  let startDisabled = (~tools=[], baseTools) =>
    startWith(
      ~strictIntent=true,
      ~extra={|"intents": false,|},
      ~tools,
      baseTools,
    );

  test("sends the schemas and the history as they are", () => {
    let fake = startDisabled({|["read", "edit"]|});
    expect((
      Js.Json.stringify(FakePi.project(fake, systemMessage)),
      fake.notifications,
    ))
    |> toEqual((Js.Json.stringify(Js.Json.parseExn(systemMessage)), []));
  });

  testPromise("runs the calls without an intent", () =>
    FakePi.respond(
      startDisabled({|["read", "edit"]|}),
      [("a", "read", {|{"path": "a"}|})],
    )
    |> Js.Promise.then_(((_, texts)) => Js.Promise.resolve(texts))
    |> resolvesTo(toEqual([{|ran read {"path":"a"}|}]))
  );

  testPromise("ignores strictIntent for the calls other tools make", () => {
    let fake = startDisabled(~tools=[script], {|["read", "script"]|});
    FakePi.startTurn(fake);
    FakePi.respond(fake, [("s", "script", "{}")])
    |> Js.Promise.then_(((_, texts)) => Js.Promise.resolve(texts))
    |> resolvesTo(toEqual([{|ran read {"path":"a"}|}]));
  });

  testPromise("keeps the selection and the policies", () => {
    let fake =
      start(
        ~settings=
          Some(
            {|{"intents": false, "baseTools": ["read", "edit"], "policies": {"edit": "deny"}}|},
          ),
        (),
      );
    Js.Promise.all2((
      FakePi.blockReason(fake, "bash"),
      FakePi.blockReason(fake, "edit"),
    ))
    |> resolvesTo(
         toEqual((
           Some(
             "bash is not allowed by the active tool selection (pi-tool-manager)",
           ),
           Some("edit is denied by the tool policy (pi-tool-manager)"),
         )),
       );
  });

  test("registers no shortcut", () =>
    expect(Hashtbl.length(startDisabled({|["read"]|}).shortcuts))
    |> toEqual(0)
  );

  test("still shows the intents the session already holds", () => {
    let fake = startDisabled({|["read"]|});
    fake.entries = [
      FakePi.customEntry(
        IntentEntry.entryType,
        IntentEntry.encode([
          {
            IntentEntry.toolCallId: "old",
            tool: "read",
            text: "Read the old file",
          },
        ]),
      ),
    ];
    FakePi.runCommand(fake, "tool-intents", "");
    expect(FakePi.widgetLines(fake))
    |> toEqual(
         Some([
           {js|<dim>|js}
           ++ Catalog.clock(Js.Date.fromString(FakePi.entryTimestamp))
           ++ {js| <accent>read<muted> · Read the old file|js},
         ]),
       );
  });
});

describe("strictIntent", () => {
  let startScript = (~strictIntent) =>
    startWith(~strictIntent, ~tools=[script], {|["read", "script"]|});

  testPromise("passes the intent of a call to the calls it makes", () => {
    let fake = startScript(~strictIntent=true);
    FakePi.startTurn(fake);
    FakePi.call(fake, "script", "{}")
    |> resolvesTo(toEqual({|ran read {"path":"a"}|}));
  });

  testPromise("blocks nested calls without an intent to inherit", () =>
    FakePi.blockReason(
      ~id="other/1",
      ~parent="other",
      startScript(~strictIntent=true),
      "read",
    )
    |> resolvesTo(
         toEqual(
           Some(
             {|Tool "read" was called by another tool that has no intent to pass on: call it directly with an "_intent" argument (strictIntent, pi-tool-manager)|},
           ),
         ),
       )
  );

  testPromise("allows nested calls without an intent by default", () =>
    FakePi.blockReason(
      ~id="other/1",
      ~parent="other",
      startScript(~strictIntent=false),
      "read",
    )
    |> resolvesTo(toEqual(None))
  );

  testPromise("asks for an intent on direct calls of model-only tools", () => {
    let fake =
      startWith(~strictIntent=true, ~tools=[ask], {|["read", "ask"]|});
    FakePi.startTurn(fake);
    FakePi.respond(fake, [("a", "ask", "{}")])
    |> Js.Promise.then_(((_, texts)) => Js.Promise.resolve(texts))
    |> resolvesTo(toEqual([missingIntent("ask")]));
  });
});

describe("policies", () => {
  let startWithPolicies = (~answer=?, ()) => {
    let fake =
      start(
        ~settings=
          Some(
            {|{
  "baseTools": ["read", "edit", "bash"],
  "presets": {"review": ["-bash"]},
  "policies": {"bash": "deny", "edit": "ask"},
  "presetPolicies": {"review": {"edit": "deny"}}
}|},
          ),
        (),
      );
    fake.answer = answer;
    fake;
  };

  testPromise("blocks denied tools despite a valid intent", () =>
    FakePi.call(startWithPolicies(), "bash", "{}")
    |> resolvesTo(
         toEqual("bash is denied by the tool policy (pi-tool-manager)"),
       )
  );

  testPromise("asks before running a tool, with the intent", () => {
    let fake = startWithPolicies(~answer=true, ());
    FakePi.call(fake, "edit", ~intent="Fix the typo", {|{"path": "a"}|})
    |> Js.Promise.then_(text =>
         Js.Promise.resolve((text, fake.confirmations))
       )
    |> resolvesTo(
         toEqual((
           {|ran edit {"path":"a"}|},
           [
             (
               "Allow edit?",
               "Intent: Fix the typo\nArguments: {\"path\":\"a\"}",
             ),
           ],
         )),
       );
  });

  testPromise("blocks a tool the user refuses", () =>
    FakePi.call(startWithPolicies(~answer=false, ()), "edit", "{}")
    |> resolvesTo(toEqual("edit was not approved"))
  );

  testPromise("blocks tools to confirm without a user interface", () =>
    FakePi.call(startWithPolicies(), "edit", "{}")
    |> resolvesTo(
         toEqual(
           "edit needs a confirmation, which is not available without a user interface (pi-tool-manager)",
         ),
       )
  );

  testPromise("applies the policies of the active preset", () => {
    let fake = startWithPolicies(~answer=true, ());
    FakePi.runCommand(fake, "tool-preset", "review");
    FakePi.call(fake, "edit", "{}")
    |> resolvesTo(
         toEqual("edit is denied by the tool policy (pi-tool-manager)"),
       );
  });
});

describe("audit log", () => {
  testPromise("records calls, intents, decisions and selection changes", () => {
    let file = tempFile();
    let fake =
      start(~settings=Some(auditSettings(~file, {|["read", "edit"]|})), ());
    FakePi.respond(
      fake,
      [
        ("a", "read", {|{"path": "a", "_intent": "Read the file"}|}),
        ("b", "edit", {|{"path": "a", "_intent": "Fix the typo"}|}),
        ("c", "read", {|{"path": "b"}|}),
      ],
    )
    |> Js.Promise.then_(_ => {
         FakePi.runCommand(fake, "tool-preset", "read-only");
         Js.Promise.resolve(readEvents(file));
       })
    |> resolvesTo(
         toEqual([
           [
             ("type", {|"tool_call"|}),
             ("tool", {|"read"|}),
             ("toolCallId", {|"a"|}),
             ("intent", {|"Read the file"|}),
             ("intentSource", {|"declared"|}),
             ("preset", "null"),
             ("decision", {|"allowed"|}),
             ("reason", "null"),
             ("status", {|"success"|}),
             ("sessionId", {|"session-1"|}),
           ],
           [
             ("type", {|"tool_call"|}),
             ("tool", {|"edit"|}),
             ("toolCallId", {|"b"|}),
             ("intent", {|"Fix the typo"|}),
             ("intentSource", {|"declared"|}),
             ("preset", "null"),
             ("decision", {|"blocked"|}),
             (
               "reason",
               {|"edit is denied by the tool policy (pi-tool-manager)"|},
             ),
             ("status", "null"),
             ("sessionId", {|"session-1"|}),
           ],
           [
             ("type", {|"tool_call"|}),
             ("tool", {|"read"|}),
             ("toolCallId", {|"c"|}),
             ("intent", "null"),
             ("intentSource", "null"),
             ("preset", "null"),
             ("decision", {|"blocked"|}),
             (
               "reason",
               Js.Json.stringify(Js.Json.string(missingIntent("read"))),
             ),
             ("status", "null"),
             ("sessionId", {|"session-1"|}),
           ],
           [
             ("type", {|"selection"|}),
             ("preset", {|"read-only"|}),
             ("sessionId", {|"session-1"|}),
           ],
         ]),
       );
  });

  testPromise("marks the intents passed on to nested calls", () => {
    let file = tempFile();
    let fake =
      start(
        ~settings=Some(auditSettings(~file, {|["read", "script"]|})),
        ~tools=[script],
        (),
      );
    FakePi.startTurn(fake);
    FakePi.call(~id="s", ~intent="Run the script", fake, "script", "{}")
    |> Js.Promise.then_(_ => Js.Promise.resolve(readEvents(file)))
    |> resolvesTo(
         toEqual([
           [
             ("type", {|"tool_call"|}),
             ("tool", {|"read"|}),
             ("toolCallId", {|"s/1"|}),
             ("intent", {|"Run the script"|}),
             ("intentSource", {|"inherited"|}),
             ("preset", "null"),
             ("decision", {|"allowed"|}),
             ("reason", "null"),
             ("status", {|"success"|}),
             ("sessionId", {|"session-1"|}),
           ],
           [
             ("type", {|"tool_call"|}),
             ("tool", {|"script"|}),
             ("toolCallId", {|"s"|}),
             ("intent", {|"Run the script"|}),
             ("intentSource", {|"declared"|}),
             ("preset", "null"),
             ("decision", {|"allowed"|}),
             ("reason", "null"),
             ("status", {|"success"|}),
             ("sessionId", {|"session-1"|}),
           ],
         ]),
       );
  });

  test("reports once that it cannot write", () => {
    let fake =
      start(
        ~settings=
          Some(
            {|{"baseTools": ["read", "edit"], "presets": {"a": ["-edit"]}, "audit": {"file": "/nonexistent/dir/audit.jsonl"}}|},
          ),
        (),
      );
    FakePi.runCommand(fake, "tool-preset", "a");
    FakePi.runCommand(fake, "tool-preset", "a");
    expect(
      fake.notifications
      |> List.filter(((level, _)) => level == "warning")
      |> List.length,
    )
    |> toEqual(1);
  });
});

describe("command-line tool environment", () => {
  let startWithEnvironment = () =>
    start(
      ~settings=
        Some(
          {|{
  "baseTools": ["show_env"],
  "inheritEnv": false,
  "allowedEnv": ["PATH"],
  "tools": {
    "show_env": {
      "description": "Print a variable",
      "command": ["printenv", "{name}"],
      "parameters": {"name": {"type": "string", "required": true}},
      "env": {"EXTRA": "yes"}
    }
  }
}|},
        ),
      (),
    );

  testPromise("hides the variables that are not allowed", () =>
    FakePi.call(startWithEnvironment(), "show_env", {|{"name": "HOME"}|})
    |> resolvesTo(toEqual("Exit code: 1"))
  );

  testPromise("passes the env of the tool", () =>
    FakePi.call(startWithEnvironment(), "show_env", {|{"name": "EXTRA"}|})
    |> resolvesTo(toEqual("stdout:\nyes\n\nExit code: 0"))
  );
});

describe("event bus", () => {
  let switchPreset = "tool-manager:switch-preset";
  let addTools = "tool-manager:add-tools";
  let removeTools = "tool-manager:remove-tools";
  let ready = "tool-manager:ready";

  let count = (fake: FakePi.t, channel) =>
    fake.emitted |> List.filter(name => name == channel) |> List.length;

  let sourceOf = line =>
    Option.bind(Js.Json.decodeObject(Js.Json.parseExn(line)), fields =>
      Json.stringField(fields, "source")
    );

  let selectionSources = file =>
    readFile(file)
    |> String.trim
    |> String.split_on_char('\n')
    |> List.filter(line => String.length(line) > 0)
    |> List.map(sourceOf);

  test("switches the preset in silence", () => {
    let fake = start();
    FakePi.request(
      fake,
      switchPreset,
      Js.Json.parseExn({|{"source": "tempete", "preset": "read-only"}|}),
    );
    expect((FakePi.active(fake), fake.notifications, fake.messages))
    |> toEqual((["read"], [], []));
  });

  test("adds tools in silence", () => {
    let fake = start();
    FakePi.request(
      fake,
      addTools,
      Js.Json.parseExn({|{"source": "tempete", "tools": ["bash"]}|}),
    );
    expect((FakePi.active(fake), fake.notifications, fake.messages))
    |> toEqual((["bash", "count", "echo", "edit", "read"], [], []));
  });

  test("removes tools in silence", () => {
    let fake = start();
    FakePi.request(
      fake,
      removeTools,
      Js.Json.parseExn({|{"source": "tempete", "tools": ["edit"]}|}),
    );
    expect((FakePi.active(fake), fake.notifications, fake.messages))
    |> toEqual((["count", "echo", "read"], [], []));
  });

  test("accepts patterns like /tool does", () => {
    let fake =
      start(
        ~tools=[
          FakePi.builtin("mcp__docs__search", "Search docs"),
          FakePi.builtin("mcp__jira__search", "Search Jira"),
        ],
        (),
      );
    FakePi.request(
      fake,
      addTools,
      Js.Json.parseExn({|{"source": "tempete", "tools": ["mcp__*"]}|}),
    );
    expect(FakePi.active(fake))
    |> toEqual([
         "count",
         "echo",
         "edit",
         "mcp__docs__search",
         "mcp__jira__search",
         "read",
       ]);
  });

  test("tells the model and shows the change with notify", () => {
    let fake = start();
    FakePi.request(
      fake,
      addTools,
      Js.Json.parseExn(
        {|{"source": "tempete", "tools": ["bash"], "notify": true}|},
      ),
    );
    expect(
      List.map(
        ((message: Pi.customMessage, delivery: Pi.delivery)) =>
          (
            message.customType,
            message.content,
            message.display,
            delivery.triggerTurn,
          ),
        fake.messages,
      ),
    )
    |> toEqual([
         (
           "pi-tool-manager.tool-changes",
           "The user changed your tools.\nAdded: bash\nContinue your task with the tools now available.",
           true,
           true,
         ),
       ]);
  });

  test("stays silent with notify when nothing changes", () => {
    let fake = start();
    FakePi.request(
      fake,
      addTools,
      Js.Json.parseExn(
        {|{"source": "tempete", "tools": ["read"], "notify": true}|},
      ),
    );
    expect(fake.messages) |> toEqual([]);
  });

  test("ignores toolChanges, which only apply to the commands", () => {
    let fake =
      start(
        ~settings=
          Some(
            {|{"baseTools": ["read", "bash"], "toolChanges": {"tellModel": true, "show": true}}|},
          ),
        (),
      );
    FakePi.request(
      fake,
      removeTools,
      Js.Json.parseExn({|{"source": "tempete", "tools": ["bash"]}|}),
    );
    expect(fake.messages) |> toEqual([]);
  });

  testAll(
    "reports an error to the user with the source",
    [
      (
        switchPreset,
        {|{"source": "tempete", "preset": "ghost"}|},
        "tempete: Unknown preset \"ghost\" (available: no-bash, read-only)",
      ),
      (
        addTools,
        {|{"source": "tempete", "tools": ["ghost"]}|},
        "tempete: Unknown tools: ghost",
      ),
      (
        removeTools,
        {|{"source": "tempete", "tools": ["nothing_*"]}|},
        "tempete: No tool matches nothing_*",
      ),
      (
        switchPreset,
        {|{"source": "tempete"}|},
        "tempete: request.preset is required",
      ),
      (
        addTools,
        {|{"source": "tempete", "tools": ["+bash"]}|},
        "tempete: request.tools must list plain tool names, got \"+bash\"",
      ),
    ],
    ((channel, data, expected)) => {
      let fake = start();
      FakePi.request(fake, channel, Js.Json.parseExn(data));
      expect((fake.notifications, fake.messages, FakePi.active(fake)))
      |> toEqual((
           [("error", expected)],
           [],
           ["count", "echo", "edit", "read"],
         ));
    },
  );

  testAll(
    "rejects a request without a source",
    [
      {|{"preset": "read-only"}|},
      {|{"source": "", "preset": "read-only"}|},
      {|"read-only"|},
    ],
    data => {
      let fake = start();
      FakePi.request(fake, switchPreset, Js.Json.parseExn(data));
      expect((
        List.map(((level, _)) => level, fake.notifications),
        FakePi.active(fake),
      ))
      |> toEqual((["error"], ["count", "echo", "edit", "read"]));
    },
  );

  test("never tells the model about an error", () => {
    let fake = start();
    FakePi.request(
      fake,
      switchPreset,
      Js.Json.parseExn(
        {|{"source": "tempete", "preset": "ghost", "notify": true}|},
      ),
    );
    expect(fake.messages) |> toEqual([]);
  });

  test("reports an invalid configuration to the user", () => {
    let fake = start(~settings=Some({|{"baseTools": "read"}|}), ());
    FakePi.request(
      fake,
      switchPreset,
      Js.Json.parseExn({|{"source": "tempete", "preset": "read-only"}|}),
    );
    expect(List.map(((level, _)) => level, fake.notifications))
    |> toEqual(["error", "error"]);
  });

  test("keeps a request until the session starts, then handles it", () => {
    let fake = FakePi.create(Some(settings()));
    Extension.activate(FakePi.api(fake));
    FakePi.request(
      fake,
      switchPreset,
      Js.Json.parseExn({|{"source": "tempete", "preset": "read-only"}|}),
    );
    let before = FakePi.active(fake);
    FakePi.startSession(fake);
    expect((before, FakePi.active(fake), count(fake, ready)))
    |> toEqual((["bash", "edit", "grep", "read"], ["read"], 1));
  });

  test("handles requests kept before the session in order", () => {
    let fake = FakePi.create(Some(settings()));
    Extension.activate(FakePi.api(fake));
    FakePi.request(
      fake,
      switchPreset,
      Js.Json.parseExn({|{"source": "tempete", "preset": "read-only"}|}),
    );
    FakePi.request(
      fake,
      addTools,
      Js.Json.parseExn({|{"source": "tempete", "tools": ["edit"]}|}),
    );
    FakePi.startSession(fake);
    expect(FakePi.active(fake)) |> toEqual(["edit", "read"]);
  });

  test("announces itself at every session start", () => {
    let fake = start();
    FakePi.startSession(~sessionId="session-2", fake);
    FakePi.startSession(~sessionId="session-3", fake);
    expect(count(fake, ready)) |> toEqual(3);
  });

  test("starts each session again from the configuration", () => {
    let fake = start();
    FakePi.request(
      fake,
      switchPreset,
      Js.Json.parseExn({|{"source": "tempete", "preset": "read-only"}|}),
    );
    FakePi.startSession(~sessionId="session-2", fake);
    expect(FakePi.active(fake))
    |> toEqual(["count", "echo", "edit", "read"]);
  });

  test("goes through the same selection as the commands", () => {
    let fake = start();
    FakePi.request(
      fake,
      switchPreset,
      Js.Json.parseExn({|{"source": "tempete", "preset": "read-only"}|}),
    );
    FakePi.runCommand(fake, "tool", "+bash");
    FakePi.request(
      fake,
      removeTools,
      Js.Json.parseExn({|{"source": "tempete", "tools": ["bash"]}|}),
    );
    expect(FakePi.active(fake)) |> toEqual(["read"]);
  });

  testPromise("keeps the policies and the selection for the calls", () => {
    let fake =
      start(
        ~settings=
          Some(
            {|{"baseTools": ["read", "edit", "bash"], "intents": false, "policies": {"edit": "deny"}}|},
          ),
        (),
      );
    FakePi.request(
      fake,
      addTools,
      Js.Json.parseExn({|{"source": "tempete", "tools": ["edit"]}|}),
    );
    FakePi.blockReason(fake, "edit")
    |> resolvesTo(
         toEqual(
           Some("edit is denied by the tool policy (pi-tool-manager)"),
         ),
       );
  });

  testPromise("tells an extension change from a command in the audit log", () => {
    let file = tempFile();
    let fake =
      start(~settings=Some(auditSettings(~file, {|["read", "edit"]|})), ());
    FakePi.request(
      fake,
      removeTools,
      Js.Json.parseExn({|{"source": "tempete", "tools": ["edit"]}|}),
    );
    FakePi.runCommand(fake, "tool", "+edit");
    Js.Promise.resolve(selectionSources(file))
    |> resolvesTo(toEqual([Some("tempete"), None]));
  });
});
