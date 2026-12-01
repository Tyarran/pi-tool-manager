type childProcess;

type stream;

type abortSignal;

type spawnOptions = {
  cwd: string,
  detached: bool,
  stdio: array(string),
  env: Js.Dict.t(string),
};

let spawn: (string, array(string), spawnOptions) => childProcess;

let pid: childProcess => option(int);

let stdout: childProcess => stream;

let stderr: childProcess => stream;

let setEncoding: (stream, string) => unit;

let onData: (stream, string => unit) => unit;

let onClose:
  (childProcess, (Js.Null.t(int), Js.Null.t(string)) => unit) => unit;

let onError: (childProcess, Js.Exn.t => unit) => unit;

let kill: (int, string) => unit;

let environment: unit => list((string, string));

let aborted: abortSignal => bool;

type listenerOptions = {signal: abortSignal};

let onAbort: (abortSignal, unit => unit, listenerOptions) => unit;

type abortController;

let abortController: unit => abortController;

let controllerSignal: abortController => abortSignal;

let abort: abortController => unit;

type fileDescriptor;

let mkdtemp: string => string;

let openFile: (string, int) => fileDescriptor;

let writeText: (fileDescriptor, string) => unit;

let closeFile: fileDescriptor => unit;

let appendFile: (string, string) => unit;

let readDirectory: string => array(string);

type stats = {mtimeMs: float};

let stat: string => stats;

type removeOptions = {
  recursive: bool,
  force: bool,
};

let remove: (string, removeOptions) => unit;

let resolvePath: (string, string) => string;

let joinPath: (string, string) => string;

let tmpdir: unit => string;

let homedir: unit => string;

let randomUUID: unit => string;
