type t = {
  text: string,
  truncated: bool,
  keptLines: int,
  totalLines: int,
};

type buffer;

let buffer: (~maxBytes: int) => buffer;

let append: (buffer, string) => buffer;

let overflowed: buffer => bool;

let window: buffer => string;

let tailOf: (~maxLines: int, ~maxBytes: int, buffer) => t;

let withNotice: (t, ~file: option(string)) => string;
