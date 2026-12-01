type text = {
  enum: option(list(string)),
  pattern: option(string),
  deny: list(string),
};

type kind =
  | String(text)
  | Array(text)
  | Integer
  | Number
  | Boolean;

type requirement =
  | Optional
  | Required
  | RequiredWhen(Names.Map.t(list(string)));

type param = {
  kind,
  description: option(string),
  requirement,
  flag: option(string),
};

type token =
  | Literal(string)
  | Placeholder(string);

type command =
  | Argv(list(token))
  | Shell(list(token));

type output = {
  maxLines: int,
  maxBytes: int,
};

type environment = {
  inherits: bool,
  allowed: list(string),
};

type t = {
  name: string,
  description: string,
  command,
  parameters: Names.Map.t(param),
  timeout: int,
  cwd: option(string),
  env: Names.Map.t(token),
  environment,
  output,
};

let defaultTimeout = 120;

let defaultEnvironment = {
  inherits: true,
  allowed: [],
};

let defaultOutput = {
  maxLines: 2000,
  maxBytes: 51200,
};

let ( let* ) = Result.bind;

let placeholder = name => "{" ++ name ++ "}";

let strings = Decode.list(Decode.string);

let patternFlags = "u";

let regexError = error =>
  Option.bind(Js.Exn.asJsExn(error), Js.Exn.message)
  |> Option.value(~default="unknown error");

let decodePattern = (path, json) => {
  let* pattern = Decode.string(path, json);
  switch (Js.Re.fromStringWithFlags(pattern, ~flags=patternFlags)) {
  | _ => Ok(pattern)
  | exception error =>
    Decode.fail(
      path,
      "must be a valid regular expression: " ++ regexError(error),
    )
  };
};

let decodeText = (path, fields) => {
  let* enum = Decode.optionalField(strings, "enum", path, fields);
  let* pattern = Decode.optionalField(decodePattern, "pattern", path, fields);
  let* deny = Decode.fieldOr(strings, "deny", ~default=[], path, fields);
  switch (enum) {
  | Some([]) => Decode.fail(path ++ ".enum", "must not be empty")
  | Some([_, ..._])
  | None =>
    Ok({
      enum,
      pattern,
      deny,
    })
  };
};

let textConstraints = ["enum", "pattern", "deny"];

let withoutTextConstraints = (kind, path, fields) =>
  switch (
    List.find_opt(
      key => Option.is_some(Js.Dict.get(fields, key)),
      textConstraints,
    )
  ) {
  | Some(key) =>
    Decode.fail(
      path ++ "." ++ key,
      "only applies to string and array parameters",
    )
  | None => Ok(kind)
  };

let decodeKind = (path, fields) => {
  let* name = Decode.field(Decode.string, "type", path, fields);
  switch (name) {
  | "string" => decodeText(path, fields) |> Result.map(text => String(text))
  | "array" => decodeText(path, fields) |> Result.map(text => Array(text))
  | "integer" => withoutTextConstraints(Integer, path, fields)
  | "number" => withoutTextConstraints(Number, path, fields)
  | "boolean" => withoutTextConstraints(Boolean, path, fields)
  | _ =>
    Decode.fail(
      path ++ ".type",
      "must be one of \"string\", \"integer\", \"number\", \"boolean\", \"array\"",
    )
  };
};

let decodeRequirement = (path, fields) => {
  let* required =
    Decode.fieldOr(Decode.bool, "required", ~default=false, path, fields);
  let* conditions =
    Decode.optionalField(
      Decode.dict(_ => strings),
      "requiredWhen",
      path,
      fields,
    );
  switch (required, conditions) {
  | (true, Some(_)) =>
    Decode.fail(path, "cannot combine required and requiredWhen")
  | (true, None) => Ok(Required)
  | (false, Some(conditions)) => Ok(RequiredWhen(conditions))
  | (false, None) => Ok(Optional)
  };
};

let decodeParam = (_name, path, json) => {
  let* fields = Decode.object_(path, json);
  let* kind = decodeKind(path, fields);
  let* description =
    Decode.optionalField(Decode.string, "description", path, fields);
  let* requirement = decodeRequirement(path, fields);
  let* flag = Decode.optionalField(Decode.string, "flag", path, fields);
  Ok({
    kind,
    description,
    requirement,
    flag,
  });
};

let hasBrace = text =>
  String.contains(text, '{') || String.contains(text, '}');

