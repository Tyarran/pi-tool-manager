type t =
  | Literal(string)
  | Placeholder(string);

let placeholder: string => string;

let placeholderName: t => option(string);
