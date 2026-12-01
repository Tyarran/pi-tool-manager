open Jest;
open Expect;

describe("Glob.matches", () =>
  testAll(
    "matches names with * wildcards",
    [
      ("PATH", "PATH", true),
      ("PATH", "PATHS", false),
      ("LC_*", "LC_ALL", true),
      ("LC_*", "LANG", false),
      ("mcp__palace__*", "mcp__palace__search", true),
      ("mcp__*__search", "mcp__docs__search", true),
      ("mcp__*__search", "mcp__docs__store", false),
      ("*", "", true),
      ("a*b*c", "aXXbYYc", true),
      ("a*b*c", "aXXcYYb", false),
    ],
    ((pattern, text, expected)) =>
    expect(Glob.matches(pattern, text)) |> toEqual(expected)
  )
);
