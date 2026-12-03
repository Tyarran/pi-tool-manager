open Jest;
open Expect;

let take = text => {
  let (declaration, arguments) = Intent.take(Helpers.json(text));
  (declaration, Js.Json.stringify(arguments));
};

describe("Intent.take", () => {
  testAll(
    "reads the intent and removes it from the arguments",
    [
      (
        {|{"path": "a", "_intent": " Read the file "}|},
        (Intent.Given("Read the file"), {|{"path":"a"}|}),
      ),
      ({|{"path": "a"}|}, (Missing, {|{"path":"a"}|})),
      ({|{"_intent": "  ", "path": "a"}|}, (Blank, {|{"path":"a"}|})),
      ({|{"_intent": 3, "path": "a"}|}, (NotAString, {|{"path":"a"}|})),
      ({|{"_intent": null}|}, (NotAString, "{}")),
      ({|"text"|}, (Missing, {|"text"|})),
    ],
    ((arguments, expected)) =>
    expect(take(arguments)) |> toEqual(expected)
  );

  test("keeps the other arguments in their order", () =>
    expect(take({|{"b": 1, "_intent": "x", "a": {"c": [1]}}|}))
    |> toEqual((Intent.Given("x"), {|{"b":1,"a":{"c":[1]}}|}))
  );

  test("returns the arguments untouched without an intent", () => {
    let arguments = Helpers.json({|{"path": "a"}|});
    expect(snd(Intent.take(arguments)) === arguments) |> toBe(true);
  });
});

describe("Intent.restore", () => {
  testAll(
    "puts the intent back at the end of the arguments",
    [
      ({|{"path": "a"}|}, {|{"path":"a","_intent":"Read"}|}),
      ({|{"_intent": "Kept"}|}, {|{"_intent":"Kept"}|}),
      ({|[]|}, {|[]|}),
    ],
    ((arguments, expected)) =>
    expect(
      Js.Json.stringify(Intent.restore(Helpers.json(arguments), "Read")),
    )
    |> toEqual(expected)
  )
});

describe("Intent entries", () => {
  let declared = [
    {
      Intent.toolCallId: "call-1",
      tool: "read",
      text: "Read the file",
    },
  ];

  let entry = (~customType=Intent.entryType, data) =>
    Js.Json.object_(
      Js.Dict.fromList([
        ("type", Js.Json.string("custom")),
        ("customType", Js.Json.string(customType)),
        ("data", data),
      ]),
    );

  test("reads back the intents it encodes", () =>
    expect(Intent.fromEntry(entry(Intent.encode(declared))))
    |> toEqual(declared)
  );

  testAll(
    "ignores other entries",
    [
      entry(~customType="other", Intent.encode(declared)),
      entry(Helpers.json({|{"intents": [{"toolCallId": 1}]}|})),
      Helpers.json({|{"type": "message", "message": {}}|}),
    ],
    entry =>
    expect(Intent.fromEntry(entry)) |> toEqual([])
  );
});
