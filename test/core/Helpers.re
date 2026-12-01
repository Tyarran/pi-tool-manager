let json = Js.Json.parseExn;

let fields = text =>
  switch (Js.Json.decodeObject(json(text))) {
  | Some(fields) => fields
  | None => failwith("expected a JSON object")
  };

let names = Names.Set.of_list;

let ok = result =>
  switch (result) {
  | Ok(value) => value
  | Error(message) => failwith(message)
  };

let config = text =>
  switch (ok(Config.decode(Some(json(text))))) {
  | Some(config) => config
  | None => failwith("expected a configuration")
  };

let message = result =>
  switch (result) {
  | Ok(_) => "ok"
  | Error(message) => message
  };
