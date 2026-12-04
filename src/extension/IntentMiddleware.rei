let claim: (list(Pi.toolInfo), Pi.toolCall) => IntentLedger.verdict;

let streamedCall: Pi.messageUpdate => option(Transcript.toolCall);

let load: Pi.context => unit;

let register: Pi.api => unit;
