open Jest;
open Expect;

let entry = text => Helpers.json(text);

describe("SessionEntry.data", () => {
  testAll(
    "decodes the data of the custom entries of a type",
    [
      ({|{"type": "custom", "customType": "a", "data": "x"}|}, Some("x")),
      ({|{"type": "custom", "customType": "b", "data": "x"}|}, None),
      ({|{"type": "message", "customType": "a", "data": "x"}|}, None),
      ({|{"type": "custom", "customType": "a", "data": 1}|}, None),
      ({|{"type": "custom", "customType": "a"}|}, None),
      ({|{"customType": "a", "data": "x"}|}, None),
      ({|"text"|}, None),
    ],
    ((text, expected)) =>
    expect(SessionEntry.data(~customType="a", Decode.string, entry(text)))
    |> toEqual(expected)
  )
});

describe("SessionEntry.timestamp", () =>
  testAll(
    "reads the time of an entry",
    [
      (
        {|{"timestamp": "2026-12-04T10:00:00.000Z"}|},
        Some("2026-12-04T10:00:00.000Z"),
      ),
      ({|{"timestamp": 3}|}, None),
      ({|{}|}, None),
      ({|[]|}, None),
    ],
    ((text, expected)) =>
    expect(SessionEntry.timestamp(entry(text))) |> toEqual(expected)
  )
);
