type content;

type result = {
  content: array(content),
  isError: bool,
};

type outcome = {
  result,
  isError: bool,
  durationMs: option(float),
};

type updateCallback;

type executeOptions = {
  signal: Js.Nullable.t(Node.abortSignal),
  onUpdate: Js.Nullable.t(updateCallback),
};

type context = {cwd: string};

type exposure = string;

type reach;

type loadout;

type declared = {
  name: string,
  description: string,
};

type loadoutChanges = {
  descriptions: Js.Dict.t(string),
  hiddenDeclarations: array(string),
};

type renderContext;

type renderOptions;

type renderedResult;

type rendererState;

type renderCall = (Js.Json.t, PiTui.theme, renderContext) => PiTui.component;

type renderResult =
  (renderedResult, renderOptions, PiTui.theme, renderContext) =>
  PiTui.component;

type renderers = {
  renderCall: option(renderCall),
  renderResult: option(renderResult),
};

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
  promptSnippet: option(string),
  promptGuidelines: option(array(string)),
  parameters: Js.Json.t,
  exposure: option(exposure),
  defaultActive: option(bool),
  reachesTools: option(Js.Dict.t(Js.Json.t) => reach),
  prepareLoadout: option(loadout => loadoutChanges),
  renderCall: option(renderCall),
  renderResult: option(renderResult),
  execute: execute('params),
};

let define =
    (
      ~name,
      ~label,
      ~description,
      ~promptSnippet=?,
      ~promptGuidelines=?,
      ~parameters,
      ~exposure=?,
      ~defaultActive=?,
      ~reachesTools=?,
      ~prepareLoadout=?,
      ~renderCall=?,
      ~renderResult=?,
      execute,
    ) => {
  name,
  label,
  description,
  promptSnippet,
  promptGuidelines,
  parameters,
  exposure,
  defaultActive,
  reachesTools,
  prepareLoadout,
  renderCall,
  renderResult,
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

[@mel.scope "Object"]
external assign: ([@mel.as {json|{}|json}] _, result, result) => result =
  "assign";

let withContent = (result, ~content, ~isError) =>
  assign(
    result,
    {
      content,
      isError,
    },
  );

[@mel.send]
external executeTool:
  (context, string, Js.Json.t, executeOptions) => Js.Promise.t(outcome) =
  "executeTool";

let modelOnly = "model-only";

external reachOf: 'a => reach = "%identity";

let allTools = reachOf("all");

let someTools = names => reachOf(names);

[@mel.get] external declared: loadout => array(declared) = "declared";

[@mel.get] external callable: loadout => array(declared) = "callable";

[@mel.send]
external promptGuidelines: (loadout, string) => array(string) =
  "getPromptGuidelines";

[@mel.get] external renderArguments: renderContext => Js.Json.t = "args";

[@mel.get] external renderCwd: renderContext => string = "cwd";

[@mel.get]
external rendererStates: renderContext => Js.Dict.t('state) = "state";

external toRendererState: Js.t({.}) => rendererState = "%identity";

let emptyRendererState = () => toRendererState(Js.Obj.empty());

type renderOverrides = {
  args: Js.Json.t,
  state: rendererState,
  lastComponent: option(PiTui.component),
};

[@mel.scope "Object"]
external assignContext:
  ([@mel.as {json|{}|json}] _, renderContext, renderOverrides) => renderContext =
  "assign";

let withRenderState = (context, ~args, ~state, ~lastComponent) =>
  assignContext(
    context,
    {
      args,
      state,
      lastComponent,
    },
  );

[@mel.module "@earendil-works/pi-coding-agent"]
external readDefinition: string => renderers = "createReadToolDefinition";

[@mel.module "@earendil-works/pi-coding-agent"]
external bashDefinition: string => renderers = "createBashToolDefinition";

[@mel.module "@earendil-works/pi-coding-agent"]
external powershellDefinition: string => renderers =
  "createPowerShellToolDefinition";

[@mel.module "@earendil-works/pi-coding-agent"]
external editDefinition: string => renderers = "createEditToolDefinition";

[@mel.module "@earendil-works/pi-coding-agent"]
external writeDefinition: string => renderers = "createWriteToolDefinition";

[@mel.module "@earendil-works/pi-coding-agent"]
external grepDefinition: string => renderers = "createGrepToolDefinition";

[@mel.module "@earendil-works/pi-coding-agent"]
external findDefinition: string => renderers = "createFindToolDefinition";

[@mel.module "@earendil-works/pi-coding-agent"]
external lsDefinition: string => renderers = "createLsToolDefinition";

let builtInRenderers = (name, ~cwd) =>
  switch (name) {
  | "read" => Some(readDefinition(cwd))
  | "bash" => Some(bashDefinition(cwd))
  | "powershell" => Some(powershellDefinition(cwd))
  | "edit" => Some(editDefinition(cwd))
  | "write" => Some(writeDefinition(cwd))
  | "grep" => Some(grepDefinition(cwd))
  | "find" => Some(findDefinition(cwd))
  | "ls" => Some(lsDefinition(cwd))
  | _ => None
  };
