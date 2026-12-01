let running = ref(Names.Map.empty);

let start = (id, intent) => running := Names.Map.add(id, intent, running^);

let finish = id => running := Names.Map.remove(id, running^);

let isRunning = id => Names.Map.mem(id, running^);

let of_ = id => Names.Map.find_opt(id, running^);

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
