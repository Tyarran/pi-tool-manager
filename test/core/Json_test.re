open Jest;
open Expect;

let fields = Helpers.fields({|{"a": 1, "b": "x", "c": [true]}|});

describe("Json", () => {
  test("builds objects and string arrays", () =>
    expect(
      Js.Json.stringify(
        Json.object_([
          ("a", Json.strings(["x", "y"])),
          ("b", Js.Json.null),
        ]),
      ),
    )
    |> toEqual({|{"a":["x","y"],"b":null}|})
  );

  test("reads a string field", () =>
    expect((
      Json.stringField(fields, "b"),
      Json.stringField(fields, "a"),
      Json.stringField(fields, "z"),
    ))
    |> toEqual((Some("x"), None, None))
  );

  test("replaces a field in place", () =>
    expect(Js.Json.stringify(Json.withField(fields, "b", Js.Json.null)))
    |> toEqual({|{"a":1,"b":null,"c":[true]}|})
  );

  test("removes a field", () =>
    expect(Js.Json.stringify(Json.without(fields, "b")))
    |> toEqual({|{"a":1,"c":[true]}|})
  );

  test("removes a field in place", () => {
    let fields = Helpers.fields({|{"a": 1, "b": "x", "c": [true]}|});
    Json.remove(fields, "b");
    Json.remove(fields, "z");
    expect(Js.Json.stringify(Js.Json.object_(fields)))
    |> toEqual({|{"a":1,"c":[true]}|});
  });

  test("appends a field", () =>
    expect(
      Js.Json.stringify(Json.appended(fields, "d", Js.Json.string("y"))),
    )
    |> toEqual({|{"a":1,"b":"x","c":[true],"d":"y"}|})
  );

  test("leaves the fields it copies untouched", () => {
    ignore(Json.without(fields, "a"));
    ignore(Json.withField(fields, "a", Js.Json.null));
    expect(Js.Json.stringify(Js.Json.object_(fields)))
    |> toEqual({|{"a":1,"b":"x","c":[true]}|});
  });

  testAll(
    "finds the first key present",
    [(["z", "c", "a"], Some("c")), (["z"], None), ([], None)],
    ((keys, expected)) =>
    expect(Json.firstPresent(keys, fields)) |> toEqual(expected)
  );
});
