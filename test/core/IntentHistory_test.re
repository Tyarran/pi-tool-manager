open Jest;
open Expect;

let entry = (~timestamp="2026-12-04T10:00:00.000Z", declared) =>
  Js.Json.object_(
    Js.Dict.fromList([
      ("type", Js.Json.string("custom")),
      ("customType", Js.Json.string(Intent.entryType)),
      ("timestamp", Js.Json.string(timestamp)),
      ("data", Intent.encode(declared)),
    ]),
  );

let declared = (tool, text) => {
  Intent.toolCallId: tool ++ "-" ++ text,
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
});

describe("IntentHistory.clock", () =>
  testAll(
    "shows hours and minutes in local time",
    [((9., 5.), "09:05"), ((14., 32.), "14:32"), ((0., 0.), "00:00")],
    (((hours, minutes), expected)) =>
    expect(
      IntentHistory.clock(
        Js.Date.make(~year=2026., ~month=11., ~date=4., ~hours, ~minutes, ()),
      ),
    )
    |> toEqual(expected)
  )
);
