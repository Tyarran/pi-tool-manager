open Jest;
open Expect;

let summary = result =>
  switch (result) {
  | Ok({ BusRequest.source, notify, change }) =>
    let change =
      switch (change) {
      | BusRequest.Preset(name) => "preset " ++ name
      | Adjust(modifiers) =>
        String.concat(" ", List.map(Selection.modifierText, modifiers))
      };
    Printf.sprintf("%s %b %s", source, notify, change);
  | Error({ BusRequest.origin, reason }) =>
    Printf.sprintf(
      "error %s: %s",
      Option.value(origin, ~default="-"),
      reason,
    )
  };

let decode = (kind, text) =>
  summary(BusRequest.decode(kind, Helpers.json(text)));

describe("BusRequest", () => {
  test("names one channel per operation", () =>
    expect(List.map(BusRequest.channel, BusRequest.kinds))
    |> toEqual([
         "tool-manager:switch-preset",
         "tool-manager:add-tools",
         "tool-manager:remove-tools",
       ])
  );

  test("names the ready channel", () =>
    expect(BusRequest.ready) |> toEqual("tool-manager:ready")
  );

  testAll(
    "decodes a request",
    [
      (
        BusRequest.SwitchPreset,
        {|{"source": "tempete", "preset": "read-only"}|},
        "tempete false preset read-only",
      ),
      (
        SwitchPreset,
        {|{"source": "tempete", "preset": "read-only", "notify": true}|},
        "tempete true preset read-only",
      ),
      (
        AddTools,
        {|{"source": "tempete", "tools": ["bash", "mcp__*"]}|},
        "tempete false +bash +mcp__*",
      ),
      (
        RemoveTools,
        {|{"source": "tempete", "tools": ["bash", "mcp__*"], "notify": true}|},
        "tempete true -bash -mcp__*",
      ),
    ],
    ((kind, text, expected)) =>
    expect(decode(kind, text)) |> toEqual(expected)
  );

  testAll(
    "rejects a request without a usable source",
    [
      ({|{"preset": "read-only"}|}, "error -: request.source is required"),
      (
        {|{"source": "", "preset": "read-only"}|},
        "error -: request.source must not be empty",
      ),
      (
        {|{"source": "  ", "preset": "read-only"}|},
        "error -: request.source must not be empty",
      ),
      (
        {|{"source": 3, "preset": "read-only"}|},
        "error -: request.source must be a string",
      ),
      ({|"read-only"|}, "error -: request must be an object"),
    ],
    ((text, expected)) =>
    expect(decode(SwitchPreset, text)) |> toEqual(expected)
  );

  testAll(
    "rejects an invalid request and names its source",
    [
      (
        BusRequest.SwitchPreset,
        {|{"source": "tempete"}|},
        "error tempete: request.preset is required",
      ),
      (
        SwitchPreset,
        {|{"source": "tempete", "preset": ""}|},
        "error tempete: request.preset must not be empty",
      ),
      (
        SwitchPreset,
        {|{"source": "tempete", "preset": 1}|},
        "error tempete: request.preset must be a string",
      ),
      (
        SwitchPreset,
        {|{"source": "tempete", "preset": "x", "notify": "yes"}|},
        "error tempete: request.notify must be a boolean",
      ),
      (
        AddTools,
        {|{"source": "tempete"}|},
        "error tempete: request.tools is required",
      ),
      (
        AddTools,
        {|{"source": "tempete", "tools": []}|},
        "error tempete: request.tools must not be empty",
      ),
      (
        AddTools,
        {|{"source": "tempete", "tools": "bash"}|},
        "error tempete: request.tools must be an array",
      ),
      (
        AddTools,
        {|{"source": "tempete", "tools": [1]}|},
        "error tempete: request.tools[0] must be a string",
      ),
      (
        AddTools,
        {|{"source": "tempete", "tools": ["+bash"]}|},
        "error tempete: request.tools must list plain tool names, got \"+bash\"",
      ),
      (
        RemoveTools,
        {|{"source": "tempete", "tools": ["-bash"]}|},
        "error tempete: request.tools must list plain tool names, got \"-bash\"",
      ),
      (
        RemoveTools,
        {|{"source": "tempete", "tools": [""]}|},
        "error tempete: request.tools contains an empty tool name",
      ),
    ],
    ((kind, text, expected)) =>
    expect(decode(kind, text)) |> toEqual(expected)
  );
});
