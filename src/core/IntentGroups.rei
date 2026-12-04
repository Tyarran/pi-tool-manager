type t;

let empty: t;

let remember: (t, list(string)) => t;

let join: (t, string) => (bool, t);

let close: t => t;

let group: (t, string) => list(string);
