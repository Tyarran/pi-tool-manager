open Jest;
open Expect;

let decode = text => Config.decode(Some(Helpers.json(text)));

let decodeField = (read, text) =>
  decode(text) |> Result.map(Option.map(read));

describe("Config.decode", () => {
  test("decodes a full configuration", () => {
    let config =
      decode(
        {|{
          "baseTools": ["read", "edit"],
          "defaultPreset": "read-only",
          "presets": {"read-only": ["-edit"], "only-ls": ["ls"]},
          "tools": {"list": {"description": "List", "command": ["ls"]}}
        }|},
      );
    expect(
      config
      |> Result.map(config =>
           switch (config) {
           | Some(config: Config.t) => (
               Names.Set.elements(config.baseTools),
               config.defaultPreset,
               Names.Set.elements(Names.keys(config.presets)),
               List.map(
                 (tool: CommandTool.Spec.t) => tool.name,
                 config.tools,
               ),
             )
           | None => ([], None, [], [])
           }
         ),
    )
    |> toEqual(
         Ok((
           ["edit", "read"],
           Some("read-only"),
           ["only-ls", "read-only"],
           ["list"],
         )),
       );
  });

  test("treats missing settings as not configured", () =>
    expect(Config.decode(None)) |> toEqual(Ok(None))
  );

  testAll(
    "decodes how many intents the history shows",
    [
      ({|{"baseTools": []}|}, Ok(Some(10))),
      ({|{"baseTools": [], "intentHistory": {}}|}, Ok(Some(10))),
      ({|{"baseTools": [], "intentHistory": {"limit": 25}}|}, Ok(Some(25))),
      (
        {|{"baseTools": [], "intentHistory": {"limit": 0}}|},
        Error(
          "pi-tool-manager.intentHistory.limit must be a positive integer",
        ),
      ),
      (
        {|{"baseTools": [], "intentHistory": 5}|},
        Error("pi-tool-manager.intentHistory must be an object"),
      ),
    ],
    ((text, expected)) =>
    expect(
      decodeField((config: Config.t) => config.intentHistory.limit, text),
    )
    |> toEqual(expected)
  );

  testAll(
    "decodes the shortcut of the intent history",
    [
      ({|{"baseTools": []}|}, Ok(Some(Some("alt+i")))),
      (
        {|{"baseTools": [], "intentHistory": {"shortcut": "ctrl+shift+i"}}|},
        Ok(Some(Some("ctrl+shift+i"))),
      ),
      (
        {|{"baseTools": [], "intentHistory": {"shortcut": " "}}|},
        Ok(Some(None)),
      ),
      (
        {|{"baseTools": [], "intentHistory": {"shortcut": false}}|},
        Error("pi-tool-manager.intentHistory.shortcut must be a string"),
      ),
    ],
    ((text, expected)) =>
    expect(
      decodeField((config: Config.t) => config.intentHistory.shortcut, text),
    )
    |> toEqual(expected)
  );

  testAll(
    "decodes whether intents are enabled",
    [
      ({|{"baseTools": []}|}, Ok(Some(true))),
      ({|{"baseTools": [], "intents": false}|}, Ok(Some(false))),
      ({|{"baseTools": [], "intents": true}|}, Ok(Some(true))),
      (
        {|{"baseTools": [], "intents": "no"}|},
        Error("pi-tool-manager.intents must be a boolean"),
      ),
    ],
    ((text, expected)) =>
    expect(decodeField((config: Config.t) => config.intents, text))
    |> toEqual(expected)
  );

  testAll(
    "decodes which intents to show",
    [
      ({|{"baseTools": []}|}, Ok(Some((true, true)))),
      ({|{"baseTools": [], "showIntents": {}}|}, Ok(Some((true, true)))),
      (
        {|{"baseTools": [], "showIntents": {"conversation": false}}|},
        Ok(Some((false, true))),
      ),
      (
        {|{"baseTools": [], "showIntents": {"workingMessage": false}}|},
        Ok(Some((true, false))),
      ),
      (
        {|{"baseTools": [], "showIntents": false}|},
        Error("pi-tool-manager.showIntents must be an object"),
      ),
      (
        {|{"baseTools": [], "showIntents": {"conversation": "no"}}|},
        Error("pi-tool-manager.showIntents.conversation must be a boolean"),
      ),
    ],
    ((text, expected)) =>
    expect(
      decodeField(
        (config: Config.t) =>
          (
            config.showIntents.conversation,
            config.showIntents.workingMessage,
          ),
        text,
      ),
    )
    |> toEqual(expected)
  );

  testAll(
    "decodes how the model hears about tool changes",
    [
      ({|{"baseTools": []}|}, Ok(Some((true, true)))),
      ({|{"baseTools": [], "toolChanges": {}}|}, Ok(Some((true, true)))),
      (
        {|{"baseTools": [], "toolChanges": {"tellModel": false}}|},
        Ok(Some((false, true))),
      ),
      (
        {|{"baseTools": [], "toolChanges": {"show": false}}|},
        Ok(Some((true, false))),
      ),
      (
        {|{"baseTools": [], "toolChanges": false}|},
        Error("pi-tool-manager.toolChanges must be an object"),
      ),
      (
        {|{"baseTools": [], "toolChanges": {"show": "no"}}|},
        Error("pi-tool-manager.toolChanges.show must be a boolean"),
      ),
    ],
    ((text, expected)) =>
    expect(
      decodeField(
        (config: Config.t) =>
          (config.toolChanges.tellModel, config.toolChanges.show),
        text,
      ),
    )
    |> toEqual(expected)
  );

  testAll(
    "shows no intent when intents are turned off",
    [
      ({|{"baseTools": []}|}, Ok(Some((true, true)))),
      (
        {|{"baseTools": [], "showIntents": {"conversation": false}}|},
        Ok(Some((false, true))),
      ),
      ({|{"baseTools": [], "intents": false}|}, Ok(Some((false, false)))),
    ],
    ((text, expected)) =>
    expect(
      decodeField(
        config => {
          let shown = Config.shownIntents(config);
          (shown.conversation, shown.workingMessage);
        },
        text,
      ),
    )
    |> toEqual(expected)
  );

  test("applies the top-level environment to command-line tools", () =>
    expect(
      decode(
        {|{
          "baseTools": [],
          "inheritEnv": false,
          "allowedEnv": ["PATH"],
          "tools": {
            "a": {"description": "a", "command": ["ls"]},
            "b": {"description": "b", "command": ["ls"], "inheritEnv": true}
          }
        }|},
      )
      |> Result.map(config =>
           switch (config) {
           | Some(config: Config.t) =>
             List.map(
               (tool: CommandTool.Spec.t) => tool.environment.inherits,
               config.tools,
             )
           | None => []
           }
         ),
    )
    |> toEqual(Ok([false, true]))
  );

  testAll(
    "reports invalid configurations",
    [
      ({|"read"|}, "pi-tool-manager must be an object"),
      ({|{}|}, "pi-tool-manager.baseTools is required"),
      (
        {|{"baseTools": "read"}|},
        "pi-tool-manager.baseTools must be an array",
      ),
      (
        {|{"baseTools": ["+read"]}|},
        "pi-tool-manager.baseTools must list plain tool names, got \"+read\"",
      ),
      (
        {|{"baseTools": [], "presets": {"code": ["-"]}}|},
        "pi-tool-manager.presets.code contains an empty tool name",
      ),
      (
        {|{"baseTools": [], "defaultPreset": "code"}|},
        "pi-tool-manager.defaultPreset names an unknown preset \"code\"",
      ),
      (
        {|{"baseTools": [], "tools": {"jj": {"description": "jj", "command": ["jj", "{rev}"]}}}|},
        "pi-tool-manager.tools.jj uses an undeclared parameter \"rev\"",
      ),
      (
        {|{"baseTools": [], "allowedEnv": ["PATH"]}|},
        "pi-tool-manager.allowedEnv only applies when inheritEnv is false",
      ),
    ],
    ((text, expected)) =>
    expect(decode(text) |> Helpers.message) |> toEqual(expected)
  );
});
