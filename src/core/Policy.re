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

let ( let* ) = Result.bind;

let permissionOf = text =>
  switch (text) {
  | "allow" => Some(Allow)
  | "ask" => Some(Ask)
  | "deny" => Some(Deny)
  | _ => None
  };

let decodePermission = (path, json) => {
  let* text = Decode.string(path, json);
  switch (permissionOf(text)) {
  | Some(permission) => Ok(permission)
  | None => Decode.fail(path, "must be one of \"allow\", \"ask\", \"deny\"")
  };
};

let decodeFallback = (path, json) => {
  let* text = Decode.string(path, json);
  switch (text, permissionOf(text)) {
  | (_, Some(permission)) => Ok(Always(permission))
  | ("annotations", None) => Ok(FromAnnotations)
  | (_, None) =>
    Decode.fail(
      path,
      "must be one of \"allow\", \"ask\", \"deny\", \"annotations\"",
    )
  };
};

let decodeRules = Decode.dict(_ => decodePermission);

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
  let* () =
    Decode.checkKnown(
      ~known=presets,
      ~what="preset",
      path ++ ".presetPolicies",
      Names.Set.elements(Names.keys(presetRules)),
    );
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
    presets:
      Names.Map.map(
        presetRules =>
          Names.Map.union(
            (_, _, presetRule) => Some(presetRule),
            rules,
            presetRules,
          ),
        presetRules,
      ),
    fallback,
  });
};

let severity = permission =>
  switch (permission) {
  | Allow => 0
  | Ask => 1
  | Deny => 2
  };

let fromHints = hints => {
  let readOnly = Option.value(hints.readOnly, ~default=false);
  let destructive = Option.value(hints.destructive, ~default=true);
  let openWorld = Option.value(hints.openWorld, ~default=true);
  hints.destructive == Some(true) || !readOnly && (destructive || openWorld)
    ? Ask : Allow;
};

let rulesFor = (policy, ~preset) =>
  Option.bind(preset, name => Names.Map.find_opt(name, policy.presets))
  |> Option.value(~default=policy.rules);

let rank = ((pattern, permission)) => (
  String.length(pattern),
  severity(permission),
);

let better = (best, candidate) =>
  switch (best) {
  | Some(current) when compare(rank(current), rank(candidate)) >= 0 => best
  | Some(_)
  | None => Some(candidate)
  };

let matching = (rules, name) =>
  Names.Map.fold(
    (pattern, permission, best) =>
      Glob.isPattern(pattern) && Glob.matches(pattern, name)
        ? better(best, (pattern, permission)) : best,
    rules,
    None,
  )
  |> Option.map(snd);

let fallback = (policy, ~hints) =>
  switch (policy.fallback) {
  | Always(permission) => permission
  | FromAnnotations => fromHints(hints)
  };

let decide = (policy, ~preset, ~hints, name) => {
  let rules = rulesFor(policy, ~preset);
  switch (Names.Map.find_opt(name, rules)) {
  | Some(permission) => permission
  | None =>
    switch (matching(rules, name)) {
    | Some(permission) => permission
    | None => fallback(policy, ~hints)
    }
  };
};
