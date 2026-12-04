type t = {
  members: Names.Map.t(list(string)),
  current: option(string),
};

let empty = {
  members: Names.Map.empty,
  current: None,
};

let remember = (groups, toolCallIds) =>
  switch (toolCallIds) {
  | [first, ..._] => {
      ...groups,
      members: Names.Map.add(first, toolCallIds, groups.members),
    }
  | [] => groups
  };

let join = (groups, toolCallId) =>
  switch (groups.current) {
  | Some(first) =>
    let members =
      Option.value(Names.Map.find_opt(first, groups.members), ~default=[]);
    (
      false,
      {
        ...groups,
        members:
          Names.Map.add(first, members @ [toolCallId], groups.members),
      },
    );
  | None => (
      true,
      {
        members: Names.Map.add(toolCallId, [toolCallId], groups.members),
        current: Some(toolCallId),
      },
    )
  };

let close = groups => {
  ...groups,
  current: None,
};

let group = (groups, first) =>
  Option.value(Names.Map.find_opt(first, groups.members), ~default=[first]);
