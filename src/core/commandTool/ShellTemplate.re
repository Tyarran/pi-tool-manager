type context =
  | Unquoted
  | SingleQuoted
  | DoubleQuoted
  | Backquoted
  | Comment;

type step =
  | Next(context)
  | SkipEscaped
  | AfterHereDocument;

let endsWord = char =>
  switch (char) {
  | ' '
  | '\t'
  | '\n'
  | '|'
  | ';'
  | '&'
  | '('
  | ')'
  | '<'
  | '>' => true
  | _ => false
  };

let startsWord = char => char == '=' || endsWord(char);

let charAt = (text, index) =>
  index >= 0 && index < String.length(text) ? Some(text.[index]) : None;

let separatedBefore = (~accept, text, index) =>
  Option.fold(~none=true, ~some=accept, charAt(text, index - 1));

let separatedAfter = (text, index) =>
  Option.fold(~none=true, ~some=endsWord, charAt(text, index));

let opensHereDocument = (text, index) =>
  charAt(text, index + 1) == Some('<')
  && charAt(text, index + 2) != Some('<')
  && charAt(text, index - 1) != Some('<');

let unquotedStep = (text, index) =>
  switch (text.[index]) {
  | '\\' => SkipEscaped
  | '\'' => Next(SingleQuoted)
  | '"' => Next(DoubleQuoted)
  | '`' => Next(Backquoted)
  | '#' when separatedBefore(~accept=endsWord, text, index) => Next(Comment)
  | '<' when opensHereDocument(text, index) => AfterHereDocument
  | _ => Next(Unquoted)
  };

let step = (text, index, context) =>
  switch (context) {
  | Unquoted => unquotedStep(text, index)
  | SingleQuoted =>
    text.[index] == '\'' ? Next(Unquoted) : Next(SingleQuoted)
  | DoubleQuoted =>
    switch (text.[index]) {
    | '\\' => SkipEscaped
    | '"' => Next(Unquoted)
    | _ => Next(DoubleQuoted)
    }
  | Backquoted =>
    switch (text.[index]) {
    | '\\' => SkipEscaped
    | '`' => Next(Unquoted)
    | _ => Next(Backquoted)
    }
  | Comment => text.[index] == '\n' ? Next(Unquoted) : Next(Comment)
  };

let placeholderAt = (text, index, ~declared) =>
  if (text.[index] == '{') {
    switch (String.index_from_opt(text, index, '}')) {
    | Some(close) =>
      let name = String.sub(text, index + 1, close - index - 1);
      Names.Set.mem(name, declared) ? Some(name) : None;
    | None => None
    };
  } else {
    None;
  };

let misplaced = (text, ~index, ~close, ~context, ~afterHereDocument) =>
  switch (context) {
  | SingleQuoted
  | DoubleQuoted =>
    Some("must not be quoted: values are quoted automatically")
  | Backquoted => Some("must not be inside backquotes")
  | Comment => Some("must not be inside a comment")
  | Unquoted when afterHereDocument => Some("must not follow a here-document")
  | Unquoted
      when
        !(
          separatedBefore(~accept=startsWord, text, index)
          && separatedAfter(text, close)
        ) =>
    Some("must be a separate shell word")
  | Unquoted => None
  };

let tokenize = (path, text, ~declared) => {
  let length = String.length(text);
  let literal = (start, stop, tokens) =>
    stop > start
      ? [Token.Literal(String.sub(text, start, stop - start)), ...tokens]
      : tokens;
  let rec scan = (index, start, context, afterHereDocument, tokens) =>
    if (index >= length) {
      Ok(List.rev(literal(start, length, tokens)));
    } else {
      switch (placeholderAt(text, index, ~declared)) {
      | Some(name) =>
        let close = index + String.length(name) + 2;
        switch (misplaced(text, ~index, ~close, ~context, ~afterHereDocument)) {
        | Some(reason) =>
          Decode.fail(
            path,
            Printf.sprintf(
              "placeholder %s %s",
              Token.placeholder(name),
              reason,
            ),
          )
        | None =>
          scan(
            close,
            close,
            Unquoted,
            false,
            [Token.Placeholder(name), ...literal(start, index, tokens)],
          )
        };
      | None =>
        switch (step(text, index, context)) {
        | Next(next) =>
          scan(index + 1, start, next, afterHereDocument, tokens)
        | SkipEscaped =>
          scan(index + 2, start, context, afterHereDocument, tokens)
        | AfterHereDocument => scan(index + 2, start, Unquoted, true, tokens)
        }
      };
    };
  scan(0, 0, Unquoted, false, []);
};
