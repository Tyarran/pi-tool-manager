type unsupported =
  | NotAnObject
  | Collision
  | Keyword(string);

let ( let* ) = Result.bind;

let definition =
  Json.object_([
    ("type", Js.Json.string("string")),
    ("minLength", Js.Json.number(1.0)),
    ("description", Js.Json.string(Intent.description)),
  ]);

let definitionText = Js.Json.stringify(definition);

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
  switch (Json.firstPresent(blockingKeywords, fields)) {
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
  Decode.optionalField(Decode.list(Decode.string), "required", "", fields)
  |> Result.map(Option.value(~default=[]))
  |> Result.map_error(_ => Keyword("required"));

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
      when Js.Json.stringify(property) == definitionText =>
    Enriched
  | (Some(_), _)
  | (None, true) => Taken
  };

let countingParameter = value =>
  switch (Js.Json.decodeNumber(value)) {
  | Some(count) => Js.Json.number(count +. 1.0)
  | None => value
  };

type extensible = {
  fields: Js.Dict.t(Js.Json.t),
  properties: list((string, Js.Json.t)),
  required: list(string),
};

let withParameter = ({ fields, properties, required }) => {
  let enrichedProperties =
    Json.object_(properties @ [(Intent.parameter, definition)]);
  let enrichedRequired = Json.strings(required @ [Intent.parameter]);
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
  Json.object_(entries @ missing);
};

let extensible = schema => {
  let* fields = objectFields(schema);
  let* () = checkKeywords(fields);
  let* properties = properties(fields);
  let* required = required(fields);
  switch (stateOf(~properties, ~required)) {
  | Enriched => Ok(None)
  | Taken => Error(Collision)
  | Absent =>
    let* () = checkPatterns(fields);
    Ok(
      Some({
        fields,
        properties,
        required,
      }),
    );
  };
};

let enrich = schema =>
  extensible(schema)
  |> Result.map(Option.fold(~none=schema, ~some=withParameter));

let takesIntent = schema =>
  switch (extensible(schema)) {
  | Ok(Some(_)) => true
  | Ok(None)
  | Error(_) => false
  };
