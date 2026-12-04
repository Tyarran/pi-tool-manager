open Jest;
open Expect;

let entry = (~timestamp="2026-12-04T10:00:00.000Z", declared) =>
  Js.Json.object_(
    Js.Dict.fromList([
      ("type", Js.Json.string("custom")),
      ("customType", Js.Json.string(IntentEntry.entryType)),
      ("timestamp", Js.Json.string(timestamp)),
      ("data", IntentEntry.encode(declared)),
    ]),
  );

let declared = (tool, text) => {
  IntentEntry.toolCallId: tool ++ "-" ++ text,
  tool,
  text,
};

let summary = items =>
  List.map((item: IntentHistory.item) => (item.tool, item.text), items);

describe("IntentHistory.recent", () => {
  let entries = [
    entry([declared("read", "a"), declared("edit", "b")]),
    Helpers.json({|{"type": "message", "message": {}}|}),
    entry([declared("bash", "c")]),
  ];

  test("lists the declared intents in the order of the branch", () =>
    expect(summary(IntentHistory.recent(~limit=10, entries)))
    |> toEqual([("read", "a"), ("edit", "b"), ("bash", "c")])
  );

  test("keeps the most recent ones", () =>
    expect(summary(IntentHistory.recent(~limit=2, entries)))
    |> toEqual([("edit", "b"), ("bash", "c")])
  );

  test("dates each intent with its entry", () =>
    expect(
      IntentHistory.recent(
        ~limit=10,
        [
          entry(
            ~timestamp="2026-12-04T10:30:00.000Z",
            [declared("read", "a")],
          ),
        ],
      )
      |> List.map((item: IntentHistory.item) =>
           Js.Date.toISOString(item.time)
         ),
    )
    |> toEqual(["2026-12-04T10:30:00.000Z"])
  );

  test("returns nothing without intents", () =>
    expect(IntentHistory.recent(~limit=10, [])) |> toEqual([])
  );

  test("skips the intents of an entry without a time", () =>
    expect(
      IntentHistory.recent(
        ~limit=10,
        [
          Json.object_([
            ("type", Js.Json.string("custom")),
            ("customType", Js.Json.string(IntentEntry.entryType)),
            ("data", IntentEntry.encode([declared("read", "a")])),
          ]),
        ],
      ),
    )
    |> toEqual([])
  );
});