let placeholderName = text => {
  let length = String.length(text);
  length > 2 && text.[0] == '{' && text.[length - 1] == '}'
    ? Some(String.sub(text, 1, length - 2)) : None;
};

let decodeToken = (path, json) => {
  let* text = Decode.string(path, json);
  switch (placeholderName(text)) {
  | Some(name) when !hasBrace(name) => Ok(Placeholder(name))
  | Some(_)
  | None =>
    hasBrace(text)
      ? Decode.fail(
          path,
          "placeholders must be standalone tokens such as \"{name}\"",
        )
      : Ok(Literal(text))
  };
};

let decodeArgv = (path, json) =>
  switch (Js.Json.classify(json)) {
  | JSONString(_) =>
    Decode.fail(
      path,
      "must be an array of strings; set shell to true to run a shell command",
    )
  | _ =>
    let* tokens = Decode.list(decodeToken, path, json);
    switch (tokens) {
    | [] => Decode.fail(path, "must not be empty")
    | [Placeholder(_), ..._] =>
      Decode.fail(path ++ "[0]", "must be the literal program to run")
    | [Literal(_), ..._] => Ok(Argv(tokens))
    };
  };

type shellContext =
  | Unquoted
  | SingleQuoted
  | DoubleQuoted
  | Backquoted
  | Comment;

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

let shellPlaceholderAt = (text, index, ~declared) =>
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

let tokenizeShell = (path, text, ~declared) => {
  let length = String.length(text);
  let at = index => index >= 0 && index < length ? Some(text.[index]) : None;
  let wordStart = index =>
    Option.fold(~none=true, ~some=startsWord, at(index - 1));
  let wordEnd = index => Option.fold(~none=true, ~some=endsWord, at(index));
  let commentStart = index =>
    Option.fold(~none=true, ~some=endsWord, at(index - 1));
  let hereDocument = index =>
    at(index + 1) == Some('<')
    && at(index + 2) != Some('<')
    && at(index - 1) != Some('<');
  let literal = (start, stop, tokens) =>
    stop > start
      ? [Literal(String.sub(text, start, stop - start)), ...tokens] : tokens;
  let fail = (name, reason) =>
    Decode.fail(
      path,
      Printf.sprintf("placeholder %s %s", placeholder(name), reason),
    );
  let rec scan = (index, start, context, afterHereDocument, tokens) =>
    if (index >= length) {
      Ok(List.rev(literal(start, length, tokens)));
    } else {
      switch (shellPlaceholderAt(text, index, ~declared)) {
      | Some(name) =>
        let close = index + String.length(name) + 2;
        switch (context) {
        | SingleQuoted
        | DoubleQuoted =>
          fail(name, "must not be quoted: values are quoted automatically")
        | Backquoted => fail(name, "must not be inside backquotes")
        | Comment => fail(name, "must not be inside a comment")
        | Unquoted when afterHereDocument =>
          fail(name, "must not follow a here-document")
        | Unquoted when !(wordStart(index) && wordEnd(close)) =>
          fail(name, "must be a separate shell word")
        | Unquoted =>
          scan(
            close,
            close,
            Unquoted,
            false,
            [Placeholder(name), ...literal(start, index, tokens)],
          )
        };
      | None =>
        let continue = context =>
          scan(index + 1, start, context, afterHereDocument, tokens);
        switch (context, text.[index]) {
        | (Unquoted | DoubleQuoted | Backquoted, '\\') =>
          scan(index + 2, start, context, afterHereDocument, tokens)
        | (Unquoted, '\'') => continue(SingleQuoted)
        | (Unquoted, '"') => continue(DoubleQuoted)
        | (Unquoted, '`') => continue(Backquoted)
        | (Unquoted, '#') when commentStart(index) => continue(Comment)
        | (Unquoted, '<') when hereDocument(index) =>
          scan(index + 2, start, Unquoted, true, tokens)
        | (SingleQuoted, '\'')
        | (DoubleQuoted, '"')
        | (Backquoted, '`')
        | (Comment, '\n') => continue(Unquoted)
        | _ => continue(context)
        };
      };
    };
  scan(0, 0, Unquoted, false, []);
};

let decodeShell = (~declared, path, json) => {
  let* text = Decode.string(path, json);
  if (String.trim(text) == "") {
    Decode.fail(path, "must not be empty");
  } else {
    let* tokens = tokenizeShell(path, text, ~declared);
    Ok(Shell(tokens));
  };
};

