open Jest;
open Expect;

let assistant = {|{
  "role": "assistant",
  "content": [
    {"type": "thinking", "thinking": "...", "thinkingSignature": "sig"},
    {"type": "toolCall", "id": "a", "name": "read", "arguments": {"path": "x", "_intent": "Read"}, "thoughtSignature": "t"},
    {"type": "text", "text": "and"},
    {"type": "toolCall", "id": "b", "name": "edit", "arguments": {"path": "y"}}
  ],
  "provider": "anthropic",
  "usage": {"input": 1},
  "stopReason": "toolUse"
}|};

let system = {|{
  "role": "system",
  "content": "",
  "toolsAdded": [
    {"name": "read", "description": "Read", "parameters": {"type": "object"}},
    {"name": "edit", "description": "Edit", "parameters": {"type": "object"}, "constrainedSampling": false}
  ],
  "timestamp": 1
}|};

let stringified = Option.map(Js.Json.stringify);

describe("Transcript", () => {
  test("lists the tool calls of an assistant message", () =>
    expect(
      Transcript.toolCalls(Helpers.json(assistant))
      |> List.map((call: Transcript.toolCall) =>
           (call.id, call.name, Js.Json.stringify(call.arguments))
         ),
    )
    |> toEqual([
         ("a", "read", {|{"path":"x","_intent":"Read"}|}),
         ("b", "edit", {|{"path":"y"}|}),
       ])
  );

  testAll(
    "finds no tool call outside assistant messages",
    [system, {|{"role": "user", "content": "hi"}|}, {|"text"|}],
    message =>
    expect(Transcript.toolCalls(Helpers.json(message))) |> toEqual([])
  );

  test("replaces arguments and keeps every other field", () =>
    expect(
      stringified(
        Transcript.replaceArguments(Helpers.json(assistant), call =>
          call.id == "a" ? Some(Helpers.json({|{"path":"x"}|})) : None
        ),
      ),
    )
    |> toEqual(
         Some(
           {|{"role":"assistant","content":[{"type":"thinking","thinking":"...","thinkingSignature":"sig"},{"type":"toolCall","id":"a","name":"read","arguments":{"path":"x"},"thoughtSignature":"t"},{"type":"text","text":"and"},{"type":"toolCall","id":"b","name":"edit","arguments":{"path":"y"}}],"provider":"anthropic","usage":{"input":1},"stopReason":"toolUse"}|},
         ),
       )
  );

  test("reports when nothing is replaced", () =>
    expect(
      Transcript.replaceArguments(Helpers.json(assistant), _call => None),
    )
    |> toEqual(None)
  );

  test("lists the declarations of a system message", () =>
    expect(Transcript.declarations(Helpers.json(system)) |> List.map(fst))
    |> toEqual(["read", "edit"])
  );

  test("replaces the parameters of declarations", () =>
    expect(
      stringified(
        Transcript.replaceDeclarations(Helpers.json(system), (~name, _) =>
          name == "edit" ? Some(Helpers.json("{}")) : None
        ),
      ),
    )
    |> toEqual(
         Some(
           {|{"role":"system","content":"","toolsAdded":[{"name":"read","description":"Read","parameters":{"type":"object"}},{"name":"edit","description":"Edit","parameters":{},"constrainedSampling":false}],"timestamp":1}|},
         ),
       )
  );
});
