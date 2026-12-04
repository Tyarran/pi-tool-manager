type content;

type result = {
  content: array(content),
  isError: bool,
};

type updateCallback;

type context = {cwd: string};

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
  defaultActive: option(bool),
  execute: execute('params),
};

let define =
    (~name, ~label, ~description, ~parameters, ~defaultActive=?, execute) => {
  name,
  label,
  description,
  parameters,
  defaultActive,
  execute,
};

type textContent = {
  [@mel.as "type"]
  kind: string,
  text: string,
};

external fromText: textContent => content = "%identity";

let text = text =>
  fromText({
    kind: "text",
    text,
  });

let success = message => {
  content: [|text(message)|],
  isError: false,
};

let failure = message => {
  content: [|text(message)|],
  isError: true,
};
