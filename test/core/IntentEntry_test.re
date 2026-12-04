open Jest;
open Expect;

let declared = [
  {
    IntentEntry.toolCallId: "call-1",
    tool: "read",
    text: "Read the file",
  },
];

let entry = (~customType=IntentEntry.entryType, data) =>
  Json.object_([
    ("type", Js.Json.string("custom")),
    ("customType", Js.Json.string(customType)),
    ("data", data),
  ]);

describe("IntentEntry", () => {
  test("reads back the intents it encodes", () =>
    expect(IntentEntry.fromEntry(entry(IntentEntry.encode(declared))))
    |> toEqual(declared)
  );

  testAll(
    "ignores other entries",
    [
      entry(~customType="other", IntentEntry.encode(declared)),
      entry(Helpers.json({|{"intents": [{"toolCallId": 1}]}|})),
      Helpers.json({|{"type": "message", "message": {}}|}),
    ],
    entry =>
    expect(IntentEntry.fromEntry(entry)) |> toEqual([])
  );
});
