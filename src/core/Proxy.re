let toolCall = "tool_call";

let toolFind = "tool_find";

let tools = Names.Set.of_list([toolCall, toolFind]);

let defaultFindLimit = 8;

let maxFindLimit = 25;

let findLimit = limit =>
  max(1, min(maxFindLimit, Option.value(limit, ~default=defaultFindLimit)));

let callParameters =
  Js.Json.parseExn(
    {|{
  "type": "object",
  "properties": {
    "tool": {
      "type": "string",
      "description": "Name of the tool to call, from the list of available tools"
    },
    "intent": {
      "type": "string",
      "minLength": 1,
      "description": "Why you call this tool, in one short sentence"
    },
    "arguments": {
      "type": "object",
      "additionalProperties": true,
      "description": "Parameters of the called tool"
    }
  },
  "required": ["tool", "intent"],
  "additionalProperties": false
}|},
  );

let findParameters =
  Js.Json.parseExn(
    Printf.sprintf(
      {|{
  "type": "object",
  "properties": {
    "query": {
      "type": "string",
      "description": "Keywords describing the tool you need"
    },
    "limit": {
      "type": "integer",
      "minimum": 1,
      "maximum": %d,
      "description": "Maximum number of tools to return. Defaults to %d, at most %d."
    }
  },
  "required": ["query"],
  "additionalProperties": false
}|},
      maxFindLimit,
      defaultFindLimit,
      maxFindLimit,
    ),
  );

let checkCall = (~selection, ~notCallable, ~tool, ~intent) => {
  let callable = Names.Set.diff(selection, notCallable);
  if (Names.Set.mem(tool, Names.Set.inter(selection, notCallable))) {
    Error(
      Printf.sprintf(
        "%s cannot be called through %s: call it directly",
        tool,
        toolCall,
      ),
    );
  } else if (String.trim(intent) == "") {
    Error("intent must explain why the tool is called");
  } else if (!Names.Set.mem(tool, callable)) {
    Error(
      Printf.sprintf(
        "Tool \"%s\" is not available. Available tools: %s",
        tool,
        Names.join(callable),
      ),
    );
  } else {
    Ok();
  };
};

let checkFind = (~query) =>
  String.trim(query) == "" ? Error("query must not be empty") : Ok();
