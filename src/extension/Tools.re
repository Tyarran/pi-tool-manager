let all = pi => Array.to_list(Pi.allTools(pi));

let names = tools =>
  tools |> List.map((tool: Pi.toolInfo) => tool.name) |> Names.Set.of_list;

let find = (tools, name) =>
  List.find_opt((tool: Pi.toolInfo) => tool.name == name, tools);

let takesIntent = (tools, name) =>
  switch (find(tools, name)) {
  | Some(tool) => IntentSchema.takesIntent(tool.parameters)
  | None => true
  };
