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

let proxied = (tool: Pi.toolInfo) =>
  callable(tool) && !Names.Set.mem(tool.name, Proxy.tools);

let notCallable = tools =>
  tools |> List.filter(tool => !proxied(tool)) |> names;
