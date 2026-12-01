type t =
  | Literal(string)
  | Placeholder(string);

let placeholder = name => "{" ++ name ++ "}";

let placeholderName = token =>
  switch (token) {
  | Placeholder(name) => Some(name)
  | Literal(_) => None
  };
