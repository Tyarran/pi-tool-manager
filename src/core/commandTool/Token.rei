type t =
  | Literal(string)
  | Placeholder(string);

let placeholder: string => string;

let parse: string => option(t);

let placeholderName: t => option(string);
