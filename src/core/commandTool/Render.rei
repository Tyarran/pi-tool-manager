let argv: (Spec.t, Arguments.t, ~home: string) => list(string);

let env: (Spec.t, Arguments.t, ~home: string) => list((string, string));

let workingDirectory: (Spec.t, ~home: string) => option(string);

type invocation = {
  argv: list(string),
  env: list((string, string)),
  cwd: option(string),
};

let invocation:
  (Spec.t, Arguments.t, ~home: string, ~parent: list((string, string))) =>
  invocation;
