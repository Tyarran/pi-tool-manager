type problem =
  | Missing
  | Blank
  | NotAString
  | OtherTool(string)
  | Reused;

type verdict =
  | Intent(Intent.t)
  | NoIntent
  | Rejected(problem);

type t;

let empty: (~sessionId: string) => t;

let sessionId: t => string;

let toolCallIds: t => list(string);

let declare: (t, ~toolCallId: string, ~tool: string, Intent.declaration) => t;

let claim:
  (
    t,
    ~toolCallId: string,
    ~tool: string,
    ~parentToolCallId: option(string),
    ~required: bool
  ) =>
  (verdict, t);

let intentOf: verdict => option(Intent.t);

let finish: (t, string) => t;

let clear: t => t;
