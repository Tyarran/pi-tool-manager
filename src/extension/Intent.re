let running = ref(Names.Set.empty);

let start = id => running := Names.Set.add(id, running^);

let finish = id => running := Names.Set.remove(id, running^);

let isRunning = id => Names.Set.mem(id, running^);

let during = (id, run) => {
  start(id);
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
