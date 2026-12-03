let all: Pi.api => list(Pi.toolInfo);

let names: list(Pi.toolInfo) => Names.Set.t;

let find: (list(Pi.toolInfo), string) => option(Pi.toolInfo);

let callable: Pi.toolInfo => bool;

let takesIntent: (list(Pi.toolInfo), string) => bool;
