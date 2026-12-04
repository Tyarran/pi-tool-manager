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
