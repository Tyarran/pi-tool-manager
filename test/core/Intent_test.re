open Jest;
open Expect;

let take = text => {
  let (declaration, arguments) = Intent.take(Helpers.json(text));
  (declaration, Js.Json.stringify(arguments));
};

let declarations = [
  (
    {|{"path": "a", "_intent": " Read the file "}|},
    Intent.Given("Read the file"),
    {|{"path":"a"}|},
  ),
  ({|{"path": "a"}|}, Invalid(Missing), {|{"path":"a"}|}),
  ({|{"_intent": "  ", "path": "a"}|}, Invalid(Blank), {|{"path":"a"}|}),
  ({|{"_intent": 3, "path": "a"}|}, Invalid(NotAString), {|{"path":"a"}|}),
  ({|{"_intent": null}|}, Invalid(NotAString), "{}"),
  ({|"text"|}, Invalid(Missing), {|"text"|}),
];

describe("Intent.take", () => {
  testAll(
    "reads the intent and removes it from the arguments",
    declarations,
    ((arguments, declaration, remaining)) =>
    expect(take(arguments)) |> toEqual((declaration, remaining))
  );

  test("keeps the other arguments in their order", () =>
    expect(take({|{"b": 1, "_intent": "x", "a": {"c": [1]}}|}))
    |> toEqual((Intent.Given("x"), {|{"b":1,"a":{"c":[1]}}|}))
  );

  test("returns the arguments untouched without an intent", () => {
    let arguments = Helpers.json({|{"path": "a"}|});
    expect(snd(Intent.take(arguments)) === arguments) |> toBe(true);
  });
});

describe("Intent.remove", () => {
  testAll(
    "reads the intent like take, and removes it from the same arguments",
    declarations,
    ((arguments, declaration, remaining)) => {
      let arguments = Helpers.json(arguments);
      let removed = Intent.remove(arguments);
      expect((removed, Js.Json.stringify(arguments)))
      |> toEqual((declaration, remaining));
    },
  );

  test("keeps the other arguments in their order", () => {
    let arguments = Helpers.json({|{"b": 1, "_intent": "x", "a": 2}|});
    ignore(Intent.remove(arguments));
    expect(Js.Json.stringify(arguments)) |> toEqual({|{"b":1,"a":2}|});
  });
});

describe("Intent.settle", () => {
  let settle = (~streamed=?, arguments) => {
    let (declaration, settled) = Intent.settle(~streamed, arguments);
    (declaration, Js.Json.stringify(settled), settled === arguments);
  };

  let cleaned = Helpers.json({|{"path": "a"}|});

  test("reads the intent still in the arguments", () =>
    expect(
      settle(
        ~streamed={
          Intent.declaration: Given("Streamed"),
          arguments: cleaned,
        },
        Helpers.json({|{"path": "a", "_intent": "Final"}|}),
      ),
    )
    |> toEqual((Intent.Given("Final"), {|{"path":"a"}|}, false))
  );

  testAll(
    "uses the streamed declaration of the arguments it cleaned",
    [Intent.Given("Read a"), Invalid(Blank), Invalid(NotAString)],
    declaration =>
    expect(
      settle(
        ~streamed={
          Intent.declaration,
          arguments: cleaned,
        },
        cleaned,
      ),
    )
    |> toEqual((declaration, {|{"path":"a"}|}, true))
  );

  test("ignores the streamed declaration of other arguments", () =>
    expect(
      settle(
        ~streamed={
          Intent.declaration: Given("Read a"),
          arguments: cleaned,
        },
        Helpers.json({|{"path": "a"}|}),
      ),
    )
    |> toEqual((Intent.Invalid(Missing), {|{"path":"a"}|}, true))
  );

  test("finds no intent without one streamed", () =>
    expect(settle(cleaned))
    |> toEqual((Intent.Invalid(Missing), {|{"path":"a"}|}, true))
  );
});

describe("Intent.isDeclared", () =>
  testAll(
    "tells whether the arguments hold an _intent field",
    declarations,
    ((arguments, declaration, _)) =>
    expect(Intent.isDeclared(Helpers.json(arguments)))
    |> toEqual(declaration != Intent.Invalid(Missing))
  )
);

describe("Intent.read", () =>
  testAll(
    "reads the intent like take, without copying the arguments",
    declarations,
    ((arguments, declaration, _)) =>
    expect(Intent.read(Helpers.json(arguments))) |> toEqual(declaration)
  )
);

describe("Intent.restore", () =>
  testAll(
    "puts the intent back at the end of the arguments",
    [
      ({|{"path": "a"}|}, {|{"path":"a","_intent":"Read"}|}),
      ({|{"_intent": "Kept"}|}, {|{"_intent":"Kept"}|}),
      ({|[]|}, {|[]|}),
    ],
    ((arguments, expected)) =>
    expect(
      Js.Json.stringify(Intent.restore(Helpers.json(arguments), "Read")),
    )
    |> toEqual(expected)
  )
);
