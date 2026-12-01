type permission =
  | Allow
  | Ask
  | Deny;

type fallback =
  | Always(permission)
  | FromAnnotations;

type hints = {
  readOnly: option(bool),
  destructive: option(bool),
  openWorld: option(bool),
};

type t = {
  rules: Names.Map.t(permission),
  presets: Names.Map.t(Names.Map.t(permission)),
  fallback,
};

let empty = {
  rules: Names.Map.empty,
  presets: Names.Map.empty,
  fallback: Always(Allow),
};

let ( let* ) = Result.bind;

let decodePermission = (path, json) => {
  let* text = Decode.string(path, json);
  switch (text) {
  | "allow" => Ok(Allow)
  | "ask" => Ok(Ask)
  | "deny" => Ok(Deny)
  | _ => Decode.fail(path, "must be one of \"allow\", \"ask\", \"deny\"")
  };
};

let decodeFallback = (path, json) => {
  let* text = Decode.string(path, json);
  switch (text) {
  | "allow" => Ok(Always(Allow))
  | "ask" => Ok(Always(Ask))
  | "deny" => Ok(Always(Deny))
  | "annotations" => Ok(FromAnnotations)
  | _ =>
    Decode.fail(
      path,
      "must be one of \"allow\", \"ask\", \"deny\", \"annotations\"",
    )
  };
};

let decodeRules = Decode.dict(_ => decodePermission);

let checkPresets = (path, ~presets, policies) =>
  switch (
    Names.Map.bindings(policies)
    |> List.find_opt(((name, _)) => !List.mem(name, presets))
  ) {
  | Some((name, _)) =>
    Decode.fail(
      path ++ ".presetPolicies",
      Printf.sprintf("names an unknown preset \"%s\"", name),
    )
  | None => Ok()
  };

let decode = (~presets, path, fields) => {
  let* rules =
    Decode.fieldOr(
      decodeRules,
      "policies",
      ~default=Names.Map.empty,
      path,
      fields,
    );
  let* presetRules =
    Decode.fieldOr(
      Decode.dict(_ => decodeRules),
      "presetPolicies",
      ~default=Names.Map.empty,
      path,
      fields,
    );
  let* () = checkPresets(path, ~presets, presetRules);
  let* fallback =
    Decode.fieldOr(
      decodeFallback,
      "defaultPolicy",
      ~default=Always(Allow),
      path,
      fields,
    );
  Ok({
    rules,
    presets: presetRules,
    fallback,
  });
};

let severity = permission =>
  switch (permission) {
  | Allow => 0
  | Ask => 1
  | Deny => 2
  };

let stricter = (a, b) => severity(a) >= severity(b) ? a : b;

let fromHints = hints => {
  let readOnly = Option.value(hints.readOnly, ~default=false);
  let destructive = Option.value(hints.destructive, ~default=true);
  let openWorld = Option.value(hints.openWorld, ~default=true);
  hints.destructive == Some(true) || !readOnly && (destructive || openWorld)
    ? Ask : Allow;
};

let rulesFor = (policy, ~preset) =>
  switch (
    Option.bind(preset, name => Names.Map.find_opt(name, policy.presets))
  ) {
  | Some(rules) =>
    Names.Map.union(
      (_, _, presetRule) => Some(presetRule),
      policy.rules,
      rules,
    )
  | None => policy.rules
  };

let matching = (rules, name) =>
  Names.Map.bindings(rules)
  |> List.filter(((pattern, _)) =>
       Glob.isPattern(pattern) && Glob.matches(pattern, name)
     )
  |> List.fold_left(
       (best, (pattern, permission)) =>
         switch (best) {
         | Some((bestPattern, bestPermission))
             when String.length(bestPattern) > String.length(pattern) =>
           Some((bestPattern, bestPermission))
         | Some((bestPattern, bestPermission))
             when String.length(bestPattern) == String.length(pattern) =>
           Some((bestPattern, stricter(bestPermission, permission)))
         | Some(_)
         | None => Some((pattern, permission))
         },
       None,
     )
  |> Option.map(snd);

let decide = (policy, ~preset, ~hints, name) => {
  let rules = rulesFor(policy, ~preset);
  switch (Names.Map.find_opt(name, rules), matching(rules, name)) {
  | (Some(permission), _)
  | (None, Some(permission)) => permission
  | (None, None) =>
    switch (policy.fallback) {
    | Always(permission) => permission
    | FromAnnotations => fromHints(hints)
    }
  };
};
