type t =
  | Exited(int)
  | Signaled(string)
  | TimedOut(int)
  | Aborted
  | Failed(string);

let ofExit: (~stopReason: option(t), option(int), option(string)) => t;

let isError: t => bool;

let format: (~stdout: string, ~stderr: string, t) => string;
