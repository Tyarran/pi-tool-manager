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
      ("*", "anything", true),
      ("**", "", true),
      ("a*", "a", true),
      ("*a", "ba", true),
      ("*a", "ab", false),
      ("a**b", "axxb", true),
      ("", "", true),
      ("", "a", false),
      ("a", "", false),
      ("*ab", "aab", true),
      ("a*a*a*a*a*a*a*a*a*a*b", String.make(60, 'a'), false),
    ],
    ((pattern, text, expected)) =>
    expect(Glob.matches(pattern, text)) |> toEqual(expected)
  )
);
