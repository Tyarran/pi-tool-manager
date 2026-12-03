open Jest;
open Expect;

let declared = text =>
  IntentLedger.Intent({
    text,
    source: Declared,
  });

let inherited = text =>
  IntentLedger.Intent({
    text,
    source: Inherited,
  });

let ledger = () =>
  IntentLedger.empty(~sessionId="session-1")
  ->IntentLedger.declare(
      ~toolCallId="a",
      ~tool="read",
      Intent.Given("Read the file"),
    )
  ->IntentLedger.declare(~toolCallId="b", ~tool="edit", Intent.Given("Fix"))
  ->IntentLedger.declare(~toolCallId="c", ~tool="edit", Intent.Blank)
  ->IntentLedger.declare(~toolCallId="d", ~tool="edit", Intent.NotAString);

let claim = (~parent=?, ~required=true, ledger, id, tool) =>
  IntentLedger.claim(
    ledger,
    ~toolCallId=id,
    ~tool,
    ~parentToolCallId=parent,
    ~required,
  );

describe("IntentLedger.claim", () => {
  testAll(
    "checks the intent declared for a direct call",
    [
      ("a", "read", declared("Read the file")),
      ("b", "edit", declared("Fix")),
      ("c", "edit", Rejected(Blank)),
      ("d", "edit", Rejected(NotAString)),
      ("e", "edit", Rejected(Missing)),
      ("a", "edit", Rejected(OtherTool("read"))),
    ],
    ((id, tool, expected)) =>
    expect(fst(claim(ledger(), id, tool))) |> toEqual(expected)
  );

  test("needs no intent for a tool that does not take one", () =>
    expect(fst(claim(~required=false, ledger(), "e", "ask")))
    |> toEqual(IntentLedger.NoIntent)
  );

  test("uses each intent once", () => {
    let (_, claimed) = claim(ledger(), "a", "read");
    expect(fst(claim(claimed, "a", "read")))
    |> toEqual(IntentLedger.Rejected(Reused));
  });

  test("keeps the first declaration of a call", () => {
    let redeclared =
      IntentLedger.declare(
        ledger(),
        ~toolCallId="a",
        ~tool="read",
        Intent.Missing,
      );
    expect(fst(claim(redeclared, "a", "read")))
    |> toEqual(declared("Read the file"));
  });

  test("keeps the intent of a call when it is claimed again", () => {
    let (_, claimed) = claim(ledger(), "a", "read");
    let (_, claimedAgain) = claim(claimed, "a", "read");
    expect(fst(claim(~parent="a", claimedAgain, "a/1", "grep")))
    |> toEqual(inherited("Read the file"));
  });

  test("keeps the intents of parallel calls apart", () => {
    let (first, claimed) = claim(ledger(), "b", "edit");
    let (second, _) = claim(claimed, "a", "read");
    expect((first, second))
    |> toEqual((declared("Fix"), declared("Read the file")));
  });

  test("passes the intent of a running call to the calls it makes", () => {
    let (_, claimed) = claim(ledger(), "a", "read");
    let (child, claimed) = claim(~parent="a", claimed, "a/1", "grep");
    let (grandchild, _) = claim(~parent="a/1", claimed, "a/1/1", "ls");
    expect((child, grandchild))
    |> toEqual((inherited("Read the file"), inherited("Read the file")));
  });

  testAll(
    "passes no intent from a call without one",
    [
      ("b", ledger()),
      ("c", snd(claim(ledger(), "c", "edit"))),
      ("e", snd(claim(~required=false, ledger(), "e", "ask"))),
    ],
    ((parent, start)) =>
    expect(fst(claim(~parent, start, parent ++ "/1", "read")))
    |> toEqual(IntentLedger.NoIntent)
  );
});

describe("IntentLedger lifecycle", () => {
  test("forgets finished calls", () =>
    expect(
      IntentLedger.toolCallIds(
        IntentLedger.finish(ledger(), "a")->IntentLedger.finish("b"),
      ),
    )
    |> toEqual(["c", "d"])
  );

  test("clears every call and keeps the session", () => {
    let cleared = IntentLedger.clear(ledger());
    expect((
      IntentLedger.toolCallIds(cleared),
      IntentLedger.sessionId(cleared),
    ))
    |> toEqual(([], "session-1"));
  });
});
