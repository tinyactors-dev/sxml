<!-- Generated from docs/book/book.xml. -->

# Give an agent the same calculation

The agent tool uses the compiled module the browser uses. It publishes the workbook interface as a tool schema and calls `calculate` for each scenario. The agent gets the workbook’s answers as data it can cite.

## Discover and call the tool

Run the server’s checked-in conversation with Node.js. The initial response names the capability. The following response lists `compare_payments` and its input and output schemas. The next call compares three recurring extra payments. The last call deliberately supplies an out-of-range term.

```sh
node base/server.mjs < mcp-cases.ndjson
```

For recurring extra payments of 0, 200, and 400, the returned payoff months are 360, 269, and 216. The interest totals are 223,814.85, 158,889.34, and 124,307.81. The result identifies each scenario by its position in the request.

The invalid scenario comes back as a tool error with a message. A caller can fix that input and try again. Calling the module directly with the same invalid value raises the same input error before any formulas run.

## Connect an MCP client

In a client that supports spawning a local stdio MCP server, configure the command `node` and give it the absolute path to [`base/server.mjs`](/book/listings?file=base%2Fserver.mjs) as its argument. Ask the agent to compare three monthly payments, report the payoff month and interest for each, and cite the tool values. In clients with a JSON server configuration, the entry typically looks like this.

```json
{
  "mcpServers": {
    "loan-workbook": {
      "command": "node",
      "args": ["/absolute/path/to/base/server.mjs"]
    }
  }
}
```

You can run the same conversation by hand when reviewing changes. The protocol test checks discovery, structured results, matching text, and the invalid-input response.

