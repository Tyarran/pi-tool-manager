open Jest;
open Expect;

describe("Catalog", () => {
  testAll(
    "explains how to fix the intent of a call",
    [
      (
        IntentLedger.Missing,
        {|Tool "edit" requires a non-empty "_intent" argument explaining why this operation is necessary.|},
      ),
      (
        Blank,
        {|Tool "edit" requires a non-empty "_intent" argument explaining why this operation is necessary. The one given is empty.|},
      ),
      (
        NotAString,
        {|Tool "edit" requires a non-empty "_intent" argument explaining why this operation is necessary. "_intent" must be a string.|},
      ),
      (
        OtherTool("read"),
        {|The "_intent" of this call was declared for "read", not "edit".|},
      ),
    ],
    ((problem, expected)) =>
    expect(Catalog.intentProblem("edit", problem)) |> toEqual(expected)
  );

  testAll(
    "shows the intent and its source in confirmations",
    [
      (
        Some({
          Intent.text: "Fix the typo",
          source: Declared,
        }),
        "Intent: Fix the typo\nArguments: {}",
      ),
      (
        Some({
          Intent.text: "Fix the typo",
          source: Inherited,
        }),
        "Intent (of the calling tool): Fix the typo\nArguments: {}",
      ),
      (None, "Arguments: {}"),
    ],
    ((intent, expected)) =>
    expect(Catalog.confirmMessage(~intent, ~arguments=Helpers.json("{}")))
    |> toEqual(expected)
  );

  test("says why a tool runs without an intent", () =>
    expect(Catalog.unsupportedSchema("search", Keyword("oneOf")))
    |> toEqual(
         {|pi-tool-manager: search runs without an intent because its parameter schema uses "oneOf" at the top level|},
       )
  );
});
