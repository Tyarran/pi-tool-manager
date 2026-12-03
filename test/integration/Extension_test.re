open Jest;
open Expect;

[@mel.module "node:fs"]
external readFile: (string, [@mel.as "utf8"] _) => string = "readFileSync";

let settings =
    (
      ~baseTools={|["read", "edit", "bash", "echo", "count"]|},
      ~strictIntent=false,
      (),
    ) =>
  Printf.sprintf(
    {|{
  "strictIntent": %b,
  "baseTools": %s,
  "defaultPreset": "no-bash",
  "presets": {"no-bash": ["-bash"], "read-only": ["read"]},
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
  );

let start = (~settings=Some(settings()), ~tools=[], ()) => {
  let fake = FakePi.create(settings);
  Extension.activate(FakePi.api(fake));
  FakePi.startSession(fake);
  List.iter(FakePi.register(fake), tools);
  fake;
};

let ask = FakePi.builtin(~exposure=PiTool.modelOnly, "ask", "Ask the user");

let startWithAsk = (~strictIntent=false, ()) =>
  start(
    ~settings=
      Some(
        settings(
          ~baseTools={|["read", "edit", "echo", "count", "ask"]|},
          ~strictIntent,
          (),
        ),
      ),
    ~tools=[ask],
    (),
  );

let callThroughProxy =
    (fake, ~tool, ~intent="Check the behavior", ~arguments="{}", ()) =>
  FakePi.call(
    fake,
    "tool_call",
    Printf.sprintf(
      {|{"tool": %s, "intent": %s, "arguments": %s}|},
      Js.Json.stringify(Js.Json.string(tool)),
      Js.Json.stringify(Js.Json.string(intent)),
      arguments,
    ),
  )
  |> Js.Promise.then_(result => Js.Promise.resolve(FakePi.text(result)));

let resolvesTo = (matcher, promise) =>
  promise
  |> Js.Promise.then_(value => Js.Promise.resolve(matcher(expect(value))));

let strictIntentReason = tool =>
  Some(
    tool
    ++ " must be called through tool_call with an intent (strictIntent, pi-tool-manager)",
  );

describe("session start", () => {
  test("activates the default preset and the proxy tools", () =>
    expect(FakePi.active(start()))
    |> toEqual(["count", "echo", "edit", "read", "tool_call", "tool_find"])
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
    |> toEqual((
         ["read", "tool_call", "tool_find"],
         [("info", "Active tools: read")],
       ));
  });

  test("/tool adjusts the session until the next preset switch", () => {
    let fake = start();
    FakePi.runCommand(fake, "tool", "+bash -edit");
    let adjusted = FakePi.active(fake);
    FakePi.runCommand(fake, "tool-preset", "no-bash");
    expect((adjusted, FakePi.active(fake)))
    |> toEqual((
         ["bash", "count", "echo", "read", "tool_call", "tool_find"],
         ["count", "echo", "edit", "read", "tool_call", "tool_find"],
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

describe("guard", () => {
  testPromise("selects late tools matched by a pattern", () => {
    let fake =
      start(
        ~settings=
          Some(
            settings(
              ~baseTools={|["read", "echo", "count", "mcp__docs__*"]|},
              (),
            ),
          ),
        ~tools=[
          FakePi.builtin("mcp__docs__search", "Search docs"),
          FakePi.builtin("mcp__jira__search", "Search Jira"),
        ],
        (),
      );
    FakePi.startTurn(fake);
    Js.Promise.all2((
      FakePi.blockReason(fake, "mcp__docs__fetch"),
      FakePi.blockReason(fake, "mcp__jira__search"),
    ))
    |> Js.Promise.then_(((docs, jira)) =>
         Js.Promise.resolve((
           FakePi.active(fake),
           docs,
           Option.is_some(jira),
         ))
       )
    |> resolvesTo(
         toEqual((
           [
             "count",
             "echo",
             "mcp__docs__search",
             "read",
             "tool_call",
             "tool_find",
           ],
           None,
           true,
         )),
       );
  });

  test("re-applies the selection when tools appear", () => {
    let fake =
      start(
        ~settings=
          Some(
            settings(
              ~baseTools={|["read", "edit", "bash", "echo", "count", "late"]|},
              (),
            ),
          ),
        ~tools=[
          FakePi.builtin("late", "Registered late"),
          FakePi.builtin("intruder", "Not selected"),
        ],
        (),
      );
    FakePi.startTurn(fake);
    expect(FakePi.active(fake))
    |> toEqual([
         "count",
         "echo",
         "edit",
         "late",
         "read",
         "tool_call",
         "tool_find",
       ]);
  });

  List.iter(
    ((tool, expected)) =>
      testPromise("blocks calls outside the selection: " ++ tool, () =>
        FakePi.blockReason(start(), tool) |> resolvesTo(toEqual(expected))
      ),
    [
      (
        "bash",
        Some(
          "bash is not allowed by the active tool selection (pi-tool-manager)",
        ),
      ),
      ("read", None),
      ("tool_find", None),
    ],
  );
});

describe("tool_call", () => {
  testPromise("runs a selected tool", () =>
    callThroughProxy(start(), ~tool="read", ())
    |> resolvesTo(toEqual("ran read"))
  );

  testPromise("refuses a tool outside the selection", () =>
    callThroughProxy(start(), ~tool="bash", ())
    |> resolvesTo(
         toEqual(
           "Tool \"bash\" is not available. Available tools: count, echo, edit, read",
         ),
       )
  );

  testPromise("requires an intent", () =>
    callThroughProxy(start(), ~tool="read", ~intent=" ", ())
    |> resolvesTo(toEqual("intent must explain why the tool is called"))
  );

  testPromise("returns the expected parameters of a rejected call", () =>
    callThroughProxy(
      start(),
      ~tool="read",
      ~arguments={|{"invalid": true}|},
      (),
    )
    |> resolvesTo(
         toContainString("Validation failed\nExpected parameters of read:"),
       )
  );

  testPromise("runs a command tool without a shell", () =>
    callThroughProxy(
      start(),
      ~tool="echo",
      ~arguments={|{"words": ["a b", "$(whoami)"]}|},
      (),
    )
    |> resolvesTo(toEqual("stdout:\na b|$(whoami)|\n\nExit code: 0"))
  );

  testPromise("rejects invalid arguments of a command tool", () =>
    callThroughProxy(
      start(),
      ~tool="echo",
      ~arguments={|{"words": ["--evil"]}|},
      (),
    )
    |> resolvesTo(toEqual("words does not allow \"--evil\""))
  );

  testPromise("quotes the values of a shell command", () =>
    callThroughProxy(
      start(),
      ~tool="count",
      ~arguments={|{"words": ["a", "b; echo hacked"]}|},
      (),
    )
    |> resolvesTo(toEqual("stdout:\n2\n\nExit code: 0"))
  );

  test("hides the selected tools and describes them", () => {
    let changes =
      FakePi.prepareLoadout(
        start(),
        "tool_call",
        FakePi.loadout(
          ~guidelines=[("read", ["Use read to inspect files."])],
          [
            {
              name: "read",
              description: "Read a file",
            },
            {
              name: "tool_call",
              description: "Proxy",
            },
          ],
        ),
      );
    let description = FakePi.description(changes, "tool_call");
    expect((
      changes.hiddenDeclarations,
      Js.String.includes(~search="- read: Read a file", description),
      Js.String.includes(~search="- Use read to inspect files.", description),
    ))
    |> toEqual(([|"read"|], true, true));
  });

  test("keeps the declarations of tools it cannot call", () => {
    let changes =
      FakePi.prepareLoadout(
        startWithAsk(),
        "tool_call",
        FakePi.loadout(
          ~guidelines=[],
          ~notCallable=["ask", "tool_call"],
          [
            {
              name: "read",
              description: "Read a file",
            },
            {
              name: "ask",
              description: "Ask the user",
            },
            {
              name: "tool_call",
              description: "Proxy",
            },
          ],
        ),
      );
    expect((
      changes.hiddenDeclarations,
      Js.String.includes(
        ~search="- ask",
        FakePi.description(changes, "tool_call"),
      ),
    ))
    |> toEqual(([|"read"|], false));
  });

  testPromise("refuses a selected tool it cannot call", () =>
    callThroughProxy(startWithAsk(), ~tool="ask", ())
    |> resolvesTo(
         toEqual("ask cannot be called through tool_call: call it directly"),
       )
  );

  testPromise("lists only the tools it can call", () =>
    callThroughProxy(startWithAsk(), ~tool="bash", ())
    |> resolvesTo(
         toEqual(
           "Tool \"bash\" is not available. Available tools: count, echo, edit, read",
         ),
       )
  );

  testPromise("refuses to call the proxy tools", () =>
    callThroughProxy(
      start(~settings=Some(settings(~baseTools={|["*"]|}, ())), ()),
      ~tool="tool_find",
      (),
    )
    |> resolvesTo(
         toEqual(
           "tool_find cannot be called through tool_call: call it directly",
         ),
       )
  );

  test(
    "renders the tool, the intent and the arguments of a tool without a built-in renderer",
    () =>
    expect(
      FakePi.renderCall(
        start(),
        {|{"tool": "echo", "intent": "Say hi", "arguments": {"words": ["hi"]}}|},
      ),
    )
    |> toEqual([
         "<toolTitle>*tool_call* <accent>echo\n<muted>Say hi\n<dim>{\"words\":[\"hi\"]}",
       ])
  );

  let editCall = {|{"tool": "edit", "intent": "Fix a typo", "arguments": {"path": "a"}}|};

  test("renders a built-in tool with its own renderer under the intent", () =>
    expect(FakePi.renderCall(start(), editCall))
    |> toEqual([
         {js|<muted>tool_call · Fix a typo|js},
         "edit call {\"path\":\"a\"} in /tmp #1 last=none",
       ])
  );

  test(
    "keeps the state and the previous component of the built-in renderer", () => {
    let fake = start();
    let state = FakePi.rendererState();
    ignore(FakePi.renderCall(~state, fake, editCall));
    expect(FakePi.renderCall(~state, fake, editCall))
    |> toEqual([
         {js|<muted>tool_call · Fix a typo|js},
         "edit call {\"path\":\"a\"} in /tmp #2 last=edit call {\"path\":\"a\"} in /tmp #1 last=none",
       ]);
  });

  test("renders the result of a built-in tool with its own renderer", () =>
    expect(
      FakePi.renderResult(start(), ~details={|{"diff": "+a"}|}, editCall),
    )
    |> toEqual([
         "edit result {\"diff\":\"+a\"} of {\"path\":\"a\"} expanded=true last=none",
       ])
  );

  test("leaves the result of other tools to the rendering of pi", () => {
    let fake = start();
    expect(() =>
      FakePi.renderResult(
        fake,
        ~details="null",
        {|{"tool": "echo", "intent": "Say hi", "arguments": {}}|},
      )
    )
    |> toThrow;
  });
});

describe("strictIntent", () => {
  let startStrict = () => startWithAsk(~strictIntent=true, ());

  List.iter(
    ((parent, tool, expected)) =>
      testPromise(
        "blocks selected tools called without tool_call: " ++ tool, () =>
        FakePi.blockReason(~parent?, startStrict(), tool)
        |> resolvesTo(toEqual(expected))
      ),
    [
      (None, "read", strictIntentReason("read")),
      (Some("codemode-1"), "read", strictIntentReason("read")),
      (None, "tool_call", None),
      (None, "tool_find", None),
      (None, "ask", None),
    ],
  );

  testPromise("runs the tools called through tool_call", () =>
    callThroughProxy(startStrict(), ~tool="read", ())
    |> resolvesTo(toEqual("ran read"))
  );

  testPromise("blocks the calls of tool_call once it has finished", () => {
    let fake = startStrict();
    callThroughProxy(fake, ~tool="read", ())
    |> Js.Promise.then_(_ =>
         FakePi.blockReason(~parent="call", fake, "read")
       )
    |> resolvesTo(toEqual(strictIntentReason("read")));
  });

  testPromise("runs the tools a script calls through tool_call", () =>
    FakePi.executeNested(
      startStrict(),
      ~parent="codemode-1",
      "tool_call",
      Js.Json.parseExn(
        {|{"tool": "read", "intent": "Check the behavior", "arguments": {}}|},
      ),
    )
    |> Js.Promise.then_((outcome: PiTool.outcome) =>
         Js.Promise.resolve(FakePi.text(outcome.result))
       )
    |> resolvesTo(toEqual("ran read"))
  );

  testPromise("lets a script search the tools with tool_find", () =>
    FakePi.executeNested(
      startStrict(),
      ~parent="codemode-1",
      "tool_find",
      Js.Json.parseExn({|{"query": "shell"}|}),
    )
    |> Js.Promise.then_((outcome: PiTool.outcome) =>
         Js.Promise.resolve(
           Js.String.includes(
             ~search="## count",
             FakePi.text(outcome.result),
           ),
         )
       )
    |> resolvesTo(toEqual(true))
  );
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

  testPromise("blocks denied tools", () =>
    callThroughProxy(startWithPolicies(), ~tool="bash", ())
    |> resolvesTo(
         toContainString(
           "bash is denied by the tool policy (pi-tool-manager)",
         ),
       )
  );

  testPromise("asks before running a tool, with the intent", () => {
    let fake = startWithPolicies(~answer=true, ());
    callThroughProxy(
      fake,
      ~tool="edit",
      ~intent="Fix the typo",
      ~arguments={|{"path": "a"}|},
      (),
    )
    |> Js.Promise.then_(text =>
         Js.Promise.resolve((text, fake.confirmations))
       )
    |> resolvesTo(
         toEqual((
           "ran edit",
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
    callThroughProxy(startWithPolicies(~answer=false, ()), ~tool="edit", ())
    |> resolvesTo(toContainString("edit was not approved"))
  );

  testPromise("blocks tools to confirm without a user interface", () =>
    callThroughProxy(startWithPolicies(), ~tool="edit", ())
    |> resolvesTo(
         toContainString(
           "edit needs a confirmation, which is not available without a user interface (pi-tool-manager)",
         ),
       )
  );

  testPromise("applies the policies of the active preset", () => {
    let fake = startWithPolicies(~answer=true, ());
    FakePi.runCommand(fake, "tool-preset", "review");
    FakePi.blockReason(fake, "edit")
    |> resolvesTo(
         toEqual(
           Some("edit is denied by the tool policy (pi-tool-manager)"),
         ),
       );
  });
});

describe("audit log", () => {
  let fields = [
    "type",
    "tool",
    "intent",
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
      fields,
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

  testPromise("records calls, decisions and selection changes", () => {
    let file =
      Node.joinPath(
        Node.tmpdir(),
        "pi-tool-manager-audit-" ++ Node.randomUUID() ++ ".jsonl",
      );
    let fake =
      start(
        ~settings=
          Some(
            Printf.sprintf(
              {|{
  "baseTools": ["read", "edit"],
  "presets": {"read-only": ["-edit"]},
  "policies": {"edit": "deny"},
  "audit": {"file": %s}
}|},
              Js.Json.stringify(Js.Json.string(file)),
            ),
          ),
        (),
      );
    callThroughProxy(fake, ~tool="read", ~intent="Read the file", ())
    |> Js.Promise.then_(_ =>
         callThroughProxy(fake, ~tool="edit", ~intent="Fix the typo", ())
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
             ("intent", {|"Read the file"|}),
             ("preset", "null"),
             ("decision", {|"allowed"|}),
             ("reason", "null"),
             ("status", {|"success"|}),
             ("sessionId", {|"session-1"|}),
           ],
           [
             ("type", {|"tool_call"|}),
             ("tool", {|"edit"|}),
             ("intent", {|"Fix the typo"|}),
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
             ("type", {|"selection"|}),
             ("preset", {|"read-only"|}),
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
    callThroughProxy(
      startWithEnvironment(),
      ~tool="show_env",
      ~arguments={|{"name": "HOME"}|},
      (),
    )
    |> resolvesTo(toEqual("Exit code: 1"))
  );

  testPromise("passes the env of the tool", () =>
    callThroughProxy(
      startWithEnvironment(),
      ~tool="show_env",
      ~arguments={|{"name": "EXTRA"}|},
      (),
    )
    |> resolvesTo(toEqual("stdout:\nyes\n\nExit code: 0"))
  );
});

describe("tool_find", () => {
  testPromise("leaves out the tools tool_call cannot call", () =>
    FakePi.call(startWithAsk(), "tool_find", {|{"query": "ask user"}|})
    |> Js.Promise.then_(result => Js.Promise.resolve(FakePi.text(result)))
    |> resolvesTo(toEqual("No matching tools found."))
  );

  testPromise("searches the selected tools only", () =>
    FakePi.call(start(), "tool_find", {|{"query": "shell"}|})
    |> Js.Promise.then_(result => {
         let text = FakePi.text(result);
         Js.Promise.resolve((
           Js.String.includes(~search="## count", text),
           Js.String.includes(~search="## bash", text),
         ));
       })
    |> resolvesTo(toEqual((true, false)))
  );

  testPromise("leaves out the proxy tools", () =>
    FakePi.call(
      start(~settings=Some(settings(~baseTools={|["*"]|}, ())), ()),
      "tool_find",
      {|{"query": "tool intent"}|},
    )
    |> Js.Promise.then_(result => {
         let text = FakePi.text(result);
         Js.Promise.resolve((
           Js.String.includes(~search="## tool_call", text),
           Js.String.includes(~search="## tool_find", text),
         ));
       })
    |> resolvesTo(toEqual((false, false)))
  );
});
