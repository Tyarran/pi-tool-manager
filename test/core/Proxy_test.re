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

let notCallable = Helpers.names(["ask"]);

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
      (
        "ask",
        "Ask the user",
        Error("ask cannot be called through tool_call: call it directly"),
      ),
    ],
    ((tool, intent, expected)) =>
    expect(
      Proxy.checkCall(
        ~selection=Names.Set.add("ask", selection),
        ~notCallable,
        ~tool,
        ~intent,
      ),
    )
    |> toEqual(expected)
  )
);

describe("Proxy.checkFind", () =>
  testAll(
    "requires a query",
    [("search", Ok()), (" ", Error("query must not be empty"))],
    ((query, expected)) =>
    expect(Proxy.checkFind(~query)) |> toEqual(expected)
  )
);
