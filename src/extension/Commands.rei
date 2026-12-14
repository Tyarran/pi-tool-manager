type origin =
  | User
  | Extension({
      source: string,
      notify: bool,
    });

let reportUnavailable: (Pi.context, State.t) => unit;

let switchTo: (Pi.api, Pi.context, origin, string) => unit;

let adjustWith:
  (Pi.api, Pi.context, origin, list(Selection.modifier)) => unit;

let register: Pi.api => unit;
