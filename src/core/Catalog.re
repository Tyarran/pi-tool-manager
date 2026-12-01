type tool = {
  name: string,
  description: string,
};

type found = {
  name: string,
  description: string,
  schema: Js.Json.t,
};

let callIntroduction = "Call one of the available tools. Every tool is reached through tool_call: pass its name in `tool`, its parameters in `arguments`, and explain in `intent` why you call it. Use tool_find to get the parameters of a tool. Invalid arguments return the expected parameter schema.";

let firstLine = text =>
  switch (String.split_on_char('\n', String.trim(text))) {
  | [line, ..._] => String.trim(line)
  | [] => ""
  };

let toolLine = (tool: tool) =>
  switch (firstLine(tool.description)) {
  | "" => "- " ++ tool.name
  | line => Printf.sprintf("- %s: %s", tool.name, line)
  };

let toolList = tools =>
  switch (tools) {
  | [] => "No tool is available in the current selection."
  | [_, ..._] => String.concat("\n", List.map(toolLine, tools))
  };

let guidelineSection = guidelines =>
  switch (guidelines) {
  | [] => []
  | [_, ..._] => [
      "Guidelines:\n"
      ++ String.concat("\n", List.map(line => "- " ++ line, guidelines)),
    ]
  };

let callDescription = (~guidelines, tools) =>
  [callIntroduction, "Available tools:\n" ++ toolList(tools)]
  @ guidelineSection(guidelines)
  |> String.concat("\n\n");

let schemaBlock = schema =>
  "```json\n" ++ Js.Json.stringifyWithSpace(schema, 2) ++ "\n```";

let foundTool = (tool: found) =>
  Printf.sprintf(
    "## %s\n\n%s\n\nParameters:\n%s",
    tool.name,
    String.trim(tool.description),
    schemaBlock(tool.schema),
  );

let foundTools = tools =>
  switch (tools) {
  | [] => "No matching tools found."
  | [_, ..._] => String.concat("\n\n", List.map(foundTool, tools))
  };

let expectedParameters = (~name, schema) =>
  Printf.sprintf(
    "Expected parameters of %s:\n%s",
    name,
    schemaBlock(schema),
  );

let intentRequired = name =>
  Printf.sprintf(
    "%s must be called through %s with an intent (strictIntent, %s)",
    name,
    Proxy.toolCall,
    Config.key,
  );

let denied = name =>
  Printf.sprintf("%s is denied by the tool policy (%s)", name, Config.key);

let notApproved = name => Printf.sprintf("%s was not approved", name);

let confirmationUnavailable = name =>
  Printf.sprintf(
    "%s needs a confirmation, which is not available without a user interface (%s)",
    name,
    Config.key,
  );

let confirmTitle = name => Printf.sprintf("Allow %s?", name);

let summary = (~maxLength, json) => {
  let text = Js.Json.stringify(json);
  String.length(text) > maxLength
    ? String.sub(text, 0, maxLength) ++ {js|…|js} : text;
};

let maxConfirmArgumentsLength = 500;

let confirmMessage = (~intent, ~arguments) =>
  [
    Option.map(intent => "Intent: " ++ intent, intent),
    Some(
      "Arguments: "
      ++ summary(~maxLength=maxConfirmArgumentsLength, arguments),
    ),
  ]
  |> List.filter_map(Fun.id)
  |> String.concat("\n");

let auditFailed = message =>
  Printf.sprintf("%s could not write its audit log: %s", Config.key, message);

let notConfigured = Config.key ++ " is not configured";

let invalidConfiguration = message =>
  Printf.sprintf(
    "%s is disabled, fix its configuration: %s",
    Config.key,
    message,
  );

let activeTools = tools => "Active tools: " ++ Names.join(tools);

let blocked = name =>
  Printf.sprintf(
    "%s is not allowed by the active tool selection (%s)",
    name,
    Config.key,
  );
