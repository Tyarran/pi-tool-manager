type file = {
  path: string,
  descriptor: Node.fileDescriptor,
};

let create: (~stream: string, string) => option(file);

let append: (file, string) => unit;

let close: file => unit;
