type config = {
  file: string,
  arguments: bool,
};

type decision =
  | Allowed
  | Approved
  | Blocked(string);

type call = {
  tool: string,
  toolCallId: string,
  parentToolCallId: option(string),
  intent: option(Intent.t),
  preset: option(string),
  arguments: Js.Json.t,
  decision,
};

type origin =
  | User
  | Extension(string);

type outcome =
  | NotRun
  | Finished({
      durationMs: float,
      isError: bool,
    });

let decode:
  (string, Js.Dict.t(Js.Json.t)) => result(option(config), string);

let callEvent:
  (config, ~timestamp: string, ~sessionId: string, call, outcome) => Js.Json.t;

let selectionEvent:
  (
    ~timestamp: string,
    ~sessionId: string,
    ~origin: origin,
    ~preset: option(string),
    ~adjustments: list(Selection.modifier),
    list(string)
  ) =>
  Js.Json.t;
