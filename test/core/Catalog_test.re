open Jest;
open Expect;

describe("Catalog", () => {
  testAll(
    "explains how to fix the intent of a call",
    [
      (
        IntentLedger.Invalid(Missing),
        {|Tool "edit" requires a non-empty "_intent" argument explaining why this operation is necessary.|},
      ),
      (
        Invalid(Blank),
        {|Tool "edit" requires a non-empty "_intent" argument explaining why this operation is necessary. The one given is empty.|},
      ),
      (
        Invalid(NotAString),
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

  testAll(
    "shows hours and minutes in local time",
    [((9., 5.), "09:05"), ((14., 32.), "14:32"), ((0., 0.), "00:00")],
    (((hours, minutes), expected)) =>
    expect(
      Catalog.clock(
        Js.Date.make(~year=2026., ~month=11., ~date=4., ~hours, ~minutes, ()),
      ),
    )
    |> toEqual(expected)
  );

  testAll(
    "reports the tools a selection change added and removed",
    [
      (["read"], ["grep", "read"], "Added: grep"),
      (["bash", "read"], ["read"], "Removed: bash"),
      (
        ["bash", "read"],
        ["read", "grep", "edit"],
        "Added: edit, grep\nRemoved: bash",
      ),
      (["read"], ["read"], "No change"),
    ],
    ((before, after, expected)) =>
    expect(
      Catalog.selectionChange(
        ~before=Names.Set.of_list(before),
        ~after=Names.Set.of_list(after),
      ),
    )
    |> toEqual(expected)
  );

  test("reports the new preset", () =>
    expect(Catalog.switchedPreset("no-bash"))
    |> toEqual("Switched to preset no-bash")
  );

  testAll(
    "tells the model how its tools changed",
    [
      (
        None,
        ["read"],
        ["bash", "read"],
        Some(
          "The user changed your tools.\nAdded: bash\nContinue your task with the tools now available.",
        ),
      ),
      (
        None,
        ["bash", "read"],
        ["edit", "read"],
        Some(
          "The user changed your tools.\nAdded: edit\nRemoved: bash\nContinue your task with the tools now available.",
        ),
      ),
      (
        Some("read-only"),
        ["edit", "read"],
        ["read"],
        Some(
          "The user switched to preset read-only.\nThe user changed your tools.\nRemoved: edit\nContinue your task with the tools now available.",
        ),
      ),
      (None, ["read"], ["read"], None),
      (Some("no-bash"), ["read"], ["read"], None),
    ],
    ((preset, before, after, expected)) =>
    expect(
      Catalog.toolChangeNotice(
        ~preset,
        ~before=Names.Set.of_list(before),
        ~after=Names.Set.of_list(after),
      ),
    )
    |> toEqual(expected)
  );

  testAll(
    "prefixes an extension error with its source",
    [
      (Some("tempete"), "tempete: Unknown preset", "Unknown preset"),
      (None, "pi-tool-manager: Unknown preset", "Unknown preset"),
    ],
    ((source, expected, message)) =>
    expect(Catalog.extensionError(~source, message)) |> toEqual(expected)
  );

  test("says why a tool runs without an intent", () =>
    expect(Catalog.unsupportedSchema("search", Keyword("oneOf")))
    |> toEqual(
         {|pi-tool-manager: search runs without an intent because its parameter schema uses "oneOf" at the top level|},
       )
  );
});
