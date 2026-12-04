type theme;

type component;

let fg: (theme, string, string) => string;

let line: string => component;

let setText: (component, string) => unit;

let live: (unit => option(component)) => component;
