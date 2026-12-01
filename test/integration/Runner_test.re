module CommandRunner = Runner;

open Jest;
open Expect;

[@mel.module "node:events"]
external getEventListeners: (Node.abortSignal, string) => array(Js.Json.t) =
  "getEventListeners";

[@mel.module "node:fs"]
external readFile: (string, [@mel.as "utf8"] _) => string = "readFileSync";

type stats = {mode: int};

[@mel.module "node:fs"] external statOf: string => stats = "statSync";

[@mel.scope "process"] external signalProcess: (int, int) => unit = "kill";

let command = (~timeout=10, ~maxLines=2000, ~maxBytes=51200, argv) => {
  CommandRunner.argv,
  env: [],
  cwd: FakePi.projectDirectory,
  timeout,
  output: {
    maxLines,
    maxBytes,
  },
};

let run = (~killGraceMs=?, ~signal=Js.Nullable.null, command) =>
  CommandRunner.run(~killGraceMs?, command, ~signal)
  |> Js.Promise.then_(result => Js.Promise.resolve(FakePi.text(result)));

let capture = (pattern, text) =>
  switch (Js.Re.exec(~str=text, Js.Re.fromString(pattern))) {
  | Some(found) =>
    Js.Re.captures(found)[1]
    |> Js.Nullable.toOption
    |> Option.value(~default="")
  | None => ""
  };

let sleep = milliseconds =>
  Js.Promise.make((~resolve, ~reject as _) =>
    ignore(
      Js.Global.setTimeout(~f=() => resolve(. milliseconds), milliseconds),
    )
  );

let alive = pid =>
  switch (signalProcess(pid, 0)) {
  | () => true
  | exception _ => false
  };

let pollInterval = 50;

let rec waitUntilDead = (pid, ~remainingMs) =>
  if (!alive(pid) || remainingMs <= 0) {
    Js.Promise.resolve(alive(pid));
  } else {
    sleep(pollInterval)
    |> Js.Promise.then_(_ =>
         waitUntilDead(pid, ~remainingMs=remainingMs - pollInterval)
       );
  };

describe("Runner", () => {
  afterAll(() =>
    Option.iter(
      directory =>
        Node.remove(
          directory,
          {
            recursive: true,
            force: true,
          },
        ),
      State.logDirectory(),
    )
  );

  testPromise("keeps the tail of a large output and saves it privately", () =>
    run(command(~maxLines=2, ~maxBytes=1000, ["seq", "1", "200000"]))
    |> Js.Promise.then_(text => {
         let file = capture("saved to: (\\S+)\\]", text);
         let saved = readFile(file);
         Js.Promise.resolve(
           expect((
             Js.String.includes(~search="last 2 of 200001 lines", text),
             Js.String.slice(~start=-14, saved),
             Js.String.length(saved),
             statOf(file).mode land 0o777,
           ))
           |> toEqual((true, "199999\n200000\n", 1288895, 0o600)),
         );
       })
  );

  testPromise("saves a short output truncated by its number of lines", () =>
    run(command(~maxLines=1, ["printf", "a\\nb\\nc"]))
    |> Js.Promise.then_(text =>
         Js.Promise.resolve(
           expect(readFile(capture("saved to: (\\S+)\\]", text)))
           |> toEqual("a\nb\nc"),
         )
       )
  );

  testPromise("removes its abort listener once the command ends", () => {
    let controller = Node.abortController();
    let signal = Node.controllerSignal(controller);
    run(~signal=Js.Nullable.return(signal), command(["true"]))
    |> Js.Promise.then_(_ =>
         Js.Promise.resolve(
           expect(Array.length(getEventListeners(signal, "abort")))
           |> toEqual(0),
         )
       );
  });

  testPromise("kills the process group after the main process exits", () =>
    run(
      ~killGraceMs=200,
      command(
        ~timeout=1,
        [
          "/bin/sh",
          "-c",
          "(trap '' TERM; exec sleep 30) >/dev/null 2>&1 & echo $!; wait",
        ],
      ),
    )
    |> Js.Promise.then_(text => {
         let pid = int_of_string(capture("stdout:\\n(\\d+)", text));
         waitUntilDead(pid, ~remainingMs=600)
         |> Js.Promise.then_(stillAlive =>
              Js.Promise.resolve(expect(stillAlive) |> toEqual(false))
            );
       })
  );
});
