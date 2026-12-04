type toolCall = {
  id: string,
  name: string,
  arguments: Js.Json.t,
};

let ( let* ) = Option.bind;

let listField = (message, ~role, ~key) => {
  let* fields = Js.Json.decodeObject(message);
  let* () = Json.stringField(fields, "role") == Some(role) ? Some() : None;
  let* items = Option.bind(Js.Dict.get(fields, key), Js.Json.decodeArray);
  Some((fields, items));
};

let toolCallOf = block => {
  let* fields = Js.Json.decodeObject(block);
  let* () =
    Json.stringField(fields, "type") == Some("toolCall") ? Some() : None;
  let* id = Json.stringField(fields, "id");
  let* name = Json.stringField(fields, "name");
  let* arguments = Js.Dict.get(fields, "arguments");
  Some((
    fields,
    {
      id,
      name,
      arguments,
    },
  ));
};

let toolCalls = message =>
  switch (listField(message, ~role="assistant", ~key="content")) {
  | Some((_, content)) =>
    content |> Array.to_list |> List.filter_map(toolCallOf) |> List.map(snd)
  | None => []
  };

let toolCallAt = (message, index) => {
  let* (_, content) = listField(message, ~role="assistant", ~key="content");
  let* block =
    index >= 0 && index < Array.length(content)
      ? Some(content[index]) : None;
  let* (_, call) = toolCallOf(block);
  Some(call);
};

let replaceItems = (message, ~role, ~key, replace) => {
  let* (fields, items) = listField(message, ~role, ~key);
  let replacements = Array.map(replace, items);
  Array.exists(Option.is_some, replacements)
    ? Some(
        Json.withField(
          fields,
          key,
          Js.Json.array(
            Array.mapi(
              (index, replacement) =>
                Option.value(replacement, ~default=items[index]),
              replacements,
            ),
          ),
        ),
      )
    : None;
};

let replaceArguments = (message, replace) =>
  replaceItems(
    message,
    ~role="assistant",
    ~key="content",
    block => {
      let* (fields, call) = toolCallOf(block);
      let* arguments = replace(call);
      Some(Json.withField(fields, "arguments", arguments));
    },
  );

let declarationOf = tool => {
  let* fields = Js.Json.decodeObject(tool);
  let* name = Json.stringField(fields, "name");
  let* parameters = Js.Dict.get(fields, "parameters");
  Some((fields, name, parameters));
};

let replaceDeclarations = (message, replace) =>
  replaceItems(
    message,
    ~role="system",
    ~key="toolsAdded",
    tool => {
      let* (fields, name, parameters) = declarationOf(tool);
      let* parameters = replace(~name, parameters);
      Some(Json.withField(fields, "parameters", parameters));
    },
  );

let declarations = message =>
  switch (listField(message, ~role="system", ~key="toolsAdded")) {
  | Some((_, tools)) =>
    tools
    |> Array.to_list
    |> List.filter_map(declarationOf)
    |> List.map(((_, name, parameters)) => (name, parameters))
  | None => []
  };
