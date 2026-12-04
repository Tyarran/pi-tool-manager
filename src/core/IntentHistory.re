type item = {
  time: Js.Date.t,
  tool: string,
  text: string,
};

let itemsOf = entry =>
  switch (IntentEntry.fromEntry(entry)) {
  | [] => []
  | declared =>
    switch (SessionEntry.timestamp(entry)) {
    | Some(timestamp) =>
      let time = Js.Date.fromString(timestamp);
      List.map(
        (declared: IntentEntry.declared) =>
          {
            time,
            tool: declared.tool,
            text: declared.text,
          },
        declared,
      );
    | None => []
    }
  };

let recent = (~limit, entries) => {
  let items = List.concat_map(itemsOf, entries);
  List.drop(List.length(items) - limit, items);
};
