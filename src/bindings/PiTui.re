type theme;

type component;

[@mel.send] external fg: (theme, string, string) => string = "fg";

[@mel.new] [@mel.module "@earendil-works/pi-tui"]
external newText: (string, int, int) => component = "Text";

[@mel.send] external render: (component, int) => array(string) = "render";

let line = content => newText(content, 1, 0);

[@mel.send] external setText: (component, string) => unit = "setText";

type live = {
  render: int => array(string),
  invalidate: unit => unit,
};

external fromLive: live => component = "%identity";

let live = draw =>
  fromLive({
    render: width =>
      switch (draw()) {
      | Some(component) => render(component, width)
      | None => [||]
      },
    invalidate: () => (),
  });
