let isRunning: string => bool;

let during: (string, unit => Js.Promise.t('a)) => Js.Promise.t('a);
