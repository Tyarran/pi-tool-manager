type t = {
  text: string,
  truncated: bool,
  keptLines: int,
  totalLines: int,
};

let utf8Size = code =>
  if (code < 0x80) {
    1;
  } else if (code < 0x800 || code >= 0xD800 && code <= 0xDFFF) {
    2;
  } else {
    3;
  };

let byteLength = text => {
  let length = Js.String.length(text);
  let rec count = (index, total) =>
    index >= length
      ? total
      : count(
          index + 1,
          total + utf8Size(int_of_float(Js.String.charCodeAt(~index, text))),
        );
  count(0, 0);
};

let keepTail = (~maxLines, ~maxBytes, ~totalLines, text) => {
  let lines = String.split_on_char('\n', text);
  let rec keep = (kept, count, bytes, remaining) =>
    switch (remaining) {
    | [] => kept
    | [line, ...rest] =>
      let size = byteLength(line) + (count == 0 ? 0 : 1);
      count >= maxLines || bytes + size > maxBytes
        ? kept : keep([line, ...kept], count + 1, bytes + size, rest);
    };
  let kept = keep([], 0, 0, List.rev(lines));
  let keptLines = List.length(kept);
  {
    text: String.concat("\n", kept),
    truncated: keptLines < totalLines,
    keptLines,
    totalLines,
  };
};

let newlines = text => {
  let rec count = (start, total) =>
    switch (Js.String.indexOf(~search="\n", ~start, text)) {
    | (-1) => total
    | index => count(index + 1, total + 1)
    };
  count(0, 0);
};

let tail = (~maxLines, ~maxBytes, text) =>
  keepTail(~maxLines, ~maxBytes, ~totalLines=newlines(text) + 1, text);

type buffer = {
  window: string,
  newlines: int,
  size: int,
  capacity: int,
};

let buffer = (~maxBytes) => {
  window: "",
  newlines: 0,
  size: 0,
  capacity: maxBytes + 1,
};

let append = (buffer, chunk) => {
  let window = buffer.window ++ chunk;
  let length = Js.String.length(window);
  {
    ...buffer,
    window:
      length > buffer.capacity
        ? Js.String.slice(~start=length - buffer.capacity, window) : window,
    newlines: buffer.newlines + newlines(chunk),
    size: buffer.size + Js.String.length(chunk),
  };
};

let overflowed = buffer => buffer.size > buffer.capacity;

let window = buffer => buffer.window;

let tailOf = (~maxLines, ~maxBytes, buffer) =>
  keepTail(
    ~maxLines,
    ~maxBytes,
    ~totalLines=buffer.newlines + 1,
    buffer.window,
  );

let withNotice = (output, ~file) =>
  Printf.sprintf(
    "[Output truncated: last %d of %d lines. %s]\n%s",
    output.keptLines,
    output.totalLines,
    switch (file) {
    | Some(file) => "Full output saved to: " ++ file
    | None => "The full output could not be saved"
    },
    output.text,
  );
