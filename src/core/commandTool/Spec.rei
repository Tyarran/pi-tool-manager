type text = {
  enum: option(list(string)),
  pattern: option(string),
  deny: list(string),
};

type kind =
  | String(text)
  | Array(text)
  | Integer
  | Number
  | Boolean;

type requirement =
  | Optional
  | Required
  | RequiredWhen(Names.Map.t(list(string)));

type param = {
  kind,
  description: option(string),
  requirement,
  flag: option(string),
};

type token = Token.t = | Literal(string) | Placeholder(string);

type command =
  | Argv(list(token))
  | Shell(list(token));

type output = {
  maxLines: int,
  maxBytes: int,
};

type environment = {
  inherits: bool,
  allowed: list(string),
};

type t = {
  name: string,
  description: string,
  command,
  parameters: Names.Map.t(param),
  timeout: int,
  cwd: option(string),
  env: Names.Map.t(token),
  environment,
  output,
};

let defaultEnvironment: environment;

let decodeEnvironment:
  (~defaults: environment, string, Js.Dict.t(Js.Json.t)) =>
  result(environment, string);

let placeholder: string => string;

let patternFlags: string;

let decode: (~environment: environment, string) => Decode.t(t);
