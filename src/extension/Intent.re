let start = (id, intent) => State.updateIntents(Names.Map.add(id, intent));

let finish = id => State.updateIntents(Names.Map.remove(id));

let isRunning = id => Names.Map.mem(id, State.intents());

let of_ = id => Names.Map.find_opt(id, State.intents());

let during = (id, ~intent, run) => {
  start(id, intent);
  run()
  |> Js.Promise.then_(result => {
       finish(id);
       Js.Promise.resolve(result);
     })
  |> Js.Promise.catch(error => {
       finish(id);
       Js.Promise.reject(Js.Exn.anyToExnInternal(error));
     });
};
