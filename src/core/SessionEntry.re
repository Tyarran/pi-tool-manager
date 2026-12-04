let customFields = (~customType, entry) =>
  switch (Js.Json.decodeObject(entry)) {
  | Some(fields)
      when
        Json.stringField(fields, "type") == Some("custom")
        && Json.stringField(fields, "customType") == Some(customType) =>
    Some(fields)
  | Some(_)
  | None => None
  };

let data = (~customType, decode, entry) =>
  Option.bind(customFields(~customType, entry), fields =>
    Result.to_option(Decode.field(decode, "data", "entry", fields))
  );

let timestamp = entry =>
  Option.bind(Js.Json.decodeObject(entry), fields =>
    Json.stringField(fields, "timestamp")
  );
