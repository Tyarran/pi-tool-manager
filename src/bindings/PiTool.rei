type content;

type result = {
  content: array(content),
  isError: bool,
};

type updateCallback;

type context = {cwd: string};

type exposure;

type execute('params) =
  (
    string,
    'params,
    Js.Nullable.t(Node.abortSignal),
    Js.Nullable.t(updateCallback),
    context
  ) =>
  Js.Promise.t(result);

type definition('params) = {
  name: string,
  label: string,
  description: string,
  parameters: Js.Json.t,
  exposure: option(exposure),
  defaultActive: option(bool),
  execute: execute('params),
};

let define:
  (
    ~name: string,
    ~label: string,
    ~description: string,
    ~parameters: Js.Json.t,
    ~exposure: exposure=?,
    ~defaultActive: bool=?,
    execute('params)
  ) =>
  definition('params);

let text: string => content;

let success: string => result;

let failure: string => result;

let modelOnly: exposure;