let tokenPlaceholder = token =>
  switch (token) {
  | Placeholder(name) => Some(name)
  | Literal(_) => None
  };

let commandPlaceholders = command =>
  switch (command) {
  | Argv(tokens)
  | Shell(tokens) =>
    Names.Set.of_list(List.filter_map(tokenPlaceholder, tokens))
  };

let conditionNames = parameters =>
  Names.Map.fold(
    (_, param, names) =>
      switch (param.requirement) {
      | RequiredWhen(conditions) =>
        Names.Set.union(Names.keys(conditions), names)
      | Required
      | Optional => names
      },
    parameters,
    Names.Set.empty,
  );

let checkReferences = (path, command, env, parameters) => {
  let declared = Names.keys(parameters);
  let used =
    Names.Set.union(
      commandPlaceholders(command),
      Names.Map.fold(
        (_, token, used) =>
          switch (tokenPlaceholder(token)) {
          | Some(name) => Names.Set.add(name, used)
          | None => used
          },
        env,
        Names.Set.empty,
      ),
    );
  switch (
    Names.Set.min_elt_opt(Names.Set.diff(used, declared)),
    Names.Set.min_elt_opt(Names.Set.diff(declared, used)),
    Names.Set.min_elt_opt(
      Names.Set.diff(conditionNames(parameters), declared),
    ),
  ) {
  | (Some(name), _, _) =>
    Decode.fail(
      path,
      Printf.sprintf("uses an undeclared parameter \"%s\"", name),
    )
  | (None, Some(name), _) =>
    Decode.fail(
      path,
      Printf.sprintf("declares an unused parameter \"%s\"", name),
    )
  | (None, None, Some(name)) =>
    Decode.fail(
      path,
      Printf.sprintf(
        "requiredWhen refers to an unknown parameter \"%s\"",
        name,
      ),
    )
  | (None, None, None) => Ok()
  };
};

let decodeOutput = (path, fields) => {
  let* maxLines =
    Decode.fieldOr(
      Decode.positiveInt,
      "maxLines",
      ~default=defaultOutput.maxLines,
      path,
      fields,
    );
  let* maxBytes =
    Decode.fieldOr(
      Decode.positiveInt,
      "maxBytes",
      ~default=defaultOutput.maxBytes,
      path,
      fields,
    );
  Ok({
    maxLines,
    maxBytes,
  });
};

let decodeEnvironment = (~defaults, path, fields) => {
  let* inherits =
    Decode.fieldOr(
      Decode.bool,
      "inheritEnv",
      ~default=defaults.inherits,
      path,
      fields,
    );
  let* allowed = Decode.optionalField(strings, "allowedEnv", path, fields);
  switch (inherits, allowed) {
  | (true, Some(_)) =>
    Decode.fail(
      path ++ ".allowedEnv",
      "only applies when inheritEnv is false",
    )
  | (false, Some(allowed)) =>
    Ok({
      inherits,
      allowed,
    })
  | (_, None) =>
    Ok({
      inherits,
      allowed: defaults.allowed,
    })
  };
};

let decode = (~environment as defaults, name, path, json) => {
  let* fields = Decode.object_(path, json);
  let* description = Decode.field(Decode.string, "description", path, fields);
  let* shell =
    Decode.fieldOr(Decode.bool, "shell", ~default=false, path, fields);
  let* parameters =
    Decode.fieldOr(
      Decode.dict(decodeParam),
      "parameters",
      ~default=Names.Map.empty,
      path,
      fields,
    );
  let* command =
    Decode.field(
      shell ? decodeShell(~declared=Names.keys(parameters)) : decodeArgv,
      "command",
      path,
      fields,
    );
  let* timeout =
    Decode.fieldOr(
      Decode.positiveInt,
      "timeout",
      ~default=defaultTimeout,
      path,
      fields,
    );
  let* cwd = Decode.optionalField(Decode.string, "cwd", path, fields);
  let* env =
    Decode.fieldOr(
      Decode.dict(_ => decodeToken),
      "env",
      ~default=Names.Map.empty,
      path,
      fields,
    );
  let* environment = decodeEnvironment(~defaults, path, fields);
  let* output = decodeOutput(path, fields);
  let* () = checkReferences(path, command, env, parameters);
  Ok({
    name,
    description,
    command,
    parameters,
    timeout,
    cwd,
    env,
    environment,
    output,
  });
};
