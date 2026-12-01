let execute =
    (spec: CommandTool.Spec.t, args, signal, context: PiTool.context) =>
  switch (CommandTool.Arguments.decode(spec, args)) {
  | Error(message) => Js.Promise.resolve(PiTool.failure(message))
  | Ok(values) =>
    let invocation =
      CommandTool.Render.invocation(
        spec,
        values,
        ~home=Node.homedir(),
        ~parent=Node.environment(),
      );
    Runner.run(
      {
        argv: invocation.argv,
        env: invocation.env,
        cwd:
          switch (invocation.cwd) {
          | Some(directory) => Node.resolvePath(context.cwd, directory)
          | None => context.cwd
          },
        timeout: spec.timeout,
        output: spec.output,
      },
      ~signal,
    );
  };

let register = (pi, spec: CommandTool.Spec.t) =>
  Pi.registerTool(
    pi,
    PiTool.define(
      ~name=spec.name,
      ~label=spec.name,
      ~description=spec.description,
      ~parameters=CommandTool.Schema.make(spec),
      ~defaultActive=false,
      (_id, args, signal, _onUpdate, context) =>
      execute(spec, args, signal, context)
    ),
  );
