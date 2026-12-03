let all = pi => Array.to_list(Pi.allTools(pi));

let names = tools =>
  tools |> List.map((tool: Pi.toolInfo) => tool.name) |> Names.Set.of_list;

let find = (tools, name) =>
  List.find_opt((tool: Pi.toolInfo) => tool.name == name, tools);

let callable = tool =>
  switch (Pi.exposureOf(tool)) {
  | Some(ModelOnly | Hidden) => false
  | Some(Direct | Codemode | Deferred)
  | None => true
  };

let takesIntent = (tools, name) =>
  switch (find(tools, name)) {
  | Some(tool) =>
    switch (IntentSchema.enrich(tool.parameters)) {
    | Ok(enriched) => enriched !== tool.parameters
    | Error(_) => false
    }
  | None => true
  };
