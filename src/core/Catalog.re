let intentArgument = name =>
  Printf.sprintf(
    "Tool \"%s\" requires a non-empty \"%s\" argument explaining why this operation is necessary.",
    name,
    Intent.parameter,
  );

let intentProblem = (name, problem: IntentLedger.problem) =>
  switch (problem) {
  | Invalid(Missing) => intentArgument(name)
  | Invalid(Blank) => intentArgument(name) ++ " The one given is empty."
  | Invalid(NotAString) =>
    intentArgument(name)
    ++ Printf.sprintf(" \"%s\" must be a string.", Intent.parameter)
  | OtherTool(declaredFor) =>
    Printf.sprintf(
      "The \"%s\" of this call was declared for \"%s\", not \"%s\".",
      Intent.parameter,
      declaredFor,
      name,
    )
  | Reused =>
    Printf.sprintf(
      "The \"%s\" of this call was already used by an earlier check.",
      Intent.parameter,
    )
  };

let inheritedIntentRequired = name =>
  Printf.sprintf(
    "Tool \"%s\" was called by another tool that has no intent to pass on: call it directly with an \"%s\" argument (strictIntent, %s)",
    name,
    Intent.parameter,
    Config.key,
  );

let unsupportedReason = (unsupported: IntentSchema.unsupported) =>
  switch (unsupported) {
  | NotAnObject => "its parameters are not a JSON object schema"
  | Collision =>
    Printf.sprintf("it already has a \"%s\" parameter", Intent.parameter)
  | Keyword(keyword) =>
    Printf.sprintf(
      "its parameter schema uses \"%s\" at the top level",
      keyword,
    )
  };

let unsupportedSchema = (name, unsupported) =>
  Printf.sprintf(
    "%s: %s runs without an intent because %s",
    Config.key,
    name,
    unsupportedReason(unsupported),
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

let intentLine = (intent: Intent.t) =>
  switch (intent.source) {
  | Declared => "Intent: " ++ intent.text
  | Inherited => "Intent (of the calling tool): " ++ intent.text
  };

let confirmMessage = (~intent, ~arguments) =>
  [
    Option.map(intentLine, intent),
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

let noIntents = "No intents in this session yet";

let emptyCommand = "empty command";

let twoDigits = value => Printf.sprintf("%02d", int_of_float(value));

let clock = time =>
  twoDigits(Js.Date.getHours(time))
  ++ ":"
  ++ twoDigits(Js.Date.getMinutes(time));

let invalidConfiguration = message =>
  Printf.sprintf(
    "%s is disabled, fix its configuration: %s",
    Config.key,
    message,
  );

let namesLine = (label, names) =>
  Names.Set.is_empty(names) ? [] : [label ++ ": " ++ Names.join(names)];

let changeLines = (~before, ~after) =>
  namesLine("Added", Names.Set.diff(after, before))
  @ namesLine("Removed", Names.Set.diff(before, after));

let selectionChange = (~before, ~after) =>
  switch (changeLines(~before, ~after)) {
  | [] => "No change"
  | lines => String.concat("\n", lines)
  };

let toolChangeNotice = (~preset, ~before, ~after) =>
  switch (changeLines(~before, ~after)) {
  | [] => None
  | lines =>
    let switched =
      Option.fold(
        ~none=[],
        ~some=name => ["The user switched to preset " ++ name ++ "."],
        preset,
      );
    Some(
      String.concat(
        "\n",
        switched
        @ ["The user changed your tools."]
        @ lines
        @ ["Continue your task with the tools now available."],
      ),
    );
  };

let switchedPreset = name => "Switched to preset " ++ name;

let extensionError = (~source, message) =>
  Option.value(source, ~default=Config.key) ++ ": " ++ message;

let blocked = name =>
  Printf.sprintf(
    "%s is not allowed by the active tool selection (%s)",
    name,
    Config.key,
  );
