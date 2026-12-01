open Jest;
open Expect;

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

let start = (~settings=Some(settings()), ()) => {
  let fake = FakePi.create(settings);
  Extension.activate(FakePi.api(fake));
  FakePi.startSession(fake);
  fake;
};

let startWithModelOnly = () => {
  let fake =
    start(
      ~settings=
        Some(
          settings(
            ~baseTools={|["read", "edit", "echo", "count", "ask"]|},
            (),
          ),
        ),
      (),
    );
  FakePi.register(
    fake,
    FakePi.builtin(~exposure=PiTool.modelOnly, "ask", "Ask the user"),
  );
  fake;
};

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

let expectReason = (expected, reason) =>
  reason
  |> Js.Promise.then_(reason =>
       Js.Promise.resolve(expect(reason) |> toEqual(expected))
     );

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
        (),
      );
    FakePi.register(
      fake,
      FakePi.builtin("mcp__docs__search", "Search docs"),
    );
    FakePi.register(
      fake,
      FakePi.builtin("mcp__jira__search", "Search Jira"),
    );
    FakePi.startTurn(fake);
    Js.Promise.all2((
      FakePi.blockReason(fake, "mcp__docs__fetch"),
      FakePi.blockReason(fake, "mcp__jira__search"),
    ))
    |> Js.Promise.then_(((docs, jira)) =>
         Js.Promise.resolve(
           expect((FakePi.active(fake), docs, Option.is_some(jira)))
           |> toEqual((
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
         )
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
        (),
      );
    FakePi.register(fake, FakePi.builtin("late", "Registered late"));
    FakePi.register(fake, FakePi.builtin("intruder", "Not selected"));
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
        FakePi.blockReason(start(), tool) |> expectReason(expected)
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
    |> Js.Promise.then_(text =>
         Js.Promise.resolve(expect(text) |> toEqual("ran read"))
       )
  );

  testPromise("refuses a tool outside the selection", () =>
    callThroughProxy(start(), ~tool="bash", ())
    |> Js.Promise.then_(text =>
         Js.Promise.resolve(
           expect(text)
           |> toEqual(
                "Tool \"bash\" is not available. Available tools: count, echo, edit, read",
              ),
         )
       )
  );

  testPromise("requires an intent", () =>
    callThroughProxy(start(), ~tool="read", ~intent=" ", ())
    |> Js.Promise.then_(text =>
         Js.Promise.resolve(
           expect(text)
           |> toEqual("intent must explain why the tool is called"),
         )
       )
  );

  testPromise("returns the expected parameters of a rejected call", () =>
    callThroughProxy(
      start(),
      ~tool="read",
      ~arguments={|{"invalid": true}|},
      (),
    )
    |> Js.Promise.then_(text =>
         Js.Promise.resolve(
           expect(text)
           |> toContainString(
                "Validation failed\nExpected parameters of read:",
              ),
         )
       )
  );

  testPromise("runs a command tool without a shell", () =>
    callThroughProxy(
      start(),
      ~tool="echo",
      ~arguments={|{"words": ["a b", "$(whoami)"]}|},
      (),
    )
    |> Js.Promise.then_(text =>
         Js.Promise.resolve(
           expect(text) |> toEqual("stdout:\na b|$(whoami)|\n\nExit code: 0"),
         )
       )
  );

  testPromise("rejects invalid arguments of a command tool", () =>
    callThroughProxy(
      start(),
      ~tool="echo",
      ~arguments={|{"words": ["--evil"]}|},
      (),
    )
    |> Js.Promise.then_(text =>
         Js.Promise.resolve(
           expect(text) |> toEqual("words does not allow \"--evil\""),
         )
       )
  );

  testPromise("quotes the values of a shell command", () =>
    callThroughProxy(
      start(),
      ~tool="count",
      ~arguments={|{"words": ["a", "b; echo hacked"]}|},
      (),
    )
    |> Js.Promise.then_(text =>
         Js.Promise.resolve(
           expect(text) |> toEqual("stdout:\n2\n\nExit code: 0"),
         )
       )
  );

  test("hides the selected tools and describes them", () => {
    let fake = start();
    let changes =
      switch (FakePi.find(fake, "tool_call").prepareLoadout) {
      | Some(prepare) =>
        prepare(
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
        )
      | None => failwith("tool_call must prepare the loadout")
      };
    let description =
      Option.value(
        Js.Dict.get(changes.descriptions, "tool_call"),
        ~default="",
      );
    expect((
      changes.hiddenDeclarations,
      Js.String.includes(~search="- read: Read a file", description),
      Js.String.includes(~search="- Use read to inspect files.", description),
    ))
    |> toEqual(([|"read"|], true, true));
  });

  test("keeps the declarations of tools it cannot call", () => {
    let fake = startWithModelOnly();
    let changes =
      switch (FakePi.find(fake, "tool_call").prepareLoadout) {
      | Some(prepare) =>
        prepare(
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
        )
      | None => failwith("tool_call must prepare the loadout")
      };
    let description =
      Option.value(
        Js.Dict.get(changes.descriptions, "tool_call"),
        ~default="",
      );
    expect((
      changes.hiddenDeclarations,
      Js.String.includes(~search="- ask", description),
    ))
    |> toEqual(([|"read"|], false));
  });

  testPromise("refuses a selected tool it cannot call", () =>
    callThroughProxy(startWithModelOnly(), ~tool="ask", ())
    |> Js.Promise.then_(text =>
         Js.Promise.resolve(
           expect(text)
           |> toEqual(
                "ask cannot be called through tool_call: call it directly",
              ),
         )
       )
  );

  testPromise("lists only the tools it can call", () =>
    callThroughProxy(startWithModelOnly(), ~tool="bash", ())
    |> Js.Promise.then_(text =>
         Js.Promise.resolve(
           expect(text)
           |> toEqual(
                "Tool \"bash\" is not available. Available tools: count, echo, edit, read",
              ),
         )
       )
  );

  test("renders the tool, the intent and the arguments", () => {
    let rendered =
      switch (FakePi.find(start(), "tool_call").renderCall) {
      | Some(render) =>
        render(
          Js.Json.parseExn(
            {|{"tool": "edit", "intent": "Fix a typo", "arguments": {"path": "a"}}|},
          ),
          FakePi.theme,
          Js.Json.null,
        )
      | None => failwith("tool_call must render its calls")
      };
    expect(FakePi.renderedText(rendered).text)
    |> toEqual(
         "<toolTitle>*tool_call* <accent>edit\n<muted>Fix a typo\n<dim>{\"path\":\"a\"}",
       );
  });
});

