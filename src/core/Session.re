type t = {
  preset: option(string),
  adjustments: list(Selection.modifier),
};

let ( let* ) = Result.bind;

let start = (config: Config.t) => {
  preset: config.defaultPreset,
  adjustments: [],
};

let presetOf = (config: Config.t, name) =>
  Names.Map.find_opt(name, config.presets);

let selection = (config: Config.t, session, ~known) => {
  let base =
    switch (Option.bind(session.preset, presetOf(config))) {
    | Some(preset) =>
      Selection.resolve(~known, ~base=config.baseTools, preset)
    | None => Selection.expandAll(~known, config.baseTools)
    };
  Selection.apply(~known, base, session.adjustments);
};

let active = (config, session, ~known) =>
  Names.Set.union(selection(config, session, ~known), Proxy.tools);

let allows = (config, session, ~known, name) =>
  Names.Set.mem(
    name,
    active(config, session, ~known=Names.Set.add(name, known)),
  );

let needsSync = (config, session, ~known, ~active as current) =>
  !
    Names.Set.equal(
      Names.Set.inter(active(config, session, ~known), known),
      current,
    );

let checkKnown = (~known, names) => {
  let unknown = Names.Set.diff(names, known);
  Names.Set.is_empty(unknown)
    ? Ok() : Error("Unknown tools: " ++ Names.join(unknown));
};

let checkPatterns = (~known, names) =>
  switch (
    List.find_opt(
      name =>
        Glob.isPattern(name) && !Names.Set.exists(Glob.matches(name), known),
      names,
    )
  ) {
  | Some(pattern) => Error(Printf.sprintf("No tool matches %s", pattern))
  | None => Ok()
  };

let switchPreset = (config: Config.t, ~known, name) =>
  switch (presetOf(config, name)) {
  | None =>
    Error(
      Printf.sprintf(
        "Unknown preset \"%s\" (available: %s)",
        name,
        String.concat(", ", Config.presetNames(config)),
      ),
    )
  | Some(preset) =>
    let session = {
      preset: Some(name),
      adjustments: [],
    };
    let* () =
      checkKnown(
        ~known,
        Names.Set.union(
          Selection.referencedNames(preset),
          selection(config, session, ~known),
        ),
      );
    Ok(session);
  };

let adjust = (~known, session, modifiers) => {
  let names = List.map(Selection.modifierName, modifiers);
  let* () =
    checkKnown(
      ~known,
      Names.Set.of_list(List.filter(name => !Glob.isPattern(name), names)),
    );
  let* () = checkPatterns(~known, names);
  Ok({
    ...session,
    adjustments: session.adjustments @ modifiers,
  });
};
