open Jest;
open Expect;

describe("CommandTool.Token", () => {
  test("writes a placeholder", () =>
    expect(CommandTool.Token.placeholder("name")) |> toEqual("{name}")
  );

  testAll(
    "names the placeholder of a token",
    [
      (CommandTool.Token.Placeholder("name"), Some("name")),
      (Literal("{name}"), None),
    ],
    ((token, expected)) =>
    expect(CommandTool.Token.placeholderName(token)) |> toEqual(expected)
  );
});
