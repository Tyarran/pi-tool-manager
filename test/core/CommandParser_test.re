open Jest;
open Expect;

describe("CommandParser", () => {
  testAll(
    "reads a preset name",
    [
      (" code ", Ok("code")),
      ("", Error("Usage: /tool-preset <name> (available: code, docs)")),
      ("code docs", Error("Usage: /tool-preset <name>")),
    ],
    ((text, expected)) =>
    expect(
      CommandParser.presetName(
        ~available=Helpers.names(["code", "docs"]),
        text,
      ),
    )
    |> toEqual(expected)
  );

  test("reads adjustments separated by whitespace", () =>
    expect(CommandParser.adjustments(" +bash\t-edit "))
    |> toEqual(Ok([Selection.Add("bash"), Selection.Remove("edit")]))
  );

  let usage =
    Error("Usage: /tool-intents [count], where count is a positive integer");

  testAll(
    "reads the request of /tool-intents",
    [
      ("", Ok(CommandParser.Toggle)),
      (" 20 ", Ok(CommandParser.Show(20))),
      ("1", Ok(CommandParser.Show(1))),
      ("0", usage),
      ("-3", usage),
      ("+3", usage),
      ("1.5", usage),
      ("0x10", usage),
      ("ten", usage),
      ("99999999999999999999", usage),
      ("20 30", usage),
    ],
    ((text, expected)) =>
    expect(CommandParser.historyRequest(text)) |> toEqual(expected)
  );

  test("requires at least one adjustment", () =>
    expect(CommandParser.adjustments(" "))
    |> toEqual(Error("Usage: /tool +name -name ..."))
  );
});
