open Jest;
open Expect;

let decode = text => Config.decode(Some(Helpers.json(text)));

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
               Config.presetNames(config),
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
      ({|{"baseTools": []}|}, Ok(10)),
      ({|{"baseTools": [], "intentHistory": {}}|}, Ok(10)),
      ({|{"baseTools": [], "intentHistory": {"limit": 25}}|}, Ok(25)),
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
      decode(text)
      |> Result.map(config =>
           switch (config) {
           | Some(config: Config.t) => config.intentHistory.limit
           | None => 0
           }
         ),
    )
    |> toEqual(expected)
  );

  testAll(
    "decodes the shortcut of the intent history",
    [
      ({|{"baseTools": []}|}, Ok(Some("alt+i"))),
      (
        {|{"baseTools": [], "intentHistory": {"shortcut": "ctrl+shift+i"}}|},
        Ok(Some("ctrl+shift+i")),
      ),
      ({|{"baseTools": [], "intentHistory": {"shortcut": " "}}|}, Ok(None)),
      (
        {|{"baseTools": [], "intentHistory": {"shortcut": false}}|},
        Error("pi-tool-manager.intentHistory.shortcut must be a string"),
      ),
    ],
    ((text, expected)) =>
    expect(
      decode(text)
      |> Result.map(config =>
           switch (config) {
           | Some(config: Config.t) => config.intentHistory.shortcut
           | None => None
           }
         ),
    )
    |> toEqual(expected)
  );

  testAll(
    "decodes whether intents are enabled",
    [
      ({|{"baseTools": []}|}, Ok(true)),
      ({|{"baseTools": [], "intents": false}|}, Ok(false)),
      ({|{"baseTools": [], "intents": true}|}, Ok(true)),
      (
        {|{"baseTools": [], "intents": "no"}|},
        Error("pi-tool-manager.intents must be a boolean"),
      ),
    ],
    ((text, expected)) =>
    expect(
      decode(text)
      |> Result.map(config =>
           switch (config) {
           | Some(config: Config.t) => config.intents
           | None => false
           }
         ),
    )
    |> toEqual(expected)
  );

  testAll(
    "decodes which intents to show",
    [
      ({|{"baseTools": []}|}, Ok((true, true))),
      ({|{"baseTools": [], "showIntents": {}}|}, Ok((true, true))),
      (
        {|{"baseTools": [], "showIntents": {"conversation": false}}|},
        Ok((false, true)),
      ),
      (
        {|{"baseTools": [], "showIntents": {"workingMessage": false}}|},
        Ok((true, false)),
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
      decode(text)
      |> Result.map(config =>
           switch (config) {
           | Some(config: Config.t) => (
               config.showIntents.conversation,
               config.showIntents.workingMessage,
             )
           | None => (false, false)
           }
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
