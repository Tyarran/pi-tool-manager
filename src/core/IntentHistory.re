type item = {
  time: Js.Date.t,
  tool: string,
  text: string,
};

let timeOf = entry =>
  Js.Json.decodeObject(entry)
  |> Option.bind(_, fields => Js.Dict.get(fields, "timestamp"))
  |> Option.bind(_, Js.Json.decodeString)
  |> Option.map(Js.Date.fromString);

let itemsOf = entry =>
  switch (timeOf(entry)) {
  | Some(time) =>
    Intent.fromEntry(entry)
    |> List.map((declared: Intent.declared) =>
         {
           time,
           tool: declared.tool,
           text: declared.text,
         }
       )
  | None => []
  };

let rec drop = (count, items) =>
  switch (items) {
  | [_, ...rest] when count > 0 => drop(count - 1, rest)
  | [_, ..._]
  | [] => items
  };

let recent = (~limit, entries) => {
  let items = List.concat_map(itemsOf, entries);
  drop(List.length(items) - limit, items);
};

let twoDigits = value => Printf.sprintf("%02d", int_of_float(value));

let clock = time =>
  twoDigits(Js.Date.getHours(time))
  ++ ":"
  ++ twoDigits(Js.Date.getMinutes(time));
