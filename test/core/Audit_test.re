open Jest;
open Expect;

let call = (~decision=Audit.Allowed, ()) => {
  Audit.tool: "edit",
  toolCallId: "call/1",
  parentToolCallId: Some("call"),
  intent:
    Some({
      text: "Fix the typo",
      source: Inherited,
    }),
  preset: None,
  arguments: Helpers.json({|{"path": "a"}|}),
  decision,
};

let event = (~arguments=false, call, outcome) =>
  Js.Json.stringify(
    Audit.callEvent(
      {
        file: "audit.jsonl",
        arguments,
      },
      ~timestamp="2026-12-01T00:00:00.000Z",
      ~sessionId="s",
      call,
      outcome,
    ),
  );

describe("Audit.callEvent", () => {
  test("describes a finished call without its arguments", () =>
    expect(
      event(
        call(),
        Finished({
          durationMs: 42.,
          isError: false,
        }),
      ),
    )
    |> toEqual(
         {|{"timestamp":"2026-12-01T00:00:00.000Z","sessionId":"s","type":"tool_call","tool":"edit","toolCallId":"call/1","parentToolCallId":"call","intent":"Fix the typo","intentSource":"inherited","preset":null,"decision":"allowed","reason":null,"durationMs":42,"status":"success"}|},
       )
  );

  test("describes a blocked call with its arguments", () =>
    expect(
      event(
        ~arguments=true,
        call(~decision=Blocked("edit is denied"), ()),
        NotRun,
      ),
    )
    |> toEqual(
         {|{"timestamp":"2026-12-01T00:00:00.000Z","sessionId":"s","type":"tool_call","tool":"edit","toolCallId":"call/1","parentToolCallId":"call","intent":"Fix the typo","intentSource":"inherited","preset":null,"decision":"blocked","reason":"edit is denied","durationMs":null,"status":null,"arguments":{"path":"a"}}|},
       )
  );
});

describe("Audit.decode", () =>
  testAll(
    "decodes the audit configuration",
    [
      ({|{}|}, "ok"),
      ({|{"audit": {"file": "a.jsonl", "arguments": true}}|}, "ok"),
      ({|{"audit": {}}|}, "pi-tool-manager.audit.file is required"),
      (
        {|{"audit": {"file": " "}}|},
        "pi-tool-manager.audit.file must not be empty",
      ),
    ],
    ((text, expected)) =>
    expect(
      Audit.decode("pi-tool-manager", Helpers.fields(text))
      |> Helpers.message,
    )
    |> toEqual(expected)
  )
);
