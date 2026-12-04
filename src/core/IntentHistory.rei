type item = {
  time: Js.Date.t,
  tool: string,
  text: string,
};

let recent: (~limit: int, list(Js.Json.t)) => list(item);

let clock: Js.Date.t => string;
