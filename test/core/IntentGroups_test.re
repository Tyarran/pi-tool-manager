open Jest;
open Expect;

let join = (groups, toolCallId) => IntentGroups.join(groups, toolCallId);

describe("IntentGroups", () => {
  test("opens a group with the first call, then adds the next ones", () => {
    let (openedA, groups) = join(IntentGroups.empty, "a");
    let (openedB, groups) = join(groups, "b");
    expect((openedA, openedB, IntentGroups.group(groups, "a")))
    |> toEqual((true, false, ["a", "b"]));
  });

  test("opens a new group once closed", () => {
    let (_, groups) = join(IntentGroups.empty, "a");
    let (opened, groups) = join(IntentGroups.close(groups), "c");
    expect((
      opened,
      IntentGroups.group(groups, "a"),
      IntentGroups.group(groups, "c"),
    ))
    |> toEqual((true, ["a"], ["c"]));
  });

  test("remembers the groups of a resumed session", () =>
    expect(
      IntentGroups.group(
        IntentGroups.remember(IntentGroups.empty, ["a", "b"]),
        "a",
      ),
    )
    |> toEqual(["a", "b"])
  );

  test("treats an unknown call as a group of its own", () =>
    expect(IntentGroups.group(IntentGroups.empty, "x")) |> toEqual(["x"])
  );
});
