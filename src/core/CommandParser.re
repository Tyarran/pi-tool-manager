let words = text =>
  String.split_on_char(' ', text)
  |> List.concat_map(String.split_on_char('\t'))
  |> List.filter(word => word != "");

let presetName = (~available, text) =>
  switch (words(text)) {
  | [name] => Ok(name)
  | [] =>
    Error(
      Printf.sprintf(
        "Usage: /tool-preset <name> (available: %s)",
        String.concat(", ", available),
      ),
    )
  | [_, _, ..._] => Error("Usage: /tool-preset <name>")
  };

type historyRequest =
  | Toggle
  | Show(int);

let historyUsage = "Usage: /tool-intents [count], where count is a positive integer";

let isDigit = character => character >= '0' && character <= '9';

let positiveCount = word =>
  String.for_all(isDigit, word)
    ? Option.bind(int_of_string_opt(word), count =>
        count >= 1 ? Some(count) : None
      )
    : None;

let historyRequest = text =>
  switch (words(text)) {
  | [] => Ok(Toggle)
  | [word] =>
    switch (positiveCount(word)) {
    | Some(count) => Ok(Show(count))
    | None => Error(historyUsage)
    }
  | [_, _, ..._] => Error(historyUsage)
  };

let adjustments = text =>
  switch (words(text)) {
  | [] => Error("Usage: /tool +name -name ...")
  | words => Selection.parseModifiers(words)
  };
