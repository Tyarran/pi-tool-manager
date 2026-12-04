let presetName: (~available: Names.Set.t, string) => result(string, string);

let adjustments: string => result(list(Selection.modifier), string);

type historyRequest =
  | Toggle
  | Show(int);

let historyRequest: string => result(historyRequest, string);
