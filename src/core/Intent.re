let parameter = "_intent";

let description = "Briefly explain why this tool call is necessary to achieve the user's current objective.";

type source =
  | Declared
  | Inherited;

type t = {
  text: string,
  source,
};

type invalid =
  | Missing
  | Blank
  | NotAString;

type declaration =
  | Given(string)
  | Invalid(invalid);

let declarationOf = value =>
  switch (Js.Json.decodeString(value)) {
  | Some(text) when String.trim(text) == "" => Invalid(Blank)
  | Some(text) => Given(String.trim(text))
  | None => Invalid(NotAString)
  };

let parameterOf = arguments =>
  Option.bind(Js.Json.decodeObject(arguments), fields =>
    Js.Dict.get(fields, parameter)
  );

let read = arguments =>
  switch (parameterOf(arguments)) {
  | Some(value) => declarationOf(value)
  | None => Invalid(Missing)
  };

let take = arguments =>
  switch (Js.Json.decodeObject(arguments)) {
  | Some(fields) =>
    switch (Js.Dict.get(fields, parameter)) {
    | Some(value) => (
        declarationOf(value),
        Json.without(fields, parameter),
      )
    | None => (Invalid(Missing), arguments)
    }
  | None => (Invalid(Missing), arguments)
  };

type streamed = {
  declaration,
  arguments: Js.Json.t,
};

let remove = arguments =>
  switch (Js.Json.decodeObject(arguments)) {
  | Some(fields) =>
    switch (Js.Dict.get(fields, parameter)) {
    | Some(value) =>
      Json.remove(fields, parameter);
      declarationOf(value);
    | None => Invalid(Missing)
    }
  | None => Invalid(Missing)
  };

let settle = (~streamed, arguments) =>
  switch (take(arguments), streamed) {
  | ((Invalid(Missing), _), Some(streamed))
      when streamed.arguments === arguments => (
      streamed.declaration,
      arguments,
    )
  | (taken, _) => taken
  };

let restore = (arguments, text) =>
  switch (Js.Json.decodeObject(arguments)) {
  | Some(fields) when Option.is_none(Js.Dict.get(fields, parameter)) =>
    Json.appended(fields, parameter, Js.Json.string(text))
  | Some(_)
  | None => arguments
  };
