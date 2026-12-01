type file = {
  path: string,
  descriptor: Node.fileDescriptor,
};

let prefix = "pi-tool-manager-";

let retentionMs = 7. *. 24. *. 3600. *. 1000.;

let current = ref(None);

let startsWithPrefix = name =>
  String.length(name) >= String.length(prefix)
  && String.sub(name, 0, String.length(prefix)) == prefix;

let removeIfStale = (~now, path) =>
  try(
    if (now -. Node.stat(path).mtimeMs > retentionMs) {
      Node.remove(
        path,
        {
          recursive: true,
          force: true,
        },
      );
    }
  ) {
  | _ => ()
  };

let sweep = root =>
  try({
    let now = Js.Date.now();
    Node.readDirectory(root)
    |> Array.iter(name =>
         if (startsWithPrefix(name)) {
           removeIfStale(~now, Node.joinPath(root, name));
         }
       );
  }) {
  | _ => ()
  };

let directory = () =>
  switch (current^) {
  | Some(directory) => directory
  | None =>
    let root = Node.tmpdir();
    sweep(root);
    let directory = Node.mkdtemp(Node.joinPath(root, prefix));
    current := Some(directory);
    directory;
  };

let append = (file, text) =>
  try(Node.writeText(file.descriptor, text)) {
  | _ => ()
  };

let create = (~stream, text) =>
  try({
    let path =
      Node.joinPath(
        directory(),
        Printf.sprintf("%s-%s.log", stream, Node.randomUUID()),
      );
    let file = {
      path,
      descriptor: Node.openFile(path, 0o600),
    };
    append(file, text);
    Some(file);
  }) {
  | _ => None
  };

let close = file =>
  try(Node.closeFile(file.descriptor)) {
  | _ => ()
  };
