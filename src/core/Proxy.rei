let toolCall: string;

let toolFind: string;

let tools: Names.Set.t;

let callParameters: Js.Json.t;

let findParameters: Js.Json.t;

let findLimit: option(int) => int;

let checkCall:
  (
    ~selection: Names.Set.t,
    ~notCallable: Names.Set.t,
    ~tool: string,
    ~intent: string
  ) =>
  result(unit, string);

let checkFind: (~query: string) => result(unit, string);
