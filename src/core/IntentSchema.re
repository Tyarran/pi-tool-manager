type unsupported =
  | NotAnObject
  | Collision
  | Keyword(string);

let ( let* ) = Result.bind;

let definition =
  Js.Json.object_(
    Js.Dict.fromList([
      ("type", Js.Json.string("string")),
      ("minLength", Js.Json.number(1.0)),
      ("description", Js.Json.string(Intent.description)),
    ]),
  );

let blockingKeywords = [
  "$ref",
  "$dynamicRef",
  "$recursiveRef",
  "allOf",
  "anyOf",
  "oneOf",
  "not",
  "if",
  "then",
  "else",
  "dependencies",
  "dependentSchemas",
  "propertyNames",
  "const",
  "enum",
];

let objectFields = json =>
  switch (Js.Json.decodeObject(json)) {
  | Some(fields)
      when Js.Dict.get(fields, "type") == Some(Js.Json.string("object")) =>
    Ok(fields)
  | Some(_)
  | None => Error(NotAnObject)
  };

let checkKeywords = fields =>
  switch (
    List.find_opt(
      keyword => Option.is_some(Js.Dict.get(fields, keyword)),
      blockingKeywords,
    )
  ) {
  | Some(keyword) => Error(Keyword(keyword))
  | None => Ok()
  };

let properties = fields =>
  switch (Js.Dict.get(fields, "properties")) {
  | None => Ok([])
  | Some(json) =>
    switch (Js.Json.decodeObject(json)) {
    | Some(properties) => Ok(Array.to_list(Js.Dict.entries(properties)))
    | None => Error(Keyword("properties"))
    }
  };

let required = fields =>
  switch (Option.map(Js.Json.decodeArray, Js.Dict.get(fields, "required"))) {
  | None => Ok([])
  | Some(Some(items)) =>
    let names = List.filter_map(Js.Json.decodeString, Array.to_list(items));
    List.length(names) == Array.length(items)
      ? Ok(names) : Error(Keyword("required"));
  | Some(None) => Error(Keyword("required"))
  };

let matchesParameter = pattern =>
  switch (Js.Re.fromStringWithFlags(pattern, ~flags="u")) {
  | regex => Js.Re.test(~str=Intent.parameter, regex)
  | exception _ => true
  };

let checkPatterns = fields =>
  switch (
    Option.map(
      Js.Json.decodeObject,
      Js.Dict.get(fields, "patternProperties"),
    )
  ) {
  | None => Ok()
  | Some(Some(patterns))
      when
        !
          List.exists(
            matchesParameter,
            Array.to_list(Js.Dict.keys(patterns)),
          ) =>
    Ok()
  | Some(_) => Error(Keyword("patternProperties"))
  };

type state =
  | Absent
  | Enriched
  | Taken;

let stateOf = (~properties, ~required) =>
  switch (
    List.assoc_opt(Intent.parameter, properties),
    List.mem(Intent.parameter, required),
  ) {
  | (None, false) => Absent
  | (Some(property), true)
      when Js.Json.stringify(property) == Js.Json.stringify(definition) =>
    Enriched
  | (Some(_), _)
  | (None, true) => Taken
  };

let stringList = names => Js.Json.stringArray(Array.of_list(names));

let countingParameter = value =>
  switch (Js.Json.decodeNumber(value)) {
  | Some(count) => Js.Json.number(count +. 1.0)
  | None => value
  };

let withParameter = (fields, ~properties, ~required) => {
  let enrichedProperties =
    Js.Json.object_(
      Js.Dict.fromList(properties @ [(Intent.parameter, definition)]),
    );
  let enrichedRequired = stringList(required @ [Intent.parameter]);
  let entries =
    Array.to_list(Js.Dict.entries(fields))
    |> List.map(((key, value)) =>
         switch (key) {
         | "properties" => (key, enrichedProperties)
         | "required" => (key, enrichedRequired)
         | "minProperties"
         | "maxProperties" => (key, countingParameter(value))
         | _ => (key, value)
         }
       );
  let missing =
    List.filter(
      ((key, _)) => Option.is_none(Js.Dict.get(fields, key)),
      [("properties", enrichedProperties), ("required", enrichedRequired)],
    );
  Js.Json.object_(Js.Dict.fromList(entries @ missing));
};

let enrich = schema => {
  let* fields = objectFields(schema);
  let* () = checkKeywords(fields);
  let* properties = properties(fields);
  let* required = required(fields);
  switch (stateOf(~properties, ~required)) {
  | Enriched => Ok(schema)
  | Taken => Error(Collision)
  | Absent =>
    let* () = checkPatterns(fields);
    Ok(withParameter(fields, ~properties, ~required));
  };
};
