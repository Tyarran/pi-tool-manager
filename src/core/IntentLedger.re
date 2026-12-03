type problem =
  | Missing
  | Blank
  | NotAString
  | OtherTool(string)
  | Reused;

type verdict =
  | Intent(Intent.t)
  | NoIntent
  | Rejected(problem);

type state =
  | Pending(Intent.declaration)
  | Checked(option(Intent.t));

type call = {
  tool: string,
  state,
};

type t = {
  sessionId: string,
  calls: Names.Map.t(call),
};

let empty = (~sessionId) => {
  sessionId,
  calls: Names.Map.empty,
};

let sessionId = ledger => ledger.sessionId;

let toolCallIds = ledger => List.map(fst, Names.Map.bindings(ledger.calls));

let record = (ledger, ~toolCallId, ~tool, state) => {
  ...ledger,
  calls:
    Names.Map.add(
      toolCallId,
      {
        tool,
        state,
      },
      ledger.calls,
    ),
};

let declare = (ledger, ~toolCallId, ~tool, declaration) =>
  Names.Map.mem(toolCallId, ledger.calls)
    ? ledger : record(ledger, ~toolCallId, ~tool, Pending(declaration));

let verdictOfDeclaration = (declaration: Intent.declaration) =>
  switch (declaration) {
  | Given(text) =>
    Intent({
      text,
      source: Declared,
    })
  | Missing => Rejected(Missing)
  | Blank => Rejected(Blank)
  | NotAString => Rejected(NotAString)
  };

let declared = (ledger, ~toolCallId, ~tool) =>
  switch (Names.Map.find_opt(toolCallId, ledger.calls)) {
  | None => Rejected(Missing)
  | Some({ state: Checked(_), _ }) => Rejected(Reused)
  | Some({ tool: declaredFor, _ }) when declaredFor != tool =>
    Rejected(OtherTool(declaredFor))
  | Some({ state: Pending(declaration), _ }) =>
    verdictOfDeclaration(declaration)
  };

let inherited = (ledger, parentToolCallId) =>
  switch (Names.Map.find_opt(parentToolCallId, ledger.calls)) {
  | Some({ state: Checked(Some(intent)), _ }) =>
    Intent({
      text: intent.text,
      source: Inherited,
    })
  | Some({ state: Checked(None) | Pending(_), _ })
  | None => NoIntent
  };

let verdictOf = (ledger, ~toolCallId, ~tool, ~parentToolCallId, ~required) =>
  switch (parentToolCallId) {
  | Some(parent) => inherited(ledger, parent)
  | None when required => declared(ledger, ~toolCallId, ~tool)
  | None => NoIntent
  };

let intentOf = verdict =>
  switch (verdict) {
  | Intent(intent) => Some(intent)
  | NoIntent
  | Rejected(_) => None
  };

let claim = (ledger, ~toolCallId, ~tool, ~parentToolCallId, ~required) => {
  let verdict =
    verdictOf(ledger, ~toolCallId, ~tool, ~parentToolCallId, ~required);
  switch (verdict) {
  | Rejected(Reused) => (verdict, ledger)
  | Rejected(Missing | Blank | NotAString | OtherTool(_))
  | Intent(_)
  | NoIntent => (
      verdict,
      record(ledger, ~toolCallId, ~tool, Checked(intentOf(verdict))),
    )
  };
};

let finish = (ledger, toolCallId) => {
  ...ledger,
  calls: Names.Map.remove(toolCallId, ledger.calls),
};

let clear = ledger => {
  ...ledger,
  calls: Names.Map.empty,
};
