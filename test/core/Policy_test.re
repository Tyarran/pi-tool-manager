open Jest;
open Expect;

let policy = text =>
  switch (
    Policy.decode(
      ~presets=["review"],
      "pi-tool-manager",
      Helpers.fields(text),
    )
  ) {
  | Ok(policy) => policy
  | Error(message) => failwith(message)
  };

let noHints = {
  Policy.readOnly: None,
  destructive: None,
  openWorld: None,
};

let decide = (~preset=?, ~hints=noHints, text, name) =>
  Policy.decide(policy(text), ~preset, ~hints, name);

describe("Policy.decide", () => {
  let rules = {|{
    "policies": {
      "bash": "deny",
      "mcp__*": "ask",
      "mcp__docs__*": "allow",
      "mcp__docs__delete_*": "deny",
      "a*": "allow",
      "*z": "ask"
    },
    "presetPolicies": {"review": {"edit": "deny", "bash": "ask"}}
  }|};

  testAll(
    "picks the exact name, then the most specific pattern",
    [
      ("read", Policy.Allow),
      ("bash", Policy.Deny),
      ("mcp__jira__search", Policy.Ask),
      ("mcp__docs__search", Policy.Allow),
      ("mcp__docs__delete_page", Policy.Deny),
      ("abz", Policy.Ask),
    ],
    ((name, expected)) =>
    expect(decide(rules, name)) |> toEqual(expected)
  );

  testAll(
    "applies the policies of the active preset on top",
    [("edit", Policy.Deny), ("bash", Policy.Ask), ("read", Policy.Allow)],
    ((name, expected)) =>
    expect(decide(~preset="review", rules, name)) |> toEqual(expected)
  );

  testAll(
    "falls back to the default policy",
    [
      ({|{"defaultPolicy": "ask"}|}, noHints, Policy.Ask),
      ({|{"defaultPolicy": "annotations"}|}, noHints, Policy.Ask),
      (
        {|{"defaultPolicy": "annotations"}|},
        {
          ...noHints,
          readOnly: Some(true),
        },
        Policy.Allow,
      ),
      (
        {|{"defaultPolicy": "annotations"}|},
        {
          readOnly: Some(false),
          destructive: Some(false),
          openWorld: Some(false),
        },
        Policy.Allow,
      ),
      (
        {|{"defaultPolicy": "annotations"}|},
        {
          ...noHints,
          readOnly: Some(true),
          destructive: Some(true),
        },
        Policy.Ask,
      ),
    ],
    ((text, hints, expected)) =>
    expect(decide(~hints, text, "tool")) |> toEqual(expected)
  );
});

describe("Policy.decode", () =>
  testAll(
    "reports invalid policies",
    [
      (
        {|{"policies": {"bash": "never"}}|},
        "pi-tool-manager.policies.bash must be one of \"allow\", \"ask\", \"deny\"",
      ),
      (
        {|{"presetPolicies": {"code": {"bash": "deny"}}}|},
        "pi-tool-manager.presetPolicies names an unknown preset \"code\"",
      ),
      (
        {|{"defaultPolicy": "maybe"}|},
        "pi-tool-manager.defaultPolicy must be one of \"allow\", \"ask\", \"deny\", \"annotations\"",
      ),
    ],
    ((text, expected)) =>
    expect(
      Policy.decode(
        ~presets=["review"],
        "pi-tool-manager",
        Helpers.fields(text),
      )
      |> Helpers.message,
    )
    |> toEqual(expected)
  )
);
