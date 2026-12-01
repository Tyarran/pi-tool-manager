open Jest;
open Expect;

let selection = Helpers.names(["read", "edit"]);

describe("Proxy.findLimit", () =>
  testAll(
    "defaults and bounds the number of results",
    [(None, 8), (Some(3), 3), (Some(0), 1), (Some(1000), 25)],
    ((limit, expected)) =>
    expect(Proxy.findLimit(limit)) |> toEqual(expected)
  )
);

describe("Proxy.checkCall", () =>
  testAll(
    "checks the tool and the intent",
    [
      ("read", "Inspect the file", Ok()),
      ("read", " ", Error("intent must explain why the tool is called")),
      (
        "bash",
        "Run it",
        Error("Tool \"bash\" is not available. Available tools: edit, read"),
      ),
    ],
    ((tool, intent, expected)) =>
    expect(Proxy.checkCall(~selection, ~tool, ~intent)) |> toEqual(expected)
  )
);
