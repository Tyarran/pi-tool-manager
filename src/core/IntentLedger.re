type problem =
  | Invalid(Intent.invalid)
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

type t = Names.Map.t(call);

let empty = Names.Map.empty;

let record = (ledger, ~toolCallId, ~tool, state) =>
  Names.Map.add(
    toolCallId,
    {
      tool,
      state,
    },
    ledger,
  );

let declare = (ledger, ~toolCallId, ~tool, declaration) =>
  Names.Map.mem(toolCallId, ledger)
    ? ledger : record(ledger, ~toolCallId, ~tool, Pending(declaration));

let verdictOfDeclaration = (declaration: Intent.declaration) =>
  switch (declaration) {
  | Given(text) =>
    Intent({
      text,
      source: Declared,
    })
  | Invalid(invalid) => Rejected(Invalid(invalid))
  };

let declared = (ledger, ~toolCallId, ~tool) =>
  switch (Names.Map.find_opt(toolCallId, ledger)) {
  | None => Rejected(Invalid(Missing))
  | Some({ state: Checked(_), _ }) => Rejected(Reused)
  | Some({ tool: declaredFor, _ }) when declaredFor != tool =>
    Rejected(OtherTool(declaredFor))
  | Some({ state: Pending(declaration), _ }) =>
    verdictOfDeclaration(declaration)
  };

let inherited = (ledger, parentToolCallId) =>
  switch (Names.Map.find_opt(parentToolCallId, ledger)) {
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
  | Rejected(Invalid(_) | OtherTool(_))
  | Intent(_)
  | NoIntent => (
      verdict,
      record(ledger, ~toolCallId, ~tool, Checked(intentOf(verdict))),
    )
  };
};

let finish = (ledger, toolCallId) => Names.Map.remove(toolCallId, ledger);

let clear = _ledger => empty;
