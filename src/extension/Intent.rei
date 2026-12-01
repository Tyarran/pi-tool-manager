let isRunning: string => bool;

let of_: string => option(string);

let during:
  (string, ~intent: string, unit => Js.Promise.t('a)) => Js.Promise.t('a);
