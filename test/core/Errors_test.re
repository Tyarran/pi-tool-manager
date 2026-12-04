open Jest;
open Expect;

describe("Errors", () => {
  test("reads the message of a JavaScript error", () =>
    expect(
      switch (Js.Exn.raiseError("boom")) {
      | () => "no error"
      | exception error => Errors.message(error)
      },
    )
    |> toEqual("boom")
  );

  test("falls back for other exceptions", () =>
    expect(Errors.message(Not_found)) |> toEqual("unknown error")
  );
});
