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

let allows = (config: Config.t, session, name) => {
  let base =
    switch (Option.bind(session.preset, presetOf(config))) {
    | Some(preset) => Selection.selects(~base=config.baseTools, preset, name)
    | None => Selection.covers(config.baseTools, name)
    };
  Names.Set.mem(name, Proxy.tools)
  || Selection.includes(~base, session.adjustments, name);
};

let needsSync = (config, session, ~known, ~active as current) =>
  !
    Names.Set.equal(
      Names.Set.inter(active(config, session, ~known), known),
      current,
    );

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
      Selection.checkKnown(
        ~known,
        Names.Set.union(
          Selection.referencedNames(preset),
          selection(config, session, ~known),
        ),
      );
    Ok(session);
  };

let adjust = (~known, session, modifiers) => {
  let* () = Selection.checkModifiers(~known, modifiers);
  Ok({
    ...session,
    adjustments: session.adjustments @ modifiers,
  });
};