describe("strictIntent", () => {
  let startStrict = () => {
    let fake =
      start(
        ~settings=
          Some(
            settings(
              ~baseTools={|["read", "edit", "echo", "count", "ask"]|},
              ~strictIntent=true,
              (),
            ),
          ),
        (),
      );
    FakePi.register(
      fake,
      FakePi.builtin(~exposure=PiTool.modelOnly, "ask", "Ask the user"),
    );
    fake;
  };

  List.iter(
    ((parent, tool, expected)) =>
      testPromise(
        "blocks selected tools called without tool_call: " ++ tool, () =>
        FakePi.blockReason(~parent?, startStrict(), tool)
        |> expectReason(expected)
      ),
    [
      (
        None,
        "read",
        Some(
          "read must be called through tool_call with an intent (strictIntent, pi-tool-manager)",
        ),
      ),
      (
        Some("codemode-1"),
        "read",
        Some(
          "read must be called through tool_call with an intent (strictIntent, pi-tool-manager)",
        ),
      ),
      (None, "tool_call", None),
      (None, "tool_find", None),
      (None, "ask", None),
    ],
  );

  testPromise("runs the tools called through tool_call", () =>
    callThroughProxy(startStrict(), ~tool="read", ())
    |> Js.Promise.then_(text =>
         Js.Promise.resolve(expect(text) |> toEqual("ran read"))
       )
  );

  testPromise("blocks the calls of tool_call once it has finished", () => {
    let fake = startStrict();
    callThroughProxy(fake, ~tool="read", ())
    |> Js.Promise.then_(_ =>
         FakePi.blockReason(~parent="call", fake, "read")
         |> expectReason(
              Some(
                "read must be called through tool_call with an intent (strictIntent, pi-tool-manager)",
              ),
            )
       );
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

  testPromise("blocks denied tools", () =>
    callThroughProxy(startWithPolicies(), ~tool="bash", ())
    |> Js.Promise.then_(text =>
         Js.Promise.resolve(
           expect(text)
           |> toContainString(
                "bash is denied by the tool policy (pi-tool-manager)",
              ),
         )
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
         Js.Promise.resolve(
           expect((text, fake.confirmations))
           |> toEqual((
                "ran edit",
                [
                  (
                    "Allow edit?",
                    "Intent: Fix the typo\nArguments: {\"path\":\"a\"}",
                  ),
                ],
              )),
         )
       );
  });

  testPromise("blocks a tool the user refuses", () =>
    callThroughProxy(startWithPolicies(~answer=false, ()), ~tool="edit", ())
    |> Js.Promise.then_(text =>
         Js.Promise.resolve(
           expect(text) |> toContainString("edit was not approved"),
         )
       )
  );

  testPromise("blocks tools to confirm without a user interface", () =>
    callThroughProxy(startWithPolicies(), ~tool="edit", ())
    |> Js.Promise.then_(text =>
         Js.Promise.resolve(
           expect(text)
           |> toContainString(
                "edit needs a confirmation, which is not available without a user interface (pi-tool-manager)",
              ),
         )
       )
  );

  testPromise("applies the policies of the active preset", () => {
    let fake = startWithPolicies(~answer=true, ());
    FakePi.runCommand(fake, "tool-preset", "review");
    FakePi.blockReason(fake, "edit")
    |> expectReason(
         Some("edit is denied by the tool policy (pi-tool-manager)"),
       );
  });
});

[@mel.module "node:fs"]
external readFile: (string, [@mel.as "utf8"] _) => string = "readFileSync";

[@mel.module "node:os"] external tmpdir: unit => string = "tmpdir";

[@mel.module "node:crypto"] external randomUUID: unit => string = "randomUUID";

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

  testPromise("records calls, decisions and selection changes", () => {
    let file =
      tmpdir() ++ "/pi-tool-manager-audit-" ++ randomUUID() ++ ".jsonl";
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
         let lines =
           readFile(file)
           |> String.trim
           |> String.split_on_char('\n')
           |> List.map(summary);
         Js.Promise.resolve(
           expect(lines)
           |> toEqual([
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
    |> Js.Promise.then_(text =>
         Js.Promise.resolve(expect(text) |> toEqual("Exit code: 1"))
       )
  );

  testPromise("passes the env of the tool", () =>
    callThroughProxy(
      startWithEnvironment(),
      ~tool="show_env",
      ~arguments={|{"name": "EXTRA"}|},
      (),
    )
    |> Js.Promise.then_(text =>
         Js.Promise.resolve(
           expect(text) |> toEqual("stdout:\nyes\n\nExit code: 0"),
         )
       )
  );
});

describe("tool_find", () => {
  testPromise("leaves out the tools tool_call cannot call", () =>
    FakePi.call(startWithModelOnly(), "tool_find", {|{"query": "ask user"}|})
    |> Js.Promise.then_(result =>
         Js.Promise.resolve(
           expect(FakePi.text(result))
           |> toEqual("No matching tools found."),
         )
       )
  );

  testPromise("searches the selected tools only", () =>
    FakePi.call(start(), "tool_find", {|{"query": "shell"}|})
    |> Js.Promise.then_(result => {
         let text = FakePi.text(result);
         Js.Promise.resolve(
           expect((
             Js.String.includes(~search="## count", text),
             Js.String.includes(~search="## bash", text),
           ))
           |> toEqual((true, false)),
         );
       })
  );
});
