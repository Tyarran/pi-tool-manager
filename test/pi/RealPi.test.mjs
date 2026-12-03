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

const settings = (strictIntent = false) => ({
  compaction: { enabled: false },
  "pi-tool-manager": {
    baseTools: ["read", "strict_echo", "script"],
    strictIntent,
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

const startSession = async ({ responses, sessionManager, strictIntent = false, received = [] }) => {
  const faux = fauxProvider({ provider: "faux", models: [{ id: "faux-1" }] });
  faux.setResponses(responses);
  const settingsManager = SettingsManager.inMemory(settings(strictIntent));
  const resourceLoader = new DefaultResourceLoader({
    cwd: directory,
    agentDir: join(directory, "agent"),
    settingsManager,
    extensionFactories: [testTools(received), activate],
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
  await session.bindExtensions({});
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
