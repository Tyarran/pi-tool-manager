import assert from "node:assert/strict";
import { mkdtempSync, rmSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { after, test } from "node:test";
import { fauxAssistantMessage, fauxProvider, fauxText, fauxToolCall, getCurrentTools } from "@earendil-works/pi-ai";
import {
  createAgentSession,
  DefaultResourceLoader,
  ModelRuntime,
  SessionManager,
  SettingsManager,
} from "@earendil-works/pi-coding-agent";
import activate from "../../index.js";

const directory = mkdtempSync(join(tmpdir(), "pi-tool-manager-real-"));
after(() => rmSync(directory, { recursive: true, force: true }));

const settings = (strictIntent = false, intents = true, presets = {}) => ({
  compaction: { enabled: false },
  "pi-tool-manager": {
    baseTools: ["read", "strict_echo", "script"],
    strictIntent,
    intents,
    presets,
  },
});

const testTools = (received) => (pi) => {
  pi.registerTool({
    name: "strict_echo",
    label: "Strict echo",
    description: "Echo a text",
    parameters: {
      type: "object",
      properties: { text: { type: "string" } },
      required: ["text"],
      additionalProperties: false,
    },
    async execute(id, params) {
      received.push([id, params]);
      await new Promise((resolve) => setTimeout(resolve, 10));
      return { content: [{ type: "text", text: `echo ${params.text}` }], details: {} };
    },
  });
  pi.registerTool({
    name: "script",
    label: "Script",
    description: "Run a script that echoes through another tool",
    parameters: { type: "object", properties: {} },
    async execute(_id, _params, _signal, _onUpdate, ctx) {
      const outcome = await ctx.executeTool("strict_echo", { text: "nested" });
      return { content: outcome.result.content, details: {}, isError: outcome.isError };
    },
  });
};

const startSession = async ({ responses, sessionManager, strictIntent = false, intents = true, presets = {}, clients = [], received = [], uiContext, tokensPerSecond }) => {
  const faux = fauxProvider({ provider: "faux", models: [{ id: "faux-1" }], tokensPerSecond });
  faux.setResponses(responses);
  const settingsManager = SettingsManager.inMemory(settings(strictIntent, intents, presets));
  const resourceLoader = new DefaultResourceLoader({
    cwd: directory,
    agentDir: join(directory, "agent"),
    settingsManager,
    extensionFactories: [testTools(received), ...clients, activate],
    noSkills: true,
    noPromptTemplates: true,
    noThemes: true,
    noContextFiles: true,
  });
  await resourceLoader.reload();
  const modelRuntime = await ModelRuntime.create({
    authPath: join(directory, "agent", "auth.json"),
    modelsPath: join(directory, "agent", "models.json"),
  });
  modelRuntime.registerNativeProvider(faux.provider);
  await modelRuntime.setRuntimeApiKey("faux", "key");
  const { session } = await createAgentSession({
    cwd: directory,
    agentDir: join(directory, "agent"),
    model: faux.getModel(),
    thinkingLevel: "off",
    modelRuntime,
    resourceLoader,
    sessionManager: sessionManager ?? SessionManager.inMemory(directory),
    settingsManager,
  });
  await session.bindExtensions(uiContext ? { uiContext } : {});
  return { session, faux, received };
};

const toolCallArguments = (messages) =>
  messages
    .filter((message) => message.role === "assistant")
    .flatMap((message) => message.content.filter((block) => block.type === "toolCall"))
    .map((block) => block.arguments);

const toolResults = (session) =>
  session.sessionManager
    .getBranch()
    .filter((entry) => entry.type === "message" && entry.message.role === "toolResult")
    .map((entry) => entry.message.content.map((content) => content.text).join(""));

const parallelCalls = () =>
  fauxAssistantMessage(
    [
      fauxToolCall("strict_echo", { text: "a", _intent: "Echo a" }, { id: "call-a" }),
      fauxToolCall("strict_echo", { text: "b", _intent: "Echo b" }, { id: "call-b" }),
      fauxToolCall("strict_echo", { text: "c" }, { id: "call-c" }),
    ],
    { stopReason: "toolUse" },
  );

test("pi validates and runs native calls without the intent, in parallel", async () => {
  const seen = [];
  const { session, faux, received } = await startSession({
    responses: [
      (context) => {
        seen.push(getCurrentTools(context.messages));
        return parallelCalls();
      },
      (context) => {
        seen.push(toolCallArguments(context.messages));
        return fauxAssistantMessage("done");
      },
    ],
  });
  await session.prompt("go");

  const echo = seen[0].find((tool) => tool.name === "strict_echo");
  assert.deepEqual(echo.parameters.required, ["text", "_intent"]);
  assert.equal(echo.parameters.additionalProperties, false);
  assert.deepEqual(
    session.getAllTools().find((tool) => tool.name === "strict_echo").parameters.required,
    ["text"],
  );
  assert.deepEqual(
    received.map(([id, params]) => [id, params]),
    [
      ["call-a", { text: "a" }],
      ["call-b", { text: "b" }],
    ],
  );
  assert.deepEqual(toolResults(session), [
    "echo a",
    "echo b",
    'Tool "strict_echo" requires a non-empty "_intent" argument explaining why this operation is necessary.',
  ]);
  assert.deepEqual(toolCallArguments(session.messages), [{ text: "a" }, { text: "b" }, { text: "c" }]);
  assert.deepEqual(seen[1], [{ text: "a", _intent: "Echo a" }, { text: "b", _intent: "Echo b" }, { text: "c" }]);
  assert.equal(faux.state.callCount, 2);
  const intents = session.sessionManager
    .getEntries()
    .filter((entry) => entry.type === "custom" && entry.customType === "pi-tool-manager.intents")
    .flatMap((entry) => entry.data.intents.map((intent) => intent.intent));
  assert.deepEqual(intents, ["Echo a", "Echo b"]);
  session.dispose();
});

test("the intents of an answer show in one block, added while it streams, untouched tools", async () => {
  const { session } = await startSession({ responses: [parallelCalls(), fauxAssistantMessage("done")] });
  const events = [];
  session.subscribe((event) => {
    if (event.type === "entry_appended" && event.entry.customType === "pi-tool-manager.intent-block") {
      events.push(`block ${event.entry.data.firstToolCallId}`);
    }
    if (event.type === "message_end" && event.message.role === "assistant") {
      events.push("answer end");
    }
  });
  await session.prompt("go");
  assert.deepEqual(events, ["block call-a", "answer end", "answer end"]);
  assert.equal(session.extensionRunner.resolveToolRenderers("edit", () => undefined), undefined);

  const { CustomEntryComponent } = await import(
    "../../node_modules/@earendil-works/pi-coding-agent/dist/modes/interactive/components/custom-entry.js"
  );
  const { initTheme } = await import(
    "../../node_modules/@earendil-works/pi-coding-agent/dist/modes/interactive/theme/theme.js"
  );
  initTheme("dark");
  const renderer = session.extensionRunner.getEntryRenderer("pi-tool-manager.intent-block");
  const [entry] = session.sessionManager
    .getEntries()
    .filter((entry) => entry.customType === "pi-tool-manager.intent-block");
  const lines = new CustomEntryComponent(entry, renderer)
    .render(60)
    .map((line) => line.replace(/\x1b\[[0-9;]*m/g, "").trim());
  assert.deepEqual(lines, ["", "◆ Echo a", "◆ Echo b"]);
  session.dispose();
});

test("the working message shows the intents, then goes back to the default", async () => {
  const messages = [];
  const uiContext = new Proxy(
    { setWorkingMessage: (message) => messages.push(message) },
    { get: (target, key) => target[key] ?? (() => undefined) },
  );
  const { session } = await startSession({ responses: [parallelCalls(), fauxAssistantMessage("done")], uiContext });
  await session.prompt("go");
  assert.ok(messages.includes("Echo a"));
  assert.ok(messages.includes("Echo b"));
  assert.equal(messages.at(-1), undefined);
  assert.ok(messages.every((message) => message === undefined || !message.includes("_intent")));
  session.dispose();
});

test("without intents, pi sends the original schemas and runs plain calls", async () => {
  const seen = [];
  const { session, received } = await startSession({
    intents: false,
    strictIntent: true,
    responses: [
      (context) => {
        seen.push(getCurrentTools(context.messages));
        return fauxAssistantMessage(
          [
            fauxToolCall("strict_echo", { text: "a" }, { id: "call-a" }),
            fauxToolCall("script", {}, { id: "s" }),
          ],
          { stopReason: "toolUse" },
        );
      },
      fauxAssistantMessage("done"),
    ],
  });
  await session.prompt("go");
  const echo = seen[0].find((tool) => tool.name === "strict_echo");
  assert.deepEqual(echo.parameters.required, ["text"]);
  assert.equal(echo.parameters.properties._intent, undefined);
  assert.deepEqual(received, [["call-a", { text: "a" }], ["s/1", { text: "nested" }]]);
  assert.deepEqual(toolResults(session), ["echo a", "echo nested"]);
  assert.equal(
    session.sessionManager.getEntries().filter((entry) => entry.type === "custom").length,
    0,
  );
  session.dispose();
});

test("a resumed session sends the intents of its history again", async () => {
  const sessionDirectory = join(directory, "sessions");
  const first = await startSession({
    responses: [parallelCalls(), fauxAssistantMessage("done")],
    sessionManager: SessionManager.create(directory, sessionDirectory),
  });
  await first.session.prompt("go");
  const file = first.session.sessionFile;
  first.session.dispose();

  const seen = [];
  const resumed = await startSession({
    responses: [
      (context) => {
        seen.push(toolCallArguments(context.messages));
        return fauxAssistantMessage(fauxText("again"));
      },
    ],
    sessionManager: SessionManager.open(file, sessionDirectory),
  });
  await resumed.session.prompt("again");
  assert.deepEqual(toolCallArguments(resumed.session.messages), [{ text: "a" }, { text: "b" }, { text: "c" }]);
  assert.deepEqual(seen[0], [{ text: "a", _intent: "Echo a" }, { text: "b", _intent: "Echo b" }, { text: "c" }]);
  resumed.session.dispose();
});

const persistedIntents = (session) =>
  session.sessionManager
    .getEntries()
    .filter((entry) => entry.type === "custom" && entry.customType === "pi-tool-manager.intents")
    .flatMap((entry) => entry.data.intents.map((intent) => intent.intent));

const recordStreamedArguments = (session, onUpdate = () => {}) => {
  const updates = [];
  session.subscribe((event) => {
    if (event.type !== "message_update" || event.message.role !== "assistant") return;
    for (const block of event.message.content) {
      if (block.type === "toolCall") {
        updates.push([event.assistantMessageEvent.type, block.id, JSON.stringify(block.arguments)]);
      }
    }
    onUpdate(event);
  });
  return updates;
};

const longIntent = (text) => `${text}, a long intent that streams over many argument deltas`;

test("streamed tool calls never show the intent, and run with it", async () => {
  const { session, received } = await startSession({
    strictIntent: true,
    tokensPerSecond: 1e9,
    responses: [
      fauxAssistantMessage(
        [
          fauxToolCall("strict_echo", { _intent: longIntent("Echo a"), text: "a" }, { id: "call-a" }),
          fauxToolCall("strict_echo", { text: "b", _intent: longIntent("Echo b") }, { id: "call-b" }),
        ],
        { stopReason: "toolUse" },
      ),
      fauxAssistantMessage("done"),
    ],
  });
  const updates = recordStreamedArguments(session);
  await session.prompt("go");

  assert.ok(updates.some(([type]) => type === "toolcall_delta"));
  assert.deepEqual(updates.filter(([, , args]) => args.includes("_intent")), []);
  assert.deepEqual(received, [
    ["call-a", { text: "a" }],
    ["call-b", { text: "b" }],
  ]);
  assert.deepEqual(persistedIntents(session), [longIntent("Echo a"), longIntent("Echo b")]);
  assert.deepEqual(toolCallArguments(session.messages), [{ text: "a" }, { text: "b" }]);
  session.dispose();
});

test("an aborted stream keeps no intent in the arguments", async () => {
  const { session, received } = await startSession({
    tokensPerSecond: 1e9,
    responses: [
      fauxAssistantMessage(
        [fauxToolCall("strict_echo", { text: "a", _intent: longIntent("Echo a") }, { id: "call-a" })],
        { stopReason: "toolUse" },
      ),
    ],
  });
  let deltas = 0;
  const updates = recordStreamedArguments(session, (event) => {
    if (event.assistantMessageEvent.type === "toolcall_delta" && ++deltas === 3) {
      session.agent.abort();
    }
  });
  await session.prompt("go");

  assert.equal(deltas, 3);
  assert.deepEqual(received, []);
  assert.deepEqual(updates.filter(([, , args]) => args.includes("_intent")), []);
  for (const args of toolCallArguments(session.messages)) {
    assert.equal(args._intent, undefined);
  }
  for (const intent of persistedIntents(session)) {
    assert.ok(longIntent("Echo a").startsWith(intent));
  }
  session.dispose();
});

test("strictIntent passes the intent of a call to the calls it makes", async () => {
  const { session, received } = await startSession({
    strictIntent: true,
    responses: [
      fauxAssistantMessage([fauxToolCall("script", { _intent: "Run the script" }, { id: "s" })], {
        stopReason: "toolUse",
      }),
      fauxAssistantMessage("done"),
    ],
  });
  await session.prompt("go");
  assert.deepEqual(received, [["s/1", { text: "nested" }]]);
  assert.deepEqual(toolResults(session), ["echo nested"]);
  session.dispose();
});

test("/tool tells the model about its new tools and resumes it", async () => {
  const seen = [];
  const { session } = await startSession({
    responses: [
      (context) => {
        const last = context.messages.at(-1);
        seen.push({
          role: last.role,
          text: last.content.map((block) => block.text).join(""),
          tools: getCurrentTools(context.messages).map((tool) => tool.name),
        });
        return fauxAssistantMessage("resumed");
      },
    ],
  });
  await session.prompt("/tool -script");
  await session.waitForIdle();

  assert.deepEqual(seen, [
    {
      role: "user",
      text: "The user changed your tools.\nRemoved: script\nContinue your task with the tools now available.",
      tools: ["read", "strict_echo"],
    },
  ]);
  session.dispose();
});

test("an extension switches the preset and adjusts the tools through the event bus", async () => {
  const seen = [];
  const client = (pi) => {
    pi.events.on("tool-manager:ready", () => {
      seen.push("ready");
      pi.events.emit("tool-manager:switch-preset", { source: "client", preset: "echo-only" });
      pi.events.emit("tool-manager:add-tools", { source: "client", tools: ["read"] });
    });
  };
  const { session } = await startSession({
    responses: [],
    presets: { "echo-only": ["strict_echo"] },
    clients: [client],
  });
  assert.deepEqual(seen, ["ready"]);
  assert.deepEqual(session.getActiveToolNames().filter((name) => ["read", "strict_echo", "script"].includes(name)).sort(), [
    "read",
    "strict_echo",
  ]);
  session.dispose();
});
