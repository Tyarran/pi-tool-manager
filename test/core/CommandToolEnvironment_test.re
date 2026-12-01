open Jest;
open Expect;

let parent = [("PATH", "/bin"), ("HOME", "/home/me"), ("LC_ALL", "C")];

let environment = (~inherits, allowed) => {
  CommandTool.Spec.inherits,
  allowed,
};

describe("CommandTool.Environment.make", () => {
  test("inherits the whole environment by default", () =>
    expect(
      CommandTool.Environment.make(
        CommandTool.Spec.defaultEnvironment,
        ~parent,
        [("A", "1")],
      ),
    )
    |> toEqual(parent @ [("A", "1")])
  );

  test("only keeps the allowed variables", () =>
    expect(
      CommandTool.Environment.make(
        environment(~inherits=false, ["PATH", "LC_*"]),
        ~parent,
        [("A", "1")],
      ),
    )
    |> toEqual([("PATH", "/bin"), ("LC_ALL", "C"), ("A", "1")])
  );
});

describe("CommandTool.Spec environment", () => {
  let decode = (~defaults=CommandTool.Spec.defaultEnvironment, text) =>
    CommandTool.Spec.decode(
      ~environment=defaults,
      "tool",
      "tools.tool",
      Helpers.json(text),
    )
    |> Result.map((spec: CommandTool.Spec.t) => spec.environment);

  testAll(
    "decodes the environment of a tool",
    [
      (
        CommandTool.Spec.defaultEnvironment,
        {|{"description": "d", "command": ["ls"]}|},
        Ok(environment(~inherits=true, [])),
      ),
      (
        CommandTool.Spec.defaultEnvironment,
        {|{"description": "d", "command": ["ls"], "inheritEnv": false, "allowedEnv": ["PATH"]}|},
        Ok(environment(~inherits=false, ["PATH"])),
      ),
      (
        environment(~inherits=false, ["PATH"]),
        {|{"description": "d", "command": ["ls"]}|},
        Ok(environment(~inherits=false, ["PATH"])),
      ),
      (
        environment(~inherits=false, ["PATH"]),
        {|{"description": "d", "command": ["ls"], "allowedEnv": ["HOME"]}|},
        Ok(environment(~inherits=false, ["HOME"])),
      ),
      (
        environment(~inherits=false, ["PATH"]),
        {|{"description": "d", "command": ["ls"], "inheritEnv": true}|},
        Ok(environment(~inherits=true, ["PATH"])),
      ),
      (
        CommandTool.Spec.defaultEnvironment,
        {|{"description": "d", "command": ["ls"], "allowedEnv": ["PATH"]}|},
        Error("tools.tool.allowedEnv only applies when inheritEnv is false"),
      ),
      (
        CommandTool.Spec.defaultEnvironment,
        {|{"description": "d", "command": ["ls"], "inheritEnv": false, "allowedEnv": "PATH"}|},
        Error("tools.tool.allowedEnv must be an array"),
      ),
    ],
    ((defaults, text, expected)) =>
    expect(decode(~defaults, text)) |> toEqual(expected)
  );
});
