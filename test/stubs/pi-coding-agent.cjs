const { Text } = require("./pi-tui.cjs");

const describeLast = (context) =>
  context.lastComponent ? context.lastComponent.text : "none";

const definition = (name) => (cwd) => ({
  name,
  renderCall(args, _theme, context) {
    context.state.renders = (context.state.renders ?? 0) + 1;
    return new Text(
      `${name} call ${JSON.stringify(args)} in ${cwd} #${context.state.renders} last=${describeLast(context)}`,
    );
  },
  renderResult(result, options, _theme, context) {
    return new Text(
      `${name} result ${JSON.stringify(result.details)} of ${JSON.stringify(context.args)} expanded=${options.expanded} last=${describeLast(context)}`,
    );
  },
});

module.exports = {
  createReadToolDefinition: definition("read"),
  createBashToolDefinition: definition("bash"),
  createPowerShellToolDefinition: definition("powershell"),
  createEditToolDefinition: definition("edit"),
  createWriteToolDefinition: definition("write"),
  createGrepToolDefinition: definition("grep"),
  createFindToolDefinition: definition("find"),
  createLsToolDefinition: definition("ls"),
};
