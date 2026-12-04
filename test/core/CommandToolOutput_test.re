open Jest;
open Expect;

let tail = (~maxLines=10, ~maxBytes=100, text) =>
  CommandTool.Output.(
    tailOf(~maxLines, ~maxBytes, append(buffer(~maxBytes), text))
  );

describe("CommandTool.Output", () => {
  test("keeps a short output", () =>
    expect(tail("a\nb"))
    |> toEqual({
         CommandTool.Output.text: "a\nb",
         truncated: false,
         keptLines: 2,
         totalLines: 2,
       })
  );

  test("keeps the last lines", () =>
    expect(tail(~maxLines=2, "a\nb\nc"))
    |> toEqual({
         CommandTool.Output.text: "b\nc",
         truncated: true,
         keptLines: 2,
         totalLines: 3,
       })
  );

  test("counts UTF-8 bytes", () =>
    expect(tail(~maxBytes=5, {js|abc
éé|js}).text) |> toEqual({js|éé|js})
  );

  test("announces where the full output is", () =>
    expect(
      CommandTool.Output.withNotice(
        tail(~maxLines=1, "a\nb"),
        ~file=Some("/tmp/x"),
      ),
    )
    |> toEqual(
         "[Output truncated: last 1 of 2 lines. Full output saved to: /tmp/x]\nb",
       )
  );

  test("announces that the full output was not saved", () =>
    expect(
      CommandTool.Output.withNotice(tail(~maxLines=1, "a\nb"), ~file=None),
    )
    |> toEqual(
         "[Output truncated: last 1 of 2 lines. The full output could not be saved]\nb",
       )
  );
});

describe("CommandTool.Output buffer", () => {
  let fill = (~maxBytes, chunks) =>
    List.fold_left(
      CommandTool.Output.append,
      CommandTool.Output.buffer(~maxBytes),
      chunks,
    );

  test("keeps everything while it fits", () => {
    let buffer = fill(~maxBytes=10, ["a\n", "b"]);
    expect((
      CommandTool.Output.window(buffer),
      CommandTool.Output.overflowed(buffer),
    ))
    |> toEqual(("a\nb", false));
  });

  test("only keeps the end of a large output", () => {
    let buffer =
      fill(
        ~maxBytes=4,
        List.init(1000, index => string_of_int(index) ++ "\n"),
      );
    expect((
      CommandTool.Output.window(buffer),
      CommandTool.Output.overflowed(buffer),
    ))
    |> toEqual(("\n999\n", true));
  });

  test("gives the same tail as the full text", () => {
    let chunks =
      List.init(500, index => {js|é|js} ++ string_of_int(index) ++ "\nxy");
    let text = String.concat("", chunks);
    expect(
      CommandTool.Output.tailOf(
        ~maxLines=7,
        ~maxBytes=30,
        fill(~maxBytes=30, chunks),
      ),
    )
    |> toEqual(tail(~maxLines=7, ~maxBytes=30, text));
  });
});
