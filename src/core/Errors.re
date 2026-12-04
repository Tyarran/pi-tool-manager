let unknown = "unknown error";

let ofJs = error => Option.value(Js.Exn.message(error), ~default=unknown);

let message = error =>
  Option.fold(~none=unknown, ~some=ofJs, Js.Exn.asJsExn(error));
