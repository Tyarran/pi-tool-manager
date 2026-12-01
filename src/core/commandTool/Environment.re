let inherited = (environment: Spec.environment, parent) =>
  environment.inherits
    ? parent
    : List.filter(
        ((name, _)) => Glob.matchesAny(environment.allowed, name),
        parent,
      );

let make = (environment, ~parent, overrides) =>
  inherited(environment, parent) @ overrides;
