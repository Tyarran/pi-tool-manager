open Jest;
open Expect;

let intentProperty = {|"_intent":{"type":"string","minLength":1,"description":"Briefly explain why this tool call is necessary to achieve the user's current objective."}|};

let enrich = text =>
  IntentSchema.enrich(Helpers.json(text)) |> Result.map(Js.Json.stringify);

describe("IntentSchema.enrich", () => {
  testAll(
    "adds a required _intent parameter",
    [
      (
        {|{"type": "object", "properties": {"path": {"type": "string"}}, "required": ["path"]}|},
        {|{"type":"object","properties":{"path":{"type":"string"},|}
        ++ intentProperty
        ++ {|},"required":["path","_intent"]}|},
      ),
      (
        {|{"type": "object", "required": ["a"], "properties": {"a": {}}, "additionalProperties": false}|},
        {|{"type":"object","required":["a","_intent"],"properties":{"a":{},|}
        ++ intentProperty
        ++ {|},"additionalProperties":false}|},
      ),
      (
        {|{"type": "object"}|},
        {|{"type":"object","properties":{|}
        ++ intentProperty
        ++ {|},"required":["_intent"]}|},
      ),
      (
        {|{"type": "object", "properties": {}, "$defs": {"x": {"oneOf": []}}, "patternProperties": {"^x_": {}}}|},
        {|{"type":"object","properties":{|}
        ++ intentProperty
        ++ {|},"$defs":{"x":{"oneOf":[]}},"patternProperties":{"^x_":{}},"required":["_intent"]}|},
      ),
    ],
    ((schema, expected)) =>
    expect(enrich(schema)) |> toEqual(Ok(expected))
  );

  test("counts _intent in the limits on the number of properties", () =>
    expect(
      enrich({|{"type": "object", "minProperties": 1, "maxProperties": 2}|}),
    )
    |> toEqual(
         Ok(
           {|{"type":"object","minProperties":2,"maxProperties":3,"properties":{|}
           ++ intentProperty
           ++ {|},"required":["_intent"]}|},
         ),
       )
  );

  test("leaves the original schema untouched", () => {
    let text = {|{"type": "object", "properties": {"path": {"type": "string"}}, "required": ["path"]}|};
    let schema = Helpers.json(text);
    ignore(IntentSchema.enrich(schema));
    expect(Js.Json.stringify(schema))
    |> toEqual(Js.Json.stringify(Helpers.json(text)));
  });

  test("is idempotent", () => {
    let once =
      Helpers.ok(
        IntentSchema.enrich(Helpers.json({|{"type": "object"}|}))
        |> Result.map_error(_ => "unsupported"),
      );
    expect(IntentSchema.enrich(once) == Ok(once)) |> toBe(true);
  });

  testAll(
    "refuses the schemas it cannot extend without changing their meaning",
    [
      (
        {|{"type": "object", "properties": {"_intent": {}}}|},
        IntentSchema.Collision,
      ),
      ({|{"type": "object", "required": ["_intent"]}|}, Collision),
      ({|{"type": "string"}|}, NotAnObject),
      ({|{"properties": {}}|}, NotAnObject),
      ({|[]|}, NotAnObject),
      ({|{"type": "object", "$ref": "#/$defs/a"}|}, Keyword("$ref")),
      ({|{"type": "object", "allOf": [{}]}|}, Keyword("allOf")),
      ({|{"type": "object", "anyOf": [{}]}|}, Keyword("anyOf")),
      ({|{"type": "object", "oneOf": [{}]}|}, Keyword("oneOf")),
      (
        {|{"type": "object", "propertyNames": {}}|},
        Keyword("propertyNames"),
      ),
      ({|{"type": "object", "if": {}}|}, Keyword("if")),
      ({|{"type": "object", "not": {}}|}, Keyword("not")),
      ({|{"type": "object", "const": {}}|}, Keyword("const")),
      ({|{"type": "object", "enum": [{}]}|}, Keyword("enum")),
      ({|{"type": "object", "properties": []}|}, Keyword("properties")),
      ({|{"type": "object", "required": [1]}|}, Keyword("required")),
      (
        {|{"type": "object", "patternProperties": {"^_": {"type": "number"}}}|},
        Keyword("patternProperties"),
      ),
      (
        {|{"type": "object", "patternProperties": {"(": {}}}|},
        Keyword("patternProperties"),
      ),
    ],
    ((schema, expected)) =>
    expect(IntentSchema.enrich(Helpers.json(schema)))
    |> toEqual(Error(expected))
  );
});

external undefinedJson: Js.Undefined.t(Js.Json.t) => Js.Json.t = "%identity";

describe("IntentSchema.takesIntent", () => {
  testAll(
    "refuses fields set to undefined without throwing",
    ["properties", "required"],
    key => {
      let schema =
        Json.object_([
          ("type", Js.Json.string("object")),
          (key, undefinedJson(Js.Undefined.empty)),
        ]);
      expect((
        IntentSchema.enrich(schema),
        IntentSchema.takesIntent(schema),
      ))
      |> toEqual((Error(IntentSchema.Keyword(key)), false));
    },
  );

  testAll(
    "tells whether enrich adds the parameter",
    [
      ({|{"type": "object", "properties": {"path": {}}}|}, true),
      ({|{"type": "object", "required": [null]}|}, false),
      ({|{"type": "object", "properties": {"_intent": {}}}|}, false),
      ({|{"type": "string"}|}, false),
      (
        {|{"type": "object", "properties": {"_intent": {"type": "string", "minLength": 1, "description": "Briefly explain why this tool call is necessary to achieve the user's current objective."}}, "required": ["_intent"]}|},
        false,
      ),
    ],
    ((schema, expected)) => {
      let schema = Helpers.json(schema);
      expect((
        IntentSchema.takesIntent(schema),
        switch (IntentSchema.enrich(schema)) {
        | Ok(enriched) => enriched !== schema
        | Error(_) => false
        },
      ))
      |> toEqual((expected, expected));
    },
  );
});
