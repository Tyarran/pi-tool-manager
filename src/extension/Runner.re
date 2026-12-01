type command = {
  argv: list(string),
  env: list((string, string)),
  cwd: string,
  timeout: int,
  output: CommandTool.Spec.output,
};

let defaultKillGraceMs = 5000;

type log =
  | NotStarted
  | Saving(Logs.file)
  | Unsaved;

type capture = {
  stream: string,
  limits: CommandTool.Spec.output,
  mutable buffer: CommandTool.Output.buffer,
  mutable log,
};

let capture = (limits: CommandTool.Spec.output, stream) => {
  stream,
  limits,
  buffer: CommandTool.Output.buffer(~maxBytes=limits.maxBytes),
  log: NotStarted,
};

let startLog = (capture, text) =>
  switch (Logs.create(~stream=capture.stream, text)) {
  | Some(file) => Saving(file)
  | None => Unsaved
  };

let record = (capture, chunk) => {
  let previous = capture.buffer;
  capture.buffer = CommandTool.Output.append(previous, chunk);
  switch (capture.log) {
  | Saving(file) => Logs.append(file, chunk)
  | NotStarted when CommandTool.Output.overflowed(capture.buffer) =>
    capture.log =
      startLog(capture, CommandTool.Output.window(previous) ++ chunk)
  | NotStarted
  | Unsaved => ()
  };
};

let display = capture => {
  let output =
    CommandTool.Output.tailOf(
      ~maxLines=capture.limits.maxLines,
      ~maxBytes=capture.limits.maxBytes,
      capture.buffer,
    );
  if (output.truncated) {
    let log =
      switch (capture.log) {
      | NotStarted =>
        startLog(capture, CommandTool.Output.window(capture.buffer))
      | Saving(_)
      | Unsaved => capture.log
      };
    switch (log) {
    | Saving(file) =>
      Logs.close(file);
      CommandTool.Output.withNotice(output, ~file=Some(file.path));
    | NotStarted
    | Unsaved => CommandTool.Output.withNotice(output, ~file=None)
    };
  } else {
    output.text;
  };
};

let resultOf = (~stdout, ~stderr, outcome) => {
  PiTool.content: [|
    PiTool.text(
      CommandTool.Outcome.format(
        ~stdout=display(stdout),
        ~stderr=display(stderr),
        outcome,
      ),
    ),
  |],
  isError: CommandTool.Outcome.isError(outcome),
};

let environment = env => {
  let merged = Node.environment();
  List.iter(((name, value)) => Js.Dict.set(merged, name, value), env);
  merged;
};

let collect = (stream, capture) => {
  Node.setEncoding(stream, "utf8");
  Node.onData(stream, record(capture));
};

let killGroup = (child, signalName) =>
  switch (Node.pid(child)) {
  | Some(pid) =>
    try(Node.kill(- pid, signalName)) {
    | _ => ()
    }
  | None => ()
  };

let exitOutcome = (~stopReason, code, signalName): CommandTool.Outcome.t =>
  switch (stopReason, Js.Null.toOption(code), Js.Null.toOption(signalName)) {
  | (Some(reason), _, _) => reason
  | (None, Some(code), _) => Exited(code)
  | (None, None, Some(signalName)) => Signaled(signalName)
  | (None, None, None) => Exited(-1)
  };

let supervise = (command, ~program, ~args, ~signal, ~killGraceMs, ~resolve) => {
  let child =
    Node.spawn(
      program,
      Array.of_list(args),
      {
        cwd: command.cwd,
        detached: true,
        stdio: [|"ignore", "pipe", "pipe"|],
        env: environment(command.env),
      },
    );
  let stdout = capture(command.output, "stdout");
  let stderr = capture(command.output, "stderr");
  collect(Node.stdout(child), stdout);
  collect(Node.stderr(child), stderr);
  let finished = ref(false);
  let stopReason = ref(None);
  let listeners = Node.abortController();
  let stop = (reason: CommandTool.Outcome.t) =>
    if (! finished^ && Option.is_none(stopReason^)) {
      stopReason := Some(reason);
      killGroup(child, "SIGTERM");
      ignore(
        Js.Global.setTimeout(
          ~f=() => killGroup(child, "SIGKILL"),
          killGraceMs,
        ),
      );
    };
  let timeout =
    Js.Global.setTimeout(
      ~f=() => stop(TimedOut(command.timeout)),
      command.timeout * 1000,
    );
  let finish = outcome =>
    if (! finished^) {
      finished := true;
      Js.Global.clearTimeout(timeout);
      Node.abort(listeners);
      resolve(resultOf(~stdout, ~stderr, outcome));
    };
  Node.onError(child, error =>
    finish(
      Failed(Option.value(Js.Exn.message(error), ~default="unknown error")),
    )
  );
  Node.onClose(child, (code, signalName) =>
    finish(exitOutcome(~stopReason=stopReason^, code, signalName))
  );
  switch (Js.Nullable.toOption(signal)) {
  | Some(signal) when Node.aborted(signal) => stop(Aborted)
  | Some(signal) =>
    Node.onAbort(
      signal,
      () => stop(Aborted),
      { signal: Node.controllerSignal(listeners) },
    )
  | None => ()
  };
};

let run = (~killGraceMs=defaultKillGraceMs, command, ~signal) =>
  switch (command.argv) {
  | [] =>
    Js.Promise.resolve(
      resultOf(
        ~stdout=capture(command.output, "stdout"),
        ~stderr=capture(command.output, "stderr"),
        Failed("empty command"),
      ),
    )
  | [program, ...args] =>
    Js.Promise.make((~resolve, ~reject as _) =>
      supervise(
        command, ~program, ~args, ~signal, ~killGraceMs, ~resolve=result =>
        resolve(. result)
      )
    )
  };
