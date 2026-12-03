type theme;

type component;

let fg: (theme, string, string) => string;

let line: string => component;

let live: (unit => option(component)) => component;
