open Jest;
open Expect;

let entry = (~customType=IntentBlock.entryType, data) =>
  Json.object_([
    ("type", Js.Json.string("custom")),
    ("customType", Js.Json.string(customType)),
    ("data", data),
  ]);

describe("IntentBlock", () => {
  test("reads back the block it encodes", () =>
    expect(
      IntentBlock.fromEntry(
        entry(IntentBlock.encode({ firstToolCallId: "call-1" })),
      ),
    )
    |> toEqual(Some({ IntentBlock.firstToolCallId: "call-1" }))
  );

  testAll(
    "ignores other entries",
    [
      entry(~customType="other", Helpers.json({|{"firstToolCallId": "a"}|})),
      entry(Helpers.json({|{"firstToolCallId": 1}|})),
      Helpers.json({|{"type": "message"}|}),
    ],
    entry =>
    expect(IntentBlock.fromEntry(entry)) |> toEqual(None)
  );
});
