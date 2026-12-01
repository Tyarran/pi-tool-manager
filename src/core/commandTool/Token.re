type t =
  | Literal(string)
  | Placeholder(string);

let placeholder = name => "{" ++ name ++ "}";

let hasBrace = text =>
  String.contains(text, '{') || String.contains(text, '}');

let wrappedName = text => {
  let length = String.length(text);
  length > 2 && text.[0] == '{' && text.[length - 1] == '}'
    ? Some(String.sub(text, 1, length - 2)) : None;
};

let parse = text =>
  switch (wrappedName(text)) {
  | Some(name) when !hasBrace(name) => Some(Placeholder(name))
  | Some(_)
  | None => hasBrace(text) ? None : Some(Literal(text))
  };

let placeholderName = token =>
  switch (token) {
  | Placeholder(name) => Some(name)
  | Literal(_) => None
  };
