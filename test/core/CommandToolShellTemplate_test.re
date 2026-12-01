open Jest;
open Expect;

let declared = Helpers.names(["unit", "since", "m"]);

let tokenize = text =>
  CommandTool.ShellTemplate.tokenize("command", text, ~declared);

describe("CommandTool.ShellTemplate.tokenize", () => {
  testAll(
    "splits literals and placeholders",
    [
      (
        "journalctl -u {unit} | awk '{print $1}'",
        [
          CommandTool.Token.Literal("journalctl -u "),
          Placeholder("unit"),
          Literal(" | awk '{print $1}'"),
        ],
      ),
      (
        "cmd --since={since}",
        [Literal("cmd --since="), Placeholder("since")],
      ),
      ("echo {other}", [Literal("echo {other}")]),
      ("cat <<< {m}", [Literal("cat <<< "), Placeholder("m")]),
      (
        "echo 'a' # note\n{m}",
        [Literal("echo 'a' # note\n"), Placeholder("m")],
      ),
    ],
    ((text, expected)) =>
    expect(tokenize(text)) |> toEqual(Ok(expected))
  );

  testAll(
    "rejects unsafe placeholders",
    [
      ({|echo "{m}"|}, "must not be quoted: values are quoted automatically"),
      ("echo '{m}'", "must not be quoted: values are quoted automatically"),
      ("echo `{m}`", "must not be inside backquotes"),
      ("ls # {m}", "must not be inside a comment"),
      ("cat <<EOF\n{m}\nEOF", "must not follow a here-document"),
      ("echo ${m}", "must be a separate shell word"),
      ("echo {m}{unit}", "must be a separate shell word"),
    ],
    ((text, reason)) =>
    expect(tokenize(text))
    |> toEqual(Error("command placeholder {m} " ++ reason))
  );
});
